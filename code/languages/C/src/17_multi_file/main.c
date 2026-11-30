/* -----------------------------------------------------------------------------
 * 17_multi_file/main.c - Programs Made of Many Files
 *
 * Concept: Translation units, headers vs sources, separate compilation,
 *          linkage (external / internal), `extern`, `static`, the opaque
 *          pointer pattern, and how the linker stitches .o files together.
 * Use Case: Every real C project. The Linux kernel has ~60,000 .c/.h files;
 *          nobody could rebuild or understand it as one giant file.
 *
 * Files in this lesson:
 *   vector.h / vector.c  - a growable int array with a hidden struct layout
 *   stats.h  / stats.c   - statistics built only on vector's public API
 *   main.c               - the application (this file)
 *   Makefile             - automates the build, rebuilding only what changed
 *
 * Build & run (with make, from this directory):
 *   make                 # compiles each .c into an object file in build/, then links
 *   make run             # builds if needed, then runs the program
 *   make clean           # deletes everything make created
 *
 * Build & run (by hand, to see what make does for you):
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g -c vector.c -o vector.o
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g -c stats.c  -o stats.o
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g -c main.c   -o main.o
 *   gcc vector.o stats.o main.o -o 17_multi       # the link step
 *   ./17_multi
 * -----------------------------------------------------------------------------
 */

// -----------------------------------------------------------------------------
// WHY SPLIT A PROGRAM INTO FILES?
// 1. Speed: each .c file is a separate *translation unit* (the .c plus all
//    the headers it includes). The compiler sees ONE unit at a time. Change
//    stats.c and only stats.o is rebuilt; the linker then reuses the
//    untouched vector.o and main.o. On big projects that turns a 30-minute
//    rebuild into 3 seconds.
// 2. Encapsulation: a module exposes a small header and hides everything
//    else. Fewer things visible = fewer things other code can break.
// 3. Teamwork & reuse: people work on different files; a module such as
//    vector can be dropped into another project unchanged.
//
// WHAT GOES WHERE?
//   Header (.h): type declarations, function prototypes, `extern` variable
//                declarations, macros, `static inline` one-liners. Nothing
//                that allocates storage or emits code on its own.
//   Source (.c): function bodies, variable definitions, private helpers.
//
// WHAT THE LINKER SEES (run `nm build/*.o` after `make`):
//   nm vector.o:  T vector_create      T = global Text (code) defined here
//                 t grow               t = local (static) text, private
//                 B vector_grow_count  B = global in .bss (zero-initialised)
//                 b live_vectors       b = local (static) .bss variable
//                 U realloc            U = Undefined: used here, defined elsewhere
//   nm main.o:    T main
//                 U vector_create      main.o calls it but cannot provide it
//                 U vector_grow_count  main.o reads it via the extern declaration
//   (A global with a non-zero initial value shows as D = .data.)
// The linker's job: match every U in one object file with exactly one T/D/B
// in another (or in libc). Zero matches -> "undefined reference to `x`".
// Two matches -> "multiple definition of `x`".
// -----------------------------------------------------------------------------

// Our own project headers use quotes: the compiler searches the current
// directory first. System headers use <>, which searches only system paths.
#include "stats.h"
#include "vector.h"   // already included by stats.h; the guard makes this free,
                      // and including what you use directly is good hygiene

#include <stdio.h>
#include <stdlib.h>

// -----------------------------------------------------------------------------
// FUNCTION: print_vector  (static: private to main.c)
// Purpose: Print every element using only the public API.
// -----------------------------------------------------------------------------
static void print_vector(const char *label, const Vector *v)
{
    printf("%s [", label);
    for (size_t i = 0; i < vector_size(v); i++) {
        int value = 0;
        if (vector_get(v, i, &value)) {          // bounds-checked access
            printf("%s%d", (i == 0) ? "" : ", ", value);
        }
    }
    printf("] (size %zu)\n", vector_size(v));
}

static void step1_create(Vector **out)
{
    // -------------------------------------------------------------------------
    // STEP 1: Creating an Object Through an Opaque Pointer
    // main.c only ever holds a `Vector *`. It never learns the struct's size
    // or fields; vector_create() allocates and initialises it.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 1: Creating an Object Through an Opaque Pointer ===\n");
    Vector *v = vector_create(4);                // room for 4 ints to begin with
    if (v == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(EXIT_FAILURE);
    }
    printf("vector_is_empty (static inline from vector.h): %s\n",
           vector_is_empty(v) ? "true" : "false");
    printf("live vectors (private counter in vector.c):   %zu\n", vector_live_count());
    printf("grow count so far (extern global):            %lu\n", vector_grow_count);

#if 0
    // These lines do NOT compile, and that is the whole point:
    printf("%zu\n", v->size);     // error: invalid use of incomplete typedef 'Vector'
    Vector copy = *v;             // error: storage size of 'copy' isn't known
    live_vectors = 0;             // error: 'live_vectors' undeclared (it is static in vector.c)
#endif
    *out = v;
}

static void step2_push(Vector *v)
{
    // -------------------------------------------------------------------------
    // STEP 2: Using the Module and Reading an extern Global
    // Pushing 10 values into a capacity-4 vector triggers growth 4->8->16,
    // i.e. 2 more reallocations (the first one happened inside create).
    // vector_grow_count is DEFINED in vector.c and DECLARED extern in
    // vector.h, so this file reads the very same memory location.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 2: Using the Module and Reading an extern Global ===\n");
    unsigned long before = vector_grow_count;
    for (int i = 1; i <= 10; i++) {
        if (!vector_push(v, i * i)) {            // push the squares 1, 4, 9, ..., 100
            fprintf(stderr, "push failed\n");
            exit(EXIT_FAILURE);
        }
    }
    print_vector("squares:", v);
    printf("reallocations caused by the pushes: %lu (4 -> 8 -> 16)\n",
           vector_grow_count - before);
    int out_of_range = 0;
    printf("vector_get(v, 99, ...) succeeded? %s (bounds-checked by the module)\n",
           vector_get(v, 99, &out_of_range) ? "yes" : "no");
}

static void step3_stats(const Vector *v)
{
    // -------------------------------------------------------------------------
    // STEP 3: A Second Module Layered on the First
    // stats.c computes these values without ever seeing struct Vector.
    // STATS_VERSION is a macro that came in through stats.h.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 3: A Second Module Layered on the First ===\n");
    long long sum = 0;
    double mean = 0.0;
    int lo = 0, hi = 0;
    printf("stats module version %s\n", STATS_VERSION);
    if (stats_sum(v, &sum) && stats_mean(v, &mean) && stats_min_max(v, &lo, &hi)) {
        printf("sum = %lld, mean = %.1f, min = %d, max = %d\n", sum, mean, lo, hi);
    }

    // Error reporting across module boundaries: an empty vector has no mean.
    Vector *empty = vector_create(0);
    double ignored = 0.0;
    printf("stats_mean(empty vector) succeeded? %s\n",
           stats_mean(empty, &ignored) ? "yes" : "no (returns false instead of dividing by zero)");
    vector_destroy(empty);
}

static void step4_destroy(Vector *v)
{
    // -------------------------------------------------------------------------
    // STEP 4: Ownership and Cleanup
    // The module that allocates is the module that frees: callers must use
    // vector_destroy(), because only vector.c knows that there is an inner
    // data block to release before the struct itself.
    // Industrial Note: Pair every *_create with a *_destroy, document who
    // owns each pointer, and let -fsanitize=address prove there are no leaks.
    // -------------------------------------------------------------------------
    printf("\n=== STEP 4: Ownership and Cleanup ===\n");
    printf("live vectors before destroy: %zu\n", vector_live_count());
    vector_destroy(v);
    printf("live vectors after destroy:  %zu\n", vector_live_count());
}

int main(void)
{
    Vector *v = NULL;
    step1_create(&v);
    step2_push(v);
    step3_stats(v);
    step4_destroy(v);
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Run `make`, then `touch stats.c` and `make` again: only stats.o is
//    rebuilt. Then `touch stats.h`: stats.o AND main.o rebuild (both include
//    it), thanks to the automatic dependency files (*.d) in build/.
// 2. Run `nm build/vector.o` and match each symbol to the table above.
// 3. Remove `static` from is_valid in BOTH vector.c and stats.c and read the
//    linker's "multiple definition" error.
// 4. Change `extern unsigned long vector_grow_count;` in vector.h into a
//    definition (`= 0`) and rebuild: another multiple-definition error.
// 5. Delete vector.o from the manual link command: "undefined reference".
// -----------------------------------------------------------------------------
