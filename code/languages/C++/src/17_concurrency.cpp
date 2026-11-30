// -----------------------------------------------------------------------------
// 17_concurrency.cpp - Doing Several Things at Once, Safely
//
// Concept: Threads (std::thread, std::jthread), joining, passing arguments
//          (copies vs std::ref), data races, std::mutex with std::lock_guard,
//          std::scoped_lock for several mutexes (deadlock avoidance),
//          std::atomic, std::condition_variable (producer/consumer),
//          cooperative cancellation with std::stop_token, std::latch,
//          std::async / std::future / std::promise, and false sharing.
// Use Case: Using every CPU core for heavy computation, keeping a UI or
//          server responsive while work happens in the background, and
//          pipelines where one thread produces data that another consumes.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g -pthread src/17_concurrency.cpp -o 17_threads
// Check:   g++ -std=c++20 -g -O1 -fsanitize=thread -pthread src/17_concurrency.cpp -o 17_tsan && ./17_tsan
// Run:     ./17_threads
// -----------------------------------------------------------------------------

#include <atomic>              // std::atomic.
#include <condition_variable>  // std::condition_variable.
#include <cstddef>             // std::size_t.
#include <functional>          // std::ref.
#include <future>              // std::async, std::future, std::promise.
#include <iostream>            // std::cout.
#include <latch>               // std::latch (C++20).
#include <mutex>               // std::mutex, std::lock_guard, std::scoped_lock, std::unique_lock.
#include <numeric>             // std::accumulate.
#include <optional>            // std::optional.
#include <queue>               // std::queue.
#include <stdexcept>           // std::runtime_error.
#include <stop_token>          // std::stop_token (C++20).
#include <thread>              // std::thread, std::jthread.
#include <vector>              // std::vector.

// -----------------------------------------------------------------------------
// BACKGROUND: PROCESSES, THREADS AND THE ONE RULE
// A PROCESS is a running program with its own private memory. A THREAD is an
// independent flow of execution INSIDE a process; all threads of a process
// share the same heap and globals, and each has its own stack. The operating
// system schedules threads onto CPU cores and may pause any thread at any
// instruction, so the interleaving of two threads is unpredictable.
//
// THE ONE RULE: if two threads access the same memory location, at least one
// of them writes, and nothing orders the accesses (a mutex, an atomic, a
// join...), that is a DATA RACE, and a data race is UNDEFINED BEHAVIOUR. Not
// "a slightly wrong number": the compiler may cache values in registers,
// reorder instructions, or tear a 64-bit write in half.
// Build with -fsanitize=thread (ThreadSanitizer) to detect races at runtime.
//
// Every demo below prints only results that are identical on every run: the
// threads' scheduling may differ, but correct synchronization makes the
// RESULT deterministic. That is precisely the goal of concurrent design.
// -----------------------------------------------------------------------------

constexpr int kThreads = 4;
constexpr int kIncrementsPerThread = 50'000;

// -----------------------------------------------------------------------------
// STEP 6: A THREAD-SAFE QUEUE WITH A CONDITION VARIABLE
// A condition variable lets a thread SLEEP until another thread signals that
// something changed, instead of burning CPU in a polling loop.
// Rules: always wait with a PREDICATE (spurious wakeups exist), always modify
// the shared state while holding the mutex, and notify after changing it.
// -----------------------------------------------------------------------------
class WorkQueue {
public:
    void push(int item)
    {
        {
            std::lock_guard lock{mutex_};             // Protect the queue.
            items_.push(item);
        }                                             // Unlock BEFORE notifying (the waiter can run at once).
        ready_.notify_one();
    }
    void close()
    {
        {
            std::lock_guard lock{mutex_};
            closed_ = true;
        }
        ready_.notify_all();                          // Wake every waiter so it can see `closed_`.
    }
    // Blocks until an item is available or the queue is closed and drained.
    std::optional<int> pop()
    {
        std::unique_lock lock{mutex_};                // unique_lock: wait() must unlock/relock it.
        ready_.wait(lock, [this] { return !items_.empty() || closed_; }); // Sleeps while false.
        if (items_.empty()) {
            return std::nullopt;                      // Closed and nothing left: we are done.
        }
        const int item = items_.front();
        items_.pop();
        return item;
    }
private:
    std::mutex mutex_;
    std::condition_variable ready_;
    std::queue<int> items_;
    bool closed_ = false;
};

// -----------------------------------------------------------------------------
// STEP 4: TWO MUTEXES AND DEADLOCK
// Thread 1 locks A then B; thread 2 locks B then A. If each grabs its first
// mutex at the same moment, both wait forever: DEADLOCK. std::scoped_lock
// (C++17) locks several mutexes at once using a deadlock-avoidance algorithm,
// so the order in which you list them no longer matters.
// -----------------------------------------------------------------------------
struct Account {
    std::mutex mutex;
    long balance = 0;
};

void transfer(Account& from, Account& to, long amount)
{
    std::scoped_lock lock{from.mutex, to.mutex};      // Both or neither: no deadlock.
    from.balance -= amount;
    to.balance += amount;
}

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: Starting and joining threads
    // A std::thread starts running immediately. Before the std::thread object
    // is destroyed you MUST call join() (wait for it) or detach() (let it run
    // unsupervised; almost always a mistake). Destroying a joinable
    // std::thread calls std::terminate.
    // Arguments are COPIED into the new thread. To pass a reference, wrap it
    // in std::ref, and make sure the referenced object outlives the thread.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: std::thread and join ---\n";
    std::vector<long> partial(kThreads, 0);           // One slot PER THREAD: no sharing, no race.
    std::vector<int> data(1'000);
    std::iota(data.begin(), data.end(), 1);           // 1..1000, sum = 500500.

    auto sum_slice = [&data](std::size_t begin, std::size_t end, long& out) {
        long local = 0;                               // Accumulate locally, write once at the end.
        for (std::size_t i = begin; i < end; ++i) { local += data[i]; }
        out = local;
    };
    std::vector<std::thread> workers;
    const std::size_t chunk = data.size() / kThreads;
    for (int t = 0; t < kThreads; ++t) {
        const std::size_t begin = static_cast<std::size_t>(t) * chunk;
        const std::size_t end = (t == kThreads - 1) ? data.size() : begin + chunk;
        workers.emplace_back(sum_slice, begin, end, std::ref(partial[static_cast<std::size_t>(t)]));
    }
    for (std::thread& w : workers) { w.join(); }      // join() also makes the writes visible to us.
    std::cout << "  parallel sum of 1..1000 = " << std::accumulate(partial.begin(), partial.end(), 0L)
              << " (expected 500500)\n";
    // Industrial Note: std::thread::hardware_concurrency() reports how many
    // threads the hardware runs in parallel; size thread pools from it rather
    // than hard-coding a number like we do here for reproducible output.

    // -------------------------------------------------------------------------
    // STEP 2: A shared counter protected by a mutex
    // `++counter` is really load, add, store: three steps another thread can
    // interleave with, losing updates. A mutex makes the critical section
    // MUTUALLY EXCLUSIVE. std::lock_guard is the RAII wrapper: it locks in
    // its constructor and unlocks in its destructor, even on exceptions.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: mutex + lock_guard ---\n";
    long guarded_counter = 0;
    std::mutex counter_mutex;
    {
        std::vector<std::jthread> crew;               // jthread joins automatically (STEP 5).
        for (int t = 0; t < kThreads; ++t) {
            crew.emplace_back([&] {
                for (int i = 0; i < kIncrementsPerThread; ++i) {
                    std::lock_guard lock{counter_mutex}; // Lock...
                    ++guarded_counter;                   // ...modify...
                }                                        // ...unlock at the brace.
            });
        }
    }                                                 // All jthreads joined here.
    std::cout << "  mutex counter = " << guarded_counter << " (expected "
              << kThreads * kIncrementsPerThread << ")\n";

    // -------------------------------------------------------------------------
    // STEP 3: std::atomic - lock-free operations on single values
    // An atomic read-modify-write (fetch_add) is one indivisible hardware
    // instruction (`lock xadd` on x86). Much cheaper than a mutex for a lone
    // counter or flag, but it protects only that one variable.
    // memory_order_relaxed: we only need the final count, not ordering with
    // other memory, so the cheapest ordering is enough. The default,
    // memory_order_seq_cst, is the safest and the right choice when unsure.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: std::atomic ---\n";
    std::atomic<long> atomic_counter{0};
    {
        std::vector<std::jthread> crew;
        for (int t = 0; t < kThreads; ++t) {
            crew.emplace_back([&atomic_counter] {
                for (int i = 0; i < kIncrementsPerThread; ++i) {
                    atomic_counter.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
    }
    std::cout << "  atomic counter = " << atomic_counter.load() << ", lock-free: "
              << std::boolalpha << std::atomic<long>::is_always_lock_free << '\n';

    std::cout << "\n--- STEP 4: scoped_lock prevents deadlock ---\n";
    Account alice;
    Account bob;
    alice.balance = 1'000;
    bob.balance = 1'000;
    {
        std::jthread a_to_b{[&] { for (int i = 0; i < 500; ++i) { transfer(alice, bob, 1); } }};
        std::jthread b_to_a{[&] { for (int i = 0; i < 500; ++i) { transfer(bob, alice, 1); } }}; // Opposite lock order!
    }
    std::cout << "  after 500 transfers each way: alice = " << alice.balance
              << ", bob = " << bob.balance << " (total conserved: " << alice.balance + bob.balance << ")\n";

    // -------------------------------------------------------------------------
    // STEP 5: std::jthread and cooperative cancellation (C++20)
    // jthread = "joining thread": its destructor requests a stop and joins, so
    // forgetting join() is impossible. If the callable's first parameter is a
    // std::stop_token, the thread can poll stop_requested() and exit cleanly.
    // C++ never kills a thread from outside; cancellation is always cooperative.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: jthread + stop_token ---\n";
    std::atomic<bool> exited_cleanly{false};
    {
        std::jthread background{[&exited_cleanly](std::stop_token token) {
            while (!token.stop_requested()) {         // Do small units of work, check often.
                std::this_thread::yield();
            }
            exited_cleanly = true;                    // Clean-up code runs before the thread ends.
        }};
        background.request_stop();                    // Ask politely (the destructor would too).
    }                                                 // Joined here.
    std::cout << "  background worker saw the stop request and exited: " << exited_cleanly.load() << '\n';

    std::cout << "\n--- STEP 6: producer / consumer ---\n";
    WorkQueue queue;
    long consumed_sum = 0;
    int consumed_count = 0;
    std::vector<int> first_five;
    {
        std::jthread consumer{[&] {                   // ONE consumer: items arrive in FIFO order.
            while (std::optional<int> item = queue.pop()) {
                consumed_sum += *item;                // Only this thread touches these variables
                if (consumed_count++ < 5) { first_five.push_back(*item); } // until it is joined.
            }
        }};
        std::jthread producer{[&queue] {
            for (int i = 1; i <= 100; ++i) { queue.push(i * i); }
            queue.close();                            // No more work: lets the consumer finish.
        }};
    }                                                 // Both joined: now main may read the results.
    std::cout << "  consumed " << consumed_count << " items, sum of squares 1..100 = " << consumed_sum
              << " (expected 338350)\n  first five in FIFO order:";
    for (int v : first_five) { std::cout << ' ' << v; }
    std::cout << '\n';

    // -------------------------------------------------------------------------
    // STEP 7: std::latch - wait until N events happened (C++20)
    // A latch is a one-shot countdown: workers count_down(), and wait() blocks
    // until the count reaches zero. (std::barrier is the reusable cousin for
    // phases of an algorithm.)
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: std::latch ---\n";
    std::vector<int> results(kThreads, 0);
    std::latch all_done{kThreads};
    std::vector<std::jthread> initializers;
    for (int t = 0; t < kThreads; ++t) {
        initializers.emplace_back([&results, &all_done, t] {
            results[static_cast<std::size_t>(t)] = (t + 1) * 100; // Each writes only its own slot.
            all_done.count_down();                    // Signal "my part is done".
        });
    }
    all_done.wait();                                  // Happens-after every count_down.
    std::cout << "  all " << kThreads << " parts ready:";
    for (int r : results) { std::cout << ' ' << r; }
    std::cout << '\n';
    initializers.clear();                             // Joins the (finished) threads.

    // -------------------------------------------------------------------------
    // STEP 8: std::async, std::future and std::promise - tasks with results
    // std::async runs a function (with launch::async: on a new thread) and
    // returns a future. future.get() waits for the result; if the task threw,
    // get() RETHROWS that exception in the caller's thread.
    // A promise is the "write end" of a future, for results produced by code
    // you do not call directly (callbacks, other threads).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 8: async / future / promise ---\n";
    auto count_primes = [](int limit) {
        int count = 0;
        for (int n = 2; n <= limit; ++n) {
            bool prime = true;
            for (int d = 2; d * d <= n; ++d) {
                if (n % d == 0) { prime = false; break; }
            }
            if (prime) { ++count; }
        }
        return count;
    };
    std::future<int> small = std::async(std::launch::async, count_primes, 1'000);
    std::future<int> large = std::async(std::launch::async, count_primes, 20'000);
    std::cout << "  primes <= 1000: " << small.get() << ", primes <= 20000: " << large.get() << '\n';

    std::future<int> failing = std::async(std::launch::async, []() -> int {
        throw std::runtime_error{"task failed inside a worker thread"};
    });
    try {
        failing.get();
    } catch (const std::runtime_error& e) {
        std::cout << "  get() rethrew: " << e.what() << '\n';
    }

    std::promise<std::string> promise;
    std::future<std::string> answer = promise.get_future();
    std::jthread responder{[p = std::move(promise)]() mutable { p.set_value("reply via promise"); }};
    std::cout << "  " << answer.get() << '\n';
    return 0;
}

// -----------------------------------------------------------------------------
// NEVER EXECUTED: the bugs this lesson prevents
#if 0
int racy = 0;
std::thread t1{[&] { for (int i = 0; i < 1000; ++i) ++racy; }};
std::thread t2{[&] { for (int i = 0; i < 1000; ++i) ++racy; }};  // DATA RACE: UB.
t1.join(); t2.join();                                            // TSan: "WARNING: ThreadSanitizer: data race".

{ std::thread t{[] {}}; }        // Destroyed while joinable: std::terminate.

std::lock_guard<std::mutex>{m};  // Unnamed temporary: locks and IMMEDIATELY unlocks!

// FALSE SHARING: per-thread counters packed next to each other share one
// 64-byte cache line, so cores fight over it even without logical sharing.
struct Counters { long a; long b; };                // Slow when two threads write a and b.
struct Padded { alignas(64) long a; alignas(64) long b; }; // Each on its own cache line.
#endif
// Industrial Notes:
//  - Prefer higher-level tools (tasks, thread pools, parallel algorithms like
//    std::sort(std::execution::par, ...)) over raw threads.
//  - Keep critical sections short; never call unknown code while holding a lock.
//  - Share as little as possible: give each thread its own data and combine
//    results at the end, exactly as STEP 1 does.
// -----------------------------------------------------------------------------
