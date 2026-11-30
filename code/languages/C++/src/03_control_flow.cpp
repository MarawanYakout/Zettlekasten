// -----------------------------------------------------------------------------
// 03_control_flow.cpp - Making Decisions and Repeating Work
//
// Concept: Boolean logic and short-circuiting, if/else, if and switch with
//          initializers (C++17), scoped enums (enum class), the conditional
//          operator, while/do-while/for loops, range-based for (including the
//          C++20 init-statement form), break/continue, and [[likely]].
// Use Case: Every non-trivial program branches ("is the password correct?")
//          and loops ("for every pixel..."). Clean control flow is the
//          difference between code you can reason about and spaghetti.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/03_control_flow.cpp -o 03_flow
// Run:     ./03_flow
// -----------------------------------------------------------------------------

#include <array>      // std::array: a fixed-size array that knows its own length.
#include <iostream>   // std::cout.
#include <map>        // std::map: sorted key->value container (used for if-with-init).
#include <string>     // std::string: a growable text string.
#include <vector>     // std::vector: a growable array.

// -----------------------------------------------------------------------------
// BACKGROUND: WHAT THE CPU ACTUALLY DOES
// The CPU executes instructions one after another. To branch, the compiler
// emits a comparison (`cmp`) followed by a conditional jump (`jle`, `jne`...),
// exactly as in Assembly lesson 04. A loop is just a conditional jump that
// goes *backwards*. Everything in this lesson compiles down to those two ideas.
// Modern CPUs guess ("predict") which way a branch will go and start running
// that path early. A wrong guess costs ~15-20 cycles, which is why predictable
// branches are fast and random ones are slow.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// A SCOPED ENUMERATION (enum class)
// An enum gives names to a small set of related constants. `enum class`
// (C++11) is the modern, safe form:
//   - its names are scoped:  TrafficLight::Red, not just Red (no collisions),
//   - it does NOT silently convert to int, so `light + 1` is a compile error,
//   - you may choose the underlying integer type (here: 1 byte).
// Industrial Note: Prefer enum class over plain C `enum` in all new code.
// -----------------------------------------------------------------------------
enum class TrafficLight : unsigned char { Red, Yellow, Green };

// A helper that converts the enum to text, using a switch (see STEP 4).
const char* to_string(TrafficLight light)
{
    switch (light) {                         // Jump straight to the matching case.
        case TrafficLight::Red:    return "Red";
        case TrafficLight::Yellow: return "Yellow";
        case TrafficLight::Green:  return "Green";
    }
    // With every enumerator handled and no `default`, -Wswitch (in -Wall)
    // warns us the day someone adds TrafficLight::Blue and forgets this switch.
    return "Unknown";                        // Only reachable with a corrupted value.
}

int main()
{
    std::cout << std::boolalpha;             // Print true/false, not 1/0.

    // -------------------------------------------------------------------------
    // STEP 1: Comparisons, logic and short-circuit evaluation
    //   ==  !=  <  <=  >  >=      produce a bool.
    //   &&  (and)   ||  (or)   !  (not)
    // && and || evaluate left to right and STOP as soon as the answer is known.
    // That is not just an optimization: code relies on it for safety.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: logic ---\n";
    int age = 20;
    bool has_ticket = true;
    std::cout << "adult and has ticket: " << (age >= 18 && has_ticket) << '\n';
    std::cout << "child or no ticket  : " << (age < 18 || !has_ticket) << '\n';

    std::vector<int> scores{};               // An empty vector.
    // Safe: if scores.empty() is true, the right side (scores[0]) is never
    // evaluated, so we never read element 0 of an empty vector (which is UB).
    if (scores.empty() || scores[0] < 50) {
        std::cout << "short-circuit protected us from reading an empty vector\n";
    }

    // -------------------------------------------------------------------------
    // STEP 2: if / else if / else
    // Conditions are checked top to bottom; the first true branch runs and the
    // rest are skipped. Always use braces, even for one-line bodies: it
    // prevents the infamous "goto fail" style bugs when a line is added later.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: if/else ---\n";
    for (int temperature : {-5, 12, 28}) {   // Range-for over a brace list (STEP 6).
        if (temperature < 0) {
            std::cout << temperature << "C: freezing\n";
        } else if (temperature < 20) {
            std::cout << temperature << "C: mild\n";
        } else {
            std::cout << temperature << "C: warm\n";
        }
    }

    // The conditional ("ternary") operator: condition ? value_if_true : value_if_false.
    // It is an *expression*, so it can initialize a const variable.
    const std::string parity = (age % 2 == 0) ? "even" : "odd";
    std::cout << "age " << age << " is " << parity << '\n';

    // -------------------------------------------------------------------------
    // STEP 3: if with an initializer (C++17)
    //     if (init-statement; condition) { ... }
    // The variable declared in the init-statement is visible in the if AND
    // else branches, and dies right after. This keeps temporary helpers out
    // of the surrounding scope, so they cannot be misused later.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: if with initializer ---\n";
    const std::map<std::string, int> stock{{"apple", 12}, {"pear", 0}};
    for (const std::string fruit : {"apple", "pear", "kiwi"}) {
        if (auto it = stock.find(fruit); it == stock.end()) {
            std::cout << fruit << ": not sold here\n";        // `it` is in scope here...
        } else if (it->second == 0) {
            std::cout << fruit << ": sold out\n";             // ...and here...
        } else {
            std::cout << fruit << ": " << it->second << " in stock\n";
        }
    }                                                         // ...but not here.

    // -------------------------------------------------------------------------
    // STEP 4: switch
    // switch compares one integral or enum value against constant case labels.
    // For dense labels the compiler often emits a *jump table*: one indexed
    // jump instead of a chain of comparisons, so it is O(1) regardless of the
    // number of cases.
    // Each case falls through into the next unless you `break` (or return).
    // Accidental fall-through is a classic bug, so -Wimplicit-fallthrough
    // (in -Wextra) warns unless you mark intent with [[fallthrough]].
    // switch also accepts an initializer since C++17.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 4: switch ---\n";
    for (int day = 1; day <= 7; ++day) {
        std::cout << "day " << day << ':';
        switch (const int weekday = day % 7; weekday) {      // Initializer + value.
            case 6:                                           // Saturday...
                std::cout << " Saturday, and also";
                [[fallthrough]];                              // Deliberate: continue into case 0's code.
            case 0:                                           // ...and Sunday share the weekend text.
                std::cout << " weekend\n";
                break;                                        // Leave the switch.
            case 5:
                std::cout << " Friday, almost weekend\n";
                break;
            default:                                          // Anything not listed above.
                std::cout << " workday (weekday index " << weekday << ")\n";
                break;
        }
    }
    const TrafficLight light = TrafficLight::Yellow;
    std::cout << "the light is " << to_string(light) << '\n';
    // std::cout << (light == 1);  // ERROR: enum class does not convert to int.
    std::cout << "its underlying value is " << static_cast<int>(light) << '\n';

    // -------------------------------------------------------------------------
    // STEP 5: while and do-while
    // while checks the condition BEFORE each iteration (may run zero times).
    // do-while checks AFTER (always runs at least once).
    // The Collatz sequence is a classic: if n is even halve it, otherwise
    // compute 3n+1; it (empirically) always reaches 1.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: while / do-while ---\n";
    int n = 6;
    int steps = 0;
    std::cout << "Collatz from 6:";
    while (n != 1) {                          // Check first.
        std::cout << ' ' << n;
        n = (n % 2 == 0) ? n / 2 : 3 * n + 1;
        ++steps;                              // Pre-increment: add one. (For ints, ++x and x++ cost the same.)
    }
    std::cout << " 1  (" << steps << " steps)\n";

    int attempts = 0;
    do {                                      // Body runs before the first check.
        ++attempts;
    } while (attempts < 3);
    std::cout << "do-while ran " << attempts << " times\n";

    // -------------------------------------------------------------------------
    // STEP 6: Classic for loop versus range-based for
    // Classic:  for (init; condition; step) { body }
    // Range-for: for (element : range) { body }   (C++11)
    // Range-for works on anything with begin()/end(): arrays, every standard
    // container, strings, brace lists. It cannot run off the end, so it
    // eliminates off-by-one errors. Prefer it whenever you do not need the index.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: for loops ---\n";
    std::array<int, 5> primes{2, 3, 5, 7, 11};

    std::cout << "classic for :";
    for (std::size_t i = 0; i < primes.size(); ++i) {    // size_t matches size()'s type: no sign warning.
        std::cout << ' ' << primes[i];
    }
    std::cout << '\n';

    std::cout << "range-for   :";
    for (int p : primes) {                    // p is a COPY of each element (fine for small types).
        std::cout << ' ' << p;
    }
    std::cout << '\n';

    for (int& p : primes) {                   // int& is a REFERENCE: modifies the real elements.
        p *= 10;
    }
    std::cout << "after *10   :";
    for (const int& p : primes) {             // const&: no copy, no modification. Best for big types.
        std::cout << ' ' << p;
    }
    std::cout << '\n';

    // C++20: range-for with an init-statement, perfect for a running index.
    std::cout << "with index  :";
    for (int index = 0; const int p : primes) {
        std::cout << " [" << index++ << "]=" << p;
    }
    std::cout << '\n';

    // -------------------------------------------------------------------------
    // STEP 7: break and continue
    // continue skips the rest of THIS iteration; break leaves the loop entirely.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: break / continue ---\n";
    std::cout << "odd numbers until the first above 12:";
    for (int i = 0; ; ++i) {                  // An empty condition means "forever".
        if (i % 2 == 0) {
            continue;                         // Even: skip to ++i.
        }
        if (i > 12) {
            break;                            // Done: leave the loop.
        }
        std::cout << ' ' << i;
    }
    std::cout << '\n';

    // break only exits the INNERMOST loop. To leave nested loops, put them in
    // a function and `return`, or use a flag (shown here). (`goto` also works
    // and is legal, but is rarely accepted in code review.)
    bool found = false;
    for (int row = 0; row < 5 && !found; ++row) {
        for (int col = 0; col < 5; ++col) {
            if (row * col == 6) {
                std::cout << "first cell with row*col==6: (" << row << ',' << col << ")\n";
                found = true;
                break;                        // Leaves only the inner loop; the flag stops the outer one.
            }
        }
    }

    // -------------------------------------------------------------------------
    // STEP 8: [[likely]] / [[unlikely]] (C++20)
    // These attributes tell the optimizer which branch is the hot path, so it
    // can lay out the common case as straight-line code. They change speed,
    // never behaviour. Use them only after profiling proves it helps.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 8: [[likely]] ---\n";
    int errors = 0;
    for (int request = 0; request < 1000; ++request) {
        if (request % 250 != 0) [[likely]] {
            continue;                         // The common, fast path.
        } else [[unlikely]] {
            ++errors;                         // The rare path.
        }
    }
    std::cout << "rare branch taken " << errors << " times out of 1000\n";

    // -------------------------------------------------------------------------
    // STEP 9: Classic loop bugs (shown, never executed)
    // -------------------------------------------------------------------------
#if 0
    // 1. Unsigned countdown never ends: size_t is never negative, so i >= 0
    //    is always true. After 0, --i wraps to 18446744073709551615.
    for (std::size_t i = primes.size() - 1; i >= 0; --i) { }
    //    Fix: for (std::size_t i = primes.size(); i-- > 0; ) { ... }

    // 2. Off-by-one: <= reads one element past the end (undefined behaviour).
    for (std::size_t i = 0; i <= primes.size(); ++i) { std::cout << primes[i]; }

    // 3. Assignment instead of comparison: always true, and changes x!
    if (x = 5) { }      // -Wparentheses warns. Write (x == 5).
#endif
    std::cout << "\nAll control-flow demos finished.\n";
    return 0;
}
