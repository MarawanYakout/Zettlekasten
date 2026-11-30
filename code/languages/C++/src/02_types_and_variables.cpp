// -----------------------------------------------------------------------------
// 02_types_and_variables.cpp - Naming Pieces of Memory
//
// Concept: Fundamental types, sizes and limits, literals, the many ways to
//          initialize a variable, brace initialization and narrowing, `auto`
//          type deduction, `const` versus `constexpr`, and implicit conversions.
// Use Case: Every value your program touches (a price, a pixel, a player's
//          health) lives in a variable. Choosing the right type decides how
//          much memory it uses, what range it can hold, and which bugs the
//          compiler can catch for you.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/02_types_and_variables.cpp -o 02_types
// Run:     ./02_types
// -----------------------------------------------------------------------------

#include <climits>     // CHAR_BIT: number of bits in a byte (8 on every modern CPU).
#include <cstddef>     // std::size_t: the unsigned type used for sizes and indexes.
#include <cstdint>     // Fixed-width integers: std::int32_t, std::uint64_t, ...
#include <iomanip>     // std::setprecision, std::boolalpha: stream formatting knobs.
#include <iostream>    // std::cout.
#include <limits>      // std::numeric_limits<T>: min/max/epsilon for any numeric type.
#include <type_traits> // std::is_same_v: compile-time questions about types.
#include <utility>     // std::cmp_less: C++20 safe signed/unsigned comparison.

// -----------------------------------------------------------------------------
// BACKGROUND: MEMORY, BYTES AND TYPES
// Your computer's RAM is one enormous array of bytes. Each byte holds 8 bits
// (0 or 1) and has a numeric address. A *variable* is a name the compiler
// attaches to a region of those bytes. A *type* tells the compiler:
//   1. how many bytes the region occupies          (sizeof),
//   2. how to interpret the bits                   (integer? float? character?),
//   3. which operations are allowed                (you cannot divide a string).
// The bits 01000001 are the integer 65 when read as an int and the letter 'A'
// when read as a char. The bits do not know their type; only the compiler does.
// -----------------------------------------------------------------------------

// A type alias gives an existing type a new, more meaningful name. It does
// not create a new type (Meters and Seconds are both just double), but it
// documents intent. `using` is the modern form of C's `typedef`.
using Meters  = double;
using Seconds = double;

// A namespace-scope constexpr constant: computed at compile time, has no
// runtime cost, and cannot be changed. Prefer it over C's #define macros,
// which are blind text substitution with no type and no scope.
constexpr double kSpeedOfLight = 299'792'458.0; // m/s. ' is a digit separator (C++14).

int main()
{
    std::cout << std::boolalpha;   // Print bools as true/false instead of 1/0.

    // -------------------------------------------------------------------------
    // STEP 1: Fundamental types and their sizes
    // The C++ standard only guarantees *minimum* sizes, so sizes can differ
    // between platforms. The values printed below are for x86_64 Linux,
    // which uses the "LP64" model: int is 32 bits, long and pointers 64 bits.
    // Industrial Note: On 64-bit Windows `long` is only 32 bits (LLP64). When
    // the exact width matters (file formats, network protocols, hashing) use
    // the fixed-width types from <cstdint> instead of int/long.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: sizes in bytes (1 byte = " << CHAR_BIT << " bits) ---\n";
    std::cout << "bool        " << sizeof(bool)        << '\n'; // Only needs 1 bit, but a byte is the smallest addressable unit.
    std::cout << "char        " << sizeof(char)        << '\n'; // Always exactly 1 by definition.
    std::cout << "short       " << sizeof(short)       << '\n'; // At least 16 bits.
    std::cout << "int         " << sizeof(int)         << '\n'; // The CPU's "natural" fast integer, at least 16 bits.
    std::cout << "long        " << sizeof(long)        << '\n'; // At least 32 bits.
    std::cout << "long long   " << sizeof(long long)   << '\n'; // At least 64 bits.
    std::cout << "float       " << sizeof(float)       << '\n'; // IEEE-754 single precision, ~7 decimal digits.
    std::cout << "double      " << sizeof(double)      << '\n'; // IEEE-754 double precision, ~15-16 digits. The default.
    std::cout << "long double " << sizeof(long double) << '\n'; // x87 80-bit extended, padded to 16 bytes here.
    std::cout << "void*       " << sizeof(void*)       << '\n'; // A memory address: 64 bits on a 64-bit machine.
    std::cout << "int32_t     " << sizeof(std::int32_t) << " (exactly 32 bits everywhere)\n";
    std::cout << "size_t      " << sizeof(std::size_t)  << " (big enough to index any array)\n";

    // -------------------------------------------------------------------------
    // STEP 2: Ranges and the signed/unsigned distinction
    // A signed N-bit integer (two's complement, mandatory since C++20) holds
    // -2^(N-1) .. 2^(N-1)-1. An unsigned one holds 0 .. 2^N-1.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: ranges ---\n";
    std::cout << "int      : " << std::numeric_limits<int>::min() << " .. "
              << std::numeric_limits<int>::max() << '\n';
    std::cout << "unsigned : " << std::numeric_limits<unsigned>::min() << " .. "
              << std::numeric_limits<unsigned>::max() << '\n';
    std::cout << "int64_t  : " << std::numeric_limits<std::int64_t>::min() << " .. "
              << std::numeric_limits<std::int64_t>::max() << '\n';
    std::cout << "double max " << std::numeric_limits<double>::max()
              << ", epsilon " << std::numeric_limits<double>::epsilon() << '\n';

    // UNSIGNED overflow is well defined: arithmetic wraps around modulo 2^N,
    // exactly like a car odometer rolling from 999999 back to 000000.
    unsigned int odometer = std::numeric_limits<unsigned int>::max();
    odometer = odometer + 1;                  // Wraps to 0. Legal and predictable.
    std::cout << "UINT_MAX + 1 wraps to " << odometer << '\n';

    // SIGNED overflow is UNDEFINED BEHAVIOUR (UB). The standard places no
    // requirements on what happens: the optimizer is allowed to assume it
    // never occurs. For example it may turn `if (x + 1 > x)` into `if (true)`.
    // We therefore never execute it; it is shown only as a comment:
    //     int bad = std::numeric_limits<int>::max();
    //     bad = bad + 1;   // UB! -fsanitize=undefined reports this at runtime.
    // Industrial Note: Build tests with -fsanitize=undefined to catch this class
    // of bug, and use a wider type (int64_t) when values may grow large.

    // -------------------------------------------------------------------------
    // STEP 3: Literals - how you write values directly in code
    // The suffix and prefix of a literal decide its type.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: literals ---\n";
    std::cout << "decimal 42       = " << 42 << '\n';          // int.
    std::cout << "hex 0x2A         = " << 0x2A << '\n';        // Base 16, handy for bit masks and addresses.
    std::cout << "binary 0b101010  = " << 0b101010 << '\n';    // Base 2 (C++14).
    std::cout << "octal 052        = " << 052 << '\n';         // Base 8! A leading 0 is a classic trap: 052 != 52.
    std::cout << "1'000'000        = " << 1'000'000 << '\n';   // Digit separators are ignored by the compiler.
    std::cout << "42u, 42L, 42LL   : unsigned, long, long long\n";
    std::cout << "3.14f            = " << 3.14f << " (float)\n"; // Without f, 3.14 is a double.
    std::cout << "'A' as int       = " << static_cast<int>('A') << '\n'; // Characters are small integers (ASCII 65).
    std::cout << "'A' + 2 as char  = " << static_cast<char>('A' + 2) << '\n'; // 'C'.

    // -------------------------------------------------------------------------
    // STEP 4: Initialization - the many ways to give a variable its first value
    // C++ grew several syntaxes over 40 years. Modern code prefers braces {}.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 4: initialization ---\n";
    int copy_init = 10;      // Copy-initialization: inherited from C.
    int direct_init(20);     // Direct-initialization: constructor-call syntax.
    int brace_init{30};      // Brace (uniform/list) initialization, C++11: preferred.
    int value_init{};        // Empty braces = value-initialization = zero. Never garbage.
    std::cout << copy_init << ' ' << direct_init << ' ' << brace_init << ' ' << value_init << '\n';

    // DANGER: a local variable written as `int x;` is *uninitialized*. Its bytes
    // are whatever happened to be on the stack. Reading it is undefined
    // behaviour. Always initialize; `int x{};` costs nothing measurable.

    // -------------------------------------------------------------------------
    // STEP 5: Narrowing conversions and why braces protect you
    // A "narrowing" conversion can lose information: double -> int drops the
    // fraction, int64 -> int8 drops high bits. With = or (), C++ performs it
    // silently (inherited from C). With {}, it is a COMPILE ERROR.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: narrowing ---\n";
    double measured = 3.99;
    int truncated = static_cast<int>(measured); // Explicit: we *say* we want truncation.
    std::cout << "static_cast<int>(3.99) = " << truncated << " (truncates toward zero, no rounding)\n";
#if 0
    int oops{measured};      // ERROR: narrowing conversion from 'double' to 'int'.
    char small{300};         // ERROR: 300 does not fit in a char.
#endif
    // Industrial Note: Add -Wconversion to your warning flags in real projects;
    // it also flags silent narrowing written with =, such as `int n = measured;`.

    // -------------------------------------------------------------------------
    // STEP 6: auto - let the compiler deduce the type from the initializer
    // auto does NOT mean "dynamic type". The type is fixed at compile time,
    // exactly as if you had written it out. static_assert proves it: if a
    // static_assert condition is false, the program does not compile at all.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: auto ---\n";
    auto a = 42;             // int
    auto b = 42u;            // unsigned int
    auto c = 42.0;           // double
    auto d = 42.0f;          // float
    auto e = 'x';            // char
    auto f = a * c;          // int * double -> double (the int is converted first)
    static_assert(std::is_same_v<decltype(a), int>);
    static_assert(std::is_same_v<decltype(b), unsigned int>);
    static_assert(std::is_same_v<decltype(c), double>);
    static_assert(std::is_same_v<decltype(d), float>);
    static_assert(std::is_same_v<decltype(e), char>);
    static_assert(std::is_same_v<decltype(f), double>);
    std::cout << "a*c = " << f << " (all auto static_asserts passed at compile time)\n";

    // auto drops top-level const and references when copying:
    const int locked = 7;
    auto unlocked = locked;          // int, NOT const int: it is a fresh copy.
    unlocked += 1;                   // Allowed, because the copy is not const.
    static_assert(std::is_same_v<decltype(unlocked), int>);
    std::cout << "copy of a const via auto can change: " << unlocked << '\n';
    // Industrial Note: Use auto when the type is obvious from the right-hand
    // side or is long and noisy (iterators, lambdas). Spell the type out when
    // it carries meaning the reader needs (e.g. `std::int64_t total = 0;`).

    // -------------------------------------------------------------------------
    // STEP 7: const versus constexpr (and C++20's consteval / constinit)
    //   const      "I promise not to modify this after initialization."
    //              The value may be computed at runtime.
    //   constexpr  "This value is known at COMPILE time." Implies const.
    //              Usable as an array size, template argument, case label...
    //   consteval  (functions only) MUST be evaluated at compile time.
    //   constinit  a global/static that must be initialized at compile time,
    //              but may be modified later. Fixes the "static init order fiasco".
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: const vs constexpr ---\n";
    const int runtime_const = brace_init * 2;     // OK: runtime value, then frozen.
    constexpr int compile_time = 6 * 7;           // OK: the compiler computes 42.
    // constexpr int bad = brace_init * 2;        // ERROR: brace_init is not a constant expression.
    int lookup_table[compile_time / 6]{};         // Array size must be a constant: 7 elements.
    static_assert(compile_time == 42);            // Checked by the compiler, costs zero at runtime.
    std::cout << "runtime const = " << runtime_const
              << ", constexpr = " << compile_time
              << ", array length = " << sizeof(lookup_table) / sizeof(lookup_table[0]) << '\n';
    // runtime_const = 5;   // ERROR: assignment of read-only variable.

    Meters  distance = kSpeedOfLight * Seconds{1.0};  // Type aliases in action.
    std::cout << "light travels " << distance << " m in 1 s\n";

    // -------------------------------------------------------------------------
    // STEP 8: Integer and floating-point arithmetic pitfalls
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 8: arithmetic pitfalls ---\n";
    std::cout << "7 / 2   = " << 7 / 2 << " (integer division truncates)\n";
    std::cout << "7.0 / 2 = " << 7.0 / 2 << " (one double operand -> floating division)\n";
    std::cout << "-7 / 2  = " << -7 / 2 << ", -7 % 2 = " << -7 % 2 << " (truncation toward zero)\n";

    // Floating point stores binary fractions. 0.1 has no exact binary form,
    // just as 1/3 has no exact decimal form, so tiny rounding errors appear.
    double sum = 0.1 + 0.2;
    std::cout << std::setprecision(17) << "0.1 + 0.2 = " << sum << '\n';
    std::cout << "0.1 + 0.2 == 0.3 ? " << (sum == 0.3) << '\n';  // false!
    std::cout << std::setprecision(6);  // Restore the default precision.
    // Industrial Note: Never compare floats with ==. Compare with a tolerance
    // (|a - b| < epsilon scaled to the magnitude), and never store money in
    // floating point: use integer cents or a decimal library.

    // -------------------------------------------------------------------------
    // STEP 9: Implicit conversions and the signed/unsigned trap
    // In an expression mixing int and unsigned, the int is converted to
    // unsigned. -1 becomes 4294967295, so "-1 < 0u" is FALSE. Compilers warn
    // about this with -Wsign-compare (part of -Wall/-Wextra).
    // C++20 added std::cmp_less & friends, which compare mathematically.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 9: signed/unsigned ---\n";
    int minus_one = -1;
    unsigned zero = 0;
    std::cout << "-1 converted to unsigned = " << static_cast<unsigned>(minus_one) << '\n';
    std::cout << "std::cmp_less(-1, 0u)    = " << std::cmp_less(minus_one, zero) << '\n';
    // Small types are "promoted" to int before arithmetic:
    char c1 = 100, c2 = 100;
    auto promoted = c1 + c2;         // char + char -> int, so no overflow at 200.
    static_assert(std::is_same_v<decltype(promoted), int>);
    std::cout << "char(100) + char(100) = " << promoted << " (promoted to int)\n";

    // -------------------------------------------------------------------------
    // STEP 10: Scope and lifetime
    // A variable lives from its declaration to the closing brace of its block.
    // Its memory (on the stack) is reclaimed automatically at that brace.
    // (A `static` local variable is the exception: lesson 04 shows it.)
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 10: scope ---\n";
    int outer = 1;
    {
        int inner = outer + 1;       // inner can see outer...
        std::cout << "inner block sees outer=" << outer << ", inner=" << inner << '\n';
    }                                // ...and inner dies here.
    // std::cout << inner;           // ERROR: 'inner' was not declared in this scope.
    std::cout << "alignof(double) = " << alignof(double)
              << " (doubles must start at addresses divisible by 8)\n";

    return 0;
}
