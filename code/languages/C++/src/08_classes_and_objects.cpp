// -----------------------------------------------------------------------------
// 08_classes_and_objects.cpp - Bundling Data with Behaviour
//
// Concept: struct vs class, encapsulation and invariants, access control,
//          constructors (default, parameterized, delegating, explicit), member
//          initializer lists and their ordering rule, default member
//          initializers, const member functions, `mutable`, the hidden `this`
//          pointer, static members, aggregates with designated initializers,
//          and object memory layout (padding and alignment).
// Use Case: Classes let you build your own types - a BankAccount, a Matrix, an
//          HttpRequest - that are as easy and safe to use as the built-in ones.
//          This is the foundation of every large C++ code base.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/08_classes_and_objects.cpp -o 08_classes
// Run:     ./08_classes
// -----------------------------------------------------------------------------

#include <cstdint>    // std::int64_t.
#include <iostream>   // std::cout.
#include <string>     // std::string.
#include <utility>    // std::move.

// -----------------------------------------------------------------------------
// STEP 1: STRUCT VERSUS CLASS
// In C++ they are the SAME thing with one difference: members of a `struct`
// are public by default, members of a `class` are private by default.
// Convention (C++ Core Guidelines C.2/C.8):
//   - struct for plain bundles of data with no rules between the fields,
//   - class when there is an INVARIANT - a rule that must always hold, such
//     as "balance is never negative" - which you protect with private data.
// -----------------------------------------------------------------------------
struct Rectangle {                 // An AGGREGATE: public data, no constructors.
    double width = 1.0;            // Default member initializers (C++11):
    double height = 1.0;           // used when no other value is given.
    std::string label = "rect";

    double area() const { return width * height; } // A member function.
};

// -----------------------------------------------------------------------------
// STEP 2: A CLASS WITH AN INVARIANT
// Invariant: balance_cents_ >= 0. Because the data is private, the ONLY way to
// change it is through member functions, and each of them preserves the rule.
// Nobody can write `account.balance_cents_ = -500;` from outside.
// Money is stored as integer cents: floating point cannot represent 0.10 exactly.
// -----------------------------------------------------------------------------
class BankAccount {
public:                            // The interface: what users of the class may call.
    // A constructor has the class name and no return type. It runs when an
    // object is created and must establish the invariant.
    // The part after ':' is the MEMBER INITIALIZER LIST. It initializes members
    // directly. Assigning in the body instead would first default-construct
    // them and then overwrite them (wasteful, and impossible for const or
    // reference members).
    BankAccount(std::string owner, std::int64_t initial_cents)
        : owner_{std::move(owner)},              // Steal the string instead of copying (lesson 13).
          balance_cents_{initial_cents < 0 ? 0 : initial_cents}, // Enforce the invariant.
          id_{++accounts_created_}               // Use (and bump) the shared counter.
    {
        // The body runs after all members are initialized. Often empty.
    }

    // DELEGATING CONSTRUCTOR (C++11): reuse another constructor's logic.
    explicit BankAccount(std::string owner)
        : BankAccount(std::move(owner), 0)       // Delegate: opening balance 0.
    {
    }

    // Member functions that change the object.
    void deposit(std::int64_t cents)
    {
        if (cents > 0) {                         // Reject nonsense input.
            balance_cents_ += cents;
        }
    }

    bool withdraw(std::int64_t cents)
    {
        if (cents <= 0 || cents > balance_cents_) {
            return false;                        // Would break the invariant: refuse.
        }
        balance_cents_ -= cents;
        return true;
    }

    // CONST MEMBER FUNCTIONS: the trailing `const` promises not to modify the
    // object. Only const member functions can be called on a const object or
    // through a const reference, so mark every read-only function const.
    std::int64_t balance() const { return balance_cents_; }
    const std::string& owner() const { return owner_; } // Return const& to avoid a copy.
    int id() const { return id_; }

    // `mutable` members may change even inside const functions. Use it only for
    // caches, statistics and mutexes that do not affect the observable value.
    void print_statement() const
    {
        ++statements_printed_;                   // Allowed: statements_printed_ is mutable.
        std::cout << "  #" << id_ << " " << owner_ << ": "
                  << balance_cents_ / 100 << '.'
                  << (balance_cents_ % 100 < 10 ? "0" : "") << balance_cents_ % 100
                  << " (statements printed: " << statements_printed_ << ")\n";
    }

    // STATIC MEMBER FUNCTION: belongs to the class, not to any object. It has
    // no `this` pointer, so it can only touch static data.
    static int accounts_created() { return accounts_created_; }

private:                           // The implementation: hidden from the outside world.
    // Members are initialized in the order they are DECLARED here, NOT in the
    // order written in the initializer list. g++/clang warn (-Wreorder) when
    // the two orders differ. Keep them identical to avoid reading a member
    // before it is initialized.
    std::string owner_;
    std::int64_t balance_cents_;
    int id_;
    mutable int statements_printed_ = 0;

    // STATIC DATA MEMBER: one variable shared by ALL BankAccount objects.
    // `inline` (C++17) lets us define it right here, even in a header.
    inline static int accounts_created_ = 0;
};

// -----------------------------------------------------------------------------
// STEP 3: EXPLICIT CONSTRUCTORS
// A constructor callable with one argument doubles as an IMPLICIT CONVERSION.
// Without `explicit`, `Meters m = 5;` and passing 5 to a function taking
// Meters would silently compile. `explicit` forbids such surprises.
// Industrial Note: Mark single-argument constructors explicit by default
// (Core Guideline C.46). Only omit it when the conversion is truly natural.
// -----------------------------------------------------------------------------
class Meters {
public:
    explicit Meters(double value) : value_{value} {}
    double value() const { return value_; }
private:
    double value_;
};

double double_it(Meters m) { return m.value() * 2; }

// -----------------------------------------------------------------------------
// STEP 4: MEMORY LAYOUT, PADDING AND ALIGNMENT
// Each type must start at an address that is a multiple of its alignment
// (double: 8). The compiler inserts invisible PADDING bytes to satisfy this.
// Member functions take NO space in objects: they are ordinary functions in
// the .text section that receive the object's address as a hidden parameter.
// -----------------------------------------------------------------------------
struct Wasteful {   // char(1) + pad(7) + double(8) + char(1) + pad(7) = 24 bytes.
    char a;
    double b;
    char c;
};
struct Compact {    // double(8) + char(1) + char(1) + pad(6) = 16 bytes.
    double b;
    char a;
    char c;
};
// Industrial Note: Ordering members from largest to smallest alignment can
// shrink objects noticeably. That matters when you store millions of them.

// -----------------------------------------------------------------------------
// STEP 5: THE HIDDEN `this` POINTER
// Inside a member function, `this` is a pointer to the object the function was
// called on. `account.deposit(500)` compiles to roughly
// `BankAccount::deposit(&account, 500)`: the object's address travels in the
// first argument register (rdi), just like a C function taking a struct*.
// Returning *this by reference enables "fluent" method chaining.
// -----------------------------------------------------------------------------
class Counter {
public:
    Counter& add(int n)
    {
        this->total_ += n;          // Explicit this-> (usually optional).
        return *this;               // Return the object itself, by reference.
    }
    int total() const { return total_; }
private:
    int total_ = 0;
};

int main()
{
    std::cout << "--- STEP 1: aggregates and designated initializers ---\n";
    Rectangle defaulted;                                    // Uses all default member initializers.
    Rectangle custom{.width = 3.0, .height = 4.0, .label = "door"}; // C++20 designated initializers.
    std::cout << defaulted.label << " area = " << defaulted.area() << '\n';
    std::cout << custom.label << " area = " << custom.area() << '\n';
    custom.width = 10.0;                                    // Public data: anyone may change it.
    std::cout << custom.label << " widened area = " << custom.area() << '\n';

    std::cout << "\n--- STEP 2: a class protecting its invariant ---\n";
    BankAccount alice{"Alice", 10'000};                     // $100.00
    BankAccount bob{"Bob"};                                 // Delegating constructor: $0.00
    BankAccount sneaky{"Mallory", -5'000};                  // Constructor clamps the negative to 0.
    alice.deposit(2'550);
    std::cout << "bob.withdraw(100) succeeded? " << std::boolalpha << bob.withdraw(100) << '\n';
    std::cout << "alice.withdraw(5000) succeeded? " << alice.withdraw(5'000) << '\n';
    alice.print_statement();
    alice.print_statement();                                // mutable counter increases.
    bob.print_statement();
    sneaky.print_statement();
    // alice.balance_cents_ = 1'000'000;                    // ERROR: private member.
    std::cout << "accounts created so far: " << BankAccount::accounts_created() << '\n';

    const BankAccount& readonly = alice;                    // A const view of alice.
    std::cout << readonly.owner() << " has " << readonly.balance() << " cents\n";
    // readonly.deposit(1);                                 // ERROR: deposit() is not const.

    std::cout << "\n--- STEP 3: explicit constructors ---\n";
    std::cout << "double_it(Meters{2.5}) = " << double_it(Meters{2.5}) << '\n';
    // double_it(2.5);                                      // ERROR: no implicit double -> Meters.

    std::cout << "\n--- STEP 4: memory layout ---\n";
    std::cout << "sizeof(Wasteful) = " << sizeof(Wasteful) << ", sizeof(Compact) = " << sizeof(Compact)
              << " (same members, different order)\n";
    std::cout << "sizeof(Counter) = " << sizeof(Counter)
              << " (just its int: member functions cost no space)\n";
    std::cout << "sizeof(BankAccount) = " << sizeof(BankAccount)
              << " (string 32 + int64 8 + int 4 + int 4; the static counter lives elsewhere)\n";

    std::cout << "\n--- STEP 5: this and method chaining ---\n";
    Counter c;
    c.add(1).add(2).add(3);                                 // Each call returns the same object.
    std::cout << "chained total = " << c.total() << '\n';

    // -------------------------------------------------------------------------
    // STEP 6: Object lifetime preview
    // Objects are constructed in the order they are declared and destroyed in
    // REVERSE order when they go out of scope. Lesson 09 builds on that rule
    // to manage resources automatically (RAII).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: lifetime preview ---\n";
    std::cout << "declared: alice, bob, sneaky -> destroyed at the closing brace of main in\n"
              << "reverse order: sneaky, bob, alice (lesson 09 makes this visible)\n";
    return 0;
}

// -----------------------------------------------------------------------------
// HEADER / SOURCE SPLIT (how real projects organize a class)
//   // bank_account.hpp
//   #pragma once                      // Include guard: process this header once.
//   class BankAccount {
//   public:
//       void deposit(std::int64_t cents);   // Declaration only.
//   private:
//       std::int64_t balance_cents_;
//   };
//
//   // bank_account.cpp
//   #include "bank_account.hpp"
//   void BankAccount::deposit(std::int64_t cents) { ... }  // ClassName:: qualifies it.
//
// Functions defined INSIDE the class body (as in this file) are implicitly
// `inline`, which allows the same definition to appear in many .cpp files
// that include the header without violating the One Definition Rule.
// -----------------------------------------------------------------------------
