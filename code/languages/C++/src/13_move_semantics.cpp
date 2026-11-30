// -----------------------------------------------------------------------------
// 13_move_semantics.cpp - Stealing Instead of Copying
//
// Concept: Value categories (lvalue, prvalue, xvalue), rvalue references
//          (T&&), what std::move really does (a cast), moved-from state,
//          copy elision (RVO/NRVO), sink parameters (pass by value + move),
//          overloading on const T& / T&&, forwarding references, reference
//          collapsing, std::forward and perfect forwarding, ref-qualified
//          member functions.
// Use Case: Returning large objects from functions, inserting into
//          containers, transferring ownership of unique resources (files,
//          sockets, unique_ptr). Move semantics (C++11) is the main reason
//          modern C++ code can be written with values and still be fast.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/13_move_semantics.cpp -o 13_move
// Run:     ./13_move
// -----------------------------------------------------------------------------

#include <iostream>  // std::cout.
#include <string>    // std::string.
#include <utility>   // std::move, std::forward, std::exchange.
#include <vector>    // std::vector.

// -----------------------------------------------------------------------------
// BACKGROUND: WHY MOVING EXISTS
// A std::vector<int> with a million elements is a 24-byte object on the stack
// that points to 4 MB on the heap. COPYING it allocates 4 MB and copies every
// element: O(n). But if the source object is about to die anyway (a temporary,
// or a local being returned), we can simply take its heap pointer and leave it
// empty: three pointer assignments, O(1). That is a MOVE.
// The language needs a way to tell "safe to steal from" apart from "the
// caller still needs this". That distinction is the VALUE CATEGORY.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// A class that reports every copy and move, so we can SEE them happen.
// -----------------------------------------------------------------------------
class Tracked {
public:
    explicit Tracked(std::string name) : name_{std::move(name)} {}

    Tracked(const Tracked& other) : name_{other.name_}
    {
        std::cout << "    [copy] " << name_ << '\n';
    }
    Tracked(Tracked&& other) noexcept : name_{std::move(other.name_)}
    {
        other.name_ = "<moved-from>";             // Our documented moved-from state.
        std::cout << "    [move] " << name_ << '\n';
    }
    Tracked& operator=(const Tracked& other)
    {
        name_ = other.name_;
        std::cout << "    [copy=] " << name_ << '\n';
        return *this;
    }
    Tracked& operator=(Tracked&& other) noexcept
    {
        name_ = std::exchange(other.name_, "<moved-from>");
        std::cout << "    [move=] " << name_ << '\n';
        return *this;
    }
    ~Tracked() = default;

    const std::string& name() const & { return name_; }   // Called on lvalues: return a reference.
    std::string name() && { return std::move(name_); }    // Called on rvalues: steal the string.

private:
    std::string name_;
};

// -----------------------------------------------------------------------------
// STEP 3: OVERLOADING ON LVALUE VS RVALUE
//   const T&  binds to anything (lvalues, temporaries), read-only.
//   T&&       binds ONLY to rvalues (temporaries and std::move results).
// The overload taking T&& is chosen for rvalues, so it may safely steal.
// -----------------------------------------------------------------------------
void consume(const Tracked& t) { std::cout << "  consume(const&) got " << t.name() << " -> must copy to keep it\n"; }
void consume(Tracked&& t)      { std::cout << "  consume(&&) got " << t.name() << " -> free to steal\n"; }

// -----------------------------------------------------------------------------
// STEP 4: COPY ELISION (RVO and NRVO)
// Returning a local object by value normally involves NO copy and NO move:
// the compiler constructs it directly in the caller's storage.
//   - Returning a prvalue (`return Tracked{"x"};`) is GUARANTEED elision (C++17).
//   - Returning a named local (`return t;`) is NRVO: not guaranteed, but done
//     by all major compilers; if it cannot be elided, the local is MOVED
//     automatically (never copied).
// Industrial Note: Never write `return std::move(local);` It disables NRVO and
// forces a move. g++/clang warn with -Wpessimizing-move.
// -----------------------------------------------------------------------------
Tracked make_prvalue() { return Tracked{"from prvalue"}; }
Tracked make_named()
{
    Tracked local{"from named local"};
    return local;                                  // NRVO: no copy, no move printed.
}

// -----------------------------------------------------------------------------
// STEP 5: SINK PARAMETERS - "take by value, then move"
// A function that will STORE its argument should take it by value and move it
// into place. Callers passing an lvalue pay one copy (unavoidable, they keep
// theirs); callers passing an rvalue pay only moves. One overload serves both.
// -----------------------------------------------------------------------------
class Library {
public:
    void add(Tracked book)                         // By value: a copy OR a move happens here...
    {
        books_.push_back(std::move(book));         // ...and then a cheap move into the vector.
    }
    std::size_t size() const { return books_.size(); }
    Library() { books_.reserve(8); }               // Reserve so vector growth adds no extra moves.
private:
    std::vector<Tracked> books_;
};

// -----------------------------------------------------------------------------
// STEP 6: FORWARDING REFERENCES AND PERFECT FORWARDING
// In a template, `T&&` where T is DEDUCED is not an rvalue reference but a
// FORWARDING reference ("universal reference"). It binds to everything:
//   pass an lvalue Tracked  -> T = Tracked&,  and T&& collapses to Tracked&
//   pass an rvalue Tracked  -> T = Tracked,   and T&& is Tracked&&
// Reference collapsing rule: & + & = &, & + && = &, && + & = &, && + && = &&.
// std::forward<T>(arg) restores the ORIGINAL category: it casts to rvalue only
// if an rvalue was passed. This is how std::make_unique, emplace_back and
// std::thread pass your arguments through untouched.
// -----------------------------------------------------------------------------
template <typename T>
void relay_forward(T&& arg)
{
    consume(std::forward<T>(arg));                 // Lvalue stays lvalue, rvalue stays rvalue.
}

template <typename T>
void relay_naive(T&& arg)
{
    consume(arg);                                  // BUG: a NAMED reference is always an lvalue.
}

// A tiny factory: perfectly forwards any constructor arguments.
template <typename T, typename... Args>
T make(Args&&... args)
{
    return T(std::forward<Args>(args)...);         // Pack expansion of forward per argument.
}

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: Value categories
    //   lvalue   has a name / an address you can take: x, arr[0], *ptr.
    //   prvalue  a pure temporary value: 42, a + b, Tracked{"t"}, f() returning by value.
    //   xvalue   an "eXpiring" object: the result of std::move(x). It has an
    //            identity but you have declared you no longer need its contents.
    //   rvalue = prvalue or xvalue: the things a T&& can bind to.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1/2: lvalues, rvalues and std::move ---\n";
    Tracked a{"A"};
    std::cout << "  copy-construct b from lvalue a:\n";
    Tracked b = a;                                 // a is an lvalue: copy.
    std::cout << "  move-construct c from std::move(b):\n";
    Tracked c = std::move(b);                      // std::move(b) is an xvalue: move.
    std::cout << "  b is now \"" << b.name() << "\" (only valid because our class documents it)\n";

    // -------------------------------------------------------------------------
    // STEP 2: std::move does not move anything!
    // It is just static_cast<T&&>(x): a permission slip saying "you may steal
    // from x". The actual moving happens in the move constructor/assignment
    // that then gets selected. Consequences:
    //   - std::move on a CONST object yields const T&&, which cannot bind to
    //     T&&, so the COPY constructor is chosen silently.
    //   - After moving from an object, it is in a "valid but unspecified"
    //     state: you may destroy it or assign to it, nothing else is safe to
    //     assume (for standard types like std::string, do not read it).
    // -------------------------------------------------------------------------
    const Tracked frozen{"FROZEN"};
    std::cout << "  std::move on a const object:\n";
    Tracked not_moved = std::move(frozen);         // Prints [copy]: const defeats the move.
    b = Tracked{"reborn"};                         // Reassigning a moved-from object is fine.
    std::cout << "  b after reassignment: " << b.name() << '\n';

    std::cout << "\n--- STEP 3: overloading on & / && ---\n";
    consume(a);                                    // Lvalue  -> const& overload.
    consume(Tracked{"temporary"});                 // Prvalue -> && overload.
    consume(std::move(c));                         // Xvalue  -> && overload (consume doesn't actually steal).

    std::cout << "\n--- STEP 4: copy elision ---\n";
    std::cout << "  make_prvalue():\n";
    Tracked r1 = make_prvalue();                   // No copy/move lines: guaranteed elision.
    std::cout << "  make_named():\n";
    Tracked r2 = make_named();                     // No copy/move lines: NRVO.
    std::cout << "  got " << r1.name() << " and " << r2.name() << " without a single copy or move\n";

    std::cout << "\n--- STEP 5: sink parameters ---\n";
    Library lib;
    Tracked keep{"Keep-me"};
    std::cout << "  add(lvalue): one copy into the parameter, one move into the vector\n";
    lib.add(keep);
    std::cout << "  add(temporary): parameter built in place (elision), then one move\n";
    lib.add(Tracked{"Temporary"});
    Tracked give{"Give-away"};
    std::cout << "  add(std::move(named)): two moves, zero copies\n";
    lib.add(std::move(give));
    std::cout << "  library holds " << lib.size() << " books; we still own " << keep.name() << '\n';

    std::cout << "\n--- STEP 6: perfect forwarding ---\n";
    Tracked fwd{"F"};
    std::cout << " relay_forward(lvalue):\n";
    relay_forward(fwd);                            // T = Tracked& -> const& overload.
    std::cout << " relay_forward(rvalue):\n";
    relay_forward(Tracked{"tmp1"});                // T = Tracked  -> && overload.
    std::cout << " relay_naive(rvalue):\n";
    relay_naive(Tracked{"tmp2"});                  // Lost rvalue-ness: const& overload!
    std::cout << " make<Tracked>(std::string{\"built in place\"}):\n";
    Tracked built = make<Tracked>(std::string{"built in place"});
    std::cout << "  " << built.name() << " (constructed once, no copies)\n";

    // -------------------------------------------------------------------------
    // STEP 7: Ref-qualified member functions
    // name() const &  is used on lvalues: returns a reference, no copy.
    // name() &&       is used on rvalues: the object is dying, so steal its string.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: ref-qualified members ---\n";
    std::string stolen = Tracked{"temporary-with-a-long-name"}.name(); // && overload: moves the string out.
    std::cout << "  extracted \"" << stolen << "\" from a temporary without copying it\n";

    // -------------------------------------------------------------------------
    // STEP 8: Move-only types
    // Some types represent UNIQUE ownership and delete their copy operations:
    // std::unique_ptr, std::thread, std::fstream, std::jthread, std::mutex
    // (not even movable). You can only transfer them with std::move, which
    // makes ownership transfers explicit and visible in code review.
    // -------------------------------------------------------------------------
    std::cout << "\n--- end of main ---\n";
    return 0;
}

// -----------------------------------------------------------------------------
// BUGS AND ANTI-PATTERNS (never executed)
#if 0
std::string s = "hello";
std::string t = std::move(s);
std::cout << s.size();          // Use-after-move: legal for std::string, but the
                                // value is unspecified. clang-tidy's
                                // bugprone-use-after-move flags this.

Tracked f() { Tracked x{"x"}; return std::move(x); }  // Pessimizing: blocks NRVO.

void g(Tracked&& t) { Tracked mine = t; }  // COPIES: `t` has a name, so it is an lvalue.
                                           // Write Tracked mine = std::move(t);

auto&& r = make_prvalue();      // OK (lifetime extended)...
const std::string& n = Tracked{"x"}.name(); // ...but this calls the && overload,
                                            // binding n to a temporary string: fine
                                            // here, dangerous if it returned a reference.
#endif
// -----------------------------------------------------------------------------
