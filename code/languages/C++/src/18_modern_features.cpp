// -----------------------------------------------------------------------------
// 18_modern_features.cpp - The Everyday Toolkit of C++17 and C++20
//
// Concept: Structured bindings, std::tuple, std::variant + std::visit (with
//          the "overloaded" lambda idiom), std::span, if constexpr, std::format
//          (including a custom formatter), <bit> utilities, std::source_location,
//          `using enum`, constinit, and a map of other C++20 features.
// Use Case: These features replace older, error-prone idioms: unions with
//          manual tags, (pointer, length) parameter pairs, printf format
//          strings, SFINAE tricks and bit-twiddling macros. Modern code bases
//          use them daily.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/18_modern_features.cpp -o 18_modern
// Run:     ./18_modern
// -----------------------------------------------------------------------------

#include <array>            // std::array.
#include <bit>              // std::popcount, std::bit_width, std::has_single_bit, std::endian.
#include <cstdint>          // std::uint32_t.
#include <format>           // std::format, std::formatter (C++20).
#include <iostream>         // std::cout.
#include <map>              // std::map.
#include <numbers>          // std::numbers::pi.
#include <source_location>  // std::source_location (C++20).
#include <span>             // std::span (C++20).
#include <string>           // std::string.
#include <tuple>            // std::tuple, std::tie, std::get.
#include <type_traits>      // std::is_integral_v, std::is_floating_point_v.
#include <variant>          // std::variant, std::visit, std::holds_alternative, std::get_if.
#include <vector>           // std::vector.

// -----------------------------------------------------------------------------
// Types for the variant demo: three unrelated shapes, NO common base class.
// -----------------------------------------------------------------------------
struct Circle   { double radius; };
struct Rect     { double width, height; };
struct Triangle { double base, height; };
using Shape = std::variant<Circle, Rect, Triangle>;  // "Exactly one of these."

// The "overloaded" idiom: a struct that inherits operator() from several
// lambdas, giving one callable with an overload per type. (C++20 aggregate
// CTAD makes the old deduction guide unnecessary.)
template <typename... Lambdas>
struct overloaded : Lambdas... {
    using Lambdas::operator()...;
};

// -----------------------------------------------------------------------------
// A user type with a custom std::format formatter.
// -----------------------------------------------------------------------------
struct Point {
    int x;
    int y;
};

template <>
struct std::formatter<Point> {
    // parse() reads the format spec between ':' and '}'. We accept none, so
    // we return the position of the closing brace unchanged.
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }
    // format() writes the text to the output iterator and returns its new end.
    auto format(const Point& p, std::format_context& ctx) const
    {
        return std::format_to(ctx.out(), "({}, {})", p.x, p.y);
    }
};

// -----------------------------------------------------------------------------
// STEP 4: if constexpr - compile-time branching inside templates
// A normal `if` must compile in every branch for every T. With `if constexpr`
// the condition is evaluated at compile time and the false branches are
// DISCARDED for that instantiation, so `value.size()` is never compiled for
// an int. This replaces most tag dispatch and SFINAE tricks.
// -----------------------------------------------------------------------------
template <typename T>
std::string describe(const T& value)
{
    if constexpr (std::is_integral_v<T>) {
        return std::format("integer {} ({} bits set)", value,
                           std::popcount(static_cast<std::make_unsigned_t<T>>(value)));
    } else if constexpr (std::is_floating_point_v<T>) {
        return std::format("floating {:.3f}", value);
    } else if constexpr (requires { value.size(); }) {  // C++20: an inline requires-expression.
        return std::format("container/string with {} elements", value.size());
    } else {
        return "something else";
    }
}

// -----------------------------------------------------------------------------
// STEP 3: std::span - a non-owning view over CONTIGUOUS memory
// span<T> is {T* data; size_t size;}. It accepts C arrays, std::array,
// std::vector and other spans without copying, and it carries its length, so
// it replaces the bug-prone `f(int* ptr, size_t len)` signature.
// span<const T> = read-only view; span<T> = may modify the elements.
// -----------------------------------------------------------------------------
double average(std::span<const int> values)
{
    if (values.empty()) { return 0.0; }
    long total = 0;
    for (int v : values) { total += v; }                 // Range-for works: it is a range.
    return static_cast<double>(total) / static_cast<double>(values.size());
}

void double_in_place(std::span<int> values)
{
    for (int& v : values) { v *= 2; }                    // Writes through to the original memory.
}

enum class Color { Red, Green, Blue };

std::string color_name(Color c)
{
    switch (c) {
        using enum Color;                                // C++20: no need to write Color:: below.
        case Red:   return "red";
        case Green: return "green";
        case Blue:  return "blue";
    }
    return "?";
}

// constinit (C++20): this global MUST be initialized at compile time (no
// hidden startup code, no "static initialization order fiasco"), yet unlike
// constexpr it may still be modified at runtime.
constinit int g_request_counter = 0;

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: Structured bindings (C++17)
    // Unpack an aggregate, array, pair or tuple into named variables in one
    // declaration. Use auto& to bind by reference (modifying the original).
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: structured bindings and tuples ---\n";
    const Point origin{3, 4};
    const auto [px, py] = origin;                        // Aggregate: binds to its members in order.
    std::cout << "  point -> x=" << px << " y=" << py << '\n';

    std::array<int, 3> rgb{255, 128, 0};
    auto& [r, g, b] = rgb;                               // References into the array.
    g = 64;                                              // Changes rgb[1].
    std::cout << "  rgb[1] after binding by reference: " << rgb[1] << " (r=" << r << ", b=" << b << ")\n";

    std::tuple<std::string, int, double> record{"widget", 3, 9.99};
    auto [item, qty, price] = record;
    std::cout << "  tuple -> " << item << " x" << qty << " @ " << price
              << ", std::get<1>(record) = " << std::get<1>(record) << '\n';

    std::map<std::string, int> ages{{"Ann", 31}, {"Ben", 27}};
    for (const auto& [name, age] : ages) {               // The most common use: map iteration.
        std::cout << "  " << name << " is " << age << '\n';
    }
    int a = 1, c = 2;
    std::tie(a, c) = std::tuple{c, a};                   // tie: assign INTO existing variables (a swap here).
    std::cout << "  after std::tie swap: a=" << a << " c=" << c << '\n';

    // -------------------------------------------------------------------------
    // STEP 2: std::variant + std::visit - a type-safe tagged union
    // A variant stores exactly ONE of its alternatives inline (no heap) plus
    // an index saying which. Accessing the wrong alternative is impossible:
    // std::get throws std::bad_variant_access, std::get_if returns nullptr,
    // and std::visit calls the right overload for whatever is stored.
    // Versus virtual functions (lesson 10): the set of types is CLOSED (fixed
    // at compile time) but the set of operations is OPEN (write a new visitor
    // any time), objects are values (no pointers, no heap), and a visitor
    // that forgets a case does not compile.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: variant and visit ---\n";
    const std::vector<Shape> shapes{Circle{1.0}, Rect{2.0, 3.0}, Triangle{4.0, 5.0}};
    const auto area = overloaded{
        [](const Circle& s)   { return std::numbers::pi * s.radius * s.radius; },
        [](const Rect& s)     { return s.width * s.height; },
        [](const Triangle& s) { return 0.5 * s.base * s.height; },
    };
    for (const Shape& s : shapes) {
        std::cout << std::format("  alternative #{} has area {:.2f}\n", s.index(), std::visit(area, s));
    }
    Shape current = Rect{1.0, 1.0};
    std::cout << "  holds Rect? " << std::boolalpha << std::holds_alternative<Rect>(current) << '\n';
    current = Circle{2.0};                               // Assigning switches the active alternative.
    if (const Circle* circle = std::get_if<Circle>(&current)) {
        std::cout << "  now a Circle with radius " << circle->radius << '\n';
    }
    try {
        [[maybe_unused]] const Rect& wrong = std::get<Rect>(current);
    } catch (const std::bad_variant_access&) {
        std::cout << "  std::get<Rect> on a Circle threw std::bad_variant_access\n";
    }
    std::cout << "  sizeof(Shape) = " << sizeof(Shape) << " (largest alternative 16 + index, padded)\n";

    std::cout << "\n--- STEP 3: std::span ---\n";
    int c_array[] = {1, 2, 3, 4};
    std::array<int, 3> std_array{10, 20, 30};
    std::vector<int> vec{5, 5, 5, 5, 6};
    std::cout << "  average(C array)   = " << average(c_array) << '\n';
    std::cout << "  average(std::array)= " << average(std_array) << '\n';
    std::cout << "  average(vector)    = " << average(vec) << '\n';
    std::span<int> whole{vec};
    std::cout << "  average(last 2 via subspan) = " << average(whole.subspan(3)) << '\n';
    double_in_place(whole.first(2));                     // Modify only the first two elements.
    std::cout << "  vec after double_in_place(first 2):";
    for (int v : vec) { std::cout << ' ' << v; }
    std::cout << '\n';
    std::cout << "  sizeof(span<int>) = " << sizeof(std::span<int>)
              << ", sizeof(span<int, 3>) = " << sizeof(std::span<int, 3>)
              << " (a static extent stores no size)\n";

    std::cout << "\n--- STEP 4: if constexpr ---\n";
    std::cout << "  " << describe(255) << '\n';
    std::cout << "  " << describe(2.71828) << '\n';
    std::cout << "  " << describe(std::string{"hello"}) << '\n';
    std::cout << "  " << describe(origin) << '\n';

    // -------------------------------------------------------------------------
    // STEP 5: std::format (C++20) - type-safe, fast, Python-style formatting
    // "{}" placeholders are filled from the arguments; the format string is
    // checked AT COMPILE TIME, so "{:d}" with a string argument does not even
    // compile (printf would just print garbage). Spec: {index:fill align width .precision type}
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: std::format ---\n";
    std::cout << std::format("  [{}] [{}] [{}]\n", 42, "text", 3.5);
    std::cout << std::format("  [{:>8}] [{:<8}] [{:^8}] [{:*^8}]\n", "right", "left", "mid", "fill");
    std::cout << std::format("  [{:.3f}] [{:10.2f}] [{:+}] [{:e}]\n", std::numbers::pi, 2.5, 7, 12345.678);
    std::cout << std::format("  hex {:#x}, binary {:#010b}, octal {:o}, char {:c}\n", 255, 5, 8, 65);
    std::cout << std::format("  positional: {1} before {0}, then {1} again\n", "zero", "one");
    std::cout << std::format("  custom formatter: origin = {}\n", origin);
    const std::string table_row = std::format("{:<10}|{:>6}|{:>8.2f}", "bolts", 120, 0.35);
    std::cout << "  " << table_row << "  (length " << table_row.size() << ")\n";

    // -------------------------------------------------------------------------
    // STEP 6: <bit> - portable bit manipulation (C++20)
    // These map to single CPU instructions (popcnt, lzcnt, rol) where available
    // and replace compiler-specific builtins like __builtin_popcount.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: <bit> ---\n";
    const std::uint32_t flags = 0b1011'0000;
    std::cout << "  popcount(0b10110000)   = " << std::popcount(flags) << '\n';
    std::cout << "  bit_width(1000)        = " << std::bit_width(1000u) << " (bits needed)\n";
    std::cout << "  has_single_bit(64)     = " << std::has_single_bit(64u) << " (power of two)\n";
    std::cout << "  bit_ceil(100)          = " << std::bit_ceil(100u) << '\n';
    std::cout << "  rotl(0x80000001, 1)    = " << std::format("{:#x}", std::rotl(0x8000'0001u, 1)) << '\n';
    std::cout << "  little-endian machine? " << (std::endian::native == std::endian::little) << '\n';
    const float f = 1.0f;
    std::cout << std::format("  bit_cast<uint32_t>(1.0f) = {:#010x} (IEEE-754 bits, no UB)\n",
                             std::bit_cast<std::uint32_t>(f));

    // -------------------------------------------------------------------------
    // STEP 7: Small conveniences
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: small conveniences ---\n";
    std::cout << "  using enum: " << color_name(Color::Green) << '\n';
    ++g_request_counter;
    std::cout << "  constinit global after ++: " << g_request_counter << '\n';
    const auto here = std::source_location::current();  // Replaces the __LINE__ / __FILE__ macros.
    std::cout << "  source_location: this statement is on line " << here.line() << '\n';
    return 0;
}

// -----------------------------------------------------------------------------
// OTHER C++20 FEATURES AND WHERE THIS COURSE COVERS THEM
//   Concepts and requires ................................ lesson 12
//   Ranges and views ..................................... lesson 15
//   Three-way comparison <=> and defaulted == ............ lesson 11
//   Designated initializers .............................. lesson 08
//   consteval / constexpr improvements ................... lesson 04
//   std::jthread, std::stop_token, std::latch ............ lesson 17
//   [[likely]] / [[unlikely]] ............................ lesson 03
//   Coroutines (co_await, co_yield, co_return) ........... lesson 19 (std::generator, C++23)
//   Modules (export module / import) ..................... need build-system support
//     (CMake 3.28+ with Ninja); `import std;` is C++23.
// -----------------------------------------------------------------------------
