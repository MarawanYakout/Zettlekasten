// -----------------------------------------------------------------------------
// 16_exceptions_and_error_handling.cpp - When Things Go Wrong
//
// Concept: Error-handling strategies, throw / try / catch, stack unwinding,
//          the standard exception hierarchy, custom exception types, catch
//          order and catching by reference, rethrowing, exceptions in
//          constructors, noexcept (specifier and operator), the exception
//          safety guarantees (no-throw, strong, basic), std::optional for
//          "no result", and assertions for programmer errors.
// Use Case: Files that do not exist, malformed network input, out-of-memory,
//          invalid user data. Robust software distinguishes expected failures
//          from bugs, never leaks resources while failing, and leaves data
//          in a consistent state.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/16_exceptions_and_error_handling.cpp -o 16_errors
// Run:     ./16_errors
// -----------------------------------------------------------------------------

#include <cassert>    // assert.
#include <iostream>   // std::cout.
#include <map>        // std::map.
#include <optional>   // std::optional, std::nullopt.
#include <stdexcept>  // std::runtime_error, std::invalid_argument, std::out_of_range, ...
#include <string>     // std::string, std::stoi.
#include <utility>    // std::move.
#include <vector>     // std::vector.

// -----------------------------------------------------------------------------
// BACKGROUND: FOUR KINDS OF "FAILURE" AND THE TOOL FOR EACH
//   1. "No result" is a normal outcome    -> std::optional<T>  (find a user by id)
//   2. Recoverable error with a reason   -> exceptions, or std::expected<T,E>
//                                           (C++23, lesson 19) / error codes
//   3. Programmer bug (broken invariant) -> assert / contracts: crash loudly
//   4. Unrecoverable (out of memory...)  -> exception (std::bad_alloc) or terminate
// HOW EXCEPTIONS WORK: `throw` creates an exception object and the runtime
// walks back up the call stack ("stack unwinding"), running the destructor of
// every local object on the way, until it finds a matching `catch`. With the
// "zero-cost" model used by g++/clang on Linux, the happy path costs nothing:
// the unwinding information lives in side tables (.eh_frame). Actually
// throwing is expensive (microseconds), so exceptions are for EXCEPTIONAL
// situations, never for ordinary control flow.
// -----------------------------------------------------------------------------

// RAII helper: its destructor runs on EVERY exit path - a normal return and
// stack unwinding alike - which the output below makes visible.
struct Guard {
    std::string name;
    ~Guard() { std::cout << "    ~Guard(" << name << ") cleaned up\n"; }
};

// -----------------------------------------------------------------------------
// STEP 1: A CUSTOM EXCEPTION TYPE
// Derive from a standard exception (usually std::runtime_error) so callers can
// catch it generically as std::exception, and add the data a handler needs.
// -----------------------------------------------------------------------------
class ParseError : public std::runtime_error {
public:
    ParseError(const std::string& message, int line)
        : std::runtime_error{message + " (line " + std::to_string(line) + ")"}, line_{line} {}
    int line() const noexcept { return line_; }
private:
    int line_;
};

int parse_positive(const std::string& text, int line)
{
    Guard g{"parse_positive"};                       // Destroyed whether we return or throw.
    int value = 0;
    try {
        value = std::stoi(text);                     // May throw std::invalid_argument / out_of_range.
    } catch (const std::invalid_argument&) {
        throw ParseError{"not a number: '" + text + "'", line}; // TRANSLATE to a domain error.
    }
    if (value <= 0) {
        throw std::domain_error{"value must be positive: " + text};
    }
    return value;
}

int load_config_value(const std::string& text)
{
    Guard g{"load_config_value"};
    return parse_positive(text, 7) * 2;              // No try here: errors pass straight through.
}

// -----------------------------------------------------------------------------
// STEP 4: EXCEPTIONS IN CONSTRUCTORS
// A constructor has no return value, so throwing is THE way to report that an
// object could not be created. If a constructor throws, the object never
// existed: its destructor does NOT run, but every member and base that was
// already fully constructed IS destroyed. This is why members should be RAII
// types: they clean up after a half-finished constructor automatically.
// -----------------------------------------------------------------------------
class Connection {
public:
    explicit Connection(const std::string& host)
        : log_{"log for " + host}                    // Fully built before the body runs.
    {
        if (host.empty()) {
            throw std::invalid_argument{"empty host name"};
        }
    }
    ~Connection() { std::cout << "    ~Connection (only for fully built objects)\n"; }
private:
    Guard log_;                                       // Destroyed even if the body throws.
};

// -----------------------------------------------------------------------------
// STEP 5: EXCEPTION SAFETY GUARANTEES (David Abrahams' classification)
//   No-throw : the operation never fails (destructors, swap, moves: noexcept).
//   Strong   : either it succeeds completely, or it fails and NOTHING changed
//              ("commit or rollback", like a database transaction).
//   Basic    : on failure no resources leak and the object is still valid,
//              but its contents may have changed.
//   None     : anything can happen. Unacceptable in professional code.
// The classic technique for the STRONG guarantee: do all the work that can
// fail on a COPY, then commit with operations that cannot fail (swap/move).
// -----------------------------------------------------------------------------
class Inventory {
public:
    // BASIC guarantee: items before the bad one stay added.
    void add_all_basic(const std::vector<std::pair<std::string, int>>& items)
    {
        for (const auto& [name, qty] : items) {
            validate(qty);                            // May throw halfway through.
            stock_[name] += qty;
        }
    }

    // STRONG guarantee: work on a copy, commit with a no-throw swap.
    void add_all_strong(const std::vector<std::pair<std::string, int>>& items)
    {
        std::map<std::string, int> draft = stock_;    // Copy (may throw: then nothing changed).
        for (const auto& [name, qty] : items) {
            validate(qty);
            draft[name] += qty;
        }
        stock_.swap(draft);                           // noexcept commit.
    }

    void print(const char* label) const
    {
        std::cout << "    " << label << ":";
        for (const auto& [name, qty] : stock_) { std::cout << ' ' << name << '=' << qty; }
        std::cout << '\n';
    }

private:
    static void validate(int qty)
    {
        if (qty <= 0) { throw std::invalid_argument{"quantity must be positive"}; }
    }
    std::map<std::string, int> stock_{{"bolts", 10}};
};

// -----------------------------------------------------------------------------
// STEP 6: noexcept
// `noexcept` promises a function never throws. If it throws anyway, the
// program calls std::terminate immediately (no unwinding to callers).
// Benefits: the optimizer drops unwinding paths, and library code chooses
// faster strategies (vector moves elements only if the move is noexcept,
// lesson 09). Destructors are implicitly noexcept.
// The noexcept OPERATOR asks the compiler at compile time: "can this throw?"
// -----------------------------------------------------------------------------
int safe_add(int a, int b) noexcept { return a + b; }
int risky(int a) { if (a < 0) { throw std::out_of_range{"negative"}; } return a; }

// -----------------------------------------------------------------------------
// STEP 7: std::optional - a value that may be absent
// optional<T> stores a T plus a bool, inline (no heap). It is the honest
// return type for lookups and parses where "nothing" is a normal outcome,
// replacing magic values like -1, nullptr or "".
// -----------------------------------------------------------------------------
std::optional<int> find_port(const std::map<std::string, int>& services, const std::string& name)
{
    if (auto it = services.find(name); it != services.end()) {
        return it->second;                            // Implicitly wraps the int.
    }
    return std::nullopt;                              // "No value".
}

int main()
{
    std::cout << "--- STEP 1/2: throw, unwinding, catch ---\n";
    for (const std::string input : {"21", "abc", "-5"}) {
        try {
            std::cout << "  input \"" << input << "\":\n";
            const int v = load_config_value(input);
            std::cout << "    success: " << v << '\n';
        }
        // -------------------------------------------------------------------------
        // STEP 2: Catch order and catching by reference
        // Handlers are tried top to bottom; the FIRST match wins, so list the
        // most specific types first. Always catch by const reference: catching
        // by value copies the exception and slices derived types (lesson 10).
        // -------------------------------------------------------------------------
        catch (const ParseError& e) {                 // Most specific first.
            std::cout << "    ParseError: " << e.what() << " -> line " << e.line() << '\n';
        } catch (const std::logic_error& e) {         // domain_error derives from logic_error.
            std::cout << "    logic_error family: " << e.what() << '\n';
        } catch (const std::exception& e) {           // Anything standard.
            std::cout << "    other std::exception: " << e.what() << '\n';
        } catch (...) {                               // Literally anything (even `throw 42;`).
            std::cout << "    unknown exception\n";
        }
    }

    // -------------------------------------------------------------------------
    // STEP 3: Rethrowing
    // `throw;` (with no operand) inside a catch block rethrows the ORIGINAL
    // exception object, preserving its dynamic type. `throw e;` would copy
    // (and slice) it. Typical use: log at one level, handle at another.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: rethrow ---\n";
    try {
        try {
            throw ParseError{"bad token", 3};
        } catch (const std::exception& e) {
            std::cout << "  inner handler logs: " << e.what() << ", then rethrows\n";
            throw;                                    // Same object, still a ParseError.
        }
    } catch (const ParseError& e) {
        std::cout << "  outer handler still sees a ParseError at line " << e.line() << '\n';
    }

    std::cout << "\n--- STEP 4: exceptions in constructors ---\n";
    try {
        Connection ok{"example.org"};
        std::cout << "  built a connection\n";
        Connection bad{""};                           // Throws from the constructor body.
        std::cout << "  never printed\n";
    } catch (const std::invalid_argument& e) {
        std::cout << "  construction failed: " << e.what() << '\n';
    }

    std::cout << "\n--- STEP 5: basic vs strong guarantee ---\n";
    const std::vector<std::pair<std::string, int>> batch{{"nuts", 5}, {"gears", -1}, {"rivets", 7}};
    Inventory basic;
    try { basic.add_all_basic(batch); } catch (const std::invalid_argument& e) {
        std::cout << "  basic failed (" << e.what() << ")\n";
    }
    basic.print("basic  state after failure (partially updated!)");
    Inventory strong;
    try { strong.add_all_strong(batch); } catch (const std::invalid_argument& e) {
        std::cout << "  strong failed (" << e.what() << ")\n";
    }
    strong.print("strong state after failure (unchanged)");

    std::cout << "\n--- STEP 6: noexcept ---\n";
    std::cout << std::boolalpha;
    std::cout << "  noexcept(safe_add(1, 2)) = " << noexcept(safe_add(1, 2)) << '\n';
    std::cout << "  noexcept(risky(1))       = " << noexcept(risky(1)) << '\n';
    std::cout << "  destructors are noexcept: " << noexcept(std::declval<Guard&>().~Guard()) << '\n';
    std::cout << "  safe_add(2, 3) = " << safe_add(2, 3) << ", risky(4) = " << risky(4) << '\n';

    std::cout << "\n--- STEP 7: std::optional ---\n";
    const std::map<std::string, int> services{{"http", 80}, {"ssh", 22}};
    for (const std::string name : {"ssh", "gopher"}) {
        const std::optional<int> port = find_port(services, name);
        if (port) {                                   // Or port.has_value().
            std::cout << "  " << name << " -> " << *port << '\n'; // * reads the value (unchecked).
        } else {
            std::cout << "  " << name << " -> not found, default " << port.value_or(-1) << '\n';
        }
    }
    try {
        [[maybe_unused]] const int p = find_port(services, "ftp").value(); // .value() is CHECKED.
    } catch (const std::bad_optional_access&) {
        std::cout << "  .value() on an empty optional threw std::bad_optional_access\n";
    }
    std::cout << "  sizeof(std::optional<int>) = " << sizeof(std::optional<int>)
              << " (int + bool flag + padding, no heap)\n";

    // -------------------------------------------------------------------------
    // STEP 8: Assertions - for BUGS, not for input errors
    // assert(cond) aborts the program with file/line if cond is false. It is
    // compiled out when NDEBUG is defined (typical in release builds), so it
    // must never contain side effects or validate external input.
    // static_assert is checked at compile time and costs nothing at runtime.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 8: assertions ---\n";
    const std::vector<int> sorted{1, 2, 3};
    assert(!sorted.empty() && "precondition: input must not be empty"); // String literal documents intent.
    static_assert(sizeof(int) >= 4, "this code assumes at least 32-bit int");
    std::cout << "  assert and static_assert passed\n";
    return 0;
}

// -----------------------------------------------------------------------------
// NEVER EXECUTED: what NOT to do
#if 0
struct BadDtor { ~BadDtor() { throw 1; } };  // Destructors are noexcept: this calls std::terminate.
void promise_broken() noexcept { throw std::runtime_error{"x"}; } // std::terminate, no unwinding.
catch (std::exception e) { }                 // By value: copies and slices. Use const&.
int* p = new int[1000]; risky(-1); delete[] p; // Leak if risky throws: use RAII (vector/unique_ptr).
#endif
// Industrial Notes:
//  - Some domains (games, embedded, kernels) compile with -fno-exceptions and
//    rely on error codes, std::optional and std::expected instead.
//  - Exceptions cannot silently be ignored, error codes can: mark functions
//    returning error codes [[nodiscard]].
//  - Throw by value, catch by const reference. Throw types derived from
//    std::exception, never raw ints or strings.
// -----------------------------------------------------------------------------
