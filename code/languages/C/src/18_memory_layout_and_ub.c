/* -----------------------------------------------------------------------------
 * 18_memory_layout_and_ub.c - Where Your Data Lives and What You Must Never Do
 *
 * Concept: The virtual address space of a process (text, rodata, data, bss,
 *          heap, mappings, stack), storage duration and lifetime, alignment,
 *          object representation, strict aliasing, `restrict`, `volatile`,
 *          and undefined behaviour (UB): what it is and why compilers exploit it.
 * Use Case: Debugging crashes and "impossible" bugs, reading sanitizer
 *          reports, writing code that survives -O2, security reviews, and
 *          nearly every senior-level C interview.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/18_memory_layout_and_ub.c -o 18_memory
 *   ./18_memory
 *   size ./18_memory          # bytes in text / data / bss
 *   nm -n ./18_memory | less  # every symbol, sorted by address
 * -----------------------------------------------------------------------------
 */

// -----------------------------------------------------------------------------
// THE VIRTUAL ADDRESS SPACE OF A LINUX PROCESS (x86-64, simplified)
// Every process believes it owns a huge private range of addresses. The
// kernel and the CPU's MMU map those *virtual* pages to physical RAM on demand.
//
//   high addresses  +-----------------------------+
//                   | kernel space (inaccessible) |
//                   +-----------------------------+
//                   | stack            grows DOWN | locals, return addresses
//                   |   (8 MiB default: ulimit -s)|
//                   +-------------v---------------+
//                   |                             |
//                   | memory-mapped region        | shared libs (libc.so), mmap(),
//                   |                             | big malloc()s (>= 128 KiB)
//                   +-------------^---------------+
//                   | heap               grows UP | malloc / calloc / realloc
//                   +-----------------------------+
//                   | .bss   zero-initialised     | globals/statics with no or 0 init
//                   | .data  initialised          | globals/statics with a value
//                   | .rodata read-only           | string literals, const globals
//                   | .text  machine code (R+X)   | your functions
//   low addresses   +-----------------------------+ (address 0 is never mapped:
//                                                    that is why NULL derefs crash)
//
// See it live:  cat /proc/self/maps   (shows the maps of the `cat` process).
// ASLR (Address Space Layout Randomisation) shifts each region by a random
// amount on every run, so exploits cannot hard-code addresses. That is also
// why this lesson never prints raw addresses: they change every run.
// -----------------------------------------------------------------------------

#include <limits.h>   // INT_MAX, INT_MIN, CHAR_MIN
#include <signal.h>   // signal, raise, sig_atomic_t
#include <stdbool.h>  // bool
#include <stddef.h>   // max_align_t, size_t
#include <stdint.h>   // uintptr_t, uint32_t
#include <stdio.h>    // printf, snprintf
#include <stdlib.h>   // malloc, aligned_alloc, free
#include <string.h>   // memcpy

// Each of these lands in a different section of the executable.
int initialized_global = 42;          // .data:   the value 42 is stored in the file itself
int zeroed_global_table[1000];        // .bss:    only "4000 bytes, all zero" is recorded
const int read_only_global = 7;       // .rodata: writing to it would crash (page is read-only)
_Thread_local int per_thread_value = 3; // .tdata: one separate copy per thread (lesson 19)

// -----------------------------------------------------------------------------
// FUNCTION: count_calls_static / count_calls_auto
// Purpose: Contrast static storage duration (lives for the whole program,
//          initialised once) with automatic duration (born at `{`, dies at `}`).
// -----------------------------------------------------------------------------
static int count_calls_static(void)
{
    static int calls = 0;   // lives in .bss, NOT on the stack; initialised once at load time
    return ++calls;         // remembers the previous value between calls
}

static int count_calls_auto(void)
{
    int calls = 0;          // a brand-new stack slot every call
    return ++calls;         // always 1
}

static void step1_segments(void)
{
    // -------------------------------------------------------------------------
    // STEP 1: Which Segment Holds Which Variable
    // `size ./18_memory` prints the totals, e.g. "text data bss". Notice that
    // zeroed_global_table adds 4000 bytes to bss but almost nothing to the
    // file on disk: the loader simply maps fresh zero pages.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 1: Which Segment Holds Which Variable ===\n");
    const char *literal = "hello";        // the 6 bytes live in .rodata; `literal` itself is on the stack
    long bss_sum = 0;
    for (size_t i = 0; i < sizeof zeroed_global_table / sizeof zeroed_global_table[0]; i++) {
        bss_sum += zeroed_global_table[i]; // the standard GUARANTEES static storage starts at zero
    }
    int *heap_block = malloc(4 * sizeof *heap_block); // lives on the heap until free()
    if (heap_block == NULL) {
        exit(EXIT_FAILURE);
    }
    heap_block[0] = 99;
    int first = count_calls_static();      // three SEPARATE statements, so the
    int second = count_calls_static();     // order of the calls is fixed (see the
    int third = count_calls_static();      // Industrial Note at the end of this step)

    printf(".data   initialized_global      = %d\n", initialized_global);
    printf(".bss    zeroed_global_table     = %zu bytes, sum of elements = %ld\n",
           sizeof zeroed_global_table, bss_sum);
    printf(".rodata read_only_global        = %d, literal \"%s\" occupies %zu bytes (incl. '\\0')\n",
           read_only_global, literal, sizeof "hello");
    printf(".bss    static local 'calls'    = %d, %d, %d  (keeps its value)\n",
           first, second, third);
    printf("stack   automatic local 'calls' = %d, %d, %d  (fresh every call)\n",
           count_calls_auto(), count_calls_auto(), count_calls_auto());
    printf("heap    heap_block[0]           = %d  (alive until free)\n", heap_block[0]);
    printf(".tdata  per_thread_value        = %d  (one copy per thread)\n", per_thread_value);
    free(heap_block);                       // lifetime ends HERE, not at the closing brace
    // Industrial Note: The order in which function ARGUMENTS are evaluated
    // is UNSPECIFIED. printf("%d %d %d", f(), f(), f()) with a stateful f()
    // really does print "3 2 1" with gcc and "1 2 3" with clang on x86-64.
    // Calls with side effects that depend on each other belong in separate
    // statements. (count_calls_auto has no lasting side effect, so it is safe.)
}

// -----------------------------------------------------------------------------
// STEP 2 helpers: three CORRECT ways to hand data back to a caller.
// -----------------------------------------------------------------------------
struct Point { int x, y; };

static struct Point make_point(int x, int y)        // 1. return BY VALUE: the struct is copied out
{
    struct Point p = { .x = x, .y = y };
    return p;                                       // copying before the frame dies is fine
}

static bool format_name(char *buf, size_t size, const char *name)   // 2. caller provides the buffer
{
    int n = snprintf(buf, size, "user:%s", name);   // never writes past `size` bytes
    return n >= 0 && (size_t)n < size;              // false if the text was truncated
}

static int *make_counter(int start)                 // 3. allocate on the heap: caller must free()
{
    int *p = malloc(sizeof *p);
    if (p != NULL) {
        *p = start;
    }
    return p;
}

#if 0
// THE CLASSIC BUG: returning the address of a local variable.
// `local` lives in this function's stack frame. When the function returns,
// the frame is popped and the next call reuses that memory. The caller
// receives a "dangling pointer"; reading it is undefined behaviour.
// gcc warns: "function returns address of local variable [-Wreturn-local-addr]"
static int *broken_counter(int start)
{
    int local = start;
    return &local;
}
#endif

static void step2_lifetimes(void)
{
    // -------------------------------------------------------------------------
    // STEP 2: Storage Duration and Lifetime
    // C has four storage durations:
    //   static    - whole program run (globals, `static` locals)
    //   automatic - from entering the block to leaving it (ordinary locals)
    //   allocated - from malloc to free (you decide)
    //   thread    - the lifetime of one thread (_Thread_local)
    // Using an object outside its lifetime is undefined behaviour, even if
    // the bytes "still look fine" when you test it.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 2: Storage Duration and Lifetime ===\n");
    struct Point p = make_point(3, 4);
    printf("returned by value      : (%d, %d)\n", p.x, p.y);

    char name[32];                                  // the caller owns this storage
    if (format_name(name, sizeof name, "ada")) {
        printf("caller-provided buffer : %s\n", name);
    }

    int *counter = make_counter(10);
    if (counter != NULL) {
        printf("heap allocation        : %d (caller frees it)\n", *counter);
        free(counter);                              // ownership was transferred to us
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: sum_to
// Purpose: Recursion to illustrate stack frames. Each active call owns a
// frame holding its return address, the saved frame pointer (rbp) and its
// locals, exactly like the push rbp / mov rbp, rsp prologue you wrote in
// the Assembly curriculum.
// -----------------------------------------------------------------------------
static unsigned long sum_to(unsigned n)
{
    if (n == 0) {
        return 0;                // base case: stop recursing
    }
    return n + sum_to(n - 1);    // one more frame per level (at -O2 gcc may turn this into a loop)
}

static void step3_stack_frames(void)
{
    // -------------------------------------------------------------------------
    // STEP 3: The Stack Frame
    //        caller's frame
    //   +----------------------+  <- higher addresses
    //   | arguments 7+ (if any)|
    //   | return address       |  pushed by `call`
    //   | saved rbp            |  pushed by the prologue
    //   | locals, spills       |  <- rsp (stack grows downward)
    //   +----------------------+
    // Industrial Note: The default stack is only 8 MiB (threads often get
    // less). A 10 MB local array or unbounded recursion overflows it and the
    // kernel kills the process with SIGSEGV. Put big data on the heap.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 3: The Stack Frame ===\n");
    printf("sum_to(1000) via 1001 nested frames = %lu (formula n(n+1)/2 = %lu)\n",
           sum_to(1000), 1000UL * 1001UL / 2UL);
}

static void step4_alignment(void)
{
    // -------------------------------------------------------------------------
    // STEP 4: Alignment
    // The CPU fetches memory most efficiently (and on some CPUs, only) when
    // an N-byte object starts at an address that is a multiple of its
    // alignment. _Alignof (or alignof from <stdalign.h>) reports it.
    // malloc guarantees memory suitably aligned for ANY standard type, i.e.
    // for max_align_t. aligned_alloc (C11) gives stricter alignment, e.g. a
    // 64-byte cache line for SIMD or to avoid false sharing between threads.
    // Converting a pointer to uintptr_t to test its low bits is
    // implementation-defined but works on every mainstream platform.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 4: Alignment ===\n");
    printf("_Alignof: char=%zu int=%zu double=%zu long double=%zu max_align_t=%zu\n",
           _Alignof(char), _Alignof(int), _Alignof(double),
           _Alignof(long double), _Alignof(max_align_t));

    void *plain = malloc(24);
    void *cache_line = aligned_alloc(64, 128);       // C17: size should be a multiple of the alignment
    if (plain == NULL || cache_line == NULL) {
        free(plain);
        free(cache_line);
        exit(EXIT_FAILURE);
    }
    printf("malloc result aligned to max_align_t? %s\n",
           ((uintptr_t)plain % _Alignof(max_align_t)) == 0 ? "yes" : "no");
    printf("aligned_alloc(64, ...) on a 64-byte boundary? %s\n",
           ((uintptr_t)cache_line % 64) == 0 ? "yes" : "no");
    free(plain);
    free(cache_line);                                // aligned_alloc memory is released with plain free()
}

static void step5_representation(void)
{
    // -------------------------------------------------------------------------
    // STEP 5: Object Representation and Strict Aliasing
    // Every object is a sequence of bytes, and C lets you inspect them through
    // an `unsigned char *` (the one type allowed to alias anything).
    // x86-64 is little-endian: the LEAST significant byte is stored first.
    //
    // STRICT ALIASING RULE: you may not access an object through a pointer to
    // an unrelated type. `*(uint32_t *)&some_float` is UB; the optimiser
    // assumes a float* and a uint32_t* never point to the same memory and
    // may reorder or delete your loads and stores. memcpy is the correct,
    // portable way to reinterpret bytes, and compilers turn a 4-byte memcpy
    // into a single register move, so it costs nothing.
    // (Reading a different member of a union than the one last written is
    // also allowed in C, unlike C++.)
    // -------------------------------------------------------------------------
    printf("\n=== STEP 5: Object Representation and Strict Aliasing ===\n");
    uint32_t value = 0x11223344u;
    const unsigned char *bytes = (const unsigned char *)&value;   // legal: char types may alias
    printf("bytes of 0x11223344 in memory: %02X %02X %02X %02X (little-endian)\n",
           bytes[0], bytes[1], bytes[2], bytes[3]);

    float one = 1.0f, neg_zero = -0.0f;
    uint32_t bits_one, bits_neg_zero;
    memcpy(&bits_one, &one, sizeof bits_one);                     // safe type punning
    memcpy(&bits_neg_zero, &neg_zero, sizeof bits_neg_zero);
    printf("IEEE-754 bits of  1.0f = 0x%08X (sign 0, exponent 127, mantissa 0)\n", (unsigned)bits_one);
    printf("IEEE-754 bits of -0.0f = 0x%08X (only the sign bit is set)\n", (unsigned)bits_neg_zero);
#if 0
    uint32_t wrong = *(uint32_t *)&one;   // UB: violates strict aliasing (-Wstrict-aliasing may warn)
#endif
}

// -----------------------------------------------------------------------------
// FUNCTION: add_twice / add_twice_restrict
// Purpose: Show why aliasing limits the optimiser.
// In add_twice the compiler must re-read *src after writing *dst, because dst
// and src MIGHT be the same address. `restrict` is the programmer's promise
// that, during this call, the object is reached only through that pointer,
// so the compiler can load *src once and keep it in a register (and
// vectorise loops). Breaking the promise is UB. memcpy is declared with
// restrict; that is exactly why overlapping copies need memmove instead.
// -----------------------------------------------------------------------------
static void add_twice(int *dst, const int *src)
{
    *dst += *src;   // if dst == src, this doubles *src too...
    *dst += *src;   // ...so the second add sees the NEW value
}

static void add_twice_restrict(int *restrict dst, const int *restrict src)
{
    *dst += *src;   // the compiler may compute *dst += 2 * (*src) in one go
    *dst += *src;
}

static void step6_restrict(void)
{
    // -------------------------------------------------------------------------
    // STEP 6: Aliasing and `restrict`
    // -------------------------------------------------------------------------
    printf("\n=== STEP 6: Aliasing and restrict ===\n");
    int a = 1, b = 1;
    add_twice(&a, &b);                       // distinct objects: 1 + 1 + 1
    printf("add_twice(&a, &b) with a=b=1        -> a = %d\n", a);
    int c = 1;
    add_twice(&c, &c);                       // aliased: 1+1=2, then 2+2=4
    printf("add_twice(&c, &c) with c=1 (aliased) -> c = %d (not 3!)\n", c);
    int d = 1, e = 1;
    add_twice_restrict(&d, &e);              // legal use: no aliasing
    printf("add_twice_restrict(&d, &e)          -> d = %d\n", d);
    // add_twice_restrict(&c, &c) would break the restrict promise: UB.
}

// -----------------------------------------------------------------------------
// STEP 7 helpers: a signal handler and its flag.
// sig_atomic_t is an integer type that can be read/written in one
// uninterruptible step; `volatile` forces every access to really touch memory.
// -----------------------------------------------------------------------------
static volatile sig_atomic_t got_signal = 0;

static void on_sigterm(int signo)
{
    (void)signo;      // unused parameter; the cast silences -Wunused-parameter
    got_signal = 1;   // the ONLY kind of work a portable handler should do
}

static void step7_volatile(void)
{
    // -------------------------------------------------------------------------
    // STEP 7: volatile - What It Does and Does NOT Do
    // volatile tells the compiler: "this object can change, or be observed,
    // outside the normal flow of this code, so perform every read and write
    // exactly as written; do not cache it in a register or delete stores".
    // Legitimate uses: memory-mapped hardware registers, flags set by signal
    // handlers, locals modified between setjmp and longjmp.
    // Industrial Note: volatile is NOT a threading tool. It gives no
    // atomicity and no ordering between CPU cores. For data shared between
    // threads use _Atomic / <stdatomic.h> or a mutex (lesson 19).
    // -------------------------------------------------------------------------
    printf("\n=== STEP 7: volatile ===\n");
    if (signal(SIGTERM, on_sigterm) == SIG_ERR) {   // install our handler
        exit(EXIT_FAILURE);
    }
    printf("flag before raise(SIGTERM): %d\n", (int)got_signal);
    raise(SIGTERM);                                 // deliver the signal to ourselves, synchronously
    printf("flag after  raise(SIGTERM): %d (set inside the handler)\n", (int)got_signal);
    signal(SIGTERM, SIG_DFL);                       // restore the default action
}

// -----------------------------------------------------------------------------
// FUNCTION: add_would_overflow
// Purpose: The correct way to detect signed overflow: check BEFORE adding.
// `a + b < a` is wrong, because the overflow itself is already UB and the
// compiler is allowed to assume it never happens.
// (GCC/Clang offer __builtin_add_overflow; C23 standardises ckd_add.)
// -----------------------------------------------------------------------------
static bool add_would_overflow(int a, int b)
{
    return (b > 0 && a > INT_MAX - b) ||   // too big
           (b < 0 && a < INT_MIN - b);     // too small
}

static void step8_undefined_behaviour(void)
{
    // -------------------------------------------------------------------------
    // STEP 8: Undefined, Unspecified and Implementation-Defined Behaviour
    //   Implementation-defined: the compiler must pick a behaviour AND
    //     document it. sizeof(int), whether `char` is signed, right-shifting
    //     a negative number.
    //   Unspecified: several valid outcomes, no documentation required.
    //     Order in which function arguments are evaluated.
    //   Undefined: the standard imposes NO requirements. The program may
    //     crash, print garbage, appear to work, or be "optimised" into
    //     something you never wrote.
    //
    // "THE COMPILER MAY ASSUME UB NEVER HAPPENS":
    //     bool always_bigger(int x) { return x + 1 > x; }
    // gcc -O2 compiles this to `mov eax, 1; ret`. Since signed overflow is
    // UB, the optimiser reasons that x + 1 cannot wrap, so the comparison is
    // always true. Likewise, after `int v = *p;` it may delete a later
    // `if (p == NULL)` check, because p was already dereferenced.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 8: Undefined, Unspecified and Implementation-Defined ===\n");
    printf("implementation-defined here: sizeof(int)=%zu, sizeof(long)=%zu, char is %s, -7 >> 1 = %d\n",
           sizeof(int), sizeof(long), (CHAR_MIN < 0) ? "signed" : "unsigned", -7 >> 1);
    printf("add_would_overflow(INT_MAX, 1)  = %s\n", add_would_overflow(INT_MAX, 1) ? "yes" : "no");
    printf("add_would_overflow(100, 1)      = %s\n", add_would_overflow(100, 1) ? "yes" : "no");
    printf("add_would_overflow(INT_MIN, -1) = %s\n", add_would_overflow(INT_MIN, -1) ? "yes" : "no");
    unsigned int wrap = UINT_MAX;
    wrap += 1u;                               // UNSIGNED overflow is defined: it wraps modulo 2^N
    printf("UINT_MAX + 1u = %u (well-defined wraparound)\n", wrap);

#if 0
    // ---- A CATALOGUE OF COMMON UNDEFINED BEHAVIOUR (never compiled) ----
    int big = INT_MAX; big++;                    // 1. signed integer overflow
    int arr[4]; arr[4] = 1;                      // 2. out-of-bounds write (arr[0..3] only)
    int *np = NULL; *np = 5;                     // 3. null pointer dereference
    int *h = malloc(sizeof *h); free(h); *h = 1; // 4. use after free
    int u; printf("%d\n", u);                    // 5. reading an uninitialised local
    /* 6. data race: two threads doing counter++ on a plain int at once (lesson 19) */
    char *s = "text"; s[0] = 'T';                // 7. modifying a string literal (.rodata)
    char buf[8]; int *mis = (int *)(buf + 1); *mis = 1; // 8. misaligned access
    int sh = 1 << 32;                            // 9. shift by >= the width of the type
    int i = 0; i = i++ + ++i;                    // 10. unsequenced modifications of i
    int f(int x) { if (x) return 1; }            // 11. using the result when no return ran
    double z = 1 / 0;                            // 12. integer division by zero
#endif
}

static void step9_tools(void)
{
    // -------------------------------------------------------------------------
    // STEP 9: Tools That Catch Memory Errors and UB
    // Industrial Note: Professionals run tests under ALL of these in CI.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 9: Tools That Catch Memory Errors and UB ===\n");
    puts("-fsanitize=address    : out-of-bounds, use-after-free, double free, leaks");
    puts("-fsanitize=undefined  : signed overflow, bad shifts, misalignment, null deref");
    puts("-fsanitize=thread     : data races (cannot be combined with address)");
    puts("valgrind ./prog       : leaks and invalid accesses without recompiling (slow)");
    puts("-fstack-protector-strong : canary value detects stack buffer overwrites");
    puts("-D_FORTIFY_SOURCE=2 -O2  : bounds-checked memcpy/strcpy/sprintf where sizes are known");
    puts("-Wall -Wextra -Wpedantic : free static checks; treat warnings as bugs");
}

int main(void)
{
    step1_segments();
    step2_lifetimes();
    step3_stack_frames();
    step4_alignment();
    step5_representation();
    step6_restrict();
    step7_volatile();
    step8_undefined_behaviour();
    step9_tools();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Run `size` on the binary, then change zeroed_global_table to have an
//    initialiser such as {1}. Watch 4000 bytes move from bss to data and
//    the file on disk grow.
// 2. Copy the `broken_counter` function out of the #if 0 block, call it, and
//    build with -fsanitize=address: read the stack-use-after-return report
//    (needs ASAN_OPTIONS=detect_stack_use_after_return=1 on older gcc).
// 3. Paste `always_bigger` into https://godbolt.org at -O0 and -O2 and
//    compare the assembly.
// 4. Enable lines from the UB catalogue one at a time under
//    -fsanitize=address,undefined and learn each report's format.
// -----------------------------------------------------------------------------
