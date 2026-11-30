/* -----------------------------------------------------------------------------
 * 02_variables_and_types.c - Naming Memory and Giving It Meaning
 *
 * Concept: Variables as named, typed regions of memory; the integer and
 *          floating-point type families; sizeof; the ranges defined in
 *          <limits.h>, <stdint.h> and <float.h>; literals; const and bool;
 *          and the printf format specifiers that print each type correctly.
 * Use Case: Choosing the right type is the first design decision in every
 *          program: file sizes, network packets, money, pixel colours and
 *          sensor readings all need a type with the right size and range.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/02_variables_and_types.c -o 02_types
 *   ./02_types
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>     // printf, snprintf
#include <stdlib.h>    // EXIT_SUCCESS
#include <limits.h>    // CHAR_BIT, INT_MAX, ... ranges of the basic integer types
#include <stdint.h>    // int8_t ... uint64_t, intptr_t, SIZE_MAX: exact-width types
#include <inttypes.h>  // PRId64, PRIu64, ...: printf specifiers for <stdint.h> types
#include <float.h>     // FLT_EPSILON, DBL_DIG, ...: properties of floating types
#include <stdbool.h>   // bool, true, false (C17 needs this header; C23 does not)
#include <stddef.h>    // size_t, ptrdiff_t
#include <math.h>      // fabs: absolute value of a double

// -----------------------------------------------------------------------------
// WHAT IS A VARIABLE?
// Memory (RAM) is one enormous array of bytes, each with a numeric address.
// A variable is a NAME the compiler attaches to a few of those bytes, plus a
// TYPE that says (a) how many bytes there are and (b) how to interpret the
// bit pattern stored in them. The bits 0x41 mean 65 as an integer and 'A'
// as a character: the type decides which.
//
// In the Assembly curriculum you picked a register size (al, ax, eax, rax)
// by hand. In C the compiler picks registers and stack slots for you, based
// on the types you declare.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 1: Declaration, Initialization and Assignment
// -----------------------------------------------------------------------------
static void step1_declaration(void)
{
    printf("\n=== STEP 1: Declaration, Initialization and Assignment ===\n");

    int apples;              // DECLARATION: reserve storage for an int named apples.
    apples = 5;              // ASSIGNMENT: store 5 into that storage later on.
    int pears = 7;           // INITIALIZATION: declare and give a value in one go.
    int total = apples + pears; // Variables can be initialised from expressions.

    printf("apples = %d, pears = %d, total = %d\n", apples, pears, total);

    // Industrial Note: A local variable that is declared but never assigned
    // holds an INDETERMINATE value: whatever bytes happened to be on the
    // stack. Reading it is undefined behaviour, and the optimizer is allowed
    // to assume it never happens, producing truly bizarre results. That is
    // why we never read one here. Always initialise at the point of
    // declaration; -Wall's -Wmaybe-uninitialized helps catch slips.
#if 0
    int garbage;             // Never assigned...
    printf("%d\n", garbage); // ...UNDEFINED BEHAVIOUR: do not do this.
#endif

    // Variables declared OUTSIDE any function (globals) or marked `static`
    // are different: they live for the whole program and are zero-initialised
    // automatically (they sit in the .bss section you saw in assembly).
    static int counter;      // Guaranteed to start at 0 by the standard.
    printf("static int with no initializer starts at %d\n", counter);
}

// -----------------------------------------------------------------------------
// STEP 2: The Integer Family and sizeof
// sizeof is an operator (not a function) that yields the size of a type or
// object in BYTES, as a value of type size_t. It is computed at compile time.
// The C standard only guarantees MINIMUM sizes:
//   char >= 8 bits, short >= 16, int >= 16, long >= 32, long long >= 64
// and sizeof(char) == 1 by definition.
// -----------------------------------------------------------------------------
static void step2_integer_sizes(void)
{
    printf("\n=== STEP 2: The Integer Family and sizeof ===\n");

    printf("CHAR_BIT (bits per byte)  = %d\n", CHAR_BIT);   // 8 on every modern machine
    printf("sizeof(char)              = %zu\n", sizeof(char)); // %zu prints a size_t
    printf("sizeof(short)             = %zu\n", sizeof(short));
    printf("sizeof(int)               = %zu\n", sizeof(int));
    printf("sizeof(long)              = %zu\n", sizeof(long));
    printf("sizeof(long long)         = %zu\n", sizeof(long long));
    printf("sizeof(void *)  (pointer) = %zu\n", sizeof(void *));

    // Industrial Note: `long` is 8 bytes on 64-bit Linux and macOS (the LP64
    // model) but only 4 bytes on 64-bit Windows (LLP64). Code that stores a
    // file offset or a pointer in a `long` breaks when ported. Use the exact
    // types from <stdint.h> (STEP 4) whenever the size really matters.

    // Every integer type has a signed version (negative and positive values,
    // stored in two's complement on all mainstream CPUs) and an `unsigned`
    // version (0 and positive only, but twice the positive range).
    unsigned int u = 4000000000u;  // Too big for a 32-bit signed int, fine unsigned.
    printf("unsigned int can hold     = %u\n", u);           // %u = unsigned decimal
}

// -----------------------------------------------------------------------------
// STEP 3: Ranges from <limits.h>
// Never hard-code "2147483647": use the named constant. It documents intent
// and stays correct on platforms with different sizes.
// -----------------------------------------------------------------------------
static void step3_limits(void)
{
    printf("\n=== STEP 3: Ranges from <limits.h> ===\n");

    printf("signed char : %d .. %d\n", SCHAR_MIN, SCHAR_MAX);
    printf("unsigned char: 0 .. %d\n", UCHAR_MAX);
    printf("short       : %d .. %d\n", SHRT_MIN, SHRT_MAX);
    printf("int         : %d .. %d\n", INT_MIN, INT_MAX);
    printf("unsigned int: 0 .. %u\n", UINT_MAX);
    printf("long        : %ld .. %ld\n", LONG_MIN, LONG_MAX);      // %ld for long
    printf("long long   : %lld .. %lld\n", LLONG_MIN, LLONG_MAX);  // %lld for long long
    printf("unsigned long long: 0 .. %llu\n", ULLONG_MAX);         // %llu unsigned

    // Two's complement explains the asymmetry: an 8-bit signed char spans
    // -128..127 because the pattern 0x80 means -128 and there is no +128.
    // Interview classic: abs(INT_MIN) cannot be represented, so it overflows.

    // `char` is special: whether plain `char` is signed or unsigned is
    // IMPLEMENTATION-DEFINED. It is signed on x86-64 Linux, unsigned on ARM
    // Linux. CHAR_MIN tells you which one you have.
    printf("plain char is %s on this platform (CHAR_MIN = %d)\n",
           CHAR_MIN < 0 ? "SIGNED" : "UNSIGNED", CHAR_MIN);
    // Industrial Note: When you handle raw bytes (files, network packets),
    // use `unsigned char` or `uint8_t` so that byte 0xFF means 255, never -1.
}

// -----------------------------------------------------------------------------
// STEP 4: Exact-Width Types from <stdint.h> and <inttypes.h>
// intN_t / uintN_t have EXACTLY N bits, no padding, two's complement.
// Use them for file formats, network protocols, hardware registers and any
// data that is shared between machines.
// -----------------------------------------------------------------------------
static void step4_stdint(void)
{
    printf("\n=== STEP 4: Exact-Width Types (<stdint.h>) ===\n");

    int8_t   i8  = INT8_MIN;           // -128: smallest 8-bit signed value
    uint8_t  u8  = UINT8_MAX;          // 255
    int16_t  i16 = INT16_MAX;          // 32767
    uint32_t u32 = UINT32_MAX;         // 4294967295
    int64_t  i64 = INT64_MIN;          // -9223372036854775808
    uint64_t u64 = UINT64_MAX;         // 18446744073709551615

    // int64_t is `long` on Linux but `long long` on Windows, so neither %ld
    // nor %lld is portable. <inttypes.h> provides macros that expand to the
    // right specifier string; string-literal concatenation glues them in.
    printf("int8_t   min = %" PRId8  "\n", i8);
    printf("uint8_t  max = %" PRIu8  "\n", u8);
    printf("int16_t  max = %" PRId16 "\n", i16);
    printf("uint32_t max = %" PRIu32 "\n", u32);
    printf("int64_t  min = %" PRId64 "\n", i64);
    printf("uint64_t max = %" PRIu64 "\n", u64);
    printf("uint32_t max in hex = 0x%" PRIX32 "\n", u32); // X = upper-case hex

    // size_t: the unsigned type of sizeof results and of array indexes/sizes.
    // It is as wide as the address space (64 bits here). Print with %zu.
    size_t n = sizeof(int64_t) * 4;
    printf("size_t n = %zu, SIZE_MAX = %zu\n", n, (size_t)SIZE_MAX);

    // intptr_t / uintptr_t: integers guaranteed wide enough to hold a pointer.
    // ptrdiff_t: the signed type of the difference between two pointers.
    printf("sizeof(intptr_t) = %zu, sizeof(ptrdiff_t) = %zu\n",
           sizeof(intptr_t), sizeof(ptrdiff_t));
}

// -----------------------------------------------------------------------------
// STEP 5: Characters Are Small Integers
// A char holds a number; ASCII is the table that maps numbers to symbols.
// -----------------------------------------------------------------------------
static void step5_characters(void)
{
    printf("\n=== STEP 5: Characters Are Small Integers ===\n");

    char letter = 'A';                         // Single quotes: a character constant.
    printf("'%c' is stored as %d (hex 0x%X)\n", letter, letter, (unsigned)letter);

    char next = (char)(letter + 1);            // Arithmetic on chars is arithmetic on numbers.
    printf("'A' + 1 = '%c'\n", next);

    int digit = '7' - '0';                     // Classic trick: digit character -> its value.
    printf("'7' - '0' = %d (digits are contiguous in every C character set)\n", digit);

    char lower = (char)(letter + ('a' - 'A')); // Upper -> lower case (ASCII only;
    printf("upper '%c' -> lower '%c'\n", letter, lower); // use <ctype.h> tolower in real code)

    // Surprise for most newcomers: in C a character constant has type int,
    // not char. (In C++ it is char.) This is why sizeof('A') is 4 here.
    printf("sizeof('A') = %zu but sizeof(char) = %zu\n", sizeof('A'), sizeof(char));
}

// -----------------------------------------------------------------------------
// STEP 6: Floating-Point Types and <float.h>
// float (usually 32-bit IEEE-754), double (64-bit), long double (80-bit x87
// extended on x86-64 Linux). They store a sign, an exponent and a binary
// fraction, so they cover a huge range but with LIMITED precision.
// -----------------------------------------------------------------------------
static void step6_floating(void)
{
    printf("\n=== STEP 6: Floating-Point Types (<float.h>) ===\n");

    printf("sizeof(float)=%zu  sizeof(double)=%zu  sizeof(long double)=%zu\n",
           sizeof(float), sizeof(double), sizeof(long double));
    // long double uses only 10 of its 16 bytes; the rest is padding that keeps
    // arrays of long double aligned to 16-byte boundaries for speed.
    printf("FLT_DIG = %d, DBL_DIG = %d (reliable decimal digits)\n", FLT_DIG, DBL_DIG);
    printf("FLT_EPSILON = %e (gap between 1.0f and the next float)\n", (double)FLT_EPSILON);
    printf("DBL_EPSILON = %e\n", DBL_EPSILON);
    printf("DBL_MAX     = %e\n", DBL_MAX);

    // 0.1 has no exact binary representation (just as 1/3 has no exact
    // decimal one), so the stored value is the nearest representable number.
    double a = 0.1, b = 0.2, sum = a + b;
    printf("0.1 + 0.2 = %.17f\n", sum);                     // Show 17 significant digits.
    printf("0.1 + 0.2 == 0.3 ? %s\n", (sum == 0.3) ? "true" : "false"); // false!

    // Correct approach: compare with a tolerance that fits your problem.
    double tolerance = 1e-9;
    bool close = fabs(sum - 0.3) < tolerance;
    printf("|sum - 0.3| < 1e-9 ? %s\n", close ? "true" : "false");

    // float has only ~7 decimal digits. 16777217 = 2^24 + 1 needs 25 bits.
    float big = 16777217.0f;                    // Silently rounded to 16777216.
    printf("16777217.0f is stored as %.1f\n", (double)big);

    // Industrial Note: NEVER store money in float/double: 0.10 cannot be
    // represented exactly and rounding errors accumulate over millions of
    // transactions. Store integer cents in an int64_t instead.
    int64_t price_cents = 1999;                 // $19.99 represented exactly.
    printf("price = $%" PRId64 ".%02" PRId64 "\n", price_cents / 100, price_cents % 100);

    long double precise = 1.0L / 3.0L;          // L suffix makes a long double literal.
    printf("1/3 as long double = %.20Lf\n", precise); // %Lf for long double
}

// -----------------------------------------------------------------------------
// STEP 7: Literals - Suffixes, Hex and the Octal Trap
// A literal's type is decided by its spelling, and that matters for overflow
// and for sizeof.
// -----------------------------------------------------------------------------
static void step7_literals(void)
{
    printf("\n=== STEP 7: Literals and Suffixes ===\n");

    printf("sizeof(42)   = %zu  (int)\n", sizeof(42));
    printf("sizeof(42u)  = %zu  (unsigned int)\n", sizeof(42u));
    printf("sizeof(42L)  = %zu  (long)\n", sizeof(42L));
    printf("sizeof(42LL) = %zu  (long long)\n", sizeof(42LL));
    printf("sizeof(1.5)  = %zu  (double: the default for decimals)\n", sizeof(1.5));
    printf("sizeof(1.5f) = %zu  (float)\n", sizeof(1.5f));

    int hex = 0xFF;         // 0x prefix = hexadecimal (base 16): 255
    int oct = 010;          // A leading 0 means OCTAL (base 8): this is 8, not 10!
    printf("0xFF = %d, 010 = %d  <- the octal trap\n", hex, oct);
    // Industrial Note: Never pad decimal numbers with leading zeros in C
    // source (e.g. a table of area codes). Octal is still useful for Unix
    // permissions: 0755 means rwxr-xr-x.

    double sci = 6.022e23;  // Scientific notation: 6.022 x 10^23
    printf("6.022e23 = %g\n", sci);

    long long big = 1LL << 40;          // The suffix makes the shift happen in 64 bits.
    printf("1LL << 40 = %lld\n", big);  // Plain 1 << 40 would overflow a 32-bit int (UB).
}

// -----------------------------------------------------------------------------
// STEP 8: const and bool
// -----------------------------------------------------------------------------
static void step8_const_and_bool(void)
{
    printf("\n=== STEP 8: const and bool ===\n");

    const double PI = 3.14159265358979;  // const: the compiler rejects any write.
    // PI = 3.0;                         // error: assignment of read-only variable
    printf("PI = %.5f\n", PI);
    // Industrial Note: Mark everything const that should not change. It
    // documents intent, lets the compiler place data in read-only memory and
    // catches accidental writes at compile time instead of in production.

    // C17 has a built-in type _Bool; <stdbool.h> gives it the friendly names
    // bool, true (1) and false (0). Any non-zero value converted to bool
    // becomes exactly 1.
    bool is_ready = true;
    bool from_number = (bool)42;          // Non-zero -> true (1)
    printf("is_ready = %d, (bool)42 = %d, sizeof(bool) = %zu\n",
           is_ready, from_number, sizeof(bool));
}

// -----------------------------------------------------------------------------
// STEP 9: The printf Format Specifier Table
// Format: %[flags][width][.precision][length]conversion
// -----------------------------------------------------------------------------
static void step9_format_specifiers(void)
{
    printf("\n=== STEP 9: Format Specifiers ===\n");

    int    n = 255;
    double x = 3.14159;
    printf("%%d   int decimal      -> [%d]\n", -n);
    printf("%%u   unsigned         -> [%u]\n", (unsigned)n);
    printf("%%ld  long             -> [%ld]\n", 1234567890123L);
    printf("%%lld long long        -> [%lld]\n", -1234567890123LL);
    printf("%%zu  size_t           -> [%zu]\n", sizeof(double));
    printf("%%x   hex lower        -> [%x]\n", (unsigned)n);
    printf("%%X   hex upper        -> [%X]\n", (unsigned)n);
    printf("%%#x  hex with 0x      -> [%#x]\n", (unsigned)n);
    printf("%%o   octal            -> [%o]\n", (unsigned)n);
    printf("%%f   fixed (6 places) -> [%f]\n", x);
    printf("%%.2f 2 decimals       -> [%.2f]\n", x);
    printf("%%e   scientific       -> [%e]\n", x);
    printf("%%g   shortest form    -> [%g]\n", x);
    printf("%%c   character        -> [%c]\n", 'Z');
    printf("%%s   string           -> [%s]\n", "text");

    // Width, flags and precision:
    printf("%%5d  right-aligned    -> [%5d]\n", 42);
    printf("%%-5d left-aligned     -> [%-5d]\n", 42);
    printf("%%05d zero-padded      -> [%05d]\n", 42);
    printf("%%+d  force sign       -> [%+d]\n", 42);
    printf("%%08.3f               -> [%08.3f]\n", x);   // width 8, 3 decimals, 0-padded
    printf("%%-10s               -> [%-10s]\n", "left");
    printf("%%10s                -> [%10s]\n", "right");
    printf("%%.3s  first 3 chars   -> [%.3s]\n", "abcdef"); // precision limits strings
    printf("%%*d  width from arg   -> [%*d]\n", 6, 42);     // * consumes an int argument

    // %p prints a pointer (an address); the argument must be a void *.
    // The value changes on every run because of ASLR (Address Space Layout
    // Randomization, a security feature), so we send it to stderr to keep
    // stdout reproducible. Pointers are covered in depth in lesson 07.
    fprintf(stderr, "[%%p example, differs every run] &n = %p\n", (void *)&n);

    // snprintf formats into a buffer instead of the screen. It never writes
    // more than the size you give it and returns the length the full text
    // WOULD have had, so comparing the result with the buffer size detects
    // truncation. (gcc's -Wformat-truncation even spots provable truncation
    // at compile time; lesson 08 explores this in depth.)
    char buf[32];
    int needed = snprintf(buf, sizeof buf, "id=%05d temp=%+.1f", 42, -3.25);
    if (needed < 0 || (size_t)needed >= sizeof buf) {   // Always check both cases.
        printf("snprintf failed or truncated\n");
    } else {
        printf("snprintf built \"%s\" (%d chars + 1 terminator byte)\n", buf, needed);
    }
    // Notice -3.25 printed as -3.2: -3.25 is exactly representable in binary,
    // so it is a true tie, and printf rounds ties to the EVEN digit (2).
}

// -----------------------------------------------------------------------------
// FUNCTION: main
// Purpose: Run every step in order.
// -----------------------------------------------------------------------------
int main(void)
{
    step1_declaration();
    step2_integer_sizes();
    step3_limits();
    step4_stdint();
    step5_characters();
    step6_floating();
    step7_literals();
    step8_const_and_bool();
    step9_format_specifiers();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Print a uint64_t with "%d" and read the -Wformat warning. Then fix it
//    with PRIu64.
// 2. Add `float f = 0.1f; double d = 0.1;` and print both with %.20f. Why
//    are they different?
// 3. Write a table of ages as {07, 08, 09}. Which line fails to compile, and
//    why? (Hint: STEP 7.)
// 4. Compute how many bytes an array of one million int32_t values needs,
//    store it in a size_t and print it with %zu.
// -----------------------------------------------------------------------------
