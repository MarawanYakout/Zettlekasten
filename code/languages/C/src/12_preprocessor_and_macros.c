/* -----------------------------------------------------------------------------
 * 12_preprocessor_and_macros.c - Code That Writes Code
 *
 * Concept: The C preprocessor: #include, object-like and function-like
 *          macros and their pitfalls, stringification (#) and token pasting
 *          (##), predefined macros, variadic macros, conditional compilation,
 *          include guards, X-macros, _Static_assert and _Generic.
 * Use Case: Build configuration (debug vs release, Linux vs Windows),
 *          logging that records file and line, generating tables that can
 *          never drift out of sync, and compile-time safety checks.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/12_preprocessor_and_macros.c -o 12_macros
 *   ./12_macros
 *   gcc -std=c17 -E src/12_preprocessor_and_macros.c | tail -80   # see the expanded code
 *   gcc -std=c17 -DDEBUG src/12_preprocessor_and_macros.c -o 12_dbg  # define DEBUG
 * -----------------------------------------------------------------------------
 */

// -----------------------------------------------------------------------------
// WHAT IS THE PREPROCESSOR?
// Before the compiler sees a single C statement, the preprocessor (stage 1 of
// the pipeline from lesson 01) rewrites your file as TEXT. It knows nothing
// about types, scopes or variables; it only manipulates *tokens* (words,
// numbers, punctuation). Every line starting with '#' is a directive for it.
// Run `gcc -E file.c` to see exactly what the compiler receives.
//
// #include <file>  searches the system include paths (/usr/include, -I dirs).
// #include "file"  searches the directory of the current file FIRST, then the
//                  system paths. Use "" for your own project headers.
// Either way, the effect is literally "paste that file's text here".
// -----------------------------------------------------------------------------
#include <stdio.h>    // printf, puts
#include <stdlib.h>   // EXIT_SUCCESS
#include <string.h>   // strrchr

// -----------------------------------------------------------------------------
// OBJECT-LIKE MACROS vs const vs enum
// `#define NAME value` replaces every later occurrence of the token NAME.
// There is no type, no scope, no symbol in the debugger: pure substitution.
// The `#ifndef` lets the build override it: gcc -DBUFFER_SIZE=1024 ...
// -----------------------------------------------------------------------------
#ifndef BUFFER_SIZE
#define BUFFER_SIZE 256           // No '=' and no ';' (they would be pasted too!).
#endif

#if BUFFER_SIZE < 16              // The preprocessor can do integer arithmetic...
#error "BUFFER_SIZE must be at least 16"   // ...and stop the build with a message.
#endif

static const int max_users = 100;  // Typed, scoped, visible in gdb; but NOT a
                                   // constant expression in C (cannot size a
                                   // static array or be a case label).
enum { MAX_RETRIES = 3 };          // Typed int, scoped, a true constant
                                   // expression: often the best choice.

// -----------------------------------------------------------------------------
// FUNCTION-LIKE MACROS and the PARENTHESES RULE
// Because substitution is textual, every parameter AND the whole body must be
// wrapped in parentheses, or operator precedence will betray you.
// -----------------------------------------------------------------------------
#define BAD_SQUARE(x) x * x               // WRONG: no parentheses.
#define SQUARE(x)     ((x) * (x))         // Right: each use of x and the whole.
#define BAD_DOUBLE(x) (x) + (x)           // WRONG: whole expression unprotected.
#define MAX(a, b)     ((a) > (b) ? (a) : (b))

// The modern replacement: a static inline function. Typed, evaluates each
// argument exactly once, debuggable, and just as fast after optimisation.
static inline int max_int(int a, int b) { return a > b ? a : b; }

// Counts how many times it has been called, to expose double evaluation.
static int call_count = 0;
static int expensive(void) { call_count++; return 10; }

// Returns the part of a path after the last '/', so output does not depend
// on the directory you compiled from.
static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void step1_object_like(void)
{
    printf("\n=== STEP 1: Object-like Macros vs const vs enum ===\n");
    char buffer[BUFFER_SIZE];                       // Macro: fine as an array size.
    int len = snprintf(buffer, sizeof buffer, "max_users=%d, MAX_RETRIES=%d",
                       max_users, MAX_RETRIES);     // The const and the enum in use.
    printf("BUFFER_SIZE=%d (sizeof buffer=%zu)\n", BUFFER_SIZE, sizeof buffer);
    printf("formatted %d chars into it: %s\n", len, buffer);
}

static void step2_function_like(void)
{
    printf("\n=== STEP 2: Function-like Macros and the Parentheses Rule ===\n");
    // BAD_SQUARE(1 + 2) expands to: 1 + 2 * 1 + 2  ->  1 + 2 + 2 = 5
    printf("BAD_SQUARE(1 + 2) = %d   (expected 9!)\n", BAD_SQUARE(1 + 2));
    printf("SQUARE(1 + 2)     = %d\n", SQUARE(1 + 2));
    // 10 * BAD_DOUBLE(3) expands to: 10 * (3) + (3) = 33
    printf("10 * BAD_DOUBLE(3) = %d  (expected 60!)\n", 10 * BAD_DOUBLE(3));

    // -------------------------------------------------------------------------
    // DOUBLE EVALUATION: a macro argument is pasted wherever the parameter
    // appears, so side effects (++, function calls, I/O) happen MORE THAN ONCE.
    // MAX(i++, j) -> ((i++) > (j) ? (i++) : (j)): i is incremented twice.
    // (That one is well-defined because ?: has a sequence point, so we run it.)
    // Industrial Note: This is why modern codebases (the Linux kernel, SQLite)
    // replace function-like macros with `static inline` functions wherever
    // possible: arguments are evaluated once, types are checked, and debuggers
    // can step into them. Keep macros for what functions cannot do (#, ##,
    // __FILE__/__LINE__ capture, generating code from lists).
    // -------------------------------------------------------------------------
    int i = 5, j = 3;
    int m = MAX(i++, j);
    printf("MAX(i++, j) with i=5,j=3 -> result %d, and i is now %d (incremented twice)\n", m, i);

    call_count = 0;
    int big = MAX(expensive(), 3);                  // expensive() runs twice.
    printf("MAX(expensive(), 3) = %d, expensive() was called %d times\n", big, call_count);
    call_count = 0;
    big = max_int(expensive(), 3);                  // A function evaluates args once.
    printf("max_int(expensive(), 3) = %d, called %d time\n", big, call_count);

    // SQUARE(i++) would expand to ((i++) * (i++)): two unsequenced
    // modifications of i in one expression = UNDEFINED BEHAVIOUR. Never run.
#if 0
    int k = 2;
    int sq = SQUARE(k++);       // UB: compiler may produce 4, 6, 9 or anything.
#endif
}

// -----------------------------------------------------------------------------
// MULTI-STATEMENT MACROS: the do { ... } while (0) idiom
// A macro that expands to several statements must behave like ONE statement
// that still requires a trailing semicolon. do/while(0) is exactly that: the
// loop body runs once and the compiler optimises the loop away completely.
// -----------------------------------------------------------------------------
#define BAD_SWAP(type, a, b)  { type tmp_ = (a); (a) = (b); (b) = tmp_; }
#define SWAP(type, a, b)      do { type tmp_ = (a); (a) = (b); (b) = tmp_; } while (0)

static void step3_do_while_zero(void)
{
    printf("\n=== STEP 3: Multi-statement Macros and do { } while (0) ===\n");
    int a = 1, b = 2;
    if (a < b)
        SWAP(int, a, b);                // Expands to ONE statement; the ';' fits.
    else
        puts("never printed");
    printf("after SWAP: a=%d b=%d\n", a, b);

    // With BAD_SWAP the code below does not even compile:
    //   if (a < b) { ...swap... } ; else ...
    // The ';' after the braces ends the if statement, leaving a dangling
    // `else` with no `if`: "error: 'else' without a previous 'if'".
#if 0
    if (a < b)
        BAD_SWAP(int, a, b);
    else
        puts("syntax error");
#endif
}

// -----------------------------------------------------------------------------
// STRINGIFICATION (#) and TOKEN PASTING (##)
//   #param     turns the argument's tokens into a string literal.
//   a ## b     glues two tokens into one new token (an identifier, usually).
// To stringify the VALUE of a macro you need two levels, because # applies
// before the argument is macro-expanded, while a plain parameter is expanded
// first when it is passed on to another macro.
// -----------------------------------------------------------------------------
#define STR(x)      #x
#define XSTR(x)     STR(x)                       // Expand x first, then stringify.
#define PRINT_INT(expr) printf("%-22s = %d\n", #expr, (expr))

// Token pasting generates a family of functions from one template.
#define DEFINE_SCALER(factor) \
    static int scale_by_##factor(int v) { return v * (factor); }   // '\' continues a line.
DEFINE_SCALER(2)                                 // Defines scale_by_2
DEFINE_SCALER(10)                                // Defines scale_by_10

static void step4_stringify_and_paste(void)
{
    printf("\n=== STEP 4: Stringification (#) and Token Pasting (##) ===\n");
    printf("STR(BUFFER_SIZE)  = \"%s\"   (the name)\n", STR(BUFFER_SIZE));
    printf("XSTR(BUFFER_SIZE) = \"%s\"           (the value)\n", XSTR(BUFFER_SIZE));
    PRINT_INT(SQUARE(4) + 1);                    // The expression text becomes the label.
    PRINT_INT(scale_by_2(21));
    PRINT_INT(scale_by_10(7));
}

// -----------------------------------------------------------------------------
// PREDEFINED MACROS and a VARIADIC LOG MACRO
// `...` in a macro's parameter list collects any number of arguments, which
// are pasted wherever __VA_ARGS__ appears. In C17 at least one argument must
// match the `...`, so LOG(fmt, ...) cannot be called as LOG("hello") under
// -Wpedantic. The GNU fix `, ##__VA_ARGS__` is a compiler extension (not ISO
// C) and C23 added __VA_OPT__. Portable trick: make the format string itself
// part of __VA_ARGS__, as below.
// -----------------------------------------------------------------------------
#define LOG(...) \
    (printf("[%s:%d %s] ", base_name(__FILE__), __LINE__, __func__), \
     printf(__VA_ARGS__), putchar('\n'))

static void step5_predefined_and_variadic(void)
{
    printf("\n=== STEP 5: Predefined Macros and Variadic Macros ===\n");
    printf("__FILE__ (base name) = %s\n", base_name(__FILE__)); // Path as passed to gcc.
    printf("__LINE__             = %d\n", __LINE__);            // Current source line.
    printf("__func__             = %s\n", __func__);            // Not a macro: a C99 identifier.
    printf("__STDC_VERSION__     = %ldL, __STDC_HOSTED__ = %d\n",
           (long)__STDC_VERSION__, __STDC_HOSTED__);            // Hosted = full stdlib available.
    // __DATE__ ("Mmm dd yyyy") and __TIME__ ("hh:mm:ss") change on every
    // build, which breaks reproducible builds, so we only show their length.
    printf("__DATE__ has %zu chars, __TIME__ has %zu chars\n",
           sizeof(__DATE__) - 1, sizeof(__TIME__) - 1);

    LOG("plain message, no extra arguments");
    LOG("user %s logged in after %d attempts", "neo", 2);
}

// -----------------------------------------------------------------------------
// CONDITIONAL COMPILATION
// #if / #ifdef / #ifndef / #elif / #else / #endif include or remove code
// BEFORE compilation. Removed code is never type-checked or compiled, so it
// costs nothing at runtime. `#if 0 ... #endif` is the standard way to disable
// a block (unlike /* */, it nests safely).
// Industrial Note: Every #if branch is a different program that must be
// built and tested. Keep platform switches in ONE file (e.g. platform.c) and
// make CI compile each configuration, or dead branches silently rot.
// -----------------------------------------------------------------------------
#ifndef DEBUG_LEVEL
#define DEBUG_LEVEL 1                 // Override with -DDEBUG_LEVEL=2
#endif

static void step6_conditional(void)
{
    printf("\n=== STEP 6: Conditional Compilation ===\n");
#ifdef DEBUG                          // Same as: #if defined(DEBUG)
    puts("DEBUG is defined: extra checks compiled in");
#else
    puts("DEBUG is not defined (compile with -DDEBUG to enable debug code)");
#endif

#if DEBUG_LEVEL >= 2
    puts("verbose tracing enabled (DEBUG_LEVEL >= 2)");
#elif DEBUG_LEVEL == 1
    puts("DEBUG_LEVEL == 1: normal logging");
#else
    puts("logging disabled");
#endif

    // Platform detection: compilers predefine macros describing the target.
#if defined(__linux__)
    puts("target OS: Linux");
#elif defined(_WIN32)
    puts("target OS: Windows");
#elif defined(__APPLE__) && defined(__MACH__)
    puts("target OS: macOS");
#else
    puts("target OS: unknown");
#endif

#if defined(__x86_64__) || defined(_M_X64)
    puts("target CPU: x86-64");
#elif defined(__aarch64__)
    puts("target CPU: ARM64");
#else
    puts("target CPU: other");
#endif
}

// -----------------------------------------------------------------------------
// INCLUDE GUARDS
// A header can be included many times in one translation unit (directly and
// via other headers). Defining the same struct twice is a compile error, so
// every header wraps itself in a guard:
//
//     // vector.h
//     #ifndef VECTOR_H          // First time: VECTOR_H is undefined...
//     #define VECTOR_H          // ...so define it and keep the contents.
//     struct Vector { ... };
//     void vector_push(struct Vector *v, int x);
//     #endif                    // Second time: everything is skipped.
//
// `#pragma once` at the top does the same in one line. It is not in the ISO
// standard, but gcc, clang and MSVC all support it. Lesson 17 uses guards.
// Industrial Note: Name guards after the project AND file (MYLIB_VECTOR_H),
// never with a leading underscore + capital (_VECTOR_H): such names are
// reserved for the compiler and C library, and a clash silently empties
// your header.
// Below we simulate including the same "header" twice, right in this file:
// -----------------------------------------------------------------------------
#ifndef FAKE_CONFIG_H
#define FAKE_CONFIG_H
struct Config { int verbose; int retries; };
#endif

#ifndef FAKE_CONFIG_H                 // The "second #include": skipped entirely,
#define FAKE_CONFIG_H                 // so struct Config is not redefined.
struct Config { int verbose; int retries; };
#endif

// -----------------------------------------------------------------------------
// X-MACROS: one list, many generated artefacts
// Problem: an enum and its name table must stay in sync. Add a member to one
// and forget the other, and you print the wrong name or read out of bounds.
// Solution: describe the data ONCE as a list of X(...) entries, then expand
// that list several times with different definitions of X.
// -----------------------------------------------------------------------------
#define COLOR_LIST(X)            \
    X(RED,    0xFF0000)          \
    X(GREEN,  0x00FF00)          \
    X(BLUE,   0x0000FF)          \
    X(ORANGE, 0xFFA500)

#define AS_ENUM(name, rgb)   COLOR_##name,
#define AS_STRING(name, rgb) #name,
#define AS_RGB(name, rgb)    rgb,

enum Color { COLOR_LIST(AS_ENUM) COLOR_COUNT };             // COLOR_RED, ..., COLOR_COUNT
static const char *const color_name[] = { COLOR_LIST(AS_STRING) };
static const unsigned color_rgb[]     = { COLOR_LIST(AS_RGB) };

#define ARRAY_LEN(arr) (sizeof(arr) / sizeof((arr)[0]))     // Only for true arrays!

// _Static_assert (C11) checks a constant expression at COMPILE time. If it is
// false, the build fails with your message: zero runtime cost.
_Static_assert(ARRAY_LEN(color_name) == COLOR_COUNT, "color names out of sync");
_Static_assert(sizeof(int) >= 4, "this program assumes int is at least 32 bits");
_Static_assert(sizeof(struct Config) == 2 * sizeof(int), "unexpected padding in Config");

static void step7_xmacros_and_static_assert(void)
{
    printf("\n=== STEP 7: Include Guards, X-Macros and _Static_assert ===\n");
    struct Config cfg = { .verbose = 1, .retries = MAX_RETRIES };
    printf("struct Config defined once despite two 'includes': verbose=%d retries=%d\n",
           cfg.verbose, cfg.retries);
    for (int c = 0; c < COLOR_COUNT; c++) {
        printf("color %d: %-6s = #%06X\n", c, color_name[c], color_rgb[c]);
    }
    puts("_Static_assert checks passed (otherwise this would not have compiled)");
}

// -----------------------------------------------------------------------------
// _Generic (C11): compile-time selection by TYPE
// _Generic(expr, type1: result1, type2: result2, default: result) picks one
// result based on the type of expr. It is how <tgmath.h> makes sqrt() work
// for float, double and long double. The expression itself is NOT evaluated.
// -----------------------------------------------------------------------------
#define TYPE_NAME(x) _Generic((x),  \
    int: "int", long: "long", double: "double", float: "float", \
    char *: "char *", const char *: "const char *", default: "other")

static inline int    abs_int(int v)       { return v < 0 ? -v : v; }
static inline long   abs_long(long v)     { return v < 0 ? -v : v; }
static inline double abs_double(double v) { return v < 0 ? -v : v; }
#define ABS(x) _Generic((x), int: abs_int, long: abs_long, double: abs_double)(x)

static void step8_generic_and_undef(void)
{
    printf("\n=== STEP 8: _Generic and #undef ===\n");
    printf("TYPE_NAME(42)    = %s\n", TYPE_NAME(42));
    printf("TYPE_NAME(42L)   = %s\n", TYPE_NAME(42L));
    printf("TYPE_NAME(4.2)   = %s\n", TYPE_NAME(4.2));
    printf("TYPE_NAME(4.2f)  = %s\n", TYPE_NAME(4.2f));
    printf("TYPE_NAME('A')   = %s   (surprise: character constants are int in C)\n", TYPE_NAME('A'));
    printf("TYPE_NAME(\"hi\")  = %s\n", TYPE_NAME("hi"));
    printf("ABS(-7)=%d  ABS(-7L)=%ld  ABS(-2.5)=%.1f\n", ABS(-7), ABS(-7L), ABS(-2.5));

    // #undef removes a macro definition; after it, the name is free again.
#define GREETING "hello"
    printf("GREETING before #undef: %s\n", GREETING);
#undef GREETING
#define GREETING "goodbye"            // Redefining without #undef first is invalid
    printf("GREETING after  #undef: %s\n", GREETING); // (unless the text is identical).
#undef GREETING
}

int main(void)
{
    step1_object_like();
    step2_function_like();
    step3_do_while_zero();
    step4_stringify_and_paste();
    step5_predefined_and_variadic();
    step6_conditional();
    step7_xmacros_and_static_assert();
    step8_generic_and_undef();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Run `gcc -std=c17 -E` on this file and find what LOG(...) became.
// 2. Add X(PURPLE, 0x800080) to COLOR_LIST: enum, names and RGB values all
//    update together. Then change ARRAY_LEN's check to fail on purpose.
// 3. Build with -DBUFFER_SIZE=8 and read the #error message.
// 4. Build with -DDEBUG -DDEBUG_LEVEL=2 and compare the output.
// -----------------------------------------------------------------------------
