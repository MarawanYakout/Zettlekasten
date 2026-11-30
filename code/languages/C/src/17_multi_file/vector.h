/* -----------------------------------------------------------------------------
 * vector.h - The Public Contract of a Growable Integer Array
 *
 * Concept: A header file declares WHAT a module offers (types, prototypes,
 *          constants, tiny inline helpers) without revealing HOW it works.
 *          The opaque-pointer pattern hides the struct layout completely.
 * Use Case: Every library you link against (stdio.h, pthread.h, sqlite3.h,
 *          openssl/ssl.h) is published exactly like this: a header for the
 *          compiler, compiled machine code for the linker.
 * -----------------------------------------------------------------------------
 */

// -----------------------------------------------------------------------------
// INCLUDE GUARD
// #include is plain copy-paste (lesson 12). If main.c includes vector.h AND
// stats.h (which itself includes vector.h), this text would be pasted twice
// and the compiler would see every typedef twice. The guard makes the second
// paste empty: the first time, VECTOR_H is undefined, so we define it and
// keep the body; every later time, #ifndef is false and everything up to
// #endif is skipped.
// Industrial Note: `#pragma once` does the same job in one line and every
// major compiler supports it, but it is not part of ISO C. Guards are 100%
// portable. Never start a guard name with an underscore + capital letter
// (e.g. _VECTOR_H): those names are reserved for the compiler and libc.
// -----------------------------------------------------------------------------
#ifndef VECTOR_H
#define VECTOR_H

// A header must include everything ITS OWN declarations need, so that any
// .c file can include it first, alone, and still compile ("self-contained").
#include <stdbool.h>  // bool appears in the prototypes below
#include <stddef.h>   // size_t appears in the prototypes below

// -----------------------------------------------------------------------------
// THE OPAQUE TYPE
// This line says "a struct called Vector exists" but NOT what is inside it.
// That is an *incomplete type*: callers may hold a `Vector *` and pass it
// around, but they cannot dereference it, read v->size, or call sizeof on it.
// Only vector.c, which contains the full definition, can see the fields.
// Industrial Note: This is C's version of `private`. You can change the
// struct's fields later (add a field, rename one) and callers never need to
// change a line of code; they only relink. stdio's FILE works the same way.
// -----------------------------------------------------------------------------
typedef struct Vector Vector;

// -----------------------------------------------------------------------------
// FUNCTION PROTOTYPES (declarations, not definitions)
// A prototype tells the compiler a function's name, parameter types and
// return type so it can type-check calls in OTHER files. The body lives in
// vector.c. Functions have external linkage by default, so the linker can
// connect a call in main.o to the code in vector.o.
// Naming convention: every public symbol starts with the module name
// (vector_...). C has one global namespace, so prefixes prevent clashes.
// -----------------------------------------------------------------------------
Vector *vector_create(size_t initial_capacity);                // NULL on failure
void    vector_destroy(Vector *v);                             // NULL is allowed
bool    vector_push(Vector *v, int value);                     // false on failure
bool    vector_get(const Vector *v, size_t index, int *out);   // false if out of range
size_t  vector_size(const Vector *v);                          // number of elements
size_t  vector_live_count(void);                               // created minus destroyed

// -----------------------------------------------------------------------------
// A SHARED GLOBAL VARIABLE: declaration with `extern`
// `extern` means "this variable exists, but its storage is defined somewhere
// else". It reserves no memory. The ONE definition (with storage) is in
// vector.c. This is the One Definition Rule: declare as often as you like,
// define exactly once in the whole program.
// Industrial Note: Writing `unsigned long vector_grow_count = 0;` here (a
// definition) would put one copy into EVERY .o that includes this header,
// and the linker would fail with "multiple definition of `vector_grow_count`"
// (GCC 10+ defaults to -fno-common, which turns this into a hard error).
// -----------------------------------------------------------------------------
extern unsigned long vector_grow_count;   // incremented each time storage is reallocated

// -----------------------------------------------------------------------------
// FUNCTION: vector_is_empty
// Purpose: A tiny helper defined right in the header.
// `static inline` gives every including file its own private copy (static =
// internal linkage, so no multiple-definition clash) and invites the
// compiler to paste the body at the call site (inline = no call overhead).
// Industrial Note: Only put one-liners here. Large bodies in headers bloat
// every object file and force a recompile of every user when they change.
// -----------------------------------------------------------------------------
static inline bool vector_is_empty(const Vector *v)
{
    return vector_size(v) == 0;   // built from the public API only
}

#endif // VECTOR_H
