// -----------------------------------------------------------------------------
// 11_operator_overloading.cpp - Making Your Types Feel Built-In
//
// Concept: Operators as functions, member vs non-member operators, the
//          canonical forms (+= then +), unary operators, ++/-- (prefix and
//          postfix), stream output <<, subscript [], function-call () (functors),
//          explicit conversion operators, C++20 defaulted == and the three-way
//          comparison operator <=> ("spaceship"), and user-defined literals.
// Use Case: Math libraries (vectors, matrices, complex numbers, big integers),
//          money and unit types, iterators, smart pointers and containers all
//          rely on operator overloading to read like ordinary arithmetic.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/11_operator_overloading.cpp -o 11_operators
// Run:     ./11_operators
// -----------------------------------------------------------------------------

#include <compare>    // std::strong_ordering, std::partial_ordering (the results of <=>).
#include <iostream>   // std::cout, std::ostream.
#include <numeric>    // std::gcd.
#include <stdexcept>  // std::out_of_range, std::invalid_argument.

// -----------------------------------------------------------------------------
// BACKGROUND: AN OPERATOR IS JUST A FUNCTION WITH A FUNNY NAME
// When the compiler sees `a + b` with a class-type operand, it looks for
//     a.operator+(b)        (a member function), or
//     operator+(a, b)       (a free function),
// and calls whichever overload matches best. There is no runtime cost beyond
// the function call, which is normally inlined.
// RULES:
//   - You cannot invent new operators (no `**`), change precedence or arity.
//   - These cannot be overloaded: ::  .  .*  ?:  sizeof  typeid.
//   - Do NOT overload && || or , : the overloads lose short-circuiting and
//     evaluation-order guarantees, which surprises every reader.
//   - Principle of least astonishment: `+` should add. If the meaning is not
//     obvious, write a named function instead.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 1: A 2D VECTOR WITH ARITHMETIC OPERATORS
// -----------------------------------------------------------------------------
class Vec2 {
public:
    // Two required arguments: no default values, so a lone double can never
    // silently convert into a Vec2 (that would make `v + 5.0` compile!).
    constexpr Vec2(double x, double y) : x_{x}, y_{y} {}

    double x() const { return x_; }
    double y() const { return y_; }

    // Compound assignment is a MEMBER (it modifies *this) and returns *this by
    // reference, so `a += b += c` and chaining work like they do for ints.
    Vec2& operator+=(const Vec2& rhs)
    {
        x_ += rhs.x_;
        y_ += rhs.y_;
        return *this;
    }
    Vec2& operator*=(double factor)
    {
        x_ *= factor;
        y_ *= factor;
        return *this;
    }

    // Unary minus: returns a NEW vector, does not modify *this, hence const.
    Vec2 operator-() const { return Vec2{-x_, -y_}; }

    // Subscript: v[0] is x, v[1] is y. Two overloads: the const one is used on
    // const objects and returns by value; the other returns a reference so
    // that `v[0] = 5;` can assign through it.
    double operator[](int i) const { return i == 0 ? x_ : y_; }
    double& operator[](int i) { return i == 0 ? x_ : y_; }

    // C++20: `= default` generates member-wise comparison for us.
    // operator== compares x then y; operator<=> compares lexicographically.
    // From these two the compiler REWRITES !=, <, <=, >, >= automatically.
    // doubles yield std::partial_ordering (NaN is unordered with everything).
    bool operator==(const Vec2&) const = default;
    auto operator<=>(const Vec2&) const = default;

    // A "hidden friend": defined inside the class, found only through
    // argument-dependent lookup. `friend` grants access to private members.
    // operator<< must be a non-member because the LEFT operand is std::ostream.
    friend std::ostream& operator<<(std::ostream& out, const Vec2& v)
    {
        return out << '(' << v.x_ << ", " << v.y_ << ')'; // Return the stream to allow chaining.
    }

private:
    double x_;
    double y_;
};

// CANONICAL FORM: implement binary + in terms of +=. Taking `lhs` BY VALUE
// gives us a copy to modify and return (and allows moving from temporaries).
// Non-member, so that conversions apply equally to both operands.
Vec2 operator+(Vec2 lhs, const Vec2& rhs) { return lhs += rhs; }
Vec2 operator-(Vec2 lhs, const Vec2& rhs) { return lhs += -rhs; }

// Scalar multiplication in BOTH orders. `2.0 * v` can only be a non-member,
// since double has no member functions we could add.
Vec2 operator*(Vec2 v, double s) { return v *= s; }
Vec2 operator*(double s, Vec2 v) { return v *= s; }

// -----------------------------------------------------------------------------
// STEP 2: A FRACTION WITH A CUSTOM <=>
// Invariant: always reduced (6/8 is stored as 3/4) and the denominator is
// positive. Thanks to the invariant, member-wise == is correct, but ordering is
// not member-wise (1/2 < 2/3 cannot be decided by comparing 1 with 2 first),
// so we write <=> ourselves: a/b <=> c/d  is the same as  a*d <=> c*b  (b,d > 0).
// -----------------------------------------------------------------------------
class Fraction {
public:
    Fraction(long long num, long long den = 1)          // Implicit from integer on purpose: 3 == 3/1.
        : num_{num}, den_{den}
    {
        if (den_ == 0) { throw std::invalid_argument("zero denominator"); }
        if (den_ < 0) { num_ = -num_; den_ = -den_; }   // Keep the sign in the numerator.
        const long long g = std::gcd(num_, den_);       // gcd(0, d) == d, so 0/5 -> 0/1.
        num_ /= g;
        den_ /= g;
    }

    bool operator==(const Fraction&) const = default;   // Valid only because of the invariant.

    std::strong_ordering operator<=>(const Fraction& rhs) const
    {
        return num_ * rhs.den_ <=> rhs.num_ * den_;     // <=> on long long gives strong_ordering.
    }

    Fraction& operator+=(const Fraction& rhs)
    {
        *this = Fraction{num_ * rhs.den_ + rhs.num_ * den_, den_ * rhs.den_}; // Re-normalizes.
        return *this;
    }

    // PREFIX ++ (++f): increment, then return the object itself.
    Fraction& operator++()
    {
        num_ += den_;                                   // Adding 1 keeps the fraction reduced.
        return *this;
    }
    // POSTFIX ++ (f++): the dummy `int` parameter only distinguishes the
    // overload. It must return the OLD value, which costs a copy. This is why
    // ++i is the habit for class types (iterators) in loops.
    Fraction operator++(int)
    {
        Fraction old = *this;
        ++*this;
        return old;
    }

    // EXPLICIT conversion operator: allows static_cast<double>(f) but forbids
    // silent conversions such as `double d = f;` or `f + 0.5`.
    explicit operator double() const { return static_cast<double>(num_) / static_cast<double>(den_); }

    // explicit operator bool is special: it still works in if/while/&&/!
    // ("contextual conversion") but not in arithmetic. Here: "is non-zero".
    explicit operator bool() const { return num_ != 0; }

    friend std::ostream& operator<<(std::ostream& out, const Fraction& f)
    {
        return out << f.num_ << '/' << f.den_;
    }

private:
    long long num_;
    long long den_;
};

Fraction operator+(Fraction lhs, const Fraction& rhs) { return lhs += rhs; }

// -----------------------------------------------------------------------------
// STEP 3: THE FUNCTION-CALL OPERATOR - FUNCTION OBJECTS ("functors")
// An object with operator() can be called like a function but can also carry
// STATE. Before lambdas (lesson 15) this was the way to pass custom behaviour
// to algorithms; a lambda is in fact compiled into exactly such a class.
// -----------------------------------------------------------------------------
class Polynomial {                                       // Evaluates a*x^2 + b*x + c.
public:
    Polynomial(double a, double b, double c) : a_{a}, b_{b}, c_{c} {}
    double operator()(double x) const { return (a_ * x + b_) * x + c_; } // Horner's scheme.
private:
    double a_, b_, c_;
};

// -----------------------------------------------------------------------------
// STEP 4: USER-DEFINED LITERALS
// operator""_suffix lets you write values with units directly: 5.0_km.
// User suffixes must start with an underscore (unprefixed ones are reserved
// for the standard library, like "s" and "sv" from lesson 06).
// -----------------------------------------------------------------------------
struct Distance {
    double meters;
};
constexpr Distance operator""_km(long double v) { return Distance{static_cast<double>(v) * 1000.0}; }
constexpr Distance operator""_m(long double v) { return Distance{static_cast<double>(v)}; }
constexpr Distance operator+(Distance a, Distance b) { return Distance{a.meters + b.meters}; }

int main()
{
    std::cout << std::boolalpha;

    std::cout << "--- STEP 1: Vec2 arithmetic ---\n";
    Vec2 a{1.0, 2.0};
    const Vec2 b{3.0, 4.0};
    std::cout << "a + b     = " << a + b << '\n';       // operator+(a, b)
    std::cout << "b - a     = " << b - a << '\n';
    std::cout << "-a        = " << -a << '\n';           // a.operator-()
    std::cout << "a * 3     = " << a * 3.0 << '\n';
    std::cout << "2 * b     = " << 2.0 * b << '\n';      // Needs the (double, Vec2) overload.
    a += b;                                               // a.operator+=(b)
    std::cout << "a += b -> " << a << '\n';
    a[0] = 10.0;                                          // Non-const operator[] returns double&.
    std::cout << "a[0] = 10 -> " << a << ", b[1] = " << b[1] << " (const overload)\n";
    std::cout << "a == b ? " << (a == b) << ", a != b ? " << (a != b)  // != is rewritten from ==.
              << ", b < a ? " << (b < a) << '\n';                      // < is rewritten from <=>.

    std::cout << "\n--- STEP 2: Fraction with <=> ---\n";
    Fraction half{1, 2};
    Fraction two_thirds{4, 6};                            // Stored reduced: 2/3.
    Fraction negative{3, -9};                             // Stored as -1/3.
    std::cout << "half = " << half << ", two_thirds = " << two_thirds
              << ", negative = " << negative << '\n';
    std::cout << "half + two_thirds = " << half + two_thirds << '\n';
    std::cout << "half < two_thirds ? " << (half < two_thirds) << '\n';
    std::cout << "half == 2/4 ? " << (half == Fraction{2, 4}) << '\n';
    std::cout << "3 == 6/2 ? " << (Fraction{6, 2} == 3) << " (3 converted implicitly to 3/1)\n";
    const auto order = negative <=> half;                 // A std::strong_ordering value.
    std::cout << "negative <=> half is less? " << (order < 0) << '\n';

    Fraction counter{1, 2};
    Fraction before = counter++;                          // Postfix: returns the old value.
    std::cout << "postfix: before = " << before << ", after = " << counter << '\n';
    std::cout << "prefix : ++counter = " << ++counter << '\n';
    std::cout << "static_cast<double>(two_thirds) = " << static_cast<double>(two_thirds) << '\n';
    // double d = two_thirds;                             // ERROR: conversion is explicit.
    if (Fraction zero{0, 5}; !zero) {                     // explicit operator bool works in conditions.
        std::cout << "0/5 is falsy and stored as " << zero << '\n';
    }

    std::cout << "\n--- STEP 3: function objects ---\n";
    const Polynomial p{1.0, -3.0, 2.0};                   // x^2 - 3x + 2 = (x-1)(x-2)
    std::cout << "p(0) = " << p(0.0) << ", p(1) = " << p(1.0)
              << ", p(2) = " << p(2.0) << ", p(5) = " << p(5.0) << '\n';

    std::cout << "\n--- STEP 4: user-defined literals ---\n";
    constexpr Distance trip = 1.5_km + 250.0_m;           // Evaluated at compile time.
    static_assert(trip.meters == 1750.0);
    std::cout << "1.5_km + 250.0_m = " << trip.meters << " m\n";

    return 0;
}

// -----------------------------------------------------------------------------
// QUICK REFERENCE: CANONICAL SIGNATURES
//   T& operator=(const T&);               T& operator=(T&&) noexcept;   (members)
//   T& operator+=(const T&);              (member, returns *this)
//   T  operator+(T lhs, const T& rhs);    (non-member, uses +=)
//   T& operator++();   T operator++(int); (prefix / postfix members)
//   bool operator==(const T&) const = default;
//   auto operator<=>(const T&) const = default;
//   R& operator[](size_t);  const R& operator[](size_t) const;
//   friend std::ostream& operator<<(std::ostream&, const T&);
//   explicit operator bool() const;
// -----------------------------------------------------------------------------
