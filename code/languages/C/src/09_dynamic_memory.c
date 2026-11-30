/* -----------------------------------------------------------------------------
 * 09_dynamic_memory.c - The Heap: Memory You Ask For (and Must Give Back)
 *
 * Concept: Stack vs heap, malloc/calloc/realloc/free, NULL checks, the
 *          sizeof *ptr idiom, overflow-safe size arithmetic, a growable
 *          array with amortized O(1) append, dynamic 2D arrays, ownership
 *          rules, and the classic memory bugs (leak, double free,
 *          use-after-free, heap overflow) and how AddressSanitizer finds them.
 * Use Case: Any data whose size is only known at run time: file contents,
 *          network messages, user lists, images, game entities. Every
 *          dynamic container in every language runtime is built on this.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/09_dynamic_memory.c -o 09_memory
 *   ./09_memory
 * Build with sanitizers (strongly recommended while learning):
 *   gcc -std=c17 -Wall -Wextra -g -fsanitize=address,undefined src/09_dynamic_memory.c -o 09_memory
 *   ./09_memory        # any leak or bad access prints a detailed report
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>    // printf, puts, snprintf
#include <stdlib.h>   // malloc, calloc, realloc, free, EXIT_SUCCESS
#include <string.h>   // memcpy, strlen
#include <stdint.h>   // SIZE_MAX
#include <stdbool.h>  // bool

// -----------------------------------------------------------------------------
// STACK vs HEAP
// STACK: where local variables live. Allocation is just moving the stack
//   pointer (rsp in the Assembly lessons), so it is nearly free. But it is
//   small (8 MiB by default on Linux; see `ulimit -s`) and every local dies
//   automatically when its function returns. Too much = stack overflow crash.
// HEAP: a large pool managed by the C library's allocator. You request bytes
//   with malloc and they live until YOU call free, so they can outlive the
//   function that created them and be gigabytes in size. The cost: a function
//   call, some bookkeeping, and the responsibility to free exactly once.
//
// HOW malloc WORKS (glibc, simplified): small requests are carved from a
// region grown with the brk/sbrk system call; large ones (>= 128 KiB by
// default) get their own pages via mmap. Each block has a hidden header just
// before the pointer you receive, storing its size, and every pointer is
// aligned to 16 bytes. Freed blocks go onto "free lists" (bins) for reuse.
// Interleaved allocations and frees of different sizes leave unusable gaps:
// FRAGMENTATION. That hidden header is why writing even one byte past your
// block can corrupt the allocator and crash a much later, unrelated call.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 1: malloc and free
// void *malloc(size_t bytes) returns a pointer to at least `bytes` bytes of
// UNINITIALIZED memory, or NULL if it cannot. free(p) gives it back.
// -----------------------------------------------------------------------------
static void step1_malloc_free(void)
{
    printf("\n=== STEP 1: malloc and free ===\n");

    size_t n = 5;                            // Pretend this came from a file or the user.
    int *nums = malloc(n * sizeof *nums);    // `sizeof *nums` = size of what nums points to.
    // Industrial Note: Prefer `sizeof *ptr` over `sizeof(int)`. If the type of
    // nums later changes to long, this line stays correct automatically.
    // In C, do NOT cast malloc's result: void * converts implicitly, and the
    // cast can hide a missing #include <stdlib.h> on old compilers.
    if (nums == NULL) {                      // ALWAYS check. Out of memory is real on
        puts("allocation failed");           // embedded systems, in containers with
        return;                              // memory limits, and for huge requests.
    }

    for (size_t i = 0; i < n; i++) {
        nums[i] = (int)(i * i);              // Write before reading: malloc memory is garbage.
    }
    printf("heap array:");
    for (size_t i = 0; i < n; i++) printf(" %d", nums[i]);
    putchar('\n');

    free(nums);                              // Return the block to the allocator.
    nums = NULL;                             // Defensive: a stale pointer now reads as NULL
                                             // instead of silently pointing at freed memory.
    free(nums);                              // free(NULL) is defined to do nothing, so this
    puts("free(NULL) is a harmless no-op");  // (and cleanup code that frees maybe-NULL
                                             // pointers) is always safe.
    // malloc(0) may return NULL or a unique pointer (implementation-defined);
    // either way you must not dereference it. Avoid requesting 0 bytes.
}

// -----------------------------------------------------------------------------
// FUNCTION: checked_mul
// Purpose: Compute a * b for sizes, refusing on overflow. `malloc(count *
// size)` with an attacker-chosen count can wrap around to a tiny number;
// the allocation "succeeds" and the following writes overflow the heap.
// This exact bug has caused many real CVEs. (C23 adds ckd_mul for this.)
// -----------------------------------------------------------------------------
static bool checked_mul(size_t a, size_t b, size_t *out)
{
    if (b != 0 && a > SIZE_MAX / b) {        // a * b would exceed SIZE_MAX.
        return false;
    }
    *out = a * b;
    return true;
}

// -----------------------------------------------------------------------------
// STEP 2: calloc and Overflow-Safe Sizes
// calloc(count, size) allocates count * size bytes, ZEROES them, and checks
// the multiplication for overflow itself (returning NULL instead of wrapping).
// -----------------------------------------------------------------------------
static void step2_calloc_and_overflow(void)
{
    printf("\n=== STEP 2: calloc and Overflow-Safe Sizes ===\n");

    double *zeros = calloc(4, sizeof *zeros); // 4 doubles, all bits zero = 0.0.
    if (zeros == NULL) return;
    printf("calloc'd doubles: %.1f %.1f %.1f %.1f\n", zeros[0], zeros[1], zeros[2], zeros[3]);
    free(zeros);

    size_t bytes = 0;
    if (checked_mul(1000, sizeof(int), &bytes)) {
        printf("1000 ints need %zu bytes: OK\n", bytes);
    }
    size_t hostile_count = SIZE_MAX / 2;     // e.g. a corrupted length field in a file.
    if (!checked_mul(hostile_count, sizeof(int), &bytes)) {
        printf("count %zu * %zu would overflow: request refused before malloc\n",
               hostile_count, sizeof(int));
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: vec_push
// Purpose: Append `value` to a growable int array described by three
// variables the CALLER owns: *data (heap block), *len (used), *cap (capacity).
// We pass their addresses so the function can update them (pointer-to-
// pointer from lesson 07; lesson 10 bundles them into a struct).
// Returns false on allocation failure; the existing data is left intact.
//
// Growth policy: when full, DOUBLE the capacity. Copying happens rarely
// (after 1, 2, 4, 8, ... elements), so the total copy work for n pushes is
// < 2n: AMORTIZED O(1) per push. Growing by +1 each time would be O(n^2).
// -----------------------------------------------------------------------------
static bool vec_push(int **data, size_t *len, size_t *cap, int value, int *grow_events)
{
    if (*len == *cap) {                      // Full: need a bigger block.
        size_t new_cap = (*cap == 0) ? 4 : *cap * 2;
        size_t new_bytes = 0;
        if (!checked_mul(new_cap, sizeof **data, &new_bytes)) return false;

        // THE realloc PATTERN: assign to a TEMPORARY. If realloc fails it
        // returns NULL but the old block is still valid and still ours.
        // Writing `*data = realloc(*data, ...)` would overwrite our only
        // pointer to the old block with NULL: a leak plus lost data.
        int *grown = realloc(*data, new_bytes); // realloc(NULL, n) acts like malloc(n).
        if (grown == NULL) return false;
        *data = grown;                       // realloc may have MOVED the block: any other
        *cap = new_cap;                      // pointer into the old block is now dangling.
        (*grow_events)++;
    }
    (*data)[(*len)++] = value;               // Parentheses needed: [] binds tighter than *.
    return true;
}

// -----------------------------------------------------------------------------
// STEP 3: A Growable Array with realloc
// -----------------------------------------------------------------------------
static void step3_growable_array(void)
{
    printf("\n=== STEP 3: A Growable Array with realloc ===\n");

    int *data = NULL;                        // Empty vector: no block yet.
    size_t len = 0, cap = 0;
    int grow_events = 0;

    for (int i = 1; i <= 1000; i++) {
        if (!vec_push(&data, &len, &cap, i, &grow_events)) {
            puts("out of memory");
            break;                           // data is still valid; fall through to free.
        }
    }

    long sum = 0;
    for (size_t i = 0; i < len; i++) sum += data[i];
    printf("pushed %zu ints, capacity %zu, sum %ld\n", len, cap, sum);
    printf("only %d reallocations were needed (capacity doubled each time)\n", grow_events);

    // Shrink-to-fit: give back unused capacity once the size is final.
    // Guard len > 0: shrinking to zero bytes would hit the realloc(p, 0) trap below.
    int *trimmed = (len > 0) ? realloc(data, len * sizeof *data) : NULL;
    if (trimmed != NULL) {                   // If shrinking fails, the old block is fine.
        data = trimmed;
        cap = len;
    }
    printf("after shrink-to-fit: capacity %zu\n", cap);

    free(data);                              // One free for the one live block.
    // realloc(p, 0) is a trap: in C17 it is implementation-defined whether
    // it frees p and returns NULL or returns a new tiny block, and C23 made
    // it undefined behaviour. Call free() explicitly instead.
}

// -----------------------------------------------------------------------------
// FUNCTION: str_dup
// Purpose: Return a heap copy of `s`.
// OWNERSHIP: the CALLER owns the result and must free() it. Returns NULL on
// allocation failure. (strdup is POSIX and only standard from C23, so in
// portable C17 we write our own.)
// -----------------------------------------------------------------------------
static char *str_dup(const char *s)
{
    size_t len = strlen(s) + 1;              // +1 for the terminator: the classic off-by-one.
    char *copy = malloc(len);
    if (copy != NULL) {
        memcpy(copy, s, len);                // Copies the '\0' too.
    }
    return copy;
}

// -----------------------------------------------------------------------------
// FUNCTION: make_greeting
// Purpose: Build "Hello, <name>! You are visitor #<n>." in an exactly-sized
// heap buffer. OWNERSHIP: caller frees the result.
// snprintf(NULL, 0, ...) measures; the second call writes.
// -----------------------------------------------------------------------------
static char *make_greeting(const char *name, int visitor)
{
    int needed = snprintf(NULL, 0, "Hello, %s! You are visitor #%d.", name, visitor);
    if (needed < 0) return NULL;             // Encoding error.
    char *buf = malloc((size_t)needed + 1);
    if (buf == NULL) return NULL;
    snprintf(buf, (size_t)needed + 1, "Hello, %s! You are visitor #%d.", name, visitor);
    return buf;
}

// -----------------------------------------------------------------------------
// STEP 4: Ownership - Who Frees What?
// C has no garbage collector, so every heap pointer needs exactly one OWNER
// responsible for freeing it. Document ownership in every function comment:
// "caller frees", "takes ownership", "borrows (do not free)". Returning heap
// memory is how a function hands back data that outlives it, something a
// local array (lesson 07, dangling pointers) can never do.
// -----------------------------------------------------------------------------
static void step4_ownership(void)
{
    printf("\n=== STEP 4: Ownership - Who Frees What? ===\n");

    char *copy = str_dup("heap-allocated copy");
    char *greet = make_greeting("Ada", 42);
    if (copy != NULL && greet != NULL) {
        printf("%s\n%s (%zu chars, buffer sized exactly)\n", copy, greet, strlen(greet));
    }
    free(copy);                              // We own both, so we free both.
    free(greet);                             // free(NULL) is fine if either failed.
}

// -----------------------------------------------------------------------------
// STEP 5: Dynamic 2D Arrays - Two Layouts
// Layout A, "array of row pointers": one malloc for the pointer table plus
//   one per row. Rows may differ in length (jagged), but memory is scattered
//   and there are rows+1 frees, so partial-failure cleanup is tricky.
// Layout B, "one contiguous block": a single malloc of rows*cols elements,
//   indexed as m[r * cols + c]. Cache-friendly, one free, no cleanup puzzle.
//   This is what image libraries and numerical code use.
// -----------------------------------------------------------------------------
static void step5_dynamic_2d(void)
{
    printf("\n=== STEP 5: Dynamic 2D Arrays - Two Layouts ===\n");
    const size_t rows = 3, cols = 4;

    // Layout A: jagged. Row r gets r+1 elements (a triangle).
    int **tri = malloc(rows * sizeof *tri);  // A table of row pointers.
    if (tri == NULL) return;
    size_t made = 0;
    for (; made < rows; made++) {
        tri[made] = malloc((made + 1) * sizeof **tri);
        if (tri[made] == NULL) break;        // Partial failure: stop, then clean up below.
        for (size_t c = 0; c <= made; c++) tri[made][c] = (int)(made * 10 + c);
    }
    if (made == rows) {
        for (size_t r = 0; r < rows; r++) {
            printf("jagged row %zu:", r);
            for (size_t c = 0; c <= r; c++) printf(" %2d", tri[r][c]);
            putchar('\n');
        }
    }
    for (size_t r = 0; r < made; r++) free(tri[r]); // Free each row that was allocated...
    free(tri);                                       // ...then the table itself, LAST.

    // Layout B: contiguous.
    size_t cells = 0;
    if (!checked_mul(rows, cols, &cells)) return;
    int *grid = malloc(cells * sizeof *grid);
    if (grid == NULL) return;
    for (size_t r = 0; r < rows; r++)
        for (size_t c = 0; c < cols; c++)
            grid[r * cols + c] = (int)(r * cols + c); // Manual row-major indexing.
    printf("contiguous grid[2][3] = %d (one malloc, one free)\n", grid[2 * cols + 3]);
    free(grid);
}

// -----------------------------------------------------------------------------
// STEP 6: The Memory Bug Hall of Fame (NOT executed)
// Each of these is undefined behaviour. They often "work" in testing and
// fail in production. Build with -fsanitize=address and flip `#if 0` to
// `#if 1` one bug at a time to see AddressSanitizer catch it.
// -----------------------------------------------------------------------------
#if 0
static void memory_bug_hall_of_fame(void)
{
    // 1. LEAK: the only pointer to a block is lost, so it can never be freed.
    //    Long-running servers slowly eat all RAM.
    //    ASan/LSan: "ERROR: LeakSanitizer: detected memory leaks
    //               Direct leak of 64 byte(s) in 1 object(s) allocated from: ..."
    char *leak = malloc(64);
    leak = NULL;

    // 2. DOUBLE FREE: corrupts the allocator's free lists; exploitable.
    //    ASan: "ERROR: AddressSanitizer: attempting double-free on 0x..."
    int *twice = malloc(sizeof *twice);
    free(twice);
    free(twice);                    // Fix: set twice = NULL after the first free.

    // 3. USE-AFTER-FREE: the block may already belong to someone else.
    //    ASan: "ERROR: AddressSanitizer: heap-use-after-free READ of size 4"
    int *gone = malloc(sizeof *gone);
    *gone = 1;
    free(gone);
    printf("%d\n", *gone);

    // 4. HEAP BUFFER OVERFLOW: writes over the next block's header.
    //    ASan: "ERROR: AddressSanitizer: heap-buffer-overflow WRITE of size 1"
    char *name = malloc(5);
    strcpy(name, "Hello");          // Needs 6 bytes ('\0'), only 5 allocated.

    // 5. FREEING WHAT malloc DID NOT RETURN: stack memory or a middle pointer.
    //    ASan: "attempting free on address which was not malloc()-ed"
    int local = 0;
    free(&local);

    // 6. THE realloc LEAK: if realloc fails, p becomes NULL and the old block leaks.
    int *p = malloc(16);
    size_t bigger = 1u << 20;
    p = realloc(p, bigger);         // Fix: the temporary-pointer pattern in vec_push.
}
#endif
// Without sanitizers, valgrind (`valgrind --leak-check=full ./09_memory`)
// finds the same bugs on an unmodified binary, about 20-50x slower.
// -----------------------------------------------------------------------------

int main(void)
{
    step1_malloc_free();
    step2_calloc_and_overflow();
    step3_growable_array();
    step4_ownership();
    step5_dynamic_2d();
    puts("\nAll heap blocks were freed; LeakSanitizer reports nothing.");
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Change the growth policy in vec_push to `*cap + 1` and count the
//    reallocations for 1000 pushes. Explain the difference.
// 2. Remove one free() call and rebuild with -fsanitize=address. Read the
//    leak report and find the allocation site it points to.
// 3. Write `int *vec_pop(...)` and a `str_concat(a, b)` that returns a new
//    heap string (document who frees it).
// 4. Run `ltrace -e malloc+free ./09_memory` (if installed) to watch every call.
// -----------------------------------------------------------------------------
