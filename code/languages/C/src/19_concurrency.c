/* -----------------------------------------------------------------------------
 * 19_concurrency.c - Doing Many Things at Once, Safely
 *
 * Concept: POSIX threads (create/join, arguments, results), data races,
 *          mutexes, condition variables (producer/consumer), C11 atomics and
 *          memory ordering, thread-local storage, splitting work across cores.
 * Use Case: Web servers handling thousands of clients, databases, game
 *          engines, compilers building files in parallel: anything that must
 *          use every CPU core or wait on many things at the same time.
 *
 * Build & run (note -pthread: it sets the right macros AND links libpthread):
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g -pthread src/19_concurrency.c -o 19_threads
 *   ./19_threads
 * Race detector build:
 *   gcc -std=c17 -Wall -Wextra -g -fsanitize=thread -pthread src/19_concurrency.c -o 19_tsan
 * -----------------------------------------------------------------------------
 */

// -----------------------------------------------------------------------------
// PROCESSES VS THREADS
// A PROCESS is a running program with its own private address space
// (lesson 18). Two processes cannot see each other's variables; they must
// communicate through pipes, sockets, files or shared memory. fork() creates
// a new process.
// A THREAD is an independent flow of execution INSIDE a process. All threads
// of a process share:   the heap, global and static variables, open files,
//                       the code itself.
// Each thread owns:     its own stack (locals, call frames), its own CPU
//                       registers (including the instruction pointer), and
//                       its own copy of _Thread_local variables.
// Sharing makes threads cheap and fast to communicate, and also dangerous:
// two threads touching the same memory at once without coordination is a
// DATA RACE, which is undefined behaviour in C11.
// -----------------------------------------------------------------------------

// With -std=c17, glibc hides everything that is not ISO C. This macro asks
// for the POSIX.1-2008 API (pthreads, sched_yield). It must appear before
// ANY #include, because the headers read it the first time they are seen.
#define _POSIX_C_SOURCE 200809L

#include <errno.h>      // EBUSY
#include <pthread.h>    // pthread_create, pthread_join, mutexes, condition variables
#include <sched.h>      // sched_yield
#include <stdatomic.h>  // atomic_long, atomic_bool, atomic_fetch_add_explicit, memory_order
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>     // strerror

#define NUM_THREADS 4
#define INCREMENTS  50000

// -----------------------------------------------------------------------------
// MACRO: CHECK_PTHREAD
// pthread functions do NOT use the -1/errno convention. They RETURN the
// error number directly (0 = success), and leave errno untouched. Wrapping
// every call keeps the checks short; the do { } while (0) idiom from
// lesson 12 makes the macro behave like a single statement.
// -----------------------------------------------------------------------------
#define CHECK_PTHREAD(call)                                                  \
    do {                                                                     \
        int rc_ = (call);                                                    \
        if (rc_ != 0) {                                                      \
            fprintf(stderr, "%s:%d: %s failed: %s\n",                        \
                    __FILE__, __LINE__, #call, strerror(rc_));               \
            exit(EXIT_FAILURE);                                              \
        }                                                                    \
    } while (0)

// -----------------------------------------------------------------------------
// STEP 1 helpers: one argument struct PER thread.
// A thread function always has the signature  void *fn(void *arg).
// -----------------------------------------------------------------------------
struct SquareJob {
    int  id;       // input
    long result;   // output, written by the worker, read by main after join
};

static void *square_worker(void *arg)
{
    struct SquareJob *job = arg;              // void * converts implicitly in C
    job->result = (long)job->id * job->id;    // each thread writes only ITS OWN struct: no race
    return job;                               // the return value is delivered to pthread_join
}

static void step1_create_and_join(void)
{
    // -------------------------------------------------------------------------
    // STEP 1: Creating and Joining Threads
    // pthread_create starts the function on a new thread and returns at once.
    // pthread_join waits for a thread to finish and collects its return
    // value. A thread that is never joined (or detached) leaks resources,
    // like memory that is never freed.
    // Industrial Note: Join also SYNCHRONISES: everything the thread wrote is
    // guaranteed visible to the joiner afterwards, so main can read
    // jobs[i].result without any lock.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 1: Creating and Joining Threads ===\n");
    pthread_t threads[NUM_THREADS];
    struct SquareJob jobs[NUM_THREADS];       // outlives the threads: they are joined below

    for (int i = 0; i < NUM_THREADS; i++) {
        jobs[i].id = i + 1;
        jobs[i].result = 0;
        CHECK_PTHREAD(pthread_create(&threads[i], NULL, square_worker, &jobs[i]));
    }
    for (int i = 0; i < NUM_THREADS; i++) {
        void *returned = NULL;
        CHECK_PTHREAD(pthread_join(threads[i], &returned));
        const struct SquareJob *done = returned;   // the pointer the worker returned
        printf("thread %d computed %d * %d = %ld\n", i, done->id, done->id, done->result);
    }
    // We print AFTER joining, in index order. Printing from inside the
    // workers would interleave in a different order on every run.

#if 0
    // CLASSIC BUG: passing the address of the loop variable.
    // Every thread receives the SAME pointer &i. By the time a thread reads
    // *arg, the loop may have advanced i (several threads see the same id)
    // or finished entirely (i no longer exists: a dangling pointer).
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, worker_reading_int, &i);
    }
#endif
}

// -----------------------------------------------------------------------------
// STEP 2 helpers: splitting work with NO shared writes.
// _Alignas(64) puts each job's `partial` at the start of its own 64-byte
// cache line. Without it, four partial sums would share one cache line, and
// every write by one core would invalidate that line in the other cores'
// caches ("false sharing"), which can make threaded code slower than serial.
// Accumulating in a local variable and storing once avoids the issue too.
// -----------------------------------------------------------------------------
struct SumJob {
    _Alignas(64) unsigned long long partial;  // output
    const unsigned *data;                     // shared input: read-only, so no race
    size_t begin, end;                        // this thread's slice [begin, end)
};

static void *sum_worker(void *arg)
{
    struct SumJob *job = arg;
    unsigned long long local = 0;             // lives in a register, private to this thread
    for (size_t i = job->begin; i < job->end; i++) {
        local += job->data[i];
    }
    job->partial = local;                     // one write at the end
    return NULL;
}

static void step2_parallel_sum(void)
{
    // -------------------------------------------------------------------------
    // STEP 2: Parallel Sum with Per-Thread Partial Results
    // The fastest synchronisation is none at all: give each thread its own
    // slice of input and its own output slot, combine after joining.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 2: Parallel Sum with Per-Thread Partial Results ===\n");
    const size_t n = 1000000;
    unsigned *data = malloc(n * sizeof *data);
    if (data == NULL) {
        exit(EXIT_FAILURE);
    }
    for (size_t i = 0; i < n; i++) {
        data[i] = (unsigned)(i + 1);          // 1, 2, ..., n
    }

    pthread_t threads[NUM_THREADS];
    struct SumJob jobs[NUM_THREADS];
    size_t chunk = n / NUM_THREADS;
    for (int t = 0; t < NUM_THREADS; t++) {
        jobs[t].data = data;
        jobs[t].begin = (size_t)t * chunk;
        jobs[t].end = (t == NUM_THREADS - 1) ? n : jobs[t].begin + chunk;   // last one takes the remainder
        jobs[t].partial = 0;
        CHECK_PTHREAD(pthread_create(&threads[t], NULL, sum_worker, &jobs[t]));
    }
    unsigned long long total = 0;
    for (int t = 0; t < NUM_THREADS; t++) {
        CHECK_PTHREAD(pthread_join(threads[t], NULL));
        printf("thread %d summed [%zu, %zu) = %llu\n", t, jobs[t].begin, jobs[t].end, jobs[t].partial);
        total += jobs[t].partial;
    }
    unsigned long long expected = (unsigned long long)n * (n + 1) / 2;   // Gauss's formula
    printf("total = %llu, expected n(n+1)/2 = %llu -> %s\n",
           total, expected, total == expected ? "correct" : "WRONG");
    printf("sizeof(struct SumJob) = %zu (padded to a full cache line)\n", sizeof(struct SumJob));
    free(data);
}

// -----------------------------------------------------------------------------
// STEP 3 helpers: a counter protected by a mutex.
// -----------------------------------------------------------------------------
struct LockedCounter {
    pthread_mutex_t lock;   // guards `value`; document which lock guards which data
    long value;
};

static void *locked_increment(void *arg)
{
    struct LockedCounter *c = arg;
    for (int i = 0; i < INCREMENTS; i++) {
        CHECK_PTHREAD(pthread_mutex_lock(&c->lock));     // only one thread may pass at a time
        c->value++;                                      // the CRITICAL SECTION: keep it tiny
        CHECK_PTHREAD(pthread_mutex_unlock(&c->lock));   // let the next thread in
    }
    return NULL;
}

static void step3_mutex(void)
{
    // -------------------------------------------------------------------------
    // STEP 3: Data Races and Mutexes
    // `counter++` looks like one operation but compiles to three:
    //     mov eax, [counter]   ; read
    //     add eax, 1           ; modify
    //     mov [counter], eax   ; write
    // Two threads can both read 41, both add 1 and both write 42: one
    // increment is lost. In C11 this is not just "a wrong number": a data
    // race is undefined behaviour, and the optimiser may keep the counter in
    // a register for the whole loop. ThreadSanitizer reports it like this:
    //     WARNING: ThreadSanitizer: data race
    //       Write of size 8 at 0x... by thread T2: #0 racy_increment 19_concurrency.c:NN
    //       Previous write of size 8 at 0x... by thread T1: ...
    // A MUTEX (mutual exclusion lock) lets only one thread at a time execute
    // the code between lock and unlock.
    //
    // DEADLOCK: thread A holds lock 1 and waits for lock 2 while thread B
    // holds lock 2 and waits for lock 1. Both wait forever. Cure: every
    // thread acquires locks in the SAME global order (e.g. always 1 then 2),
    // and never calls unknown code (callbacks) while holding a lock.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 3: Data Races and Mutexes ===\n");
#if 0
    static long racy_counter = 0;
    static void *racy_increment(void *arg) { for (int i = 0; i < INCREMENTS; i++) racy_counter++; return NULL; }
    // 4 threads -> usually prints far less than 4 * INCREMENTS, and it is UB.
#endif
    struct LockedCounter counter = { .value = 0 };
    CHECK_PTHREAD(pthread_mutex_init(&counter.lock, NULL));   // NULL = default attributes
    pthread_t threads[NUM_THREADS];
    for (int t = 0; t < NUM_THREADS; t++) {
        CHECK_PTHREAD(pthread_create(&threads[t], NULL, locked_increment, &counter));
    }
    for (int t = 0; t < NUM_THREADS; t++) {
        CHECK_PTHREAD(pthread_join(threads[t], NULL));
    }
    printf("%d threads x %d locked increments = %ld (expected %d)\n",
           NUM_THREADS, INCREMENTS, counter.value, NUM_THREADS * INCREMENTS);

    // pthread functions return error NUMBERS. trylock never blocks: if the
    // mutex is already held (even by us) it returns EBUSY immediately.
    CHECK_PTHREAD(pthread_mutex_lock(&counter.lock));
    int rc = pthread_mutex_trylock(&counter.lock);
    printf("trylock on a held mutex returned %s\n", rc == EBUSY ? "EBUSY (as expected)" : "something else");
    CHECK_PTHREAD(pthread_mutex_unlock(&counter.lock));
    CHECK_PTHREAD(pthread_mutex_destroy(&counter.lock));      // only when no thread can use it anymore
}

// -----------------------------------------------------------------------------
// STEP 4 helpers: atomics.
// -----------------------------------------------------------------------------
static atomic_long atomic_counter;   // static storage: starts at 0

static void *atomic_increment(void *arg)
{
    (void)arg;
    for (int i = 0; i < INCREMENTS; i++) {
        // One indivisible read-modify-write (`lock xadd` on x86-64).
        // relaxed = atomicity only, no ordering of OTHER memory: perfect for a
        // statistics counter that nothing else depends on.
        atomic_fetch_add_explicit(&atomic_counter, 1, memory_order_relaxed);
    }
    return NULL;
}

static void step4_atomics(void)
{
    // -------------------------------------------------------------------------
    // STEP 4: C11 Atomics
    // An _Atomic object can be accessed by many threads at once without a
    // data race. For a single integer that is much cheaper than a mutex.
    // Memory orders, from strongest to weakest:
    //   memory_order_seq_cst (default for `x++`, atomic_load, atomic_store):
    //     all threads agree on one global order of these operations. Safest.
    //   memory_order_acquire / memory_order_release: the publish pattern (STEP 5).
    //   memory_order_relaxed: atomic, but no ordering guarantees for other data.
    // Industrial Note: Start with mutexes or seq_cst. Weaker orders are an
    // optimisation for experts, verified with ThreadSanitizer and review.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 4: C11 Atomics ===\n");
    atomic_store(&atomic_counter, 0);
    pthread_t threads[NUM_THREADS];
    for (int t = 0; t < NUM_THREADS; t++) {
        CHECK_PTHREAD(pthread_create(&threads[t], NULL, atomic_increment, NULL));
    }
    for (int t = 0; t < NUM_THREADS; t++) {
        CHECK_PTHREAD(pthread_join(threads[t], NULL));
    }
    printf("%d threads x %d atomic increments = %ld (no mutex needed)\n",
           NUM_THREADS, INCREMENTS, atomic_load(&atomic_counter));
    printf("atomic_long is lock-free on this CPU? %s\n",
           atomic_is_lock_free(&atomic_counter) ? "yes" : "no");
}

// -----------------------------------------------------------------------------
// STEP 5 helpers: publishing data with release/acquire.
// -----------------------------------------------------------------------------
struct Mailbox {
    int payload[4];        // ordinary, NON-atomic data
    atomic_bool ready;     // the atomic flag that guards it
    int reader_sum;        // written by the reader, read by main after join
};

static void *mailbox_writer(void *arg)
{
    struct Mailbox *box = arg;
    for (int i = 0; i < 4; i++) {
        box->payload[i] = (i + 1) * 10;                            // 10, 20, 30, 40
    }
    // RELEASE: every write above becomes visible to any thread that later
    // ACQUIRES `ready` and sees true. Without it, the CPU or compiler could
    // make `ready` visible before the payload.
    atomic_store_explicit(&box->ready, true, memory_order_release);
    return NULL;
}

static void *mailbox_reader(void *arg)
{
    struct Mailbox *box = arg;
    while (!atomic_load_explicit(&box->ready, memory_order_acquire)) {
        sched_yield();                     // politely give the CPU away while waiting
    }
    int sum = 0;
    for (int i = 0; i < 4; i++) {
        sum += box->payload[i];            // guaranteed to see 10, 20, 30, 40
    }
    box->reader_sum = sum;
    return NULL;
}

static void step5_publish(void)
{
    // -------------------------------------------------------------------------
    // STEP 5: Acquire/Release - Publishing Data to Another Thread
    // -------------------------------------------------------------------------
    printf("\n=== STEP 5: Acquire/Release - Publishing Data ===\n");
    struct Mailbox box = { .reader_sum = 0 };
    atomic_init(&box.ready, false);        // atomics in automatic storage need atomic_init
    pthread_t reader, writer;
    CHECK_PTHREAD(pthread_create(&reader, NULL, mailbox_reader, &box));   // start the reader first:
    CHECK_PTHREAD(pthread_create(&writer, NULL, mailbox_writer, &box));   // it really has to wait
    CHECK_PTHREAD(pthread_join(writer, NULL));
    CHECK_PTHREAD(pthread_join(reader, NULL));
    printf("reader saw payload sum = %d (expected 100)\n", box.reader_sum);
}

// -----------------------------------------------------------------------------
// STEP 6 helpers: a bounded, blocking FIFO queue.
// A CONDITION VARIABLE lets a thread sleep until another thread says
// "something changed". It is always used together with a mutex and a
// condition (a "predicate") on shared state.
// -----------------------------------------------------------------------------
#define QUEUE_CAPACITY 4

struct BoundedQueue {
    int items[QUEUE_CAPACITY];
    size_t head, tail, count;        // ring buffer indices (lesson 15)
    bool closed;                     // producer has finished
    pthread_mutex_t lock;            // guards every field above
    pthread_cond_t not_empty;        // signalled when an item is added or the queue closes
    pthread_cond_t not_full;         // signalled when an item is removed
};

static void queue_push(struct BoundedQueue *q, int value)
{
    CHECK_PTHREAD(pthread_mutex_lock(&q->lock));
    // WHILE, not IF: wakeups can be spurious, and another thread may have
    // filled the slot between the signal and our wakeup. Re-check always.
    while (q->count == QUEUE_CAPACITY) {
        // Atomically: unlock the mutex and sleep. On wakeup it re-locks
        // before returning, so the check above runs under the lock again.
        CHECK_PTHREAD(pthread_cond_wait(&q->not_full, &q->lock));
    }
    q->items[q->tail] = value;
    q->tail = (q->tail + 1) % QUEUE_CAPACITY;
    q->count++;
    CHECK_PTHREAD(pthread_cond_signal(&q->not_empty));   // wake one waiting consumer
    CHECK_PTHREAD(pthread_mutex_unlock(&q->lock));
}

static void queue_close(struct BoundedQueue *q)
{
    CHECK_PTHREAD(pthread_mutex_lock(&q->lock));
    q->closed = true;
    CHECK_PTHREAD(pthread_cond_broadcast(&q->not_empty));   // wake ALL consumers so they can exit
    CHECK_PTHREAD(pthread_mutex_unlock(&q->lock));
}

static bool queue_pop(struct BoundedQueue *q, int *out)
{
    CHECK_PTHREAD(pthread_mutex_lock(&q->lock));
    while (q->count == 0 && !q->closed) {
        CHECK_PTHREAD(pthread_cond_wait(&q->not_empty, &q->lock));
    }
    bool got = q->count > 0;                 // empty AND closed means "no more items ever"
    if (got) {
        *out = q->items[q->head];
        q->head = (q->head + 1) % QUEUE_CAPACITY;
        q->count--;
        CHECK_PTHREAD(pthread_cond_signal(&q->not_full));
    }
    CHECK_PTHREAD(pthread_mutex_unlock(&q->lock));
    return got;
}

struct ConsumerResult {
    int order[32];       // the values in the order they were received
    int received;
    long sum;
};

struct ConsumerArgs {                 // a thread gets ONE void *, so bundle
    struct BoundedQueue *queue;       // everything it needs into a struct
    struct ConsumerResult *result;
};

static void *producer(void *arg)
{
    struct BoundedQueue *q = arg;
    for (int i = 1; i <= 20; i++) {
        queue_push(q, i);                    // blocks whenever 4 items are waiting
    }
    queue_close(q);
    return NULL;
}

static void *consumer(void *arg)
{
    struct ConsumerArgs *args = arg;
    struct BoundedQueue *q = args->queue;
    struct ConsumerResult *r = args->result;   // only this thread writes it until join
    int value = 0;
    while (queue_pop(q, &value)) {
        r->order[r->received++] = value;
        r->sum += value;
    }
    return NULL;
}

static void step6_producer_consumer(void)
{
    // -------------------------------------------------------------------------
    // STEP 6: Condition Variables - A Producer/Consumer Queue
    // The producer makes 20 items; the queue holds only 4, so the producer
    // must sleep whenever the consumer falls behind (back-pressure), and the
    // consumer sleeps whenever the queue is empty. Nobody busy-waits.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 6: Condition Variables - Producer/Consumer ===\n");
    struct BoundedQueue q = { .head = 0, .tail = 0, .count = 0, .closed = false };
    CHECK_PTHREAD(pthread_mutex_init(&q.lock, NULL));
    CHECK_PTHREAD(pthread_cond_init(&q.not_empty, NULL));
    CHECK_PTHREAD(pthread_cond_init(&q.not_full, NULL));

    struct ConsumerResult result = { .received = 0, .sum = 0 };
    struct ConsumerArgs consumer_args = { .queue = &q, .result = &result };
    pthread_t prod, cons;
    CHECK_PTHREAD(pthread_create(&cons, NULL, consumer, &consumer_args));
    CHECK_PTHREAD(pthread_create(&prod, NULL, producer, &q));
    CHECK_PTHREAD(pthread_join(prod, NULL));
    CHECK_PTHREAD(pthread_join(cons, NULL));

    printf("consumer received %d items in FIFO order:", result.received);
    for (int i = 0; i < result.received; i++) {
        printf(" %d", result.order[i]);
    }
    printf("\nsum = %ld (expected 210)\n", result.sum);
    CHECK_PTHREAD(pthread_cond_destroy(&q.not_full));
    CHECK_PTHREAD(pthread_cond_destroy(&q.not_empty));
    CHECK_PTHREAD(pthread_mutex_destroy(&q.lock));
}

// -----------------------------------------------------------------------------
// STEP 7 helpers: thread-local storage.
// -----------------------------------------------------------------------------
static _Thread_local int tls_counter = 0;   // every thread gets its OWN zero-initialised copy

struct TlsJob {
    int times;   // how often to increment
    int seen;    // the final value this thread observed
};

static void *tls_worker(void *arg)
{
    struct TlsJob *job = arg;
    for (int i = 0; i < job->times; i++) {
        tls_counter++;          // no lock needed: no other thread can see this copy
    }
    job->seen = tls_counter;
    return NULL;
}

static void step7_thread_local(void)
{
    // -------------------------------------------------------------------------
    // STEP 7: _Thread_local Storage
    // Real-world uses: errno itself (each thread has its own errno), per-
    // thread caches, random-number generator state, allocator arenas.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 7: _Thread_local Storage ===\n");
    pthread_t threads[NUM_THREADS];
    struct TlsJob jobs[NUM_THREADS];
    for (int t = 0; t < NUM_THREADS; t++) {
        jobs[t].times = (t + 1) * 100;       // 100, 200, 300, 400
        jobs[t].seen = 0;
        CHECK_PTHREAD(pthread_create(&threads[t], NULL, tls_worker, &jobs[t]));
    }
    for (int t = 0; t < NUM_THREADS; t++) {
        CHECK_PTHREAD(pthread_join(threads[t], NULL));
        printf("thread %d incremented its tls_counter %d times and saw %d\n",
               t, jobs[t].times, jobs[t].seen);
    }
    printf("main thread's own tls_counter is still %d\n", tls_counter);

    // C11 also standardised <threads.h> (thrd_create, mtx_lock, cnd_wait).
    // It is portable on paper, but it arrived late in many C libraries and
    // lacks features such as read-write locks and thread attributes, so
    // pthreads remains the norm on Linux and macOS (Windows has its own API).
}

int main(void)
{
    step1_create_and_join();
    step2_parallel_sum();
    step3_mutex();
    step4_atomics();
    step5_publish();
    step6_producer_consumer();
    step7_thread_local();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Copy racy_increment out of the #if 0 block, run it with 4 threads, and
//    print the result several times. Then build with -fsanitize=thread.
// 2. Remove _Alignas(64) from struct SumJob, make the worker add directly
//    into job->partial, raise n, and time both versions (false sharing).
// 3. Change `while` to `if` in queue_pop and reason about what can go wrong
//    with two consumers.
// 4. Create a deadlock on purpose with two mutexes locked in opposite orders,
//    then fix it by imposing a single lock order.
// -----------------------------------------------------------------------------
