/* -----------------------------------------------------------------------------
 * 20_capstone_calculator.c - Capstone: A Tiny Expression Interpreter
 *
 * Concept: Everything from lessons 01-19 working together in one program:
 *          a lexer (strings, ctype, enums, X-macros), a recursive-descent
 *          parser (recursion, structs, tagged unions, error reporting), an
 *          arena allocator (dynamic memory, alignment, flexible array members),
 *          an evaluator with checked 64-bit arithmetic (no undefined
 *          behaviour on overflow), a hash table for variables (open
 *          addressing, FNV-1a, resizing), a dispatch table of builtin
 *          functions (function pointers) and qsort for the final report.
 * Use Case: This is the same pipeline used by real interpreters and compilers
 *          (Lua, CPython, SQLite's SQL engine, gcc itself):
 *              source text -> tokens -> syntax tree -> result.
 *          Config-file readers, query languages, spreadsheet formulas and
 *          command shells are all built on the ideas below.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/20_capstone_calculator.c -o 20_calc
 *   ./20_calc
 *
 * The language it understands (one statement per line):
 *   statement := NAME '=' expr | expr
 *   expr      := term   { ('+' | '-') term }             left-associative
 *   term      := unary  { ('*' | '/' | '%') unary }      left-associative
 *   unary     := ('-' | '+') unary | power
 *   power     := primary [ '^' unary ]                    right-associative
 *   primary   := NUMBER | NAME | NAME '(' args ')' | '(' expr ')'
 *   args      := expr { ',' expr }
 * Each grammar rule becomes exactly one C function below. The nesting of the
 * rules IS the operator precedence: rules lower in the list bind tighter.
 * -----------------------------------------------------------------------------
 */

#include <assert.h>    // assert: documents invariants that must never fail (lesson 16)
#include <ctype.h>     // isdigit, isalpha, isalnum, isspace (lesson 08)
#include <inttypes.h>  // PRId64: the portable printf specifier for int64_t (lesson 02)
#include <stdarg.h>    // va_list for our printf-style error reporter (lesson 16)
#include <stdbool.h>   // bool, true, false (lesson 02)
#include <stddef.h>    // size_t, max_align_t (lesson 18)
#include <stdint.h>    // int64_t, INT64_MAX, INT64_MIN, uint64_t (lesson 02)
#include <stdio.h>     // printf, putchar, vsnprintf
#include <stdlib.h>    // malloc, calloc, free, qsort, EXIT_SUCCESS
#include <string.h>    // strcmp, strlen, memcpy

// -----------------------------------------------------------------------------
// CONFIGURATION
// An anonymous enum is the idiomatic way to declare integer constants that
// the compiler can use as array sizes (a `const int` cannot size a
// non-VLA array in C, unlike in C++). See lesson 12 for macros vs enums.
// -----------------------------------------------------------------------------
enum {
    MAX_NAME_LEN      = 31,    // Longest identifier we accept (+1 for '\0' in storage).
    MAX_ARGS          = 4,     // Most arguments any builtin function takes.
    MAX_DEPTH         = 64,    // Deepest nesting the parser allows (stack protection).
    ARENA_CHUNK_BYTES = 4096,  // Default arena chunk size: one memory page.
    SYMTAB_START_CAP  = 4,     // Initial hash-table slots (must be a power of two).
};

// =============================================================================
// STEP 1: The Arena Allocator  (lessons 09, 10, 18)
// An arena (also "region" or "bump" allocator) hands out memory by simply
// advancing a pointer inside a big block. Individual objects are never freed;
// instead the WHOLE arena is released at once when the work is done.
//
// Why use one here? A syntax tree contains many small nodes that all die at
// the same moment (when the line has been evaluated). With malloc we would
// need a recursive free_tree() and would risk leaks on every error path.
// With an arena, cleanup is one call, and allocation is a few instructions.
//
// Industrial Note: Compilers (gcc's obstacks, LLVM's BumpPtrAllocator), game
// engines (per-frame arenas) and web servers (per-request pools in nginx and
// Apache) all use this pattern for speed and leak-proof cleanup.
// =============================================================================
typedef struct ArenaChunk {
    struct ArenaChunk *next;   // Chunks form a singly linked list (lesson 15).
    size_t used;               // Bytes already handed out from data[].
    size_t capacity;           // Total bytes available in data[].
    max_align_t data[];        // Flexible array member (lesson 10). Declaring it as
                               // max_align_t guarantees the storage is aligned for
                               // ANY object type, which malloc-like functions require.
} ArenaChunk;

typedef struct {
    ArenaChunk *head;          // Most recent chunk; allocation happens here first.
} Arena;

// -----------------------------------------------------------------------------
// FUNCTION: arena_alloc
// Purpose: Return `size` bytes of suitably aligned memory, or NULL when the
//          system is out of memory. The memory is NOT zeroed.
// -----------------------------------------------------------------------------
static void *arena_alloc(Arena *arena, size_t size)
{
    const size_t align = _Alignof(max_align_t);           // 16 on x86-64 Linux.
    if (size > SIZE_MAX - align - sizeof(ArenaChunk)) {   // Defensive: the rounding and
        return NULL;                                      // header math below must not wrap.
    }
    size = (size + align - 1) & ~(align - 1);             // Round up to a multiple of align
                                                          // (bit trick from lesson 14) so the
                                                          // NEXT allocation stays aligned too.
    ArenaChunk *chunk = arena->head;
    if (chunk == NULL || chunk->capacity - chunk->used < size) {   // Current chunk full?
        size_t capacity = size > ARENA_CHUNK_BYTES ? size : ARENA_CHUNK_BYTES;
        chunk = malloc(sizeof *chunk + capacity);         // Header + payload in ONE block.
        if (chunk == NULL) {
            return NULL;                                  // Report failure; caller decides.
        }
        chunk->next = arena->head;                        // Push the new chunk on the list.
        chunk->used = 0;
        chunk->capacity = capacity;
        arena->head = chunk;
    }
    void *result = (unsigned char *)chunk->data + chunk->used;  // Byte arithmetic needs
                                                                // an unsigned char pointer.
    chunk->used += size;                                  // "Bump" the pointer forward.
    return result;
}

// -----------------------------------------------------------------------------
// FUNCTION: arena_release
// Purpose: Free every chunk at once. All pointers obtained from the arena
//          become invalid (dangling) after this call.
// -----------------------------------------------------------------------------
static void arena_release(Arena *arena)
{
    ArenaChunk *chunk = arena->head;
    while (chunk != NULL) {
        ArenaChunk *next = chunk->next;   // Read `next` BEFORE free: touching a freed
        free(chunk);                      // chunk would be a use-after-free (lesson 09).
        chunk = next;
    }
    arena->head = NULL;                   // Leave the arena empty but reusable.
}

// =============================================================================
// STEP 2: The Lexer (tokenizer)  (lessons 08, 10, 12)
// The lexer turns raw characters into TOKENS: the "words" of the language.
// "width*3" becomes  NAME(width)  STAR  NUMBER(3)  END.
// The parser never looks at characters again; it only sees tokens.
//
// The token list is written ONCE as an X-macro (lesson 12). From that single
// list we generate both the enum and the table of human-readable names, so
// the two can never drift out of sync.
// =============================================================================
#define TOKEN_LIST(X)                            \
    X(TOK_NUMBER,     "NUMBER")                  \
    X(TOK_NAME,       "NAME")                    \
    X(TOK_PLUS,       "'+'")                     \
    X(TOK_MINUS,      "'-'")                     \
    X(TOK_STAR,       "'*'")                     \
    X(TOK_SLASH,      "'/'")                     \
    X(TOK_PERCENT,    "'%'")                     \
    X(TOK_CARET,      "'^'")                     \
    X(TOK_LPAREN,     "'('")                     \
    X(TOK_RPAREN,     "')'")                     \
    X(TOK_COMMA,      "','")                     \
    X(TOK_ASSIGN,     "'='")                     \
    X(TOK_END,        "END")                     \
    X(TOK_INVALID,    "INVALID")                 \
    X(TOK_BAD_NUMBER, "BAD_NUMBER")

typedef enum {
#define AS_ENUM(id, text) id,           // Expand each entry to "TOK_xxx,".
    TOKEN_LIST(AS_ENUM)
#undef AS_ENUM                          // Tidy up: the helper macro is no longer needed.
    TOK_COUNT                           // Sentinel: equals the number of token kinds.
} TokenKind;

static const char *const token_names[] = {
#define AS_NAME(id, text) [id] = text,  // Designated initializer keeps index == enum value.
    TOKEN_LIST(AS_NAME)
#undef AS_NAME
};

// Compile-time proof that the table covers every token kind (lesson 12).
_Static_assert(sizeof token_names / sizeof token_names[0] == TOK_COUNT,
               "token_names must have one entry per TokenKind");

typedef struct {
    TokenKind   kind;     // What sort of token this is.
    const char *start;    // Points INTO the source line: no copying needed.
    size_t      length;   // Number of characters the token spans.
    size_t      pos;      // Column where it starts, for error carets.
    int64_t     value;    // The numeric value when kind == TOK_NUMBER.
} Token;

typedef struct {
    const char *src;      // The full input line (not owned, not modified).
    size_t      pos;      // Index of the next unread character.
} Lexer;

// -----------------------------------------------------------------------------
// FUNCTION: lex_next
// Purpose: Read and return the next token, advancing the lexer.
// Never fails: unknown characters become TOK_INVALID so the PARSER can report
// them with full context ("expected a number but found '$'").
// -----------------------------------------------------------------------------
static Token lex_next(Lexer *lx)
{
    const char *s = lx->src;
    while (s[lx->pos] != '\0' && isspace((unsigned char)s[lx->pos])) {
        lx->pos++;                      // Whitespace separates tokens but is not one.
    }                                   // The (unsigned char) cast is mandatory: passing a
                                        // negative char to ctype functions is UB (lesson 08).
    Token tok = {
        .kind = TOK_END, .start = s + lx->pos, .length = 0, .pos = lx->pos, .value = 0,
    };
    char c = s[lx->pos];
    if (c == '\0') {
        return tok;                     // End of the line: TOK_END, length 0.
    }

    if (isdigit((unsigned char)c)) {    // NUMBER: a run of decimal digits.
        int64_t value = 0;
        bool too_big = false;
        while (isdigit((unsigned char)s[lx->pos])) {
            int digit = s[lx->pos] - '0';                 // '0'..'9' are contiguous in every
                                                          // character set, so this is portable.
            if (value > (INT64_MAX - digit) / 10) {       // Would value*10+digit overflow?
                too_big = true;                           // Check BEFORE doing the math:
            } else {                                      // signed overflow is UB (lesson 03).
                value = value * 10 + digit;
            }
            lx->pos++;                                    // Keep consuming so the whole bad
        }                                                 // number becomes ONE token.
        tok.kind = too_big ? TOK_BAD_NUMBER : TOK_NUMBER;
        tok.value = too_big ? 0 : value;
        tok.length = lx->pos - tok.pos;
        return tok;
    }

    if (isalpha((unsigned char)c) || c == '_') {          // NAME: letter/underscore first,
        while (isalnum((unsigned char)s[lx->pos]) || s[lx->pos] == '_') {
            lx->pos++;                                    // then letters, digits, underscores
        }                                                 // (the same rule C uses).
        tok.kind = TOK_NAME;
        tok.length = lx->pos - tok.pos;
        return tok;
    }

    switch (c) {                        // Single-character operators (lesson 04).
    case '+': tok.kind = TOK_PLUS;    break;
    case '-': tok.kind = TOK_MINUS;   break;
    case '*': tok.kind = TOK_STAR;    break;
    case '/': tok.kind = TOK_SLASH;   break;
    case '%': tok.kind = TOK_PERCENT; break;
    case '^': tok.kind = TOK_CARET;   break;
    case '(': tok.kind = TOK_LPAREN;  break;
    case ')': tok.kind = TOK_RPAREN;  break;
    case ',': tok.kind = TOK_COMMA;   break;
    case '=': tok.kind = TOK_ASSIGN;  break;
    default:  tok.kind = TOK_INVALID; break;   // Anything else, e.g. '$' or '#'.
    }
    lx->pos++;                          // Every operator is exactly one character.
    tok.length = 1;
    return tok;
}

// =============================================================================
// STEP 3: The Abstract Syntax Tree  (lessons 10, 07)
// The parser builds a TREE that mirrors the structure of the expression:
//     "1 + 2 * 3"   becomes        (+)
//                                 /   \    .
//                                1    (*)
//                                     /  \ .
//                                    2    3
// (The dots are deliberate: a '\' as the LAST character of a // comment
// splices the next line into the comment, a classic preprocessor trap that
// gcc reports with -Wcomment.)
// Precedence is now explicit in the shape: '*' sits deeper, so it is
// evaluated first. Each node is a TAGGED UNION: the `kind` field says which
// member of the union is valid (lesson 10).
// =============================================================================
typedef enum { NODE_NUMBER, NODE_VARIABLE, NODE_UNARY, NODE_BINARY, NODE_CALL, NODE_ASSIGN } NodeKind;

typedef enum {                          // Evaluation results (lesson 16: error enums).
    EVAL_OK,
    EVAL_DIVISION_BY_ZERO,
    EVAL_OVERFLOW,
    EVAL_UNKNOWN_VARIABLE,
    EVAL_NEGATIVE_EXPONENT,
    EVAL_OUT_OF_MEMORY,
    EVAL_INTERNAL_ERROR,
    EVAL_STATUS_COUNT
} EvalStatus;

static const char *const eval_messages[] = {   // Index with an EvalStatus to get text.
    [EVAL_OK]                = "ok",
    [EVAL_DIVISION_BY_ZERO]  = "division by zero",
    [EVAL_OVERFLOW]          = "integer overflow (result does not fit in int64_t)",
    [EVAL_UNKNOWN_VARIABLE]  = "unknown variable",
    [EVAL_NEGATIVE_EXPONENT] = "negative exponent (this calculator is integer-only)",
    [EVAL_OUT_OF_MEMORY]     = "out of memory",
    [EVAL_INTERNAL_ERROR]    = "internal error (corrupt syntax tree)",
};
_Static_assert(sizeof eval_messages / sizeof eval_messages[0] == EVAL_STATUS_COUNT,
               "eval_messages must have one entry per EvalStatus");

// A builtin function receives its already-evaluated arguments and writes the
// result through `out`. Returning a status instead of the value lets every
// builtin report errors the same way (lesson 13: function pointer typedefs).
typedef EvalStatus (*BuiltinFn)(const int64_t *args, int64_t *out);

typedef struct {
    const char *name;     // Name the user types, e.g. "max".
    int         arity;    // Exact number of arguments required.
    BuiltinFn   fn;       // The C function that implements it.
} Builtin;

typedef struct Node Node;               // Forward declaration: Node contains Node pointers.
struct Node {
    NodeKind kind;                      // The tag: says which union member is active.
    size_t   pos;                       // Source column, so errors can point at the culprit.
    union {
        int64_t number;                                              // NODE_NUMBER
        struct { char name[MAX_NAME_LEN + 1]; } var;                 // NODE_VARIABLE
        struct { char op; Node *operand; } unary;                    // NODE_UNARY
        struct { char op; Node *lhs; Node *rhs; } binary;            // NODE_BINARY
        struct { const Builtin *fn; Node *args[MAX_ARGS]; int argc; } call;   // NODE_CALL
        struct { char name[MAX_NAME_LEN + 1]; Node *value; } assign; // NODE_ASSIGN
    } as;                               // Only ONE member is in use at a time, so the
};                                      // union is as big as its largest member, not the sum.

// =============================================================================
// STEP 4: Checked Arithmetic and the Builtin Dispatch Table  (lessons 03, 13, 16)
// In C, int64_t overflow is UNDEFINED BEHAVIOUR: the optimiser may assume it
// never happens and produce nonsense. A calculator fed arbitrary input MUST
// detect overflow before it happens. Each helper below checks first and only
// then performs an operation that is proven safe. (C23 adds ckd_add/ckd_mul
// in <stdckdint.h> for exactly this; in C17 we write the checks ourselves.)
// =============================================================================
static EvalStatus checked_add(int64_t a, int64_t b, int64_t *out)
{
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) {
        return EVAL_OVERFLOW;           // a + b would leave the representable range.
    }
    *out = a + b;                       // Proven safe, so this can no longer overflow.
    return EVAL_OK;
}

static EvalStatus checked_sub(int64_t a, int64_t b, int64_t *out)
{
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) {
        return EVAL_OVERFLOW;           // Mirror image of the addition check.
    }
    *out = a - b;
    return EVAL_OK;
}

static EvalStatus checked_mul(int64_t a, int64_t b, int64_t *out)
{
    // Four sign cases, as recommended by the SEI CERT C rule INT32-C.
    // Division is used for the test because division of in-range values can
    // never overflow (except MIN / -1, which these branches never compute).
    if (a > 0) {
        if (b > 0) { if (a > INT64_MAX / b) return EVAL_OVERFLOW; }   // + * +
        else       { if (b < INT64_MIN / a) return EVAL_OVERFLOW; }   // + * -
    } else {
        if (b > 0) { if (a < INT64_MIN / b) return EVAL_OVERFLOW; }   // - * +
        else       { if (a != 0 && b < INT64_MAX / a) return EVAL_OVERFLOW; } // - * -
    }
    *out = a * b;
    return EVAL_OK;
}

static EvalStatus checked_div(int64_t a, int64_t b, int64_t *out, bool want_remainder)
{
    if (b == 0) {
        return EVAL_DIVISION_BY_ZERO;   // x / 0 and x % 0 are UB in C (often SIGFPE crash).
    }
    if (a == INT64_MIN && b == -1) {    // The ONE overflowing division: -MIN is not
        return EVAL_OVERFLOW;           // representable. x86 raises SIGFPE here too.
    }
    *out = want_remainder ? a % b : a / b;   // C truncates toward zero, so -17 / 5 == -3
    return EVAL_OK;                          // and -17 % 5 == -2 (sign follows the dividend).
}

static EvalStatus checked_neg(int64_t a, int64_t *out)
{
    if (a == INT64_MIN) {               // Two's complement is asymmetric: there is one
        return EVAL_OVERFLOW;           // more negative value than positive ones.
    }
    *out = -a;
    return EVAL_OK;
}

static EvalStatus checked_pow(int64_t base, int64_t exponent, int64_t *out)
{
    if (exponent < 0) {
        return EVAL_NEGATIVE_EXPONENT;  // 2^-1 = 0.5 is not an integer.
    }
    if (base == 0 || base == 1) {       // Fast paths that also stop a huge exponent like
        *out = (exponent == 0) ? 1 : base;   // 1^9000000000000 from looping forever.
        return EVAL_OK;
    }
    if (base == -1) {
        *out = (exponent % 2 == 0) ? 1 : -1;
        return EVAL_OK;
    }
    int64_t result = 1;                 // |base| >= 2 now, so overflow occurs within at most
    for (int64_t i = 0; i < exponent; i++) {        // 63 iterations: the loop is bounded.
        EvalStatus st = checked_mul(result, base, &result);
        if (st != EVAL_OK) {
            return st;
        }
    }
    *out = result;
    return EVAL_OK;
}

// Magnitude of a signed value as unsigned. Unsigned negation is well-defined
// (it wraps modulo 2^64), so this works even for INT64_MIN, whose magnitude
// 2^63 does not fit in int64_t.
static uint64_t magnitude(int64_t v)
{
    return v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
}

// The builtins. Each has the BuiltinFn signature, so they can share one table.
static EvalStatus fn_abs(const int64_t *a, int64_t *out) { return a[0] < 0 ? checked_neg(a[0], out) : (*out = a[0], EVAL_OK); }
static EvalStatus fn_min(const int64_t *a, int64_t *out) { *out = a[0] < a[1] ? a[0] : a[1]; return EVAL_OK; }
static EvalStatus fn_max(const int64_t *a, int64_t *out) { *out = a[0] > a[1] ? a[0] : a[1]; return EVAL_OK; }
static EvalStatus fn_pow(const int64_t *a, int64_t *out) { return checked_pow(a[0], a[1], out); }

static EvalStatus fn_gcd(const int64_t *a, int64_t *out)
{
    uint64_t x = magnitude(a[0]), y = magnitude(a[1]);   // Euclid works on magnitudes.
    while (y != 0) {                                     // gcd(x, y) == gcd(y, x mod y)
        uint64_t r = x % y;                              // (lesson 04).
        x = y;
        y = r;
    }
    if (x > (uint64_t)INT64_MAX) {      // gcd(INT64_MIN, 0) = 2^63: too big for int64_t.
        return EVAL_OVERFLOW;
    }
    *out = (int64_t)x;                  // Safe: we just proved x fits.
    return EVAL_OK;
}

static EvalStatus fn_clamp(const int64_t *a, int64_t *out)
{
    int64_t value = a[0], lo = a[1], hi = a[2];
    *out = value < lo ? lo : (value > hi ? hi : value);  // Nested ternary (lesson 03).
    return EVAL_OK;
}

// The dispatch table (lesson 13): adding a builtin means adding one line here.
// The parser looks names up in this table and stores a pointer to the entry
// in the syntax tree, so evaluation never has to search again.
static const Builtin builtins[] = {
    { "abs",   1, fn_abs   },
    { "min",   2, fn_min   },
    { "max",   2, fn_max   },
    { "pow",   2, fn_pow   },
    { "gcd",   2, fn_gcd   },
    { "clamp", 3, fn_clamp },
};

static const Builtin *find_builtin(const char *name, size_t length)
{
    for (size_t i = 0; i < sizeof builtins / sizeof builtins[0]; i++) {
        if (strlen(builtins[i].name) == length && memcmp(builtins[i].name, name, length) == 0) {
            return &builtins[i];        // Token text is not '\0'-terminated, so we compare
        }                               // a known length with memcmp, not strcmp.
    }
    return NULL;                        // NULL means "no such function".
}

// =============================================================================
// STEP 5: The Recursive-Descent Parser  (lessons 05, 07, 16)
// One C function per grammar rule. A function for a LOWER-precedence rule
// calls the function for the next HIGHER-precedence rule to get its operands.
// The C call stack therefore mirrors the nesting of the expression.
//
// Error strategy: the first error is recorded in the Parser struct (message
// + column) and every function returns NULL from then on. The caller checks
// one flag at the end instead of after every token.
// =============================================================================
typedef struct {
    Lexer  lexer;         // Source of tokens.
    Token  tok;           // The current (look-ahead) token: we decide by peeking at it.
    Arena *arena;         // Where nodes are allocated.
    int    depth;         // Current nesting depth, to stop malicious "((((((...".
    bool   failed;        // Set once on the first error.
    size_t error_pos;     // Column of the first error.
    char   error[128];    // Human-readable message for the first error.
} Parser;

// -----------------------------------------------------------------------------
// FUNCTION: parser_fail
// Purpose: Record the FIRST syntax error in printf style. Later errors are
//          ignored because they are usually knock-on effects of the first.
// Industrial Note: gcc/clang can type-check custom printf-like functions via
// __attribute__((format(printf, 3, 4))), a GNU extension we skip under
// -Wpedantic. Real projects add it through a portability macro.
// -----------------------------------------------------------------------------
static void parser_fail(Parser *p, size_t pos, const char *fmt, ...)
{
    if (p->failed) {
        return;                         // Keep only the first (most accurate) error.
    }
    p->failed = true;
    p->error_pos = pos;
    va_list args;                       // Variadic arguments (lesson 16).
    va_start(args, fmt);
    int written = vsnprintf(p->error, sizeof p->error, fmt, args);  // Bounded: can never
    va_end(args);                                                   // overflow p->error.
    if (written < 0) {                  // Encoding error: keep a generic message instead.
        p->error[0] = '\0';
    }
}

// Complain about the current token, choosing the most helpful wording.
static void parser_unexpected(Parser *p, const char *expected)
{
    const Token *t = &p->tok;
    if (t->kind == TOK_END) {
        parser_fail(p, t->pos, "expected %s but reached the end of the line", expected);
    } else if (t->kind == TOK_INVALID) {
        parser_fail(p, t->pos, "invalid character '%c'", *t->start);
    } else if (t->kind == TOK_BAD_NUMBER) {
        parser_fail(p, t->pos, "number '%.*s' does not fit in 64 bits", (int)t->length, t->start);
    } else {                            // "%.*s" prints exactly `length` chars of a string
        parser_fail(p, t->pos, "expected %s but found '%.*s'",      // that is not
                    expected, (int)t->length, t->start);            // '\0'-terminated.
    }
}

static void advance(Parser *p)
{
    p->tok = lex_next(&p->lexer);       // Move the look-ahead window one token forward.
}

static Node *new_node(Parser *p, NodeKind kind, size_t pos)
{
    Node *n = arena_alloc(p->arena, sizeof *n);   // `sizeof *n` stays correct even if the
    if (n == NULL) {                              // type of n changes later (lesson 09).
        parser_fail(p, pos, "out of memory");
        return NULL;
    }
    n->kind = kind;
    n->pos = pos;
    return n;
}

// Copy a NAME token into fixed storage, rejecting names that would not fit.
static bool copy_name(Parser *p, const Token *t, char dest[MAX_NAME_LEN + 1])
{
    if (t->length > MAX_NAME_LEN) {
        parser_fail(p, t->pos, "name longer than %d characters", MAX_NAME_LEN);
        return false;
    }
    memcpy(dest, t->start, t->length);  // Bounded copy: length was just validated.
    dest[t->length] = '\0';             // Terminate it ourselves (lesson 08).
    return true;
}

// Recursion guards: every rule that can recurse calls enter()/leave().
static bool enter(Parser *p)
{
    if (++p->depth > MAX_DEPTH) {       // Without this, "(((((...1...)))))" with a
        parser_fail(p, p->tok.pos,      // million parentheses would overflow the C stack
                    "expression nested more than %d levels deep", MAX_DEPTH);
        return false;                   // and crash: a classic denial-of-service bug.
    }
    return true;
}
static void leave(Parser *p) { p->depth--; }

static Node *parse_expr(Parser *p);     // Prototype: the rules are mutually recursive
static Node *parse_unary(Parser *p);    // (primary calls expr, expr calls ... primary).

static Node *parse_primary(Parser *p)
{
    Token t = p->tok;                   // Struct copy: we keep the token after advancing.
    if (t.kind == TOK_NUMBER) {
        advance(p);
        Node *n = new_node(p, NODE_NUMBER, t.pos);
        if (n != NULL) {
            n->as.number = t.value;
        }
        return n;
    }
    if (t.kind == TOK_NAME) {
        advance(p);
        if (p->tok.kind != TOK_LPAREN) {                  // Plain NAME: a variable.
            Node *n = new_node(p, NODE_VARIABLE, t.pos);
            if (n == NULL || !copy_name(p, &t, n->as.var.name)) {
                return NULL;
            }
            return n;
        }
        const Builtin *fn = find_builtin(t.start, t.length);   // NAME '(' : a call.
        if (fn == NULL) {
            parser_fail(p, t.pos, "unknown function '%.*s'", (int)t.length, t.start);
            return NULL;
        }
        Node *n = new_node(p, NODE_CALL, t.pos);
        if (n == NULL) {
            return NULL;
        }
        n->as.call.fn = fn;
        n->as.call.argc = 0;
        advance(p);                                       // Consume '('.
        if (p->tok.kind != TOK_RPAREN) {                  // Allow zero-argument calls.
            for (;;) {
                if (n->as.call.argc == MAX_ARGS) {        // Bounds check BEFORE writing
                    parser_fail(p, p->tok.pos, "too many arguments");   // into args[].
                    return NULL;
                }
                Node *arg = parse_expr(p);
                if (arg == NULL) {
                    return NULL;
                }
                n->as.call.args[n->as.call.argc++] = arg;
                if (p->tok.kind != TOK_COMMA) {
                    break;                                // No comma: argument list is over.
                }
                advance(p);                               // Consume ','.
            }
        }
        if (p->tok.kind != TOK_RPAREN) {
            parser_unexpected(p, "',' or ')'");
            return NULL;
        }
        advance(p);                                       // Consume ')'.
        if (n->as.call.argc != fn->arity) {               // Arity check at PARSE time, so
            parser_fail(p, t.pos, "%s() takes %d argument(s) but got %d",  // bad calls never
                        fn->name, fn->arity, n->as.call.argc);             // reach eval.
            return NULL;
        }
        return n;
    }
    if (t.kind == TOK_LPAREN) {
        advance(p);                                       // Consume '('.
        Node *inner = parse_expr(p);                      // Parentheses restart at the
        if (inner == NULL) {                              // LOWEST precedence level.
            return NULL;
        }
        if (p->tok.kind != TOK_RPAREN) {
            parser_unexpected(p, "')'");
            return NULL;
        }
        advance(p);                                       // Consume ')'.
        return inner;                                     // No node needed for parentheses:
    }                                                     // the tree shape already says it.
    parser_unexpected(p, "a number, a name or '('");
    return NULL;
}

static Node *parse_power(Parser *p)
{
    Node *base = parse_primary(p);
    if (base == NULL || p->tok.kind != TOK_CARET) {
        return base;
    }
    size_t op_pos = p->tok.pos;
    advance(p);                                           // Consume '^'.
    Node *exponent = parse_unary(p);    // Calling UNARY (which can reach power again)
    if (exponent == NULL) {             // makes 2^3^2 parse as 2^(3^2): right-associative,
        return NULL;                    // as in mathematics.
    }
    Node *n = new_node(p, NODE_BINARY, op_pos);
    if (n != NULL) {
        n->as.binary.op = '^';
        n->as.binary.lhs = base;
        n->as.binary.rhs = exponent;
    }
    return n;
}

static Node *parse_unary(Parser *p)
{
    if (p->tok.kind != TOK_MINUS && p->tok.kind != TOK_PLUS) {
        return parse_power(p);
    }
    if (!enter(p)) {                    // "- - - - 1" recurses once per sign: guard it.
        return NULL;
    }
    Token sign = p->tok;
    advance(p);
    Node *operand = parse_unary(p);     // Unary binds LOOSER than '^', so -2^2 == -(2^2) == -4.
    leave(p);
    if (operand == NULL || sign.kind == TOK_PLUS) {
        return operand;                 // Unary plus changes nothing: drop it from the tree.
    }
    Node *n = new_node(p, NODE_UNARY, sign.pos);
    if (n != NULL) {
        n->as.unary.op = '-';
        n->as.unary.operand = operand;
    }
    return n;
}

// Builds a left-leaning chain for left-associative operators: 10 - 3 - 2 must
// mean (10 - 3) - 2 == 5, NOT 10 - (3 - 2) == 9. A loop, not recursion, gives
// exactly that: each new operator takes the tree-so-far as its left operand.
static Node *parse_term(Parser *p)
{
    Node *lhs = parse_unary(p);
    while (lhs != NULL && (p->tok.kind == TOK_STAR || p->tok.kind == TOK_SLASH ||
                           p->tok.kind == TOK_PERCENT)) {
        Token op = p->tok;
        advance(p);
        Node *rhs = parse_unary(p);
        Node *n = (rhs == NULL) ? NULL : new_node(p, NODE_BINARY, op.pos);
        if (n == NULL) {
            return NULL;
        }
        n->as.binary.op = *op.start;    // The operator character itself: '*', '/' or '%'.
        n->as.binary.lhs = lhs;
        n->as.binary.rhs = rhs;
        lhs = n;                        // The new node becomes the left side of the next.
    }
    return lhs;
}

static Node *parse_expr(Parser *p)
{
    if (!enter(p)) {                    // Every '(' re-enters here: guard the depth.
        return NULL;
    }
    Node *lhs = parse_term(p);
    while (lhs != NULL && (p->tok.kind == TOK_PLUS || p->tok.kind == TOK_MINUS)) {
        Token op = p->tok;
        advance(p);
        Node *rhs = parse_term(p);
        Node *n = (rhs == NULL) ? NULL : new_node(p, NODE_BINARY, op.pos);
        if (n == NULL) {
            lhs = NULL;
            break;
        }
        n->as.binary.op = *op.start;
        n->as.binary.lhs = lhs;
        n->as.binary.rhs = rhs;
        lhs = n;
    }
    leave(p);
    return lhs;
}

static Node *parse_statement(Parser *p)
{
    Node *result;
    Lexer peek = p->lexer;              // Copy the lexer (a small struct) to look one token
    Token next = lex_next(&peek);       // further ahead WITHOUT consuming anything.
    if (p->tok.kind == TOK_NAME && next.kind == TOK_ASSIGN) {
        Token name = p->tok;
        advance(p);                     // Consume NAME.
        advance(p);                     // Consume '='.
        Node *value = parse_expr(p);
        result = (value == NULL) ? NULL : new_node(p, NODE_ASSIGN, name.pos);
        if (result != NULL) {
            if (!copy_name(p, &name, result->as.assign.name)) {
                return NULL;
            }
            result->as.assign.value = value;
        }
    } else {
        result = parse_expr(p);
    }
    if (result != NULL && p->tok.kind != TOK_END) {   // Leftovers like "1 2" are an error,
        parser_unexpected(p, "an operator or the end of the line");   // not silently ignored.
        return NULL;
    }
    return p->failed ? NULL : result;
}

// =============================================================================
// STEP 6: The Symbol Table - a hash table with open addressing (lesson 15)
// Variables live in an array of slots. A name is hashed (FNV-1a) to a start
// index; if that slot is taken by another name we probe the NEXT slot
// (linear probing). Because the capacity is a power of two, "index modulo
// capacity" is a single AND with (capacity - 1) (lesson 14).
// We keep the table at most half full so probe sequences stay short, and
// double it (rehashing every entry) when that limit would be exceeded.
// Industrial Note: Deleting from an open-addressing table needs "tombstone"
// markers, otherwise later probe chains break. Our language never deletes
// variables, so we skip that complexity.
// =============================================================================
typedef struct {
    char    name[MAX_NAME_LEN + 1];   // Stored inline: no per-variable malloc.
    int64_t value;
    bool    in_use;                   // calloc zeroes this to false for empty slots.
} Slot;

typedef struct {
    Slot  *slots;
    size_t capacity;                  // Always a power of two.
    size_t count;                     // Slots in use.
} SymbolTable;

static uint64_t fnv1a_hash(const char *s)
{
    uint64_t h = UINT64_C(14695981039346656037);   // FNV offset basis.
    for (; *s != '\0'; s++) {
        h ^= (unsigned char)*s;                     // Mix in one byte...
        h *= UINT64_C(1099511628211);               // ...then scramble with the FNV prime.
    }                                               // Unsigned overflow WRAPS: well-defined.
    return h;
}

// Return the slot holding `name`, or the empty slot where it would go.
static Slot *probe(Slot *slots, size_t capacity, const char *name)
{
    size_t mask = capacity - 1;
    size_t i = (size_t)(fnv1a_hash(name) & mask);
    for (;;) {                        // Terminates: the table is never full (load <= 50%).
        Slot *s = &slots[i];
        if (!s->in_use || strcmp(s->name, name) == 0) {
            return s;
        }
        i = (i + 1) & mask;           // Linear probing with wrap-around.
    }
}

static bool symtab_init(SymbolTable *t)
{
    t->slots = calloc(SYMTAB_START_CAP, sizeof *t->slots);   // calloc: zeroed AND checks
    t->capacity = (t->slots != NULL) ? SYMTAB_START_CAP : 0; // count*size for overflow.
    t->count = 0;
    return t->slots != NULL;
}

static bool symtab_grow(SymbolTable *t)
{
    size_t new_capacity = t->capacity * 2;
    Slot *fresh = calloc(new_capacity, sizeof *fresh);
    if (fresh == NULL) {
        return false;                 // Old table is untouched: still valid and usable.
    }
    for (size_t i = 0; i < t->capacity; i++) {     // Rehash: positions depend on capacity,
        if (t->slots[i].in_use) {                  // so every entry must be re-inserted.
            *probe(fresh, new_capacity, t->slots[i].name) = t->slots[i];   // Struct copy.
        }
    }
    free(t->slots);
    t->slots = fresh;
    t->capacity = new_capacity;
    return true;
}

static bool symtab_get(const SymbolTable *t, const char *name, int64_t *out)
{
    const Slot *s = probe(t->slots, t->capacity, name);
    if (!s->in_use) {
        return false;                 // Reached an empty slot: the name is not stored.
    }
    *out = s->value;
    return true;
}

static bool symtab_set(SymbolTable *t, const char *name, int64_t value)
{
    if ((t->count + 1) * 2 > t->capacity && !symtab_grow(t)) {   // Keep load factor <= 0.5.
        return false;
    }
    Slot *s = probe(t->slots, t->capacity, name);
    if (!s->in_use) {                 // New variable: claim the empty slot.
        size_t len = strlen(name);
        assert(len <= MAX_NAME_LEN);  // Guaranteed by copy_name() in the parser.
        memcpy(s->name, name, len + 1);   // +1 copies the '\0' terminator too.
        s->in_use = true;
        t->count++;
    }
    s->value = value;                 // Existing variable: just overwrite the value.
    return true;
}

static void symtab_free(SymbolTable *t)
{
    free(t->slots);
    t->slots = NULL;                  // Defensive: a second free(NULL) is harmless.
    t->capacity = t->count = 0;
}

// =============================================================================
// STEP 7: The Evaluator - walking the tree recursively  (lessons 05, 10)
// Post-order traversal: evaluate the children first, then apply this node's
// operator. On failure, *where is left pointing at the node that failed, so
// the error caret can point at the exact operator or name in the source.
// =============================================================================
static EvalStatus eval(const Node *n, SymbolTable *vars, int64_t *out, const Node **where)
{
    *where = n;                       // Deeper failures overwrite this with their node.
    switch (n->kind) {
    case NODE_NUMBER:
        *out = n->as.number;
        return EVAL_OK;

    case NODE_VARIABLE:
        return symtab_get(vars, n->as.var.name, out) ? EVAL_OK : EVAL_UNKNOWN_VARIABLE;

    case NODE_UNARY: {
        int64_t v;
        EvalStatus st = eval(n->as.unary.operand, vars, &v, where);
        if (st != EVAL_OK) {
            return st;                // Propagate the child's error unchanged.
        }
        *where = n;                   // From here on, a failure is THIS node's fault.
        return checked_neg(v, out);
    }

    case NODE_BINARY: {
        int64_t l, r;
        EvalStatus st = eval(n->as.binary.lhs, vars, &l, where);
        if (st == EVAL_OK) {
            st = eval(n->as.binary.rhs, vars, &r, where);
        }
        if (st != EVAL_OK) {
            return st;
        }
        *where = n;
        switch (n->as.binary.op) {    // Dispatch on the operator character.
        case '+': return checked_add(l, r, out);
        case '-': return checked_sub(l, r, out);
        case '*': return checked_mul(l, r, out);
        case '/': return checked_div(l, r, out, false);
        case '%': return checked_div(l, r, out, true);
        case '^': return checked_pow(l, r, out);
        default:  return EVAL_INTERNAL_ERROR;   // The parser never creates other ops.
        }
    }

    case NODE_CALL: {
        int64_t args[MAX_ARGS] = {0};             // Evaluate arguments left to right.
        for (int i = 0; i < n->as.call.argc; i++) {
            EvalStatus st = eval(n->as.call.args[i], vars, &args[i], where);
            if (st != EVAL_OK) {
                return st;
            }
        }
        *where = n;
        return n->as.call.fn->fn(args, out);      // Indirect call through the table entry.
    }

    case NODE_ASSIGN: {
        int64_t v;
        EvalStatus st = eval(n->as.assign.value, vars, &v, where);
        if (st != EVAL_OK) {
            return st;                // A failed right-hand side assigns NOTHING.
        }
        *where = n;
        if (!symtab_set(vars, n->as.assign.name, v)) {
            return EVAL_OUT_OF_MEMORY;
        }
        *out = v;                     // An assignment's value is the value assigned, like C.
        return EVAL_OK;
    }
    }
    return EVAL_INTERNAL_ERROR;       // Unreachable for valid trees, but an enum can hold
}                                     // any int, so the compiler insists on a return here.

// =============================================================================
// STEP 8: Printing Tokens and Trees  (seeing what each stage produced)
// The tree is printed in prefix "S-expression" form: (op left right).
// Reading it shows exactly how precedence and associativity were resolved.
// =============================================================================
static void print_tokens(const char *line)
{
    Lexer lx = { .src = line, .pos = 0 };
    printf("  tokens:");
    for (;;) {
        Token t = lex_next(&lx);
        if (t.kind == TOK_NUMBER) {
            printf(" NUMBER(%" PRId64 ")", t.value);  // PRId64 expands to "ld" or "lld".
        } else if (t.kind == TOK_NAME) {
            printf(" NAME(%.*s)", (int)t.length, t.start);
        } else {
            printf(" %s", token_names[t.kind]);       // Table lookup via the X-macro list.
        }
        if (t.kind == TOK_END) {
            break;
        }
    }
    putchar('\n');
}

static void print_tree(const Node *n)
{
    switch (n->kind) {
    case NODE_NUMBER:   printf("%" PRId64, n->as.number); break;
    case NODE_VARIABLE: printf("%s", n->as.var.name);     break;
    case NODE_UNARY:
        printf("(neg ");
        print_tree(n->as.unary.operand);
        putchar(')');
        break;
    case NODE_BINARY:
        printf("(%c ", n->as.binary.op);
        print_tree(n->as.binary.lhs);
        putchar(' ');
        print_tree(n->as.binary.rhs);
        putchar(')');
        break;
    case NODE_CALL:
        printf("(%s", n->as.call.fn->name);
        for (int i = 0; i < n->as.call.argc; i++) {
            putchar(' ');
            print_tree(n->as.call.args[i]);
        }
        putchar(')');
        break;
    case NODE_ASSIGN:
        printf("(= %s ", n->as.assign.name);
        print_tree(n->as.assign.value);
        putchar(')');
        break;
    }
}

// Print a caret under column `pos` of the echoed line "> <line>".
static void print_caret(size_t pos)
{
    printf("%*s^\n", (int)(pos + 2), "");   // "%*s" takes the field width as an argument;
}                                           // +2 skips the "> " prompt prefix.

// =============================================================================
// STEP 9: The Driver - one line through the whole pipeline
// =============================================================================
// -----------------------------------------------------------------------------
// FUNCTION: run_line
// Purpose: Lex, parse and evaluate one statement, printing every stage.
// Returns true on success. Ownership: all tree memory lives in a local arena
// that is released before returning, on EVERY path (no leaks, lesson 16).
// -----------------------------------------------------------------------------
static bool run_line(const char *line, SymbolTable *vars, bool show_tokens)
{
    printf("> %s\n", line);
    if (show_tokens) {
        print_tokens(line);
    }

    Arena arena = { .head = NULL };
    Parser parser = { .lexer = { .src = line, .pos = 0 }, .arena = &arena };
    advance(&parser);                         // Load the first look-ahead token.
    Node *tree = parse_statement(&parser);

    bool ok = false;
    if (tree == NULL) {
        print_caret(parser.error_pos);
        printf("  syntax error: %s\n", parser.error);
    } else {
        printf("  tree:   ");
        print_tree(tree);
        putchar('\n');

        int64_t value = 0;
        const Node *where = tree;
        EvalStatus st = eval(tree, vars, &value, &where);
        if (st == EVAL_OK) {
            printf("  value:  %" PRId64 "\n", value);
            ok = true;
        } else {
            print_caret(where->pos);
            if (st == EVAL_UNKNOWN_VARIABLE) {
                printf("  runtime error: %s '%s'\n", eval_messages[st], where->as.var.name);
            } else {
                printf("  runtime error: %s\n", eval_messages[st]);
            }
        }
    }
    arena_release(&arena);                    // One call frees the entire tree.
    return ok;
}

// qsort comparator for the final report (lesson 13). It receives pointers TO
// the array elements; our elements are `const Slot *`, so we get `Slot **`.
static int compare_slots_by_name(const void *a, const void *b)
{
    const Slot *const *sa = a;
    const Slot *const *sb = b;
    return strcmp((*sa)->name, (*sb)->name);   // Names are unique: no ties, stable output.
}

int main(void)
{
    // -------------------------------------------------------------------------
    // The "program" we run. In a real tool these lines would come from a file
    // or the keyboard (fgets, lesson 11); a fixed script keeps the output
    // deterministic. The second half deliberately triggers every error path.
    // -------------------------------------------------------------------------
    static const char *const script[] = {
        "1 + 2 * 3",                          // Precedence: * before +
        "(1 + 2) * 3",                        // Parentheses override precedence
        "10 - 3 - 2",                         // Left-associative: (10-3)-2 = 5
        "2 ^ 3 ^ 2",                          // Right-associative: 2^(3^2) = 512
        "-2 ^ 2",                             // Unary minus binds looser than ^
        "-17 / 5",                            // C division truncates toward zero
        "-17 % 5",                            // Remainder takes the dividend's sign
        "width = 12",                         // Assignment creates a variable
        "height = width * 3 - 4",
        "area = width * height",
        "rate = 7",
        "total = area * rate",                // 5th variable: forces a table resize
        "max(area, 500) - min(width, height)",
        "gcd(84, 36) + abs(-5)",
        "clamp(total, 0, 255)",
        "pow(2, 62)",
        // ---- error handling: each line fails cleanly instead of crashing ----
        "9223372036854775807 + 1",            // INT64_MAX + 1 -> overflow detected
        "pow(2, 63)",                         // 2^63 does not fit in int64_t
        "10 / (width - 12)",                  // Division by zero at runtime
        "depth * 2",                          // Unknown variable
        "3 + * 4",                            // Syntax error
        "(1 + 2",                             // Missing ')'
        "max(1)",                             // Wrong number of arguments
        "sqrt(16)",                           // Unknown function
        "x = 99999999999999999999",           // Literal too large for 64 bits
        "5 $ 3",                              // Invalid character
        "1 2",                                // Leftover tokens
    };
    const size_t script_len = sizeof script / sizeof script[0];

    SymbolTable vars;
    if (!symtab_init(&vars)) {
        fprintf(stderr, "fatal: cannot allocate the symbol table\n");
        return EXIT_FAILURE;                  // Nothing else to clean up yet.
    }

    puts("=== Tiny Interpreter: source -> tokens -> tree -> value ===");
    size_t passed = 0, failed = 0;
    for (size_t i = 0; i < script_len; i++) {
        if (run_line(script[i], &vars, i == 0)) {   // Show the token stream once.
            passed++;
        } else {
            failed++;
        }
    }

    // -------------------------------------------------------------------------
    // Defensive programming demo: a line nested 100 levels deep. It is built
    // at runtime with a bounded loop; the depth guard rejects it long before
    // the C stack could be exhausted.
    // -------------------------------------------------------------------------
    char deep[256];
    size_t len = 0;
    for (int i = 0; i < 100; i++) deep[len++] = '(';   // 100 + 1 + 100 = 201 chars plus
    deep[len++] = '1';                                 // the terminator: fits in 256.
    for (int i = 0; i < 100; i++) deep[len++] = ')';
    deep[len] = '\0';
    printf("> (100 nested parentheses around 1)\n");
    Arena arena = { .head = NULL };
    Parser parser = { .lexer = { .src = deep, .pos = 0 }, .arena = &arena };
    advance(&parser);
    if (parse_statement(&parser) == NULL) {
        printf("  syntax error at column %zu: %s\n", parser.error_pos, parser.error);
        failed++;
    } else {
        passed++;
    }
    arena_release(&arena);

    // -------------------------------------------------------------------------
    // Final report: variables sorted by name with qsort (lesson 13).
    // We sort an array of POINTERS to the slots instead of the slots
    // themselves: cheaper to swap, and the hash table stays intact.
    // -------------------------------------------------------------------------
    printf("\n=== Session summary ===\n");
    printf("statements: %zu ok, %zu rejected\n", passed, failed);
    printf("symbol table: %zu variables in %zu slots (grew from %d)\n",
           vars.count, vars.capacity, SYMTAB_START_CAP);

    const Slot **sorted = malloc(vars.count * sizeof *sorted);
    if (sorted == NULL && vars.count > 0) {
        fprintf(stderr, "fatal: out of memory\n");
        symtab_free(&vars);                   // Clean up before the early exit.
        return EXIT_FAILURE;
    }
    size_t n = 0;
    for (size_t i = 0; i < vars.capacity; i++) {
        if (vars.slots[i].in_use) {
            sorted[n++] = &vars.slots[i];
        }
    }
    qsort(sorted, n, sizeof *sorted, compare_slots_by_name);
    for (size_t i = 0; i < n; i++) {
        printf("  %-8s = %" PRId64 "\n", sorted[i]->name, sorted[i]->value);
    }

    free(sorted);                             // Release in reverse order of acquisition.
    symtab_free(&vars);
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Make it interactive: replace the script loop with
//        char buf[256]; while (fgets(buf, sizeof buf, stdin)) { ... }
//    (strip the trailing '\n' first, lesson 08) and type expressions live.
// 2. Add comparison operators (<, >, ==) as a new precedence level between
//    `statement` and `expr`. You need new tokens (two-character '=='!), a new
//    parse function and new cases in eval.
// 3. Add a builtin `fact(n)` to the dispatch table. Only the table and one
//    function change, which is the point of a dispatch table.
// 4. Remove the depth guard (enter/leave) and feed it 1,000,000 '(' under
//    -fsanitize=address. Read the stack-overflow report: this is why
//    parsers of untrusted input always limit recursion.
// 5. Replace `int64_t` with `double` and drop the checked arithmetic. What
//    new problems appear? (Hint: 0.1 + 0.2, and what does 1/0 give now?)
// -----------------------------------------------------------------------------
