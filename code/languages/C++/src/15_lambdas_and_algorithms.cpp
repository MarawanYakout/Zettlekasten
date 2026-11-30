// -----------------------------------------------------------------------------
// 15_lambdas_and_algorithms.cpp - Behaviour as a Value, Loops as Vocabulary
//
// Concept: Lambda expressions (captures by value/reference, init-captures,
//          mutable, generic and template lambdas, immediately-invoked
//          lambdas), what the compiler generates for a lambda, std::function
//          and its cost, the <algorithm>/<numeric> toolbox, comparators and
//          strict weak ordering, and C++20 ranges (projections, lazy views,
//          pipelines with |).
// Use Case: Sorting records by any field, filtering and transforming data,
//          callbacks, event handlers, and custom predicates. Replacing
//          hand-written loops with named algorithms makes intent obvious and
//          removes whole classes of off-by-one bugs.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/15_lambdas_and_algorithms.cpp -o 15_lambdas
// Run:     ./15_lambdas
// -----------------------------------------------------------------------------

#include <algorithm>   // sort, find_if, count_if, transform, partition, ... and std::ranges::*.
#include <functional>  // std::function, std::greater.
#include <iostream>    // std::cout.
#include <iterator>    // std::back_inserter.
#include <memory>      // std::make_unique.
#include <numeric>     // std::accumulate, std::iota.
#include <ranges>      // std::views::filter, transform, take, iota, reverse.
#include <string>      // std::string.
#include <vector>      // std::vector.

struct Employee {
    std::string name;
    std::string team;
    int salary;
};

// Print helper for any range of streamable elements.
// It takes a FORWARDING reference (Range&&, lesson 13) rather than
// `const Range&` on purpose: some C++20 views, notably views::filter, cache
// their begin() the first time it is computed, so they can only be iterated
// through a NON-const reference. Generic code that accepts views should take
// them by forwarding reference (or by value: views are cheap to copy).
template <typename Range>
void show(const std::string& label, Range&& range)
{
    std::cout << "  " << label << ":";
    for (const auto& x : range) { std::cout << ' ' << x; }
    std::cout << '\n';
}

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: Lambda anatomy
    //     [captures] (parameters) -> return_type { body }
    // The compiler turns every lambda into an unnamed CLASS (a "closure type")
    // with an operator() and one data member per captured variable, then
    // creates one object of it. So this lambda:
    //     auto add_n = [n](int x) { return x + n; };
    // is compiled roughly as:
    //     struct __lambda_1 { int n; int operator()(int x) const { return x + n; } };
    //     auto add_n = __lambda_1{n};
    // Calls are direct and easily inlined: lambdas are zero-overhead.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: lambda basics ---\n";
    auto square = [](int x) { return x * x; };            // No captures: return type deduced (int).
    auto divide = [](double a, double b) -> double {      // Explicit return type.
        return b == 0.0 ? 0.0 : a / b;
    };
    std::cout << "  square(7) = " << square(7) << ", divide(1, 4) = " << divide(1, 4) << '\n';
    std::cout << "  sizeof(capture-less lambda) = " << sizeof(square) << " (an empty class)\n";

    // -------------------------------------------------------------------------
    // STEP 2: Captures - how a lambda sees the surrounding variables
    //   [x]      copy x into the closure (snapshot at creation time)
    //   [&x]     refer to x (sees later changes; x must outlive the lambda!)
    //   [=] [&]  capture everything USED, by copy / by reference (be explicit
    //            in production code: implicit captures hide dependencies)
    //   [y = expr]   init-capture (C++14): a new member initialized by expr,
    //                e.g. [p = std::move(ptr)] to move a unique_ptr in.
    //   [this]       capture the object pointer inside member functions.
    // By default operator() is const, so by-copy captures cannot be modified;
    // `mutable` lifts that restriction (the copy inside the lambda changes).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: captures ---\n";
    int base = 10;
    auto by_value = [base](int x) { return x + base; };   // Snapshot: base == 10 forever.
    auto by_ref = [&base](int x) { return x + base; };    // Live view of base.
    base = 100;
    std::cout << "  by_value(1) = " << by_value(1) << ", by_ref(1) = " << by_ref(1) << '\n';
    std::cout << "  sizeof(by_value) = " << sizeof(by_value) << " (holds one int)\n";

    int calls = 0;
    auto counter = [calls]() mutable { return ++calls; }; // Its OWN copy of calls.
    counter();
    counter();
    std::cout << "  mutable counter returned " << counter() << ", outer calls still " << calls << '\n';

    auto owned = std::make_unique<std::string>("moved into the lambda");
    auto holder = [text = std::move(owned)] { return *text; }; // The closure now owns the string.
    std::cout << "  init-capture: \"" << holder() << "\", outer pointer is "
              << (owned ? "set" : "null") << '\n';

    // -------------------------------------------------------------------------
    // STEP 3: Generic lambdas, template lambdas, immediately-invoked lambdas
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: generic and template lambdas ---\n";
    auto twice = [](const auto& x) { return x + x; };     // A template operator() (C++14).
    std::cout << "  twice(21) = " << twice(21) << ", twice(std::string) = "
              << twice(std::string{"ab"}) << '\n';
    auto first_of = []<typename T>(const std::vector<T>& v) { return v.front(); }; // C++20 syntax.
    std::cout << "  first_of(vector<double>) = " << first_of(std::vector<double>{2.5, 3.5}) << '\n';

    // IIFE: initialize a const variable with logic too complex for one expression.
    const std::string level = [&] {
        if (base > 50) { return "high"; }
        return "low";
    }();                                                  // Note the () that calls it immediately.
    std::cout << "  IIFE-initialized const: " << level << '\n';

    // -------------------------------------------------------------------------
    // STEP 4: std::function - a type-erased callable
    // Every lambda has its own unique type, so you cannot write that type in a
    // struct member or a vector. std::function<R(Args...)> can hold ANY
    // callable with a matching signature. The price: an indirect call that
    // the optimizer usually cannot inline, and possibly a heap allocation for
    // large captures. Use `auto` or a template parameter when you can, and
    // std::function when you must store heterogeneous callbacks.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 4: std::function ---\n";
    std::vector<std::function<int(int)>> pipeline{
        square,                                           // A lambda.
        [](int x) { return x + 1; },                      // Another lambda.
        std::negate<int>{},                               // A standard function object.
    };
    int value = 3;
    for (const auto& step : pipeline) { value = step(value); }
    std::cout << "  -(3^2 + 1) = " << value << '\n';
    std::cout << "  sizeof(std::function<int(int)>) = " << sizeof(std::function<int(int)>) << '\n';

    // -------------------------------------------------------------------------
    // STEP 5: Classic algorithms (iterator pairs)
    // Every algorithm takes a half-open range [first, last). Their names say
    // what the loop does, and their complexity is guaranteed by the standard.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: <algorithm> and <numeric> ---\n";
    std::vector<int> v(10);
    std::iota(v.begin(), v.end(), 1);                     // 1, 2, ..., 10.
    show("iota", v);
    std::cout << "  accumulate = " << std::accumulate(v.begin(), v.end(), 0) << '\n'; // Sum. O(n).
    std::cout << "  product    = " << std::accumulate(v.begin(), v.end(), 1LL,
                                                          [](long long acc, int x) { return acc * x; })
              << " (init 1LL makes the accumulator a long long)\n";
    std::cout << "  count_if even = " << std::count_if(v.begin(), v.end(), [](int x) { return x % 2 == 0; }) << '\n';
    std::cout << "  any_of > 9: " << std::boolalpha << std::any_of(v.begin(), v.end(), [](int x) { return x > 9; })
              << ", all_of > 0: " << std::all_of(v.begin(), v.end(), [](int x) { return x > 0; }) << '\n';

    if (auto it = std::find_if(v.begin(), v.end(), [](int x) { return x * x > 30; }); it != v.end()) {
        std::cout << "  first x with x*x > 30: " << *it << '\n';
    }

    std::vector<int> squares;
    std::transform(v.begin(), v.end(), std::back_inserter(squares), square); // back_inserter calls push_back.
    show("transform square", squares);

    std::vector<int> odds;
    std::copy_if(v.begin(), v.end(), std::back_inserter(odds), [](int x) { return x % 2 == 1; });
    show("copy_if odd", odds);

    std::vector<int> mixed{5, 3, 8, 1, 9, 2, 8, 3};
    std::sort(mixed.begin(), mixed.end());                // O(n log n), introsort.
    show("sort", mixed);
    mixed.erase(std::unique(mixed.begin(), mixed.end()), mixed.end()); // unique compacts, erase trims.
    show("unique+erase", mixed);
    std::cout << "  binary_search 8: " << std::binary_search(mixed.begin(), mixed.end(), 8)
              << " (O(log n), requires sorted input)\n";
    std::sort(mixed.begin(), mixed.end(), std::greater<>{}); // Descending with a standard comparator.
    show("sort descending", mixed);
    auto [min_it, max_it] = std::minmax_element(mixed.begin(), mixed.end());
    std::cout << "  min = " << *min_it << ", max = " << *max_it << '\n';

    // -------------------------------------------------------------------------
    // STEP 6: Custom comparators and strict weak ordering
    // A comparator must behave like "<": irreflexive (comp(a,a) is false),
    // transitive, and consistent. Using "<=" breaks this and makes std::sort
    // undefined behaviour (real-world crashes: it can read past the range).
    // std::stable_sort keeps equal elements in their original order.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: sorting records ---\n";
    std::vector<Employee> staff{
        {"Ada", "eng", 120}, {"Bob", "ops", 90}, {"Cy", "eng", 110},
        {"Di", "ops", 95},   {"Eve", "sec", 130},
    };
    std::stable_sort(staff.begin(), staff.end(),
                     [](const Employee& a, const Employee& b) { return a.team < b.team; });
    std::cout << "  stable by team:";
    for (const auto& e : staff) { std::cout << ' ' << e.name << '(' << e.team << ')'; }
    std::cout << "  <- Ada stays before Cy\n";
    const std::string wanted_team = "ops";
    const auto ops_total = std::accumulate(staff.begin(), staff.end(), 0,
        [&wanted_team](int acc, const Employee& e) {      // Capture by reference: no copy of the string.
            return e.team == wanted_team ? acc + e.salary : acc;
        });
    std::cout << "  ops payroll = " << ops_total << '\n';

    // -------------------------------------------------------------------------
    // STEP 7: C++20 ranges
    // std::ranges:: algorithms take the whole container (no begin/end pairs)
    // and accept a PROJECTION: a function applied to each element before
    // comparing, e.g. "sort by salary" is just &Employee::salary.
    // VIEWS are lazy, non-owning adaptors. Nothing is computed until you
    // iterate, no intermediate vectors are allocated, and they compose with |.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: ranges and views ---\n";
    std::ranges::sort(staff, std::ranges::greater{}, &Employee::salary); // Projection onto a member.
    std::cout << "  by salary desc:";
    for (const auto& e : staff) { std::cout << ' ' << e.name << '=' << e.salary; }
    std::cout << '\n';
    auto top = std::ranges::max_element(staff, {}, &Employee::salary);
    std::cout << "  top earner: " << top->name << '\n';

    auto even_squares = std::views::iota(1)               // 1, 2, 3, ... (infinite, lazy!)
                      | std::views::filter([](int x) { return x % 2 == 0; })
                      | std::views::transform([](int x) { return x * x; })
                      | std::views::take(5);              // Stops after 5: the infinite range is safe.
    show("first 5 even squares", even_squares);

    auto names_reversed = staff
                        | std::views::transform(&Employee::name)
                        | std::views::reverse;
    show("names reversed", names_reversed);
    std::cout << "  ranges::count_if(team==eng) = "
              << std::ranges::count_if(staff, [](const std::string& t) { return t == "eng"; }, &Employee::team)
              << '\n';

    // -------------------------------------------------------------------------
    // STEP 8: Pitfalls (never executed)
    // -------------------------------------------------------------------------
#if 0
    std::function<int()> make_bad() {
        int local = 5;
        return [&local] { return local; };   // Captures a reference to a dying local: dangling!
    }
    std::sort(v.begin(), v.end(), [](int a, int b) { return a <= b; }); // Not a strict weak ordering: UB.
    auto view = std::vector<int>{1, 2, 3} | std::views::reverse; // ERROR (good!): view over a temporary.
#endif
    return 0;
}

// -----------------------------------------------------------------------------
// ALGORITHM COMPLEXITY CHEAT SHEET
//   find, find_if, count, accumulate, transform, copy_if, any_of ... O(n)
//   sort, stable_sort (n log n; stable may use extra memory), partial_sort
//   nth_element (O(n) average: "median of a vector")
//   binary_search, lower_bound, upper_bound, equal_range (O(log n), sorted input)
//   unique, remove, remove_if (O(n); they MOVE elements, then you erase())
// Industrial Note: "No raw loops" (Sean Parent): when a loop implements a
// known algorithm, call the algorithm. Readers recognize std::partition in a
// second; a hand-written partition loop must be read line by line.
// -----------------------------------------------------------------------------
