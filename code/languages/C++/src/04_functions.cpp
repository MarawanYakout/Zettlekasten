// -----------------------------------------------------------------------------
// 04_functions.cpp - Naming and Reusing Behaviour
//
// Concept: Declarations vs definitions, the call stack, pass by value /
//          reference / const reference, returning several values, overloading,
//          default arguments, constexpr and consteval functions, recursion,
//          static local variables, [[nodiscard]] and function pointers.
// Use Case: Functions are the basic unit of design. Choosing the right way to
//          pass parameters is one of the most frequent performance and
//          correctness decisions you will make in professional C++.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/04_functions.cpp -o 04_functions
// Run:     ./04_functions
// -----------------------------------------------------------------------------

#include <cstdint>    // std::uint64_t.
#include <iostream>   // std::cout.
#include <string>     // std::string.
#include <utility>    // std::pair.
#include <vector>     // std::vector.

// -----------------------------------------------------------------------------
// STEP 1: DECLARATION VERSUS DEFINITION
// A declaration (also called a prototype) states the name, return type and
// parameter types. It is enough for the compiler to type-check a call.
// The definition provides the body. In real projects declarations live in
// header files (.hpp) and definitions in source files (.cpp), so many files
// can call a function that is compiled only once.
// -----------------------------------------------------------------------------
int add(int a, int b);                       // Declaration only. Note the semicolon.

// Default arguments are written in the DECLARATION (once), and only for
// trailing parameters. Callers may then omit them.
std::string greet(const std::string& name, const std::string& greeting = "Hello");

// -----------------------------------------------------------------------------
// BACKGROUND: THE CALL STACK
// When main calls add(2, 3), the CPU (System V AMD64 ABI, see Assembly
// lesson 05):
//   1. places the arguments in registers (edi = 2, esi = 3),
//   2. executes `call add`, which pushes the return address on the stack,
//   3. add reserves a "stack frame" for its local variables,
//   4. puts the result in eax and executes `ret`, popping the return address.
// Each active call owns one frame; when it returns, the frame is discarded.
// That is why local variables vanish when a function returns, and why
// infinitely deep recursion crashes with a "stack overflow" (Linux default
// stack: 8 MiB, see `ulimit -s`).
// Industrial Note: With -O2 the compiler usually *inlines* tiny functions like
// add(): it pastes the body at the call site, so the call costs nothing.
// Small, well-named functions are therefore free; write them generously.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 2: THREE WAYS TO PASS A PARAMETER
// -----------------------------------------------------------------------------

// (a) BY VALUE: the function gets its own COPY. Changes stay inside.
//     Best for cheap-to-copy types: int, double, char, pointers, small structs.
void increment_copy(int value)
{
    value += 1;                              // Modifies the local copy only.
    std::cout << "inside increment_copy    : " << value << " (the copy changed)\n";
}

// (b) BY REFERENCE (T&): the parameter is another NAME for the caller's
//     variable. No copy is made and changes are visible to the caller.
//     Use it for "out" or "in-out" parameters; the & at the call site is
//     invisible, so name such functions clearly.
void increment_in_place(int& value)
{
    value += 1;                              // Modifies the caller's variable.
}

// (c) BY CONST REFERENCE (const T&): no copy AND no modification allowed.
//     The default for read-only access to anything larger than ~16 bytes or
//     that owns heap memory (std::string, std::vector, user classes).
//     Passing a 1-million-element vector by value would copy 4 MB every call!
long long sum_all(const std::vector<int>& numbers)
{
    long long total = 0;                     // Wider type than int to avoid overflow.
    for (int n : numbers) {
        total += n;
    }
    // numbers.push_back(1);                 // ERROR: numbers is read-only here.
    return total;
}

// -----------------------------------------------------------------------------
// STEP 3: RETURNING SEVERAL VALUES
// Prefer returning values over "out" parameters: the signature then tells the
// whole story. A small struct with named fields is the clearest option.
// Returning a local by value is cheap thanks to "copy elision" (RVO): the
// compiler constructs the result directly in the caller's memory.
// -----------------------------------------------------------------------------
struct MinMax {                              // A simple aggregate type (lesson 08 covers classes).
    int min;
    int max;
};

MinMax find_min_max(const std::vector<int>& values)
{
    MinMax result{values.front(), values.front()}; // Precondition: values is not empty.
    for (int v : values) {
        if (v < result.min) { result.min = v; }
        if (v > result.max) { result.max = v; }
    }
    return result;                           // No copy: constructed in place (NRVO).
}

std::pair<int, int> divide_with_remainder(int dividend, int divisor)
{
    return {dividend / divisor, dividend % divisor}; // Brace-init the return value.
}

// -----------------------------------------------------------------------------
// STEP 4: OVERLOADING
// Several functions may share a name if their PARAMETER LISTS differ. The
// compiler picks the best match at compile time ("overload resolution"),
// using the argument types. Return type alone cannot distinguish overloads.
// Under the hood each overload gets a different mangled name (lesson 01).
// -----------------------------------------------------------------------------
std::string describe(int value)          { return "int "    + std::to_string(value); }
std::string describe(double value)       { return "double " + std::to_string(value); }
std::string describe(const std::string& s) { return "string \"" + s + "\""; }
std::string describe(bool value)         { return value ? "bool true" : "bool false"; }

// -----------------------------------------------------------------------------
// STEP 5: constexpr AND consteval FUNCTIONS
// A constexpr function CAN run at compile time when its arguments are
// constants, and otherwise runs normally at runtime. A consteval function
// (C++20) MUST run at compile time; calling it with a runtime value is an
// error. Compile-time evaluation also checks for UB: an overflow inside a
// constant expression is a compile error instead of a silent bug.
// -----------------------------------------------------------------------------
constexpr std::uint64_t factorial(unsigned n)
{
    std::uint64_t result = 1;                // Loops and locals are allowed in constexpr (C++14+).
    for (unsigned i = 2; i <= n; ++i) {
        result *= i;
    }
    return result;
}

consteval int square_at_compile_time(int x)
{
    return x * x;
}

// -----------------------------------------------------------------------------
// STEP 6: RECURSION
// A function that calls itself. Each call gets its own stack frame. Every
// recursive function needs a BASE CASE that stops the recursion.
// -----------------------------------------------------------------------------
int fibonacci(int n)
{
    if (n < 2) {                             // Base case: fib(0)=0, fib(1)=1.
        return n;
    }
    return fibonacci(n - 1) + fibonacci(n - 2); // Two recursive calls: O(2^n) time!
}
// Industrial Note: The naive version above recomputes the same values over and
// over; fib(40) makes ~330 million calls. An iterative loop is O(n). Recursion
// is elegant for trees and divide-and-conquer, but watch depth and cost.

// -----------------------------------------------------------------------------
// STEP 7: STATIC LOCAL VARIABLES
// A `static` local is initialized the first time control passes through it
// and then lives until the program ends, keeping its value between calls.
// Since C++11 that first initialization is thread-safe.
// -----------------------------------------------------------------------------
int next_ticket_number()
{
    static int counter = 100;                // Initialized once, not on every call.
    return ++counter;
}

// -----------------------------------------------------------------------------
// STEP 8: [[nodiscard]]
// Marks a function whose result must not be ignored. If a caller writes
// `checked_divide(1, 0);` and throws the result away, the compiler warns.
// Use it for functions whose return value reports success or carries the
// whole point of the call (e.g. std::vector::empty is [[nodiscard]]).
// -----------------------------------------------------------------------------
[[nodiscard]] bool checked_divide(int a, int b, int& out)
{
    if (b == 0) {
        return false;                        // Division by zero is UB for ints: refuse it.
    }
    out = a / b;
    return true;
}

// The definitions promised by the declarations at the top.
int add(int a, int b)
{
    return a + b;
}

std::string greet(const std::string& name, const std::string& greeting) // No default repeated here.
{
    return greeting + ", " + name + "!";
}

// auto return type: the compiler deduces `double` from the return statement.
auto average(int a, int b)
{
    return (a + b) / 2.0;
}

int main()
{
    std::cout << "--- STEP 1: declaration/definition ---\n";
    std::cout << "add(2, 3) = " << add(2, 3) << '\n';
    std::cout << greet("Ada") << '\n';                 // Uses the default "Hello".
    std::cout << greet("Linus", "Welcome") << '\n';    // Overrides the default.

    std::cout << "\n--- STEP 2: passing parameters ---\n";
    int counter = 10;
    increment_copy(counter);
    std::cout << "after increment_copy    : " << counter << " (unchanged)\n";
    increment_in_place(counter);
    std::cout << "after increment_in_place: " << counter << " (changed)\n";
    const std::vector<int> data{4, 8, 15, 16, 23, 42};
    std::cout << "sum_all(data) = " << sum_all(data) << " (no copy made)\n";
    // increment_in_place(5);   // ERROR: a non-const reference cannot bind to a literal.
    // A const reference CAN bind to a temporary, which is why sum_all({1,2,3}) works:
    std::cout << "sum_all({1, 2, 3}) = " << sum_all({1, 2, 3}) << '\n';

    std::cout << "\n--- STEP 3: returning several values ---\n";
    const MinMax mm = find_min_max(data);
    std::cout << "min = " << mm.min << ", max = " << mm.max << '\n';
    const auto [quotient, remainder] = divide_with_remainder(17, 5); // Structured binding (C++17).
    std::cout << "17 / 5 = " << quotient << " remainder " << remainder << '\n';

    std::cout << "\n--- STEP 4: overloading ---\n";
    std::cout << describe(42) << '\n';                  // Exact match: int.
    std::cout << describe(3.5) << '\n';                 // Exact match: double.
    std::cout << describe(std::string{"text"}) << '\n'; // Exact match: string.
    std::cout << describe(true) << '\n';                // Exact match: bool.
    std::cout << describe('A') << '\n';                 // char -> int is a *promotion*: picks int.
    // describe(3.5f) picks double (float->double promotion).
    // describe(10L) would be AMBIGUOUS: long converts equally well to int,
    // double and bool, so the compiler refuses to guess. Fix: cast explicitly.
    // A famous trap: describe("text") (a string LITERAL, type const char*)
    // picks the BOOL overload! pointer->bool is a built-in conversion, which
    // beats the user-defined conversion const char* -> std::string.
    std::cout << describe("literal") << "   <- surprise: const char* chose bool\n";

    std::cout << "\n--- STEP 5: constexpr / consteval ---\n";
    constexpr auto f20 = factorial(20);                 // Computed by the COMPILER.
    static_assert(f20 == 2'432'902'008'176'640'000ULL); // Proven before the program runs.
    std::cout << "20! = " << f20 << " (computed at compile time)\n";
    unsigned runtime_n = static_cast<unsigned>(data.size()); // Not a constant expression.
    std::cout << "6!  = " << factorial(runtime_n) << " (same function, at runtime)\n";
    constexpr int sq = square_at_compile_time(12);
    std::cout << "consteval 12^2 = " << sq << '\n';
    // square_at_compile_time(counter);  // ERROR: counter is not a constant.

    std::cout << "\n--- STEP 6: recursion ---\n";
    std::cout << "fibonacci(0..10):";
    for (int i = 0; i <= 10; ++i) {
        std::cout << ' ' << fibonacci(i);
    }
    std::cout << '\n';

    std::cout << "\n--- STEP 7: static locals ---\n";
    std::cout << "tickets: " << next_ticket_number() << ", " << next_ticket_number()
              << ", " << next_ticket_number() << '\n';

    std::cout << "\n--- STEP 8: [[nodiscard]] ---\n";
    int result = 0;
    if (checked_divide(10, 0, result)) {
        std::cout << "10 / 0 = " << result << '\n';
    } else {
        std::cout << "10 / 0 refused (would be undefined behaviour)\n";
    }
    if (checked_divide(10, 3, result)) {
        std::cout << "10 / 3 = " << result << '\n';
    }
    std::cout << "average(3, 4) = " << average(3, 4) << " (auto-deduced double)\n";

    // -------------------------------------------------------------------------
    // STEP 9: Function pointers
    // Functions live in memory too (in the .text section), so they have
    // addresses. A function pointer stores such an address and can be called
    // later. This is how C callbacks work (qsort, signal handlers).
    // Modern C++ usually prefers lambdas and std::function (lesson 15).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 9: function pointers ---\n";
    int (*operation)(int, int) = &add;      // "operation is a pointer to a function taking (int,int) returning int".
    std::cout << "operation(20, 22) = " << operation(20, 22) << '\n';
    using BinaryOp = int (*)(int, int);     // A readable alias for the same type.
    BinaryOp same_operation = add;          // The & is optional for functions.
    std::cout << "same_operation(1, 1) = " << same_operation(1, 1) << '\n';

    return 0;
}

// -----------------------------------------------------------------------------
// PARAMETER-PASSING CHEAT SHEET (C++ Core Guidelines F.15-F.21)
//   Read-only, cheap to copy (<= ~16 bytes):  f(T x)
//   Read-only, expensive or unknown size:     f(const T& x)
//   Modify the caller's object (in-out):      f(T& x)
//   Produce a result:                         T f()           (not an out-param)
//   Take ownership / will move from it:       f(T&& x) or f(T x) + std::move (lesson 13)
//   Optional object ("may be absent"):        f(const T* x)   (nullptr means absent)
// -----------------------------------------------------------------------------
