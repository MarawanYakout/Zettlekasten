// -----------------------------------------------------------------------------
// 19_cpp23_expected_and_print.cpp - A Look at C++23
//
// REQUIRES: -std=c++23   (every other lesson in this course is C++20)
//           Tested with g++ 16 and clang++ 23 on libstdc++. You need at least
//           GCC 14 / Clang 19 for <print>, <generator>, std::ranges::to.
//
// Concept: std::print / std::println, std::expected<T, E> and its monadic
//          operations, monadic std::optional, "deducing this" (explicit object
//          parameters), new range views (enumerate, zip, chunk, slide),
//          std::ranges::to and fold_left, coroutines through std::generator,
//          the multidimensional subscript operator and std::mdspan,
//          std::flat_map, and small additions (to_underlying, uz, contains).
// Use Case: C++23 polishes everyday code: printing without iostream noise,
//          returning errors as values without exceptions, and expressing data
//          pipelines and lazy sequences directly.
//
// Build:   g++ -std=c++23 -Wall -Wextra -Wpedantic -O2 -g src/19_cpp23_expected_and_print.cpp -o 19_cpp23
// Run:     ./19_cpp23
// -----------------------------------------------------------------------------

#include <algorithm>    // std::ranges::fold_left (C++23).
#include <array>        // std::array.
#include <charconv>     // std::from_chars.
#include <cstddef>      // std::size_t.
#include <expected>     // std::expected, std::unexpected (C++23).
#include <flat_map>     // std::flat_map (C++23).
#include <format>       // std::format.
#include <functional>   // std::plus.
#include <generator>    // std::generator (C++23).
#include <mdspan>       // std::mdspan, std::extents (C++23).
#include <optional>     // std::optional.
#include <print>        // std::print, std::println (C++23).
#include <ranges>       // views::enumerate, zip, chunk, slide; ranges::to.
#include <string>       // std::string.
#include <string_view>  // std::string_view.
#include <type_traits>  // std::is_same_v.
#include <utility>      // std::to_underlying, std::exchange, std::unreachable.
#include <vector>       // std::vector.

// -----------------------------------------------------------------------------
// STEP 2: std::expected<T, E> - "a T, or the reason why not"
// Like std::optional, but the empty state carries an ERROR VALUE of type E.
// Errors become part of the function's signature and must be handled
// explicitly; nothing is thrown, so it suits -fno-exceptions code bases and
// hot paths where failure is common (parsing untrusted input).
// -----------------------------------------------------------------------------
enum class ParseError { Empty, NotANumber, OutOfRange };

std::string_view to_text(ParseError e)
{
    switch (e) {
        case ParseError::Empty:      return "empty input";
        case ParseError::NotANumber: return "not a number";
        case ParseError::OutOfRange: return "out of range";
    }
    std::unreachable();      // C++23: tells the optimizer this point is never reached.
}                            // (Actually reaching it would be undefined behaviour.)

std::expected<int, ParseError> parse_int(std::string_view text)
{
    if (text.empty()) {
        return std::unexpected{ParseError::Empty};      // The error path.
    }
    int value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec == std::errc::result_out_of_range) {
        return std::unexpected{ParseError::OutOfRange};
    }
    if (ec != std::errc{} || end != text.data() + text.size()) {
        return std::unexpected{ParseError::NotANumber};
    }
    return value;                                       // The success path: implicitly wrapped.
}

std::expected<int, ParseError> validate_port(int port)
{
    if (port < 1 || port > 65'535) {
        return std::unexpected{ParseError::OutOfRange};
    }
    return port;
}

// -----------------------------------------------------------------------------
// STEP 4: DEDUCING THIS (explicit object parameter)
// A member function may name its object parameter explicitly: `this Self&& self`.
// Self is deduced as T&, const T&, T&&... so ONE template replaces the usual
// const / non-const (and & / &&) overload pairs.
// -----------------------------------------------------------------------------
class Settings {
public:
    // One function instead of two: Self is deduced from the object it is
    // called on, so this returns int& for a non-const Settings and const int&
    // for a const one. Previously you had to write both overloads by hand.
    template <typename Self>
    auto&& timeout(this Self&& self) { return std::forward<Self>(self).timeout_; }
private:
    int timeout_ = 30;
};

// -----------------------------------------------------------------------------
// STEP 6: COROUTINES WITH std::generator
// A COROUTINE is a function that can SUSPEND in the middle (co_yield, co_await)
// and later RESUME where it left off, with all its locals intact. The
// compiler moves those locals into a heap-allocated "coroutine frame".
// std::generator<T> (C++23) is a ready-made coroutine type that produces a
// LAZY sequence: each value is computed only when the consumer asks for it,
// so even an infinite sequence is fine.
// -----------------------------------------------------------------------------
std::generator<long long> fibonacci()
{
    long long a = 0;
    long long b = 1;
    while (true) {                                      // Infinite, but lazy.
        co_yield a;                                     // Hand out a value and suspend here.
        a = std::exchange(b, a + b);                    // Resumes here on the next request.
    }
}

std::generator<std::string_view> split_words(std::string_view text)
{
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find(' ', start);
        const std::size_t stop = (end == std::string_view::npos) ? text.size() : end;
        if (stop > start) { co_yield text.substr(start, stop - start); }
        start = stop + 1;
    }
}

// -----------------------------------------------------------------------------
// STEP 7: MULTIDIMENSIONAL SUBSCRIPT - operator[] with several arguments
// -----------------------------------------------------------------------------
class Grid {
public:
    int& operator[](std::size_t row, std::size_t col) { return cells_[row * 3 + col]; }
    int operator[](std::size_t row, std::size_t col) const { return cells_[row * 3 + col]; }
private:
    std::array<int, 9> cells_{};
};

enum class Level : unsigned char { Low = 1, High = 9 };

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: std::print and std::println
    // They use std::format syntax (lesson 18) and write straight to stdout.
    // Compared with std::cout: shorter, type-safe at compile time, usually
    // faster, and they print Unicode correctly even on Windows consoles.
    // C++23 can also format whole RANGES and tuples: println("{}", vec).
    // -------------------------------------------------------------------------
    std::println("--- STEP 1: print / println ---");
    std::println("  Hello from C++{}! pi is about {:.4f}", 23, 3.14159265);
    std::print("  print() adds no newline, ");
    std::println("println() does.");
    const std::vector<int> primes{2, 3, 5, 7, 11};
    std::println("  a whole vector: {}", primes);
    std::println("  a pair and a string: {} {:?}", std::pair{1, 2.5}, "quoted\tescaped");

    std::println("\n--- STEP 2: std::expected ---");
    for (std::string_view input : {"8080", "", "80x", "99999999999", "70000"}) {
        // Monadic chain: and_then runs only on success and may fail again;
        // transform maps a successful value; errors flow through untouched.
        const auto result = parse_int(input)
                                .and_then(validate_port)
                                .transform([](int port) { return std::format("port {} ok", port); });
        if (result) {
            std::println("  {:>13} -> {}", std::format("\"{}\"", input), *result);
        } else {
            std::println("  {:>13} -> error: {}", std::format("\"{}\"", input), to_text(result.error()));
        }
    }
    std::println("  value_or on failure: {}", parse_int("oops").value_or(-1));

    std::println("\n--- STEP 3: monadic std::optional ---");
    const std::optional<int> maybe = 20;
    const std::optional<int> nothing;
    auto half_if_even = [](int x) -> std::optional<int> {
        return x % 2 == 0 ? std::optional{x / 2} : std::nullopt;
    };
    std::println("  20 -> and_then(half) -> transform(+1) = {}",
                 maybe.and_then(half_if_even).transform([](int x) { return x + 1; }).value_or(-1));
    std::println("  empty -> or_else(default 7) = {}",
                 nothing.or_else([] { return std::optional{7}; }).value());

    std::println("\n--- STEP 4: deducing this ---");
    Settings settings;
    settings.timeout() = 60;                            // Non-const object: gets int&, can assign.
    const Settings& frozen = settings;
    std::println("  timeout through a const reference: {}", frozen.timeout()); // const int&.
    // A RECURSIVE LAMBDA, previously impossible without std::function tricks:
    auto factorial = [](this auto self, int n) -> long long { return n <= 1 ? 1 : n * self(n - 1); };
    std::println("  recursive lambda: 15! = {}", factorial(15));

    std::println("\n--- STEP 5: new ranges tools ---");
    const std::vector<std::string> names{"ada", "bjarne", "grace", "linus", "margaret"};
    for (const auto [index, name] : names | std::views::enumerate) {   // (index, element) pairs.
        std::print("  {}:{}", index, name);
    }
    std::println("");
    const std::vector<int> scores{90, 85, 77, 92, 60};
    for (const auto& [name, score] : std::views::zip(names, scores)) { // Walk two ranges in lockstep.
        std::print("  {}={}", name, score);
    }
    std::println("");
    const auto chunks = scores | std::views::chunk(2) | std::ranges::to<std::vector<std::vector<int>>>();
    std::println("  chunk(2) materialized with ranges::to: {}", chunks);
    std::println("  slide(3) windows: {}", scores | std::views::slide(3));
    std::println("  fold_left sum: {}", std::ranges::fold_left(scores, 0, std::plus{}));
    const std::string motto = "zero overhead abstraction";
    std::println("  string::contains(\"overhead\"): {}", motto.contains("overhead"));

    std::println("\n--- STEP 6: std::generator (coroutines) ---");
    std::println("  first 12 Fibonacci numbers: {}",
                 fibonacci() | std::views::take(12) | std::ranges::to<std::vector>());
    std::print("  lazily split words:");
    for (std::string_view word : split_words("  coroutines  suspend and   resume ")) {
        std::print(" [{}]", word);
    }
    std::println("");

    std::println("\n--- STEP 7: multidimensional subscript and mdspan ---");
    Grid grid;
    grid[1, 2] = 7;                                     // C++23: a comma inside [] means two arguments.
    std::println("  grid[1, 2] = {}", grid[1, 2]);
    std::array<int, 6> storage{1, 2, 3, 4, 5, 6};
    std::mdspan matrix{storage.data(), 2, 3};           // A 2x3 VIEW over flat storage (no copy).
    std::println("  mdspan 2x3: rows={}, cols={}, matrix[1, 0]={}", matrix.extent(0), matrix.extent(1), matrix[1, 0]);

    std::println("\n--- STEP 8: small additions ---");
    std::flat_map<std::string, int> sorted_map{{"pear", 3}, {"apple", 5}}; // Sorted vectors, not a tree.
    std::println("  flat_map (cache-friendly sorted map): {}", sorted_map);
    std::println("  to_underlying(Level::High) = {}", std::to_underlying(Level::High));
    auto count = 10uz;                                  // `uz` suffix: a std::size_t literal.
    static_assert(std::is_same_v<decltype(count), std::size_t>);
    std::println("  10uz is a std::size_t: {}", count);
    std::println("  to_text(ParseError::Empty) = {}", to_text(ParseError::Empty));
    return 0;
}

// -----------------------------------------------------------------------------
// INDUSTRIAL NOTES
//  - std::expected vs exceptions: use expected when failure is a normal,
//    frequent outcome the immediate caller handles (parsing, validation);
//    exceptions when failure is rare and handled far up the stack.
//  - Check your toolchain before adopting C++23 in production: compiler and
//    standard-library support still varies between vendors and versions.
//  - Other C++23 features: std::stacktrace (link with -lstdc++exp on GCC),
//    `import std;` (needs module-aware build tooling), if consteval,
//    std::move_only_function, auto(x) decay-copy.
// -----------------------------------------------------------------------------
