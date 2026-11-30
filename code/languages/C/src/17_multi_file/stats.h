/* -----------------------------------------------------------------------------
 * stats.h - Public Interface of a Statistics Module Built on Vector
 *
 * Concept: Modules depend on other modules through their headers only.
 *          stats knows Vector's functions, never Vector's fields.
 * Use Case: Layered design: low-level containers at the bottom, algorithms
 *          above them, application logic (main.c) on top.
 * -----------------------------------------------------------------------------
 */
#ifndef STATS_H
#define STATS_H

#include <stdbool.h>  // bool in the prototypes
#include "vector.h"   // the prototypes mention Vector, so we include its header.
                      // Thanks to vector.h's include guard, a file that includes
                      // both stats.h and vector.h still sees Vector only once.

// Object-like macros (constants) are a classic header ingredient: every file
// that includes stats.h sees the same value.
#define STATS_VERSION "1.0"

// Every function reports success with its bool return value and writes the
// actual answer through an out-parameter. That way "the vector was empty"
// can never be confused with a legitimate result such as 0.
bool stats_sum(const Vector *v, long long *out_sum);
bool stats_mean(const Vector *v, double *out_mean);
bool stats_min_max(const Vector *v, int *out_min, int *out_max);

#endif // STATS_H
