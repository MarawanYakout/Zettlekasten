/* -----------------------------------------------------------------------------
 * 03_operators_and_expressions.c - How C Actually Computes
 *
 * Concept: Arithmetic, integer division and remainder, implicit conversions
 *          (integer promotion and the usual arithmetic conversions), casts,
 *          signed overflow (undefined) versus unsigned wraparound (defined),
 *          increment, compound assignment, logical operators with
 *          short-circuit evaluation, the ternary and comma operators,
 *          sizeof, and the precedence rules that trip up professionals.
 * Use Case: Every calculation in every program. Most security bugs in C
 *          (buffer size miscalculations, integer overflows in allocators)
 *          begin with a misunderstood expression from this lesson.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/03_operators_and_expressions.c -o 03_ops
 *   ./03_ops
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>     // printf
#include <stdlib.h>    // EXIT_SUCCESS
#include <limits.h>    // INT_MAX, INT_MIN, UINT_MAX
#include <stdint.h>    // uint8_t, int8_t
#include <stdbool.h>   // bool, true, false

// -----------------------------------------------------------------------------
// VOCABULARY
// An EXPRESSION is anything that produces a value: 3, x, x + 3, f(x) * 2.
// An OPERATOR combines operands: + - * / % = == && ...
// A STATEMENT is an expression (or declaration) followed by ';'.
// Every expression has a TYPE, and the type decides which CPU instructions
// the compiler emits: `add` for int, `addsd` for double, and so on.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 1: Arithmetic, Integer Division and Remainder
// -----------------------------------------------------------------------------
static void step1_arithmetic(void)
{
    printf("\n=== STEP 1: Arithmetic, Division and Remainder ===\n");

    int a = 17, b = 5;
    printf("%d + %d = %d\n", a, b, a + b);
    printf("%d - %d = %d\n", a, b, a - b);
    printf("%d * %d = %d\n", a, b, a * b);
    printf("%d / %d = %d   <- integer division DISCARDS the fraction\n", a, b, a / b);
    printf("%d %% %d = %d   <- remainder (modulo)\n", a, b, a % b);

    // Since C99, integer division truncates TOWARD ZERO, and the remainder
    // takes the sign of the LEFT operand. The identity
    //     (a / b) * b + (a % b) == a
    // always holds. Python behaves differently (it floors), a common
    // source of bugs when porting code.
    printf("-7 / 2 = %d, -7 %% 2 = %d\n", -7 / 2, -7 % 2);  // -3 and -1
    printf(" 7 / -2 = %d,  7 %% -2 = %d\n", 7 / -2, 7 % -2); // -3 and 1
    // Industrial Note: `n % 2 == 1` fails for negative odd numbers (they give
    // -1). Test oddness with `n % 2 != 0` instead.
    int neg_odd = -3;
    printf("-3 %% 2 == 1 ? %s;  -3 %% 2 != 0 ? %s\n",
           (neg_odd % 2 == 1) ? "yes" : "no", (neg_odd % 2 != 0) ? "yes" : "no");

    // Getting a fractional result requires at least one floating operand.
    printf("7 / 2 = %d, 7 / 2.0 = %.1f, (double)7 / 2 = %.1f\n", 7 / 2, 7 / 2.0, (double)7 / 2);

    // Division (or %) by zero is UNDEFINED BEHAVIOUR for integers: on x86-64
    // the `idiv` instruction raises a hardware exception and Linux kills the
    // process with SIGFPE. INT_MIN / -1 is also UB (the result, 2^31, does
    // not fit) and crashes the same way. Always validate divisors.
#if 0
    int zero = 0;
    printf("%d\n", 10 / zero);   // UB: crashes with "Floating point exception"
#endif
}

// -----------------------------------------------------------------------------
// STEP 2: Integer Promotion
// The CPU's arithmetic works on full registers, so C never does arithmetic
// directly on char or short: they are first PROMOTED to int.
// -----------------------------------------------------------------------------
static void step2_promotion(void)
{
    printf("\n=== STEP 2: Integer Promotion ===\n");

    signed char c1 = 100, c2 = 100;       // Each fits in a signed char (max 127)...
    int wide = c1 + c2;                   // ...but the sum is computed as int: 200.
    printf("signed char 100 + 100 = %d (computed in int, no overflow)\n", wide);
    printf("sizeof(c1) = %zu but sizeof(c1 + c2) = %zu\n", sizeof c1, sizeof(c1 + c2));

    uint8_t x = 200, y = 100;             // 8-bit unsigned values.
    int as_int = x + y;                   // Promoted to int: 300.
    uint8_t stored = (uint8_t)(x + y);    // Converting back keeps the low 8 bits: 300 - 256 = 44.
    printf("uint8_t 200 + 100 = %d as int, %d when stored back in a uint8_t\n",
           as_int, (int)stored);
    // We wrote the (uint8_t) cast explicitly to show the narrowing that C
    // would otherwise do silently. -Wconversion (not part of -Wall) would
    // flag the implicit version; many companies enable it for this reason.
}

// -----------------------------------------------------------------------------
// STEP 3: The Usual Arithmetic Conversions and the Signed/Unsigned Trap
// When a binary operator gets two different types, C converts both to a
// common type: roughly "the bigger one wins, and unsigned wins a tie".
//   int + double         -> double
//   int + long           -> long
//   int + unsigned int   -> unsigned int   <- the dangerous one
// -----------------------------------------------------------------------------
static void step3_conversions(void)
{
    printf("\n=== STEP 3: Usual Arithmetic Conversions ===\n");

    int i = 3;
    double d = 0.5;
    printf("int 3 + double 0.5 = %.1f (int converted to double)\n", i + d);

    // The trap: comparing a negative int with an unsigned int.
    int minus_one = -1;
    unsigned int one = 1u;
    // In `minus_one < one`, C would silently convert minus_one to unsigned,
    // turning -1 into 4294967295. We write that conversion out with a cast
    // so you can see exactly what the compiler does (gcc -Wextra's
    // -Wsign-compare warns about the implicit form).
    unsigned int converted = (unsigned int)minus_one;
    printf("(unsigned int)-1 = %u\n", converted);
    printf("so (-1 < 1u) evaluates to %d  <- false!\n", converted < one);

#if 0
    // The real-world shape of this bug:
    int index = -1;
    if (index < sizeof(buffer)) {      // sizeof yields size_t (unsigned)...
        buffer[index] = 0;             // ...so -1 becomes huge, the test fails
    }                                  // or worse, passes when it should not.
#endif
    // Industrial Note: Keep sizes and indexes in size_t, keep signed values
    // signed, and never mix them in a comparison without thinking. Treat
    // every -Wsign-compare warning as a real bug report.
}

// -----------------------------------------------------------------------------
// STEP 4: Explicit Casts, Truncation and Float-to-Int Conversion
// A cast `(type)expr` converts a value to another type on purpose.
// -----------------------------------------------------------------------------
static void step4_casts(void)
{
    printf("\n=== STEP 4: Casts and Truncation ===\n");

    double price = 3.99;
    printf("(int)3.99  = %d  (truncates toward zero, does NOT round)\n", (int)price);
    printf("(int)-3.99 = %d\n", (int)-price);

    // Rounding a non-negative value to the nearest integer by hand:
    printf("(int)(3.99 + 0.5) = %d  (manual rounding for positive values)\n", (int)(price + 0.5));
    // Real code uses lround() from <math.h>, which also handles negatives.

    // Out-of-range float -> int is UNDEFINED BEHAVIOUR, e.g. (int)1e20.
    // Check the range first: if (x >= INT_MIN && x <= INT_MAX) ...

    // Converting to an UNSIGNED type is always well defined: the value is
    // reduced modulo 2^N (keep the low N bits).
    printf("(unsigned char)300 = %d  (300 mod 256)\n", (int)(unsigned char)300);
    // Converting an out-of-range value to a SIGNED type is
    // implementation-defined; gcc and clang keep the low bits (two's complement).
    printf("(int8_t)200 = %d  (bit pattern 0xC8 read as signed)\n", (int)(int8_t)200);

    // Integer -> double is exact up to 2^53; larger values lose precision.
    long long huge = 9007199254740993LL;   // 2^53 + 1
    printf("(double)%lld = %.0f  (lost the last unit)\n", huge, (double)huge);
}

// -----------------------------------------------------------------------------
// FUNCTION: checked_add
// Purpose: Add two ints only if the mathematical result fits in an int.
//          Returns true and writes the sum through `out` on success.
// Why: Signed overflow is UNDEFINED. The check must happen BEFORE the
//      addition, because after it the damage is already done.
// -----------------------------------------------------------------------------
static bool checked_add(int a, int b, int *out)
{
    if (b > 0 && a > INT_MAX - b) return false;  // Would exceed INT_MAX.
    if (b < 0 && a < INT_MIN - b) return false;  // Would go below INT_MIN.
    *out = a + b;                                // Now provably safe.
    return true;
}

// -----------------------------------------------------------------------------
// STEP 5: Signed Overflow (UB) versus Unsigned Wraparound (Defined)
// -----------------------------------------------------------------------------
static void step5_overflow(void)
{
    printf("\n=== STEP 5: Signed Overflow vs Unsigned Wraparound ===\n");

    // UNSIGNED arithmetic is defined to wrap modulo 2^N. This is guaranteed
    // and is used deliberately in hash functions and checksums.
    unsigned int umax = UINT_MAX;
    printf("UINT_MAX + 1u = %u (wraps to zero)\n", umax + 1u);
    printf("0u - 1u       = %u (wraps to UINT_MAX)\n", 0u - 1u);

    // SIGNED overflow is UNDEFINED BEHAVIOUR. The optimizer assumes it never
    // happens. For example it may compile `if (x + 1 > x)` to `if (1)`,
    // deleting your overflow check entirely. Never "test for overflow" by
    // doing the overflow and looking at the result.
#if 0
    int big = INT_MAX;
    int boom = big + 1;          // UB: -fsanitize=undefined reports it at runtime
#endif

    int result = 0;
    if (checked_add(INT_MAX - 5, 3, &result)) {
        printf("checked_add(INT_MAX-5, 3) = %d\n", result);
    }
    if (!checked_add(INT_MAX, 1, &result)) {
        printf("checked_add(INT_MAX, 1) refused: would overflow\n");
    }
    // Industrial Note: gcc/clang offer __builtin_add_overflow, and C23 adds
    // the portable ckd_add() in <stdckdint.h>. In C17, write checks like
    // checked_add above. Compile tests with -fsanitize=undefined to catch
    // any overflow you missed.
}

// -----------------------------------------------------------------------------
// STEP 6: Increment, Decrement and Compound Assignment
// -----------------------------------------------------------------------------
static void step6_increment(void)
{
    printf("\n=== STEP 6: Increment and Compound Assignment ===\n");

    int i = 5;
    int post = i++;      // POST-increment: yields the OLD value (5), then i becomes 6.
    int pre = ++i;       // PRE-increment: i becomes 7 first, then yields 7.
    printf("post = %d, pre = %d, i = %d\n", post, pre, i);

    int x = 10;
    x += 5;  printf("x += 5  -> %d\n", x);   // Same as x = x + 5
    x -= 3;  printf("x -= 3  -> %d\n", x);
    x *= 2;  printf("x *= 2  -> %d\n", x);
    x /= 4;  printf("x /= 4  -> %d\n", x);   // Integer division: 24 / 4 = 6
    x %= 4;  printf("x %%= 4  -> %d\n", x);
    x = 3;
    x *= 2 + 1;          // The whole right side is evaluated first: x = x * (2 + 1)
    printf("x = 3; x *= 2 + 1 -> %d (not 7)\n", x);

    // Assignment is itself an expression whose value is the assigned value,
    // which is why chained assignment works (right to left).
    int p, q, r;
    p = q = r = 0;
    printf("p = q = r = 0 -> %d %d %d\n", p, q, r);

    // UNSEQUENCED modification: changing the same variable twice in one
    // expression without a sequence point is UNDEFINED BEHAVIOUR. gcc and
    // clang genuinely produce different answers for these lines.
#if 0
    int k = 1;
    k = k++ + 1;                  // UB: two writes to k, unsequenced
    printf("%d %d\n", k++, k++);  // UB: argument evaluation order unspecified
#endif
}

// -----------------------------------------------------------------------------
// FUNCTION: noisy_check
// Purpose: Return `value` and print a line, so we can SEE whether a
//          sub-expression of && or || was evaluated at all.
// -----------------------------------------------------------------------------
static bool noisy_check(const char *name, bool value)
{
    printf("    (evaluated %s -> %s)\n", name, value ? "true" : "false");
    return value;
}

// -----------------------------------------------------------------------------
// STEP 7: Relational and Logical Operators, Short-Circuit Evaluation
// Relational (< <= > >= == !=) and logical (&& || !) operators yield an
// int: 1 for true, 0 for false.
// -----------------------------------------------------------------------------
static void step7_logical(void)
{
    printf("\n=== STEP 7: Logical Operators and Short-Circuit ===\n");

    printf("(3 < 5) = %d, (3 == 5) = %d, !0 = %d, !7 = %d\n", 3 < 5, 3 == 5, !0, !7);

    // && stops at the first false operand; || stops at the first true one.
    // The right side is not "evaluated as false": it is NOT RUN AT ALL.
    printf("false && B:\n");
    bool r1 = noisy_check("A", false) && noisy_check("B", true);   // B is skipped
    printf("  result %d\n", r1);
    printf("true || B:\n");
    bool r2 = noisy_check("A", true) || noisy_check("B", false);   // B is skipped
    printf("  result %d\n", r2);
    printf("true && B:\n");
    bool r3 = noisy_check("A", true) && noisy_check("B", true);    // both run
    printf("  result %d\n", r3);

    // Industrial Note: Short-circuiting is a guarantee you can rely on. The
    // idiom `if (ptr != NULL && ptr->size > 0)` is safe precisely because
    // the dereference never runs when ptr is NULL. Same for
    // `if (divisor != 0 && total / divisor > 10)`.
    int divisor = 0, total = 100;
    if (divisor != 0 && total / divisor > 10) {
        printf("never printed\n");
    } else {
        printf("division safely skipped because divisor == 0\n");
    }
}

// -----------------------------------------------------------------------------
// STEP 8: Ternary, Comma and sizeof
// -----------------------------------------------------------------------------
static void step8_ternary_comma_sizeof(void)
{
    printf("\n=== STEP 8: Ternary, Comma and sizeof ===\n");

    // condition ? value_if_true : value_if_false  (an expression, not a statement)
    int temperature = 31;
    const char *label = (temperature > 30) ? "hot" : "mild";
    printf("%d degrees is %s\n", temperature, label);
    int a = 4, b = 9;
    int max = (a > b) ? a : b;            // The classic max idiom.
    printf("max(%d, %d) = %d\n", a, b, max);

    // The comma OPERATOR evaluates left to right and yields the last value.
    // (Not to be confused with the commas separating function arguments.)
    int m = 1, n = 2;
    int c = (m++, n++, m + n);            // m becomes 2, n becomes 3, c = 5
    printf("(m++, n++, m + n) = %d\n", c);
    // Its only common use is in for-loop headers: for (i = 0, j = n; ...).

    // sizeof is an OPERATOR evaluated at compile time. Its operand is NOT
    // executed: in `sizeof(k++)`, k is never incremented. (clang even warns
    // about it.) Parentheses are only required around type names.
    double arr[10];
    printf("sizeof arr = %zu, element count = %zu\n", sizeof arr, sizeof arr / sizeof arr[0]);
}

// -----------------------------------------------------------------------------
// STEP 9: Precedence Pitfalls
// C has 15 precedence levels. Nobody memorises them all; professionals add
// parentheses whenever there is the slightest doubt. A few famous traps:
// -----------------------------------------------------------------------------
static void step9_precedence(void)
{
    printf("\n=== STEP 9: Precedence Pitfalls ===\n");

    printf("2 + 3 * 4 = %d (multiplication binds tighter)\n", 2 + 3 * 4);

    // TRAP 1: == binds tighter than &. `flags & 0x4 == 0` means
    // `flags & (0x4 == 0)` = `flags & 0` = always 0. -Wparentheses warns.
    unsigned flags = 0x6;
#if 0
    if (flags & 0x4 == 0) { }             // Wrong: always false
#endif
    printf("(flags & 0x4) == 0 -> %d (bit 2 is set, so false)\n", (flags & 0x4) == 0);

    // TRAP 2: + binds tighter than <<, so `1 << 2 + 1` is 1 << 3 = 8, not 5.
    printf("(1 << 2) + 1 = %d, but 1 << (2 + 1) = %d\n", (1 << 2) + 1, 1 << (2 + 1));

    // TRAP 3: *p++ means *(p++): read the element, then advance the POINTER.
    // (*p)++ increments the ELEMENT instead. Pointers are lesson 07.
    int data[3] = {10, 20, 30};
    int *p = data;                        // p points at data[0]
    int v = *p++;                         // v = 10, p now points at data[1]
    printf("*p++ gave %d, p now points at %d\n", v, *p);
    (*p)++;                               // data[1] becomes 21
    printf("(*p)++ changed data[1] to %d\n", data[1]);

    // TRAP 4: Assignment has very low precedence: `x = y == z` stores the
    // comparison result (0 or 1) in x.
    int y = 5, z = 5;
    int x = y == z;
    printf("x = y == z stores %d\n", x);
}

// -----------------------------------------------------------------------------
// FUNCTION: main
// Purpose: Run every step in order.
// -----------------------------------------------------------------------------
int main(void)
{
    step1_arithmetic();
    step2_promotion();
    step3_conversions();
    step4_casts();
    step5_overflow();
    step6_increment();
    step7_logical();
    step8_ternary_comma_sizeof();
    step9_precedence();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Move `int boom = big + 1;` out of the #if 0 block, build with
//    -fsanitize=undefined and read the runtime report.
// 2. Write `int avg = (a + b) / 2;` for two large ints. Why can it overflow?
//    Rewrite it as `a + (b - a) / 2` (for a <= b) and explain why that is safe.
// 3. Predict, then print: 5 / 2 * 2.0 and 5 / 2.0 * 2.
// 4. Enable -Wconversion and rebuild this file with the casts removed from
//    STEP 2 and STEP 4. Read every warning.
// -----------------------------------------------------------------------------
