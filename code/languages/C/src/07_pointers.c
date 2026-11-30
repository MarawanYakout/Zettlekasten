/* -----------------------------------------------------------------------------
 * 07_pointers.c - Addresses: The Heart of C
 *
 * Concept: Memory addresses, the & and * operators, pointer types and
 *          arithmetic, NULL, pass-by-reference via pointers, out-parameters,
 *          pointer-to-pointer, const correctness, void *, and restrict.
 * Use Case: Pointers let functions modify their caller's data, let programs
 *          share large data without copying, and are the foundation of
 *          dynamic memory, strings, data structures and every OS/driver API.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/07_pointers.c -o 07_pointers
 *   ./07_pointers
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>   // printf, puts, fprintf
#include <stdlib.h>  // EXIT_SUCCESS
#include <stddef.h>  // size_t, ptrdiff_t, NULL

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

// -----------------------------------------------------------------------------
// THE MENTAL MODEL
// To your program, memory looks like one gigantic array of bytes. Every byte
// has a number, its ADDRESS (0x0000..., 0x0001..., up to 2^48 on x86-64).
// A variable is a named group of bytes at some address: `int x` occupies 4
// consecutive bytes. A POINTER is simply a variable whose value is an
// address. On a 64-bit system every pointer is 8 bytes, whatever it points to.
//
//   &x   "address of x"          -> produces a pointer
//   *p   "the thing p points to" -> follows (dereferences) a pointer
//
// These are inverses: *&x is x. In assembly, `lea rax, [x]` is &x and
// `mov eax, [rax]` is *p; pointers are C's name for memory operands.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 1: Address-of (&) and Dereference (*)
// -----------------------------------------------------------------------------
static void step1_address_and_deref(void)
{
    printf("\n=== STEP 1: Address-of (&) and Dereference (*) ===\n");

    int x = 42;                              // An ordinary int living somewhere in memory.
    int *p = &x;                             // p holds x's address. Read as "p is a pointer to int".

    printf("x = %d, *p = %d (reading through the pointer)\n", x, *p);
    *p = 100;                                // Writing through p changes x itself.
    printf("after *p = 100: x = %d\n", x);
    printf("*&x = %d (address-of then dereference gives x back)\n", *&x);

    // Printing an address uses %p and REQUIRES a cast to (void *); passing
    // any other pointer type to %p is technically undefined behaviour.
    // We send it to stderr on purpose: thanks to ASLR (Address Space Layout
    // Randomization, a security feature) the OS places the stack at a random
    // location every run, so the value changes each time. Keeping
    // non-reproducible data out of stdout lets you diff program output.
    fprintf(stderr, "[varies each run due to ASLR] &x = %p\n", (void *)&x);

    printf("sizeof(int *) = %zu, sizeof(double *) = %zu, sizeof(char *) = %zu\n",
           sizeof(int *), sizeof(double *), sizeof(char *)); // All 8 on x86-64.

    // Declaration gotcha: the * binds to the NAME, not the type.
    int *a, b;                               // a is int*, b is a plain int!
    a = &b;                                  // Prefer one declaration per line.
    b = 7;
    printf("int *a, b; declares a pointer and an int: *a = %d\n", *a);
}

// -----------------------------------------------------------------------------
// STEP 2: Pointer Types and Pointer Arithmetic
// The pointer's TYPE tells the compiler two things: how many bytes to read
// when dereferencing, and how far `p + 1` moves. p + 1 advances by
// sizeof(*p) BYTES, not by one byte. That is why a[i] is simply *(a + i).
// Subtracting two pointers into the same array gives the distance in
// ELEMENTS, as a signed ptrdiff_t (printed with %td).
// -----------------------------------------------------------------------------
static void step2_types_and_arithmetic(void)
{
    printf("\n=== STEP 2: Pointer Types and Pointer Arithmetic ===\n");

    char   c[4] = {0};
    int    i[4] = {0};
    double d[4] = {0};

    // Measure the step in bytes by converting both pointers to char *
    // (char is exactly 1 byte, so char-pointer differences count bytes).
    printf("char*   + 1 moves %td byte(s)\n", (char *)(c + 1) - (char *)c);
    printf("int*    + 1 moves %td byte(s)\n", (char *)(i + 1) - (char *)i);
    printf("double* + 1 moves %td byte(s)\n", (char *)(d + 1) - (char *)d);

    int primes[] = {2, 3, 5, 7, 11, 13};
    int *first = primes;                     // Array decays to &primes[0].
    int *fourth = first + 3;                 // Points at primes[3].
    printf("*(first + 3) = %d, primes[3] = %d, 3[primes] = %d\n",
           *(first + 3), primes[3], 3[primes]);
    // Trivia: a[i] is DEFINED as *(a + i), and addition commutes, so i[a]
    // also works. Interviewers love it; never write it in real code.

    ptrdiff_t gap = fourth - first;          // Element distance, not byte distance.
    printf("fourth - first = %td elements\n", gap);

    // Comparing pointers with < > is only defined when both point into the
    // SAME array (or one past its end). Comparing unrelated objects is UB.
    int *end = primes + ARRAY_LEN(primes);   // One-past-the-end: legal to form, never deref.
    printf("walking with a pointer:");
    for (int *it = primes; it < end; it++) { // Same-array comparison: well-defined.
        printf(" %d", *it);
    }
    putchar('\n');

    // Looking at the BYTES of an int through an unsigned char pointer is
    // explicitly allowed (char types may alias anything). It reveals the
    // CPU's byte order: x86-64 is little-endian, least significant byte first.
    unsigned int value = 0x11223344u;
    const unsigned char *bytes = (const unsigned char *)&value;
    printf("bytes of 0x11223344 in memory: %02x %02x %02x %02x (%s-endian)\n",
           bytes[0], bytes[1], bytes[2], bytes[3], bytes[0] == 0x44 ? "little" : "big");
    // Industrial Note: The reverse (reading a float through an int *) breaks
    // the "strict aliasing" rule and is UB; the optimiser may reorder or
    // delete such accesses. Use memcpy or a union for type punning (lesson 10).
}

// -----------------------------------------------------------------------------
// STEP 3: NULL - The Pointer to Nothing
// NULL is a special value that points to no object. Use it to mean "no
// result" or "not yet set". Dereferencing NULL is UB; on Linux the page at
// address 0 is unmapped, so it usually crashes with SIGSEGV (segmentation
// fault). Tony Hoare, who invented null references, called them his
// "billion-dollar mistake".
// -----------------------------------------------------------------------------
static const int *find_first_negative(const int *a, size_t n)
{
    for (size_t k = 0; k < n; k++) {
        if (a[k] < 0) return &a[k];          // Found: return its address.
    }
    return NULL;                             // Not found: an unambiguous "nothing".
}

static void step3_null(void)
{
    printf("\n=== STEP 3: NULL - The Pointer to Nothing ===\n");

    int with_neg[] = {4, 9, -3, 7};
    int all_pos[]  = {1, 2, 3};

    const int *hit = find_first_negative(with_neg, ARRAY_LEN(with_neg));
    if (hit != NULL) {                       // ALWAYS check before dereferencing.
        printf("first negative: %d at index %td\n", *hit, hit - with_neg);
    }

    const int *miss = find_first_negative(all_pos, ARRAY_LEN(all_pos));
    if (!miss) {                             // `!p` is the idiomatic NULL test.
        puts("no negative number found (function returned NULL)");
    }

#if 0
    int bad = *miss;     // UB: dereferencing NULL. Typically "Segmentation fault
                         // (core dumped)". Worse, because it is UB the optimiser
                         // may assume it never happens and delete later NULL checks.
#endif

    // `int *p;` declared inside a function without an initializer holds
    // GARBAGE (leftover stack bytes), NOT NULL, so a NULL check cannot catch
    // it; even reading it is UB. Initialize every pointer when you declare
    // it, to NULL if you have nothing better yet.
    int *safe = NULL;
    printf("safe pointer starts as NULL: %s\n", safe == NULL ? "yes" : "no");
}

// -----------------------------------------------------------------------------
// FUNCTION: swap_wrong / swap
// Purpose: C passes every argument BY VALUE (a copy). swap_wrong swaps its
// private copies and the caller sees nothing. swap receives ADDRESSES, so it
// can reach back into the caller's variables. This is how C simulates
// "pass by reference".
// -----------------------------------------------------------------------------
static void swap_wrong(int a, int b)
{
    int t = a; a = b; b = t;                 // Only the local copies change.
    (void)a; (void)b;                        // Values are discarded on return.
}

static void swap(int *a, int *b)
{
    int t = *a;                              // Save what a points to.
    *a = *b;                                 // Overwrite the caller's first variable.
    *b = t;                                  // Overwrite the caller's second variable.
}

// -----------------------------------------------------------------------------
// FUNCTION: min_max
// Purpose: Return TWO results via out-parameters. The return value reports
// success (0) or failure (-1, for empty input), the standard C convention.
// -----------------------------------------------------------------------------
static int min_max(const int *a, size_t n, int *out_min, int *out_max)
{
    if (a == NULL || n == 0 || out_min == NULL || out_max == NULL) {
        return -1;                           // Defensive: refuse bad input instead of crashing.
    }
    int lo = a[0], hi = a[0];
    for (size_t k = 1; k < n; k++) {
        if (a[k] < lo) lo = a[k];
        if (a[k] > hi) hi = a[k];
    }
    *out_min = lo;                           // Write results through the pointers.
    *out_max = hi;
    return 0;
}

// -----------------------------------------------------------------------------
// STEP 4: Pass-by-Reference and Out-Parameters
// -----------------------------------------------------------------------------
static void step4_pass_by_reference(void)
{
    printf("\n=== STEP 4: Pass-by-Reference and Out-Parameters ===\n");

    int x = 1, y = 2;
    swap_wrong(x, y);
    printf("after swap_wrong(x, y): x=%d y=%d (unchanged)\n", x, y);
    swap(&x, &y);                            // Pass addresses with &.
    printf("after swap(&x, &y):     x=%d y=%d\n", x, y);

    int readings[] = {17, -4, 88, 23, 0};
    int lo = 0, hi = 0;
    if (min_max(readings, ARRAY_LEN(readings), &lo, &hi) == 0) {
        printf("min_max -> min=%d max=%d\n", lo, hi);
    }
    printf("min_max on empty input returns %d (error)\n", min_max(readings, 0, &lo, &hi));
}

// -----------------------------------------------------------------------------
// FUNCTION: point_at_larger
// Purpose: Change WHICH variable the caller's pointer points to. To modify a
// caller's int we pass int *; to modify a caller's int * we pass int **.
// -----------------------------------------------------------------------------
static void point_at_larger(int **target, int *a, int *b)
{
    *target = (*a >= *b) ? a : b;            // *target IS the caller's pointer variable.
}

// -----------------------------------------------------------------------------
// STEP 5: Pointer-to-Pointer (int **, char **)
// -----------------------------------------------------------------------------
static void step5_pointer_to_pointer(void)
{
    printf("\n=== STEP 5: Pointer-to-Pointer ===\n");

    int a = 10, b = 25;
    int *chosen = NULL;
    int **pp = &chosen;                      // pp -> chosen -> (some int)
    point_at_larger(pp, &a, &b);
    printf("chosen now points to b? %s, **pp = %d\n", chosen == &b ? "yes" : "no", **pp);

    // char ** is everywhere: main's argv is an array of char * strings,
    // which decays to char **. Walk a NULL-terminated list exactly like argv.
    const char *words[] = {"alpha", "beta", "gamma", NULL}; // NULL marks the end.
    const char **w = words;                  // Pointer to the first char *.
    printf("NULL-terminated list:");
    while (*w != NULL) {                     // *w is a const char * (one string).
        printf(" %s(%c)", *w, **w);          // **w is that string's first char.
        w++;                                 // Move to the next string pointer.
    }
    putchar('\n');
}

// -----------------------------------------------------------------------------
// STEP 6: const Correctness
// Read pointer declarations RIGHT TO LEFT, starting from the name:
//   const int *p        "p is a pointer to int that is const"   -> *p read-only
//   int *const p        "p is a const pointer to int"            -> p cannot move
//   const int *const p  "p is a const pointer to const int"      -> neither
// (`int const *p` means the same as `const int *p`.)
// Industrial Note: Mark every pointer parameter you do not write through as
// const. It documents intent, lets callers pass read-only data (string
// literals) and lets the compiler catch accidental writes.
// -----------------------------------------------------------------------------
static void step6_const_correctness(void)
{
    printf("\n=== STEP 6: const Correctness ===\n");

    int m = 1, n = 2;

    const int *ptr_to_const = &m;            // Can move, cannot write through.
    // *ptr_to_const = 5;                    // ERROR: assignment of read-only location.
    ptr_to_const = &n;                       // OK: re-pointing is allowed.
    printf("const int *:       re-pointed, now reads %d\n", *ptr_to_const);

    int *const const_ptr = &m;               // Cannot move, can write through.
    *const_ptr = 50;                         // OK: modifies m.
    // const_ptr = &n;                       // ERROR: assignment of read-only variable.
    printf("int *const:        wrote through it, m = %d\n", m);

    const int *const locked = &n;            // Neither moves nor writes.
    // *locked = 0; locked = &m;             // Both are compile errors.
    printf("const int *const:  read-only view of n = %d\n", *locked);

    // Adding const is automatic (int * -> const int *). Removing it needs a
    // cast, and writing to an object that was DEFINED const is UB.
}

// -----------------------------------------------------------------------------
// FUNCTION: describe
// Purpose: void * is a generic "address of something" with no type. It
// cannot be dereferenced or used in arithmetic until converted back to a
// real type. malloc, memcpy, qsort and thread APIs all traffic in void *.
// -----------------------------------------------------------------------------
enum kind { KIND_INT, KIND_DOUBLE };

static void describe(const void *data, enum kind k)
{
    if (k == KIND_INT) {
        const int *ip = data;                // void * converts implicitly in C (not C++).
        printf("  int value %d\n", *ip);
    } else {
        const double *dp = data;             // We trust `k`; a wrong tag means UB.
        printf("  double value %.2f\n", *dp);
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: add_arrays
// Purpose: `restrict` promises the compiler that, for the pointer's lifetime,
// the memory it reaches is accessed ONLY through that pointer (no overlap).
// The optimiser can then keep values in registers and vectorise freely.
// Breaking the promise (passing overlapping arrays) is UB. memcpy's
// parameters are declared restrict; memmove's are not (lesson 08).
// -----------------------------------------------------------------------------
static void add_arrays(int *restrict out, const int *restrict a,
                       const int *restrict b, size_t n)
{
    for (size_t k = 0; k < n; k++) {
        out[k] = a[k] + b[k];
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: copy_string
// Purpose: The iconic K&R one-liner copy. *src++ reads the current char then
// advances src (postfix ++ binds tighter than *). The assignment's value is
// the char copied; the loop stops after copying the '\0' terminator (value 0).
// The extra parentheses tell gcc (-Wparentheses) "yes, I mean assignment,
// not ==". The caller must guarantee dst is large enough.
// -----------------------------------------------------------------------------
static void copy_string(char *restrict dst, const char *restrict src)
{
    while ((*dst++ = *src++)) {
        // Empty body: all work happens in the condition.
    }
}

// -----------------------------------------------------------------------------
// STEP 7: void *, restrict, and Pointer Idioms
// -----------------------------------------------------------------------------
static void step7_void_restrict_idioms(void)
{
    printf("\n=== STEP 7: void *, restrict, and Pointer Idioms ===\n");

    int i = 7;
    double d = 3.14;
    puts("describe() via void *:");
    describe(&i, KIND_INT);
    describe(&d, KIND_DOUBLE);

    int a[] = {1, 2, 3, 4}, b[] = {10, 20, 30, 40}, sum[4];
    add_arrays(sum, a, b, ARRAY_LEN(a));
    printf("add_arrays: %d %d %d %d\n", sum[0], sum[1], sum[2], sum[3]);

    // Index walk vs pointer walk: modern compilers generate identical code
    // at -O2. Prefer whichever reads more clearly (usually the index).
    long by_index = 0, by_pointer = 0;
    for (size_t k = 0; k < ARRAY_LEN(b); k++) by_index += b[k];
    for (const int *p = b; p != b + ARRAY_LEN(b); p++) by_pointer += *p;
    printf("sum by index = %ld, sum by pointer = %ld\n", by_index, by_pointer);

    char buffer[16];
    copy_string(buffer, "pointers!");
    printf("copy_string result: \"%s\"\n", buffer);
}

// -----------------------------------------------------------------------------
// DANGLING POINTERS (not executed)
// A local variable dies when its function returns; its stack bytes are
// reused by the next call. A pointer that outlives its target "dangles".
#if 0
static int *broken_make_counter(void)
{
    int count = 0;
    return &count;   // gcc: "function returns address of local variable"
}                    // [-Wreturn-local-addr]. Using the result is UB: it may
                     // appear to work, then fail after an unrelated change.
#endif
// Fixes: return the value itself, let the caller pass a pointer to its own
// storage (out-parameter), use `static` storage, or allocate on the heap.
// -----------------------------------------------------------------------------

int main(void)
{
    step1_address_and_deref();
    step2_types_and_arithmetic();
    step3_null();
    step4_pass_by_reference();
    step5_pointer_to_pointer();
    step6_const_correctness();
    step7_void_restrict_idioms();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Run the program twice: the &x line on stderr changes, stdout does not.
//    Then run `setarch -R ./07_pointers` (ASLR off) and watch it stay fixed.
// 2. Uncomment `*ptr_to_const = 5;` and read the compiler error.
// 3. Write `void reset_all(int *a, size_t n)` that zeroes an array via a pointer.
// 4. Draw boxes-and-arrows for pp -> chosen -> b in step 5.
// 5. Explain why `int *p; *p = 5;` might work today and crash tomorrow.
// -----------------------------------------------------------------------------
