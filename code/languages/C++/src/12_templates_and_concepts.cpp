// -----------------------------------------------------------------------------
// 12_templates_and_concepts.cpp - Writing Code Once for Every Type
//
// Concept: Function templates and argument deduction, class templates and
//          CTAD, non-type template parameters, default template arguments,
//          full and partial specialization, variadic templates and fold
//          expressions, dependent names, C++20 concepts (requires clauses,
//          requires expressions, standard concepts, abbreviated templates,
//          constrained overloading), and static vs dynamic polymorphism.
// Use Case: The entire standard library (vector<T>, sort, unique_ptr<T>...) is
//          built from templates. Writing your own generic containers,
//          algorithms and math types needs them, and concepts make the
//          requirements explicit and the error messages readable.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/12_templates_and_concepts.cpp -o 12_templates
// Run:     ./12_templates
// -----------------------------------------------------------------------------

#include <array>        // std::array.
#include <concepts>     // std::integral, std::floating_point, std::totally_ordered, ...
#include <cstddef>      // std::size_t.
#include <iostream>     // std::cout.
#include <stdexcept>    // std::out_of_range.
#include <string>       // std::string.
#include <type_traits>  // std::is_same_v, std::is_pointer_v.
#include <vector>       // std::vector.

// -----------------------------------------------------------------------------
// BACKGROUND: WHAT A TEMPLATE REALLY IS
// A template is a BLUEPRINT, not code. When you call max_of(3, 7), the compiler
// deduces T = int and INSTANTIATES (generates) a real function max_of<int>.
// Call it with doubles and a second, separate function max_of<double> is
// generated. This is called monomorphization:
//   + zero runtime overhead: each instantiation is optimized for its type,
//   - every instantiation adds machine code ("template bloat"),
//   - the full template DEFINITION must be visible where it is used, which
//     is why templates live in header files instead of .cpp files.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 1: FUNCTION TEMPLATES
// -----------------------------------------------------------------------------
template <typename T>                     // T is a placeholder for a type.
T max_of(T a, T b)
{
    return (a < b) ? b : a;               // Requires only that T supports <.
}

// -----------------------------------------------------------------------------
// STEP 2: CLASS TEMPLATES
// A generic, bounds-checked stack. `T` is the element type, `Capacity` is a
// NON-TYPE template parameter: a compile-time value baked into the type, so
// Stack<int, 4> and Stack<int, 8> are different types. Storage is a
// std::array, so there is no heap allocation at all.
// -----------------------------------------------------------------------------
template <typename T, std::size_t Capacity = 16>  // Default template argument.
class Stack {
public:
    void push(const T& value)
    {
        if (size_ == Capacity) { throw std::out_of_range("Stack overflow"); }
        items_[size_++] = value;
    }
    T pop()
    {
        if (size_ == 0) { throw std::out_of_range("Stack underflow"); }
        return items_[--size_];
    }
    std::size_t size() const { return size_; }
    static constexpr std::size_t capacity() { return Capacity; }
private:
    std::array<T, Capacity> items_{};
    std::size_t size_ = 0;
};

// A simple pair-like template used to show CTAD (class template argument
// deduction, C++17): `Pair p{1, 2.5};` deduces Pair<int, double>.
template <typename First, typename Second>
struct Pair {
    First first;
    Second second;
};

// -----------------------------------------------------------------------------
// STEP 3: SPECIALIZATION
// The PRIMARY template handles the general case; a FULL specialization
// (template <>) replaces it for one exact type; a PARTIAL specialization
// replaces it for a family of types (here: every pointer type).
// We use it to print type names portably (typeid(T).name() is mangled).
// -----------------------------------------------------------------------------
template <typename T>
struct TypeName { static std::string get() { return "unknown"; } };   // Primary.

template <> struct TypeName<int>         { static std::string get() { return "int"; } };
template <> struct TypeName<double>      { static std::string get() { return "double"; } };
template <> struct TypeName<std::string> { static std::string get() { return "std::string"; } };

template <typename T>
struct TypeName<T*> {                     // Partial: matches int*, double*, std::string*...
    static std::string get() { return TypeName<T>::get() + "*"; } // Recurses on the pointee.
};

// -----------------------------------------------------------------------------
// STEP 4: VARIADIC TEMPLATES AND FOLD EXPRESSIONS (C++17)
// `typename... Args` is a PARAMETER PACK: zero or more types. `args...`
// expands it. A fold expression applies an operator across the whole pack:
//     (args + ...)            ->  a1 + (a2 + (a3 + a4))
//     ((std::cout << args), ...) -> prints each argument in order.
// This is how std::make_unique, std::format and std::tuple accept any number
// of arguments of any types, fully type-checked at compile time.
// -----------------------------------------------------------------------------
template <typename... Args>
auto sum(Args... args)
{
    return (args + ...);                  // Unary right fold.
}

template <typename... Args>
void print_all(const Args&... args)
{
    std::cout << "  " << sizeof...(Args) << " args:"; // sizeof... counts the pack.
    ((std::cout << ' ' << args), ...);    // Comma fold: one << per argument, left to right.
    std::cout << '\n';
}

// -----------------------------------------------------------------------------
// STEP 5: DEPENDENT NAMES
// Inside a template, a name that depends on T (like Container::value_type) is
// assumed to be a VALUE unless you say `typename`. This is a parsing rule:
// until T is known, the compiler cannot tell whether value_type is a type.
// -----------------------------------------------------------------------------
template <typename Container>
typename Container::value_type first_element(const Container& c)  // `typename` required.
{
    return *c.begin();
}

// -----------------------------------------------------------------------------
// STEP 6: C++20 CONCEPTS - NAMED REQUIREMENTS ON TEMPLATE ARGUMENTS
// Without constraints, max_of(someVector, otherVector) fails DEEP inside the
// template body with pages of errors. A concept is a compile-time predicate
// on types; using it in a `requires` clause rejects bad types at the call
// site with a short, clear message ("constraints not satisfied").
// -----------------------------------------------------------------------------

// Form 1: requires clause after the template header, using standard concepts.
template <typename T>
    requires std::integral<T>
T gcd(T a, T b)
{
    while (b != 0) {
        T r = a % b;
        a = b;
        b = r;
    }
    return a < 0 ? -a : a;
}

// Form 2: a concept in place of `typename`.
template <std::floating_point T>
T average(const std::vector<T>& values)
{
    T total{};
    for (T v : values) { total += v; }
    return values.empty() ? T{} : total / static_cast<T>(values.size());
}

// Form 3: our OWN concept, defined with a requires EXPRESSION that lists
// operations that must compile and what they must return.
template <typename T>
concept HasArea = requires(const T& shape) {
    { shape.area() } -> std::convertible_to<double>; // shape.area() must exist and yield a number.
    { shape.name() } -> std::convertible_to<std::string>;
};

struct Square {
    double side;
    double area() const { return side * side; }
    std::string name() const { return "square"; }
};
struct Circle {
    double r;
    double area() const { return 3.14159265358979 * r * r; }
    std::string name() const { return "circle"; }
};
struct NotAShape {
    int x;
};

// Form 4: ABBREVIATED function template (C++20): `HasArea auto` is a
// constrained template parameter written like a regular parameter.
void print_area(const HasArea auto& shape)
{
    std::cout << "  " << shape.name() << " area = " << shape.area() << '\n';
}

// -----------------------------------------------------------------------------
// STEP 7: OVERLOADING ON CONCEPTS
// When several constrained overloads match, the compiler picks the MOST
// constrained one ("subsumption"). std::unsigned_integral is defined as
// integral && !signed_integral, so it is more specific than std::integral.
// Subsumption only breaks ties between templates whose parameters have the
// SAME form, so every overload below takes `const X auto&` (mixing by-value
// and by-reference parameters would make the calls ambiguous).
// -----------------------------------------------------------------------------
std::string classify(const std::integral auto&)          { return "some integer"; }
std::string classify(const std::unsigned_integral auto&) { return "an UNSIGNED integer (more specific)"; }
std::string classify(const std::floating_point auto&)    { return "a floating-point number"; }
std::string classify(const auto&)                        { return "something else (unconstrained fallback)"; }

// -----------------------------------------------------------------------------
// STEP 8: STATIC POLYMORPHISM VERSUS VIRTUAL FUNCTIONS
// print_area works for Square and Circle WITHOUT a common base class and
// WITHOUT virtual calls: each call is resolved at compile time and can be
// inlined. The price: a separate instantiation per type, and you cannot store
// a Square and a Circle in one std::vector (they share no type). Virtual
// functions (lesson 10) choose at runtime and allow heterogeneous containers.
// -----------------------------------------------------------------------------
template <HasArea... Shapes>
double total_area(const Shapes&... shapes)
{
    return (shapes.area() + ... + 0.0);   // Binary fold with an initial value: works for 0 shapes too.
}

int main()
{
    std::cout << "--- STEP 1: function templates ---\n";
    std::cout << "  max_of(3, 7)              = " << max_of(3, 7) << "  (T deduced as int)\n";
    std::cout << "  max_of(2.5, 1.5)          = " << max_of(2.5, 1.5) << "  (T = double)\n";
    std::cout << "  max_of<std::string>(...)  = " << max_of<std::string>("apple", "pear") << '\n';
    // max_of(1, 2.5);                    // ERROR: T cannot be both int and double.
    std::cout << "  max_of<double>(1, 2.5)    = " << max_of<double>(1, 2.5) << "  (explicit T)\n";

    std::cout << "\n--- STEP 2: class templates ---\n";
    Stack<int, 4> small;                  // Capacity 4, baked into the type.
    for (int i = 1; i <= 4; ++i) { small.push(i * i); }
    std::cout << "  popped " << small.pop() << ", size now " << small.size()
              << " of " << Stack<int, 4>::capacity() << '\n';
    try {
        small.push(100);
        small.push(200);                  // Fifth element: overflow.
    } catch (const std::out_of_range& e) {
        std::cout << "  caught: " << e.what() << '\n';
    }
    Stack<std::string> words;             // Uses the default capacity 16.
    words.push("templates");
    std::cout << "  Stack<std::string> default capacity = " << decltype(words)::capacity()
              << ", top = " << words.pop() << '\n';
    Pair p{42, 3.5};                      // CTAD: Pair<int, double>.
    static_assert(std::is_same_v<decltype(p), Pair<int, double>>);
    std::cout << "  CTAD deduced Pair<" << TypeName<decltype(p.first)>::get() << ", "
              << TypeName<decltype(p.second)>::get() << ">\n";

    std::cout << "\n--- STEP 3: specialization ---\n";
    std::cout << "  " << TypeName<int>::get() << ", " << TypeName<double*>::get() << ", "
              << TypeName<std::string**>::get() << ", " << TypeName<char>::get() << '\n';

    std::cout << "\n--- STEP 4: variadic templates ---\n";
    std::cout << "  sum(1, 2, 3, 4)   = " << sum(1, 2, 3, 4) << '\n';
    std::cout << "  sum(1.5, 2, 3.5f) = " << sum(1.5, 2, 3.5f) << " (mixed types promote)\n";
    print_all(1, "two", 3.0, 'c', std::string{"five"});

    std::cout << "\n--- STEP 5: dependent names ---\n";
    const std::vector<std::string> names{"Bjarne", "Herb"};
    std::cout << "  first_element(names) = " << first_element(names) << '\n';

    std::cout << "\n--- STEP 6: concepts ---\n";
    std::cout << "  gcd(84, 36)  = " << gcd(84, 36) << '\n';
    std::cout << "  gcd(-12L, 18L) = " << gcd(-12L, 18L) << '\n';
    // gcd(1.5, 2.5);                     // ERROR: constraints not satisfied (double is not integral).
    std::cout << "  average({1.0, 2.0, 4.5}) = " << average(std::vector<double>{1.0, 2.0, 4.5}) << '\n';
    print_area(Square{3.0});
    print_area(Circle{1.0});
    // print_area(NotAShape{1});          // ERROR: NotAShape does not satisfy HasArea.
    static_assert(HasArea<Square> && !HasArea<NotAShape>); // Concepts are compile-time bools.
    std::cout << "  HasArea<Square> = true, HasArea<NotAShape> = false (checked by static_assert)\n";

    std::cout << "\n--- STEP 7: overloading on concepts ---\n";
    std::cout << "  -5     is " << classify(-5) << '\n';
    std::cout << "  5u     is " << classify(5u) << '\n';
    std::cout << "  2.5    is " << classify(2.5) << '\n';
    std::cout << "  \"hi\"   is " << classify("hi") << '\n';

    std::cout << "\n--- STEP 8: static polymorphism ---\n";
    std::cout << "  total_area(Square{2}, Circle{1}, Square{1}) = "
              << total_area(Square{2.0}, Circle{1.0}, Square{1.0}) << '\n';
    std::cout << "  total_area() with no shapes = " << total_area() << '\n';
    return 0;
}

// -----------------------------------------------------------------------------
// INDUSTRIAL NOTES
//  - Constrain every template you publish. Unconstrained templates accept
//    anything and fail with unreadable errors far from the real mistake.
//  - Prefer function overloading to explicit specialization of FUNCTION
//    templates; specializations do not participate in overload resolution.
//  - Templates increase compile times. Big projects use `extern template` to
//    instantiate common cases once, and keep heavy templates out of widely
//    included headers.
//  - Before C++20, constraints were written with SFINAE (std::enable_if). You
//    will meet it in older code; concepts replace it in new code.
// -----------------------------------------------------------------------------
