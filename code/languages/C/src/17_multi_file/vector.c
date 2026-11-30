/* -----------------------------------------------------------------------------
 * vector.c - The Private Implementation of the Vector Module
 *
 * Concept: A .c file holds DEFINITIONS: function bodies, the full struct
 *          layout, and the single storage location of shared globals.
 *          `static` marks helpers and state as private to this file.
 * Use Case: Separate compilation. This file becomes vector.o on its own;
 *          editing it recompiles only vector.o, then the linker reruns.
 * -----------------------------------------------------------------------------
 */

// Include order convention: our OWN header comes first. If vector.h forgot
// to include something it needs (say <stddef.h>), this line fails to compile
// right here, so the bug is caught by the module's author, not by a user.
#include "vector.h"

#include <stdint.h>   // SIZE_MAX, for the overflow check in grow()
#include <stdlib.h>   // malloc, realloc, free

// -----------------------------------------------------------------------------
// STEP 1: The Full Struct Definition (visible ONLY inside this file)
// Because this definition is not in vector.h, no other file can access the
// fields. They must go through the functions below, which keep the
// invariant size <= capacity true at all times.
// -----------------------------------------------------------------------------
struct Vector {
    int    *data;      // heap block holding `capacity` ints
    size_t  size;      // how many slots are in use
    size_t  capacity;  // how many slots are allocated
};

// -----------------------------------------------------------------------------
// STEP 2: The One Definition of the Shared Global
// No `extern` and no `static`: this line allocates storage and gives the
// symbol external linkage, so main.o and stats.o can see it through the
// `extern` declaration in vector.h. In `nm vector.o` it appears as
//   B vector_grow_count   (B = .bss, because it is zero-initialised)
// A global with a non-zero initial value would show as D (.data).
// -----------------------------------------------------------------------------
unsigned long vector_grow_count = 0;

// -----------------------------------------------------------------------------
// STEP 3: Private State with Internal Linkage
// `static` at file scope means "visible only in this translation unit".
// Nobody outside can read or corrupt it; they must call vector_live_count().
// In `nm vector.o` it shows as lowercase `b live_vectors` (lowercase = local).
// -----------------------------------------------------------------------------
static size_t live_vectors = 0;   // incremented on create, decremented on destroy

// -----------------------------------------------------------------------------
// FUNCTION: is_valid  (private)
// Purpose: Sanity-check a vector before using it.
// stats.c ALSO has a private function called is_valid. Both compile and link
// happily because each is `static`: the names never leave their own .o file.
// Industrial Note: Delete `static` from both and the link step fails with
//   multiple definition of `is_valid'; vector.o: first defined here
// Forgetting `static` on helpers is the most common cause of that error.
// -----------------------------------------------------------------------------
static bool is_valid(const Vector *v)
{
    return v != NULL && v->size <= v->capacity;   // the invariant we promise
}

// -----------------------------------------------------------------------------
// FUNCTION: grow  (private)
// Purpose: Double the capacity (or start at 4) using realloc.
// Shows as lowercase `t grow` in nm: a local text (code) symbol.
// -----------------------------------------------------------------------------
static bool grow(Vector *v)
{
    size_t new_capacity = (v->capacity == 0) ? 4 : v->capacity * 2;   // geometric growth = amortised O(1) push
    if (new_capacity > SIZE_MAX / sizeof *v->data) {                    // would the byte count overflow size_t?
        return false;                                                    // refuse instead of allocating too little
    }
    int *bigger = realloc(v->data, new_capacity * sizeof *v->data);     // may move the block
    if (bigger == NULL) {                                                // on failure the OLD block is still valid,
        return false;                                                    // so we keep it and report the error
    }
    v->data = bigger;                       // only overwrite after success (never `v->data = realloc(v->data, ...)`)
    v->capacity = new_capacity;
    vector_grow_count++;                    // update the shared, extern-declared counter
    return true;
}

// -----------------------------------------------------------------------------
// PUBLIC FUNCTIONS (external linkage: capital `T` symbols in nm)
// -----------------------------------------------------------------------------
Vector *vector_create(size_t initial_capacity)
{
    Vector *v = malloc(sizeof *v);          // sizeof works here because the type is complete in this file
    if (v == NULL) {
        return NULL;
    }
    v->data = NULL;                         // realloc(NULL, n) behaves like malloc(n)
    v->size = 0;
    v->capacity = 0;
    while (v->capacity < initial_capacity) {   // reuse grow() so there is one allocation path
        if (!grow(v)) {
            free(v->data);                  // undo the half-built object by hand: vector_destroy()
            free(v);                        // would wrongly decrement live_vectors, which we
            return NULL;                    // have not incremented yet
        }
    }
    live_vectors++;                         // private bookkeeping
    return v;
}

void vector_destroy(Vector *v)
{
    if (v == NULL) {                        // like free(NULL), destroying NULL is a harmless no-op
        return;
    }
    free(v->data);                          // free the inner block first (free(NULL) is a no-op)...
    free(v);                                // ...then the struct that pointed to it; reversed order
                                            // would read v->data from already-freed memory
    live_vectors--;                         // every successful create is matched by one destroy
}

bool vector_push(Vector *v, int value)
{
    if (!is_valid(v)) {
        return false;
    }
    if (v->size == v->capacity && !grow(v)) {   // full? grow first; give up if that fails
        return false;
    }
    v->data[v->size++] = value;             // store, then advance size
    return true;
}

bool vector_get(const Vector *v, size_t index, int *out)
{
    if (!is_valid(v) || out == NULL || index >= v->size) {   // bounds check: C arrays never do this for you
        return false;
    }
    *out = v->data[index];                  // result goes through an out-parameter
    return true;
}

size_t vector_size(const Vector *v)
{
    return is_valid(v) ? v->size : 0;       // treat NULL as an empty vector
}

size_t vector_live_count(void)
{
    return live_vectors;                    // read-only window into private state
}
