/* -----------------------------------------------------------------------------
 * 05_functions.c - Modular Code, the Call Stack and Storage Classes
 *
 * Concept: Declaring (prototyping) and defining functions, parameters versus
 *          arguments, pass-by-value, return values and early returns,
 *          recursion and the call stack, scope and shadowing, lifetime and
 *          storage classes (auto, static, extern, register), inline helpers,
 *          const parameters, _Noreturn, and pure functions versus side effects.
 * Use Case: Splitting a program into small, named, testable units is how
 *          every large C code base (Linux, Git, Redis) stays maintainable.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/05_functions.c -o 05_functions
 *   ./05_functions
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>     // printf, fprintf
#include <stdlib.h>    // EXIT_SUCCESS, EXIT_FAILURE, exit
#include <stddef.h>    // size_t

// -----------------------------------------------------------------------------
// WHY FUNCTIONS?
// A function is a named block of code that takes inputs (parameters),
// does one job, and optionally returns one output. Functions let you:
//   - write logic once and reuse it (no copy-paste bugs),
//   - give a meaningful NAME to a piece of logic (readability),
//   - test each piece in isolation,
//   - hide details behind an interface (the prototype).
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// PROTOTYPES (DECLARATIONS)
// The compiler reads a file top to bottom, once. Before you can CALL a
// function it must know the function's name, return type and parameter
// types. A prototype tells it exactly that, without the body. The full
// DEFINITION (with the body) may then appear anywhere later, even in another
// .c file (lesson 17 puts prototypes in header files for that reason).
//
// Calling an undeclared function was allowed in C89 (an "implicit
// declaration" assumed it returned int). It was removed in C99, and modern
// gcc rejects it outright, because a wrong guess corrupts return values.
// -----------------------------------------------------------------------------
static int add_two_numbers(int a, int b);            // Declaration: ends with ';'
static unsigned long long factorial(unsigned int n); // Definitions come after main.

// -----------------------------------------------------------------------------
// FUNCTION: add_two_numbers
// Purpose: The same function as Assembly lesson 05, now written in C.
//
// SYSTEM V AMD64 ABI (the calling convention on Linux x86-64):
//   1st..6th integer/pointer arguments -> rdi, rsi, rdx, rcx, r8, r9
//   further arguments                  -> pushed on the stack
//   floating-point arguments           -> xmm0..xmm7
//   return value                       -> rax (or xmm0 for floating point)
// Run `gcc -O1 -S src/05_functions.c` and you will find this function as
// roughly `lea eax, [rdi+rsi]` followed by `ret`: a and b arrive in edi and
// esi exactly as you passed them by hand in assembly.
// -----------------------------------------------------------------------------
static int add_two_numbers(int a, int b)   // a and b are PARAMETERS (the placeholders).
{
    return a + b;                          // The value travels back to the caller in eax.
}

// -----------------------------------------------------------------------------
// STEP 1: Declarations, Definitions, Parameters and Arguments
// -----------------------------------------------------------------------------
static void step1_basics(void)
{
    printf("\n=== STEP 1: Declaring and Calling Functions ===\n");

    int result = add_two_numbers(10, 20);  // 10 and 20 are ARGUMENTS (the actual values).
    printf("add_two_numbers(10, 20) = %d\n", result);

    // `(void)` in a parameter list means "takes NO arguments". In C17, an
    // empty list `int f()` means "takes UNSPECIFIED arguments", so the
    // compiler cannot check calls: f(1, 2, 3) would compile silently. C23
    // finally made () mean (void), but in C17 always write (void).
    printf("step1_basics itself is declared as (void): it takes no arguments\n");
}

// -----------------------------------------------------------------------------
// FUNCTION: try_to_reset
// Purpose: Show that C passes arguments BY VALUE: the parameter is a fresh
//          COPY in the callee's stack frame, so changing it changes nothing
//          in the caller.
// -----------------------------------------------------------------------------
static void try_to_reset(int value)
{
    value = 0;                             // Modifies the local copy only.
    printf("  inside try_to_reset: local copy is now %d\n", value);
}

// -----------------------------------------------------------------------------
// FUNCTION: reset_via_pointer
// Purpose: Preview of lesson 07. We pass the ADDRESS of the caller's
//          variable; the copy of an address still points at the original.
// -----------------------------------------------------------------------------
static void reset_via_pointer(int *value)
{
    *value = 0;                            // '*' follows the address to the original.
}

// -----------------------------------------------------------------------------
// STEP 2: Pass-by-Value
// -----------------------------------------------------------------------------
static void step2_pass_by_value(void)
{
    printf("\n=== STEP 2: Pass-by-Value ===\n");

    int score = 99;
    try_to_reset(score);                   // A copy of 99 is passed.
    printf("after try_to_reset(score):        score = %d (unchanged)\n", score);
    reset_via_pointer(&score);             // '&' takes the address of score.
    printf("after reset_via_pointer(&score):  score = %d (changed)\n", score);
    // Industrial Note: Even "pass by pointer" is pass-by-value in C: the
    // POINTER is copied. Large structs are usually passed by pointer to avoid
    // copying many bytes (lesson 10).
}

// -----------------------------------------------------------------------------
// FUNCTION: divide_with_remainder
// Purpose: Return a status code AND two results. C returns only one value,
//          so extra results go through "out-parameters" (pointers).
// Returns: 0 on success, -1 if the divisor is zero (nothing is written).
// -----------------------------------------------------------------------------
static int divide_with_remainder(int dividend, int divisor, int *quotient, int *remainder)
{
    if (divisor == 0) {                    // GUARD CLAUSE: reject bad input first...
        return -1;                         // ...and return early.
    }
    *quotient = dividend / divisor;        // The "happy path" stays un-nested.
    *remainder = dividend % divisor;
    return 0;
}

// -----------------------------------------------------------------------------
// FUNCTION: classify_triangle
// Purpose: Several early returns keep each case flat and readable.
// Returns: a pointer to a string literal (string literals live for the whole
//          program, so returning one is always safe).
// -----------------------------------------------------------------------------
static const char *classify_triangle(int a, int b, int c)
{
    if (a <= 0 || b <= 0 || c <= 0)            return "invalid (non-positive side)";
    if (a + b <= c || a + c <= b || b + c <= a) return "invalid (violates triangle inequality)";
    if (a == b && b == c)                       return "equilateral";
    if (a == b || b == c || a == c)             return "isosceles";
    return "scalene";
}

// -----------------------------------------------------------------------------
// STEP 3: Return Values, Early Returns and Out-Parameters
// -----------------------------------------------------------------------------
static void step3_returns(void)
{
    printf("\n=== STEP 3: Return Values and Early Returns ===\n");

    int q = 0, r = 0;
    if (divide_with_remainder(17, 5, &q, &r) == 0) {
        printf("17 / 5 -> quotient %d, remainder %d\n", q, r);
    }
    if (divide_with_remainder(1, 0, &q, &r) != 0) {
        printf("1 / 0  -> rejected with status -1\n");
    }
    printf("triangle(3,4,5) is %s\n", classify_triangle(3, 4, 5));
    printf("triangle(2,2,2) is %s\n", classify_triangle(2, 2, 2));
    printf("triangle(1,2,9) is %s\n", classify_triangle(1, 2, 9));
    // Industrial Note: The C library convention is "return 0 (or a valid
    // value) on success, a negative number or NULL on failure" and the
    // caller MUST check it. Lesson 16 is dedicated to error handling.
}

// -----------------------------------------------------------------------------
// FUNCTION: factorial
// Purpose: n! = n * (n-1)!, with 0! = 1 as the BASE CASE that stops recursion.
// Note: 20! is the largest factorial that fits in 64 bits.
// -----------------------------------------------------------------------------
static unsigned long long factorial(unsigned int n)
{
    if (n <= 1) {                          // BASE CASE: without it, recursion never ends.
        return 1;
    }
    return n * factorial(n - 1);           // RECURSIVE CASE: a smaller problem.
}

static long fib_calls = 0;                 // File-scope counter (see STEP 6 for `static`).

// -----------------------------------------------------------------------------
// FUNCTION: fib_naive / fib_iterative
// Purpose: Contrast exponential recursion with a linear loop.
// -----------------------------------------------------------------------------
static long fib_naive(int n)
{
    fib_calls++;                           // Count every call to expose the cost.
    if (n < 2) return n;
    return fib_naive(n - 1) + fib_naive(n - 2);   // Recomputes the same values repeatedly.
}

static long fib_iterative(int n)
{
    long prev = 0, curr = 1;               // fib(0), fib(1)
    for (int i = 0; i < n; i++) {
        long next = prev + curr;           // Each value computed exactly once.
        prev = curr;
        curr = next;
    }
    return prev;
}

// -----------------------------------------------------------------------------
// FUNCTION: trace_sum
// Purpose: Print one line per stack frame so the call stack becomes visible.
// -----------------------------------------------------------------------------
static int trace_sum(int n, int depth)
{
    printf("  %*sframe %d: trace_sum(%d) called\n", depth * 2, "", depth, n);
    int result = (n == 0) ? 0 : n + trace_sum(n - 1, depth + 1);
    printf("  %*sframe %d: returns %d\n", depth * 2, "", depth, result);
    return result;
}

// -----------------------------------------------------------------------------
// STEP 4: Recursion and the Call Stack
// Each call pushes a new STACK FRAME holding the return address, saved
// registers and the callee's locals (the `push rbp / mov rbp, rsp` prologue
// from Assembly lesson 05). Returning pops it. Recursion just means a
// function's frame sits on the stack several times at once, each with its
// own copy of the parameters.
// -----------------------------------------------------------------------------
static void step4_recursion(void)
{
    printf("\n=== STEP 4: Recursion and the Call Stack ===\n");

    printf("5!  = %llu\n", factorial(5));
    printf("20! = %llu (largest that fits in 64 bits)\n", factorial(20));

    printf("watching the stack grow and shrink for trace_sum(3):\n");
    trace_sum(3, 0);

    fib_calls = 0;
    long slow = fib_naive(25);
    printf("fib_naive(25)     = %ld using %ld calls (exponential, about 1.6^n)\n", slow, fib_calls);
    printf("fib_iterative(25) = %ld using 25 loop iterations (linear)\n", fib_iterative(25));

    // STACK OVERFLOW: the stack is small (8 MiB by default on Linux, see
    // `ulimit -s`). Recursing a million levels deep, or forgetting the base
    // case, exhausts it and the OS kills the process with SIGSEGV.
#if 0
    factorial(100000000);   // Too deep: crashes with a segmentation fault
#endif
    // Industrial Note: Use recursion when the data is naturally recursive
    // (trees, parsers) and the depth is bounded. For unbounded depth, use a
    // loop. Safety-critical standards (MISRA C, NASA's "Power of 10") ban
    // recursion entirely so that stack usage can be proven in advance.
}

// -----------------------------------------------------------------------------
// STEP 5: Scope and Shadowing
// SCOPE = where in the source a name is visible.
//   file scope : declared outside every function; visible from that point to
//                the end of the file.
//   block scope: declared inside { }; visible until the closing brace.
// -----------------------------------------------------------------------------
static int g_level = 1;                    // File scope ("g_" prefix marks a global).

static void step5_scope(void)
{
    printf("\n=== STEP 5: Scope and Shadowing ===\n");

    printf("file-scope g_level = %d\n", g_level);
    int level = 2;                         // Block scope: local to this function.
    {
        int level = 3;                     // SHADOWS the outer `level` inside these braces.
        printf("inner block sees level = %d\n", level);
    }                                      // The inner `level` ceases to exist here.
    printf("outer block sees level = %d\n", level);

    for (int i = 0; i < 1; i++) {          // `i` is scoped to the loop only.
        printf("loop variable i = %d exists only inside the loop\n", i);
    }
    // Industrial Note: Shadowing compiles fine but confuses readers and causes
    // "I changed the wrong variable" bugs. Enable -Wshadow (not part of -Wall)
    // in your own projects to flag it.
}

// -----------------------------------------------------------------------------
// FUNCTION: next_ticket
// Purpose: A `static` LOCAL variable keeps its value between calls. It is
//          initialised once (before the program starts) and lives in the
//          .data/.bss section, not on the stack.
// -----------------------------------------------------------------------------
static int next_ticket(void)
{
    static int counter = 100;              // Initialised ONCE, not on every call.
    int temporary = 0;                     // `auto`: created fresh on every call.
    temporary++;                           // Always becomes 1; nothing remembers it.
    counter += temporary;
    return counter;
}

// -----------------------------------------------------------------------------
// STEP 6: Lifetime and Storage Classes
// LIFETIME = how long the storage exists while the program runs.
//   auto     : the default for locals. Lives on the stack until the block ends.
//   static   : (a) on a local -> lives for the whole program.
//              (b) on a file-scope name -> INTERNAL LINKAGE: invisible to
//                  other .c files. Every helper in this file is `static`.
//   extern   : "this variable/function is DEFINED in another file", e.g.
//                  extern int g_shared;   // declared here, defined elsewhere
//              Real demonstration in lesson 17 (multi-file programs).
//   register : an obsolete hint to keep a variable in a CPU register. Modern
//              optimizers ignore it; its only effect is that you cannot take
//              the variable's address with &.
// -----------------------------------------------------------------------------
static void step6_storage_classes(void)
{
    printf("\n=== STEP 6: Lifetime and Storage Classes ===\n");

    for (int i = 0; i < 3; i++) {
        printf("next_ticket() -> %d\n", next_ticket());   // 101, 102, 103
    }

    // DANGLING POINTER: returning the address of an `auto` local is a classic
    // bug. The frame is popped on return, so the pointer refers to stack
    // memory that the very next call will overwrite. -Wreturn-local-addr
    // catches the simple case.
    //     static int *broken(void) { int x = 42; return &x; }
    //     int *p = broken();   // p points into a frame that no longer exists
    //     printf("%d", *p);    // UNDEFINED BEHAVIOUR: may print 42, garbage, or crash
    // A static local (like `counter` in next_ticket) does NOT have this
    // problem: its storage lives for the whole program.
    // Industrial Note: Global mutable state (including static locals) makes
    // functions non-reentrant and unsafe across threads (lesson 19). Prefer
    // passing state explicitly through parameters.
}

// -----------------------------------------------------------------------------
// FUNCTION: clamp
// Purpose: `static inline` invites the compiler to paste the body at each
//          call site instead of emitting a call. For tiny helpers this removes
//          the call overhead. At -O2 the compiler inlines small static
//          functions on its own anyway; `inline` is a hint, not an order.
// -----------------------------------------------------------------------------
static inline int clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

// -----------------------------------------------------------------------------
// FUNCTION: sum_array
// Purpose: `const int *` promises the function will only READ the data.
//          The compiler enforces the promise, and callers can trust it.
// -----------------------------------------------------------------------------
static int sum_array(const int *values, size_t count)
{
    int total = 0;
    for (size_t i = 0; i < count; i++) {
        total += values[i];
        // values[i] = 0;                 // error: assignment of read-only location
    }
    return total;
}

// -----------------------------------------------------------------------------
// FUNCTION: die
// Purpose: `_Noreturn` tells the compiler this function never returns (it
//          calls exit). The optimizer can then drop code after calls to it,
//          and -Wall warns if the body could accidentally return.
//          (C23 spells it [[noreturn]]; <stdnoreturn.h> offers `noreturn`.)
// -----------------------------------------------------------------------------
_Noreturn static void die(const char *message)
{
    fprintf(stderr, "fatal: %s\n", message);
    exit(EXIT_FAILURE);                    // Terminates the process; never returns.
}

// -----------------------------------------------------------------------------
// STEP 7: inline, const Parameters and _Noreturn
// -----------------------------------------------------------------------------
static void step7_qualifiers(void)
{
    printf("\n=== STEP 7: inline, const Parameters and _Noreturn ===\n");

    printf("clamp(150, 0, 100) = %d, clamp(-5, 0, 100) = %d\n",
           clamp(150, 0, 100), clamp(-5, 0, 100));

    const int readings[] = {3, 5, 7, 9};
    int total = sum_array(readings, sizeof readings / sizeof readings[0]);
    printf("sum_array(readings) = %d\n", total);

    if (total != 24) {                     // A sanity check that should never fire.
        die("sum_array is broken");        // If it did, the program would stop here.
    }
    printf("sanity check passed, so die() was never called\n");
}

static int g_log_count = 0;                // State touched by an impure function.

// -----------------------------------------------------------------------------
// FUNCTION: rectangle_area (PURE) / logged_area (IMPURE)
// A PURE function's result depends only on its arguments and it changes
// nothing else. An IMPURE one has SIDE EFFECTS (printing, globals, files).
// -----------------------------------------------------------------------------
static int rectangle_area(int width, int height)
{
    return width * height;                 // Same inputs -> same output, always.
}

static int logged_area(int width, int height)
{
    g_log_count++;                         // Side effect: modifies global state.
    printf("  [log #%d] computing %d x %d\n", g_log_count, width, height); // Side effect: I/O.
    return width * height;
}

// -----------------------------------------------------------------------------
// STEP 8: Pure Functions versus Side Effects
// -----------------------------------------------------------------------------
static void step8_purity(void)
{
    printf("\n=== STEP 8: Pure Functions vs Side Effects ===\n");

    printf("rectangle_area(3, 4) = %d\n", rectangle_area(3, 4));
    int a1 = logged_area(3, 4);
    int a2 = logged_area(3, 4);
    printf("logged_area twice -> %d and %d, and g_log_count = %d\n", a1, a2, g_log_count);

    // ORDER OF EVALUATION: in f(a(), b()) the standard does NOT say whether
    // a() or b() runs first. With pure functions that does not matter; with
    // side effects (printing, modifying globals) gcc and clang may produce
    // different output. Store results in named variables first, as above.
    // Industrial Note: Push side effects to the edges of a program and keep
    // the core logic pure. Pure functions are trivially unit-testable,
    // thread-safe and easy for the optimizer to reason about.
}

// -----------------------------------------------------------------------------
// FUNCTION: main
// Purpose: Run every step in order.
// -----------------------------------------------------------------------------
int main(void)
{
    step1_basics();
    step2_pass_by_value();
    step3_returns();
    step4_recursion();
    step5_scope();
    step6_storage_classes();
    step7_qualifiers();
    step8_purity();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Delete the prototype of factorial at the top and rebuild. Read the error.
// 2. Count fib_naive's calls for n = 30 and n = 35. Estimate n = 50.
// 3. Make fib_naive fast with memoization: a static array caching results.
// 4. Write a recursive `int power(int base, unsigned exp)` using
//    exponentiation by squaring: x^n = (x^(n/2))^2, times x when n is odd.
// 5. Run `gcc -O2 -S src/05_functions.c` and check whether clamp still
//    exists as a separate function in the assembly.
// -----------------------------------------------------------------------------
