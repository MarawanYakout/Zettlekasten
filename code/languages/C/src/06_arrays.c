/* -----------------------------------------------------------------------------
 * 06_arrays.c - Rows of Boxes in Memory
 *
 * Concept: Arrays as contiguous blocks of same-type elements, initialization
 *          rules, sizeof and the ARRAY_LEN idiom, bounds and undefined
 *          behaviour, 2D arrays and row-major layout, array-to-pointer decay
 *          when passing to functions, and classic array algorithms.
 * Use Case: Image pixels, audio samples, sensor readings, lookup tables,
 *          game boards and matrices are all arrays. Every higher-level
 *          container (vectors, strings, hash tables) is built on top of them.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/06_arrays.c -o 06_arrays
 *   ./06_arrays
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>   // printf, puts
#include <stdlib.h>  // EXIT_SUCCESS
#include <string.h>  // memcpy, memcmp
#include <stddef.h>  // size_t, ptrdiff_t

// -----------------------------------------------------------------------------
// ARRAY_LEN: number of elements in a TRUE array.
// sizeof(a) is the size of the whole array in bytes; sizeof(a[0]) is the size
// of one element. Dividing gives the element count, computed at compile time
// (zero runtime cost). The parentheses around `a` protect against operator
// precedence surprises when the macro argument is an expression (lesson 12).
// Industrial Note: This ONLY works on a real array, never on a pointer. Once
// an array "decays" to a pointer (STEP 5), sizeof returns the pointer's size
// (8 on x86-64) and the macro silently returns a wrong number.
// -----------------------------------------------------------------------------
#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

#define COLS 4       // Column count for the 2D examples; a named constant
                     // instead of a "magic number" scattered through code.

// -----------------------------------------------------------------------------
// FUNCTION: print_int_array
// Purpose: Print `len` ints. Shows the professional way to pass an array:
//          a pointer to the first element PLUS an explicit length.
// `const int *a` promises the function will not modify the elements; the
// compiler enforces that promise and callers can pass read-only data.
// -----------------------------------------------------------------------------
static void print_int_array(const char *label, const int *a, size_t len)
{
    printf("%-12s [", label);                // %-12s pads the label to 12 chars, left-aligned.
    for (size_t i = 0; i < len; i++) {       // size_t: the unsigned type for sizes and indices.
        printf("%s%d", i ? ", " : "", a[i]); // Print a comma before every element except the first.
    }
    puts("]");
}

// -----------------------------------------------------------------------------
// STEP 1: Declaring and Initializing Arrays
// An array is N elements of ONE type stored back-to-back with no gaps.
// `int scores[5]` reserves 5 * sizeof(int) = 20 contiguous bytes.
// Indices run from 0 to N-1. Element i lives at byte offset i * sizeof(int)
// from the start, which is why indexing is a single multiply-and-add: O(1).
// -----------------------------------------------------------------------------
static void step1_declare_and_init(void)
{
    printf("\n=== STEP 1: Declaring and Initializing Arrays ===\n");

    int full[5] = {10, 20, 30, 40, 50};      // Every element given explicitly.
    int partial[5] = {1, 2};                 // Missing elements are ZERO-filled: {1,2,0,0,0}.
    int zeros[5] = {0};                      // Idiom: all elements zero.
    int designated[6] = {[3] = 7, [5] = 9};  // C99 designated initializers: pick indices.
    int inferred[] = {4, 8, 15, 16, 23, 42}; // Size left empty: compiler counts 6 for you.

    // Industrial Note: A LOCAL array with no initializer at all
    // (`int junk[5];`) contains whatever bytes were previously on the stack.
    // Reading it before writing is a classic bug. Arrays at file scope or
    // marked `static` are zero-initialized automatically.

    print_int_array("full", full, ARRAY_LEN(full));
    print_int_array("partial", partial, ARRAY_LEN(partial));
    print_int_array("zeros", zeros, ARRAY_LEN(zeros));
    print_int_array("designated", designated, ARRAY_LEN(designated));
    print_int_array("inferred", inferred, ARRAY_LEN(inferred));

    full[0] = 99;                            // Write: index 0 is the FIRST element.
    printf("full[0] after write = %d, full[4] (last) = %d\n", full[0], full[4]);
}

// -----------------------------------------------------------------------------
// STEP 2: sizeof, ARRAY_LEN and Iterating with size_t
// sizeof is an OPERATOR evaluated by the compiler, not a function call. Its
// result type is size_t (printed with %zu).
// -----------------------------------------------------------------------------
static void step2_sizeof_and_iteration(void)
{
    printf("\n=== STEP 2: sizeof, ARRAY_LEN and Iterating with size_t ===\n");

    double temps[7] = {21.5, 22.0, 19.8, 24.1, 25.3, 23.9, 20.4};

    printf("sizeof(temps)    = %zu bytes (7 doubles x 8 bytes)\n", sizeof(temps));
    printf("sizeof(temps[0]) = %zu bytes (one double)\n", sizeof(temps[0]));
    printf("ARRAY_LEN(temps) = %zu elements\n", ARRAY_LEN(temps));

    // Iterate with size_t because ARRAY_LEN yields a size_t. Comparing an
    // `int i` against a size_t triggers -Wsign-compare, and a negative int
    // would be converted to a huge unsigned number (lesson 03).
    double total = 0.0;                      // Accumulator starts at zero, not garbage.
    for (size_t i = 0; i < ARRAY_LEN(temps); i++) {
        total += temps[i];                   // Read each element exactly once.
    }
    printf("average temperature = %.2f\n", total / (double)ARRAY_LEN(temps));

    // Industrial Note: Counting DOWN with size_t is a trap: `i >= 0` is
    // always true for an unsigned type, so the loop never ends. The safe
    // idiom is `for (size_t i = n; i-- > 0; )`, which tests then decrements.
    printf("reverse walk:");
    for (size_t i = ARRAY_LEN(temps); i-- > 0; ) {
        printf(" %.1f", temps[i]);
    }
    putchar('\n');
}

// -----------------------------------------------------------------------------
// STEP 3: Bounds - C Does NOT Check Them
// Accessing a[N] or a[-1] compiles fine and is UNDEFINED BEHAVIOUR (UB): the
// standard places no requirements on what happens. In practice the CPU just
// reads or writes whatever bytes sit next to the array: another variable,
// the saved return address, heap metadata.
//
// Buffer overflows have been the #1 class of security vulnerabilities for
// decades (the 1988 Morris worm, Heartbleed, countless CVEs). Writing past
// a stack array can overwrite the function's return address, letting an
// attacker redirect execution. Defences such as stack canaries
// (-fstack-protector), ASLR and non-executable stacks make exploitation
// harder but do not make the bug go away.
// -----------------------------------------------------------------------------
static void step3_bounds(void)
{
    printf("\n=== STEP 3: Bounds - C Does NOT Check Them ===\n");

    int box[4] = {1, 2, 3, 4};
    size_t requested = 6;                    // Imagine this index came from user input.

#if 0
    // NEVER DO THIS. Valid indices are 0..3. Index 4 and beyond is UB.
    box[4] = 123;          // Off-by-one: the most common overflow (`<=` instead of `<`).
    int x = box[requested]; // Reads 8 bytes past the end; with ASan you get
                            // "stack-buffer-overflow READ of size 4".
#endif

    // The professional pattern: validate EVERY index that did not come from
    // a loop bounded by the array length.
    if (requested < ARRAY_LEN(box)) {
        printf("box[%zu] = %d\n", requested, box[requested]);
    } else {
        printf("index %zu rejected: valid range is 0..%zu\n", requested, ARRAY_LEN(box) - 1);
    }

    // One-past-the-end is special: you may FORM the address &box[4] (useful
    // as an end marker for loops) but you may never dereference it.
    printf("one-past-the-end pointer is legal to compute; elements spanned = %td\n",
           (&box[4]) - (&box[0]));           // %td prints a ptrdiff_t.
}

// -----------------------------------------------------------------------------
// STEP 4: 2D Arrays and Row-Major Layout
// `int m[3][COLS]` is "an array of 3 rows, each row an array of COLS ints".
// C stores it row-major: all of row 0, then all of row 1, and so on, in one
// contiguous block. Element m[r][c] sits at flat index r * COLS + c.
// Industrial Note: Loop over rows on the outside and columns on the inside.
// That walks memory sequentially, which the CPU cache rewards; the opposite
// order jumps COLS*4 bytes each step and can be many times slower on large
// matrices.
// -----------------------------------------------------------------------------
static void step4_two_dimensional(void)
{
    printf("\n=== STEP 4: 2D Arrays and Row-Major Layout ===\n");

    int m[3][COLS] = {
        {0, 1, 2, 3},                        // Row 0
        {10, 11, 12, 13},                    // Row 1
        {20, 21, 22, 23},                    // Row 2
    };

    for (size_t r = 0; r < 3; r++) {        // Outer loop: rows (cache-friendly order).
        printf("row %zu:", r);
        for (size_t c = 0; c < COLS; c++) {  // Inner loop: columns, adjacent in memory.
            printf(" %3d", m[r][c]);
        }
        putchar('\n');
    }

    // Prove the layout using byte OFFSETS from the start (deterministic,
    // unlike raw addresses which change every run because of ASLR).
    const char *base = (const char *)&m[0][0];                   // View the block as bytes.
    ptrdiff_t off_end_row0 = (const char *)&m[0][COLS - 1] - base; // Last element of row 0.
    ptrdiff_t off_row1     = (const char *)&m[1][0] - base;        // First element of row 1.
    printf("offset of m[0][3] = %td bytes, offset of m[1][0] = %td bytes\n",
           off_end_row0, off_row1);
    printf("row 1 starts right after row 0 ends: %s\n",
           off_row1 == off_end_row0 + (ptrdiff_t)sizeof(int) ? "yes" : "no");
    printf("sizeof(m) = %zu, sizeof(m[0]) (one row) = %zu\n", sizeof(m), sizeof(m[0]));

    // Treat the whole block as a flat 1D array: same bytes, different view.
    const int *flat = &m[0][0];
    printf("flat[1 * COLS + 2] = %d (same as m[1][2] = %d)\n", flat[1 * COLS + 2], m[1][2]);
}

// -----------------------------------------------------------------------------
// FUNCTION: sum_matrix
// Purpose: Sum a matrix with any number of rows but exactly COLS columns.
// The parameter `const int m[][COLS]` is really `const int (*m)[COLS]`, a
// pointer to a row. The compiler must know COLS to compute m[r][c]'s offset
// (r * COLS + c); only the FIRST dimension may be left empty.
// Industrial Note: We would like to write `const int m[][COLS]`, but before
// C23 passing a plain `int[2][COLS]` to it is a constraint violation: C17
// will not implicitly add const to a pointer-to-ARRAY (only to a pointer to
// a plain element). gcc -Wpedantic reports "pointers to arrays with
// different qualifiers". C23 fixed this; in C17 we drop const or cast.
// -----------------------------------------------------------------------------
static long sum_matrix(int m[][COLS], size_t rows)
{
    long total = 0;                          // long: a wider accumulator reduces overflow risk.
    for (size_t r = 0; r < rows; r++) {
        for (size_t c = 0; c < COLS; c++) {
            total += m[r][c];
        }
    }
    return total;
}

// -----------------------------------------------------------------------------
// FUNCTION: report_param_size
// Purpose: Demonstrate decay. Although the parameter is WRITTEN as an array,
// C rewrites `int a[]` (and even `int a[100]`) into `int *a`. The function
// receives only the address of the first element; the length is lost.
// -----------------------------------------------------------------------------
static size_t report_param_size(const int *a)
{
    (void)a;                                 // Silence "unused parameter"; we only need the type.
    return sizeof(a);                        // Size of a POINTER, not of the caller's array.
}

// -----------------------------------------------------------------------------
// STEP 5: Array Decay and Passing Arrays to Functions
// In almost every expression an array name "decays" into a pointer to its
// first element: `arr` becomes `&arr[0]`. The exceptions are sizeof(arr),
// &arr and a string literal initializing a char array.
// Consequence: functions never receive arrays by value. They receive a
// pointer, so (a) changes inside the function affect the caller's array and
// (b) the function cannot know the length. Always pass it separately.
// -----------------------------------------------------------------------------
static void step5_decay_and_passing(void)
{
    printf("\n=== STEP 5: Array Decay and Passing Arrays to Functions ===\n");

    int data[10] = {5, 3, 8, 1, 9, 2, 7, 4, 6, 0};
    printf("in caller: sizeof(data) = %zu bytes (10 ints)\n", sizeof(data));
    printf("in callee: sizeof(param) = %zu bytes (just a pointer!)\n", report_param_size(data));

    // The classic bug: using ARRAY_LEN on a parameter. Written at file scope
    //     static size_t broken_len(int a[]) { return sizeof(a) / sizeof(a[0]); }
    // it returns 8 / 4 = 2, not 10. gcc catches this array-syntax form with
    // -Wsizeof-array-argument: "sizeof on array function parameter 'a' will
    // return size of 'int *'". Our report_param_size above uses pointer
    // syntax on purpose, which is honest about what it receives.

    print_int_array("data", data, ARRAY_LEN(data)); // Length computed HERE, where it is still known.

    int grid[2][COLS] = {{1, 2, 3, 4}, {5, 6, 7, 8}};
    printf("sum_matrix(grid) = %ld\n", sum_matrix(grid, 2));

    // Note on VLAs (variable-length arrays, `int buf[n]` with runtime n):
    // C99 made them mandatory, C11 made them OPTIONAL, and many style guides
    // (including the Linux kernel's) ban them. A large or attacker-controlled
    // n silently overflows the stack with no way to detect failure. Use
    // malloc (lesson 09) for runtime-sized buffers instead.
}

// -----------------------------------------------------------------------------
// STEP 6: Copying and Comparing - Arrays Are Not Assignable
// `b = a;` does not compile for arrays, and `a == b` compares ADDRESSES (the
// decayed pointers), not contents. Use memcpy to copy bytes and memcmp to
// compare them. Industrial Note: memcpy takes a BYTE count, so always write
// sizeof(dest) or n * sizeof(elem); passing the element count is a bug.
// -----------------------------------------------------------------------------
static void step6_copy_and_compare(void)
{
    printf("\n=== STEP 6: Copying and Comparing ===\n");

    int src[5] = {1, 1, 2, 3, 5};
    int dst[5];                              // Uninitialized is fine: memcpy overwrites all of it.

    // dst = src;                            // ERROR: array type 'int[5]' is not assignable.
    memcpy(dst, src, sizeof(dst));           // Copies 20 bytes. Sizes MUST match (or be smaller).
    print_int_array("copy", dst, ARRAY_LEN(dst));

    printf("memcmp(src, dst) == 0 ? %s (contents equal)\n",
           memcmp(src, dst, sizeof(src)) == 0 ? "yes" : "no");
    printf("src == dst ? %s (compares addresses of two different arrays)\n",
           (const void *)src == (const void *)dst ? "yes" : "no");

    dst[4] = 8;                              // Change one element.
    int cmp = memcmp(src, dst, sizeof(src)); // Sign tells which buffer is "less" byte-wise.
    // Careful: memcmp compares raw BYTES, so its ordering matches numeric
    // ordering of ints only by luck (here the first differing byte is 5 vs 8).
    // Use it for equality tests; write a real loop for numeric ordering.
    printf("after dst[4]=8, memcmp result sign = %d\n", (cmp > 0) - (cmp < 0));

    // Wrapping an array in a struct DOES make it assignable (lesson 10).
}

// -----------------------------------------------------------------------------
// FUNCTION: insertion_sort
// Purpose: Sort ascending in place. O(n^2) worst case but very fast for small
// or nearly-sorted arrays, which is why real qsort implementations switch to
// it for small partitions.
// -----------------------------------------------------------------------------
static void insertion_sort(int *a, size_t n)
{
    for (size_t i = 1; i < n; i++) {        // a[0..i-1] is already sorted.
        int key = a[i];                      // The element we are inserting.
        size_t j = i;
        while (j > 0 && a[j - 1] > key) {    // Test j > 0 FIRST: short-circuit prevents a[-1].
            a[j] = a[j - 1];                 // Shift the bigger element one slot right.
            j--;
        }
        a[j] = key;                          // Drop key into the gap.
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: binary_search
// Purpose: Find `target` in a SORTED array in O(log n). Returns its index, or
// -1 if absent (ptrdiff_t is signed, so -1 is a valid "not found" marker).
// Uses a half-open range [lo, hi). Industrial Note: `lo + (hi - lo) / 2`
// avoids the famous overflow of `(lo + hi) / 2`, a bug that sat in Java's
// standard library binary search for nine years.
// -----------------------------------------------------------------------------
static ptrdiff_t binary_search(const int *a, size_t n, int target)
{
    size_t lo = 0, hi = n;                   // Search window [lo, hi).
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;     // Overflow-safe midpoint.
        if (a[mid] < target)      lo = mid + 1; // Target is in the right half.
        else if (a[mid] > target) hi = mid;     // Target is in the left half.
        else                      return (ptrdiff_t)mid;
    }
    return -1;
}

// -----------------------------------------------------------------------------
// STEP 7: Classic Array Algorithms
// These patterns appear in every codebase and in nearly every interview.
// -----------------------------------------------------------------------------
static void step7_algorithms(void)
{
    printf("\n=== STEP 7: Classic Array Algorithms ===\n");

    int v[] = {42, 7, 19, 73, 7, 3, 58, 26};
    const size_t n = ARRAY_LEN(v);
    print_int_array("input", v, n);

    // Sum / min / max / average in ONE pass. Start min/max at the first
    // element rather than 0 or INT_MAX, so the code is correct for any data.
    long sum = 0;
    int min = v[0], max = v[0];
    for (size_t i = 0; i < n; i++) {
        sum += v[i];
        if (v[i] < min) min = v[i];
        if (v[i] > max) max = v[i];
    }
    printf("sum=%ld min=%d max=%d avg=%.3f\n", sum, min, max, (double)sum / (double)n);

    // Linear search: O(n), works on unsorted data. Stops at the first match.
    int wanted = 73;
    size_t found_at = n;                     // n means "not found" (an impossible index).
    for (size_t i = 0; i < n; i++) {
        if (v[i] == wanted) { found_at = i; break; }
    }
    printf("linear search for %d: index %zu\n", wanted, found_at);

    // Reverse in place with two indices walking towards each other.
    int r[] = {1, 2, 3, 4, 5};
    for (size_t i = 0, j = ARRAY_LEN(r) - 1; i < j; i++, j--) {
        int tmp = r[i];                      // Classic three-step swap via a temporary.
        r[i] = r[j];
        r[j] = tmp;
    }
    print_int_array("reversed", r, ARRAY_LEN(r));

    // Sort, then binary search (binary search REQUIRES sorted input).
    insertion_sort(v, n);
    print_int_array("sorted", v, n);
    printf("binary search 58 -> index %td\n", binary_search(v, n, 58));
    printf("binary search 50 -> index %td (not present)\n", binary_search(v, n, 50));

    // Histogram: use the VALUE as an INDEX into a counting array. This is
    // the core of counting sort and of letter-frequency analysis.
    int dice_rolls[] = {3, 6, 1, 3, 3, 5, 6, 2, 3, 1, 4, 6};
    int counts[7] = {0};                     // Index 1..6 used; index 0 wasted for clarity.
    for (size_t i = 0; i < ARRAY_LEN(dice_rolls); i++) {
        int face = dice_rolls[i];
        if (face >= 1 && face <= 6) {        // Validate before using data as an index!
            counts[face]++;
        }
    }
    for (int face = 1; face <= 6; face++) {
        printf("face %d: %-6.*s (%d)\n", face, counts[face], "######", counts[face]);
    }                                        // %.*s prints `counts[face]` chars of the bar.
}

// -----------------------------------------------------------------------------
// FUNCTION: main
// Purpose: Run every step in order.
// -----------------------------------------------------------------------------
int main(void)
{
    step1_declare_and_init();
    step2_sizeof_and_iteration();
    step3_bounds();
    step4_two_dimensional();
    step5_decay_and_passing();
    step6_copy_and_compare();
    step7_algorithms();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Enable the #if 0 block in step3 (change it to #if 1), build with
//    -fsanitize=address -g and read the "stack-buffer-overflow" report.
// 2. Swap the loop order in step4 for a 4000x4000 matrix and time both.
// 3. Make insertion_sort sort descending by changing ONE character.
// 4. Write `size_t count_if_greater(const int *a, size_t n, int limit)`.
// 5. Explain why ARRAY_LEN(data) inside report_param_size would be wrong.
// -----------------------------------------------------------------------------
