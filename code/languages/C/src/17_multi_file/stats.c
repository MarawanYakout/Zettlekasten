/* -----------------------------------------------------------------------------
 * stats.c - Statistics Implemented Purely Through Vector's Public API
 *
 * Concept: Encapsulation in practice. This file cannot write v->data[i]
 *          (the struct is incomplete here), so it must call vector_get().
 * Use Case: If vector.c later switches to a different storage scheme, this
 *          file keeps working without a single change.
 * -----------------------------------------------------------------------------
 */
#include "stats.h"   // own header first: proves stats.h is self-contained

#include <limits.h>  // INT_MAX, INT_MIN as starting points for min/max

// -----------------------------------------------------------------------------
// FUNCTION: is_valid  (private, internal linkage)
// Purpose: Same NAME as the helper in vector.c, different meaning. Legal only
// because both are `static`; see the Industrial Note in vector.c.
// -----------------------------------------------------------------------------
static bool is_valid(const Vector *v)
{
    return v != NULL && !vector_is_empty(v);   // statistics of nothing are undefined
}

bool stats_sum(const Vector *v, long long *out_sum)
{
    if (!is_valid(v) || out_sum == NULL) {
        return false;
    }
    long long total = 0;                       // wider than int: 1e6 ints can exceed INT_MAX
    for (size_t i = 0; i < vector_size(v); i++) {
        int value = 0;
        if (!vector_get(v, i, &value)) {       // cannot fail for i < size, but checking is free insurance
            return false;
        }
        total += value;
    }
    *out_sum = total;
    return true;
}

bool stats_mean(const Vector *v, double *out_mean)
{
    long long total = 0;
    if (out_mean == NULL || !stats_sum(v, &total)) {   // reuse instead of duplicating the loop
        return false;
    }
    *out_mean = (double)total / (double)vector_size(v);   // convert BEFORE dividing to keep the fraction
    return true;
}

bool stats_min_max(const Vector *v, int *out_min, int *out_max)
{
    if (!is_valid(v) || out_min == NULL || out_max == NULL) {
        return false;
    }
    int lo = INT_MAX;                          // anything real is <= INT_MAX
    int hi = INT_MIN;                          // anything real is >= INT_MIN
    for (size_t i = 0; i < vector_size(v); i++) {
        int value = 0;
        if (!vector_get(v, i, &value)) {
            return false;
        }
        if (value < lo) lo = value;
        if (value > hi) hi = value;
    }
    *out_min = lo;
    *out_max = hi;
    return true;
}
