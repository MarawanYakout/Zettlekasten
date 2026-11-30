// -----------------------------------------------------------------------------
// 07_stl_containers.cpp - Storing Collections of Data
//
// Concept: The Standard Template Library (STL) containers: vector, array,
//          deque, list, map, unordered_map, set, and the adaptors stack, queue
//          and priority_queue. Iterators, Big-O complexity, memory layout,
//          growth strategy, and iterator invalidation.
// Use Case: Choosing the right container is one of the most consequential
//          performance decisions in a C++ program. The rule of thumb used in
//          industry: "use std::vector unless you have measured a reason not to".
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/07_stl_containers.cpp -o 07_containers
// Run:     ./07_containers
// -----------------------------------------------------------------------------

#include <algorithm>      // std::sort, std::find.
#include <array>          // std::array.
#include <deque>          // std::deque.
#include <iostream>       // std::cout.
#include <iterator>       // std::next.
#include <list>           // std::list.
#include <map>            // std::map, std::multimap.
#include <queue>          // std::queue, std::priority_queue.
#include <set>            // std::set.
#include <stack>          // std::stack.
#include <string>         // std::string.
#include <unordered_map>  // std::unordered_map.
#include <unordered_set>  // std::unordered_set.
#include <utility>        // std::pair.
#include <vector>         // std::vector.

// -----------------------------------------------------------------------------
// BACKGROUND: BIG-O NOTATION AND WHY MEMORY LAYOUT MATTERS
// Big-O describes how the cost of an operation grows with the number of
// elements n: O(1) constant, O(log n) logarithmic (n = 1 000 000 -> ~20 steps),
// O(n) linear, O(n log n) (good sorting), O(n^2) (nested loops - beware).
//
// Big-O is not the whole story. The CPU loads memory in 64-byte "cache lines".
// Walking a CONTIGUOUS array uses every byte of every line and lets the
// hardware prefetcher stream data ahead of time. Following POINTERS (list,
// map) jumps to random addresses and stalls on each cache miss (~100 ns,
// hundreds of instructions' worth of time). That is why a vector often beats
// a list even for workloads where the list "wins" on paper.
//
// COMPLEXITY TABLE (average case)
// Container        | Access by index | Find     | Insert/erase at end | Insert/erase middle | Ordered?
// -----------------+-----------------+----------+---------------------+---------------------+---------
// vector           | O(1)            | O(n)     | O(1) amortized      | O(n)                | insertion
// array            | O(1)            | O(n)     | fixed size          | fixed size          | insertion
// deque            | O(1)            | O(n)     | O(1) both ends      | O(n)                | insertion
// list             | -               | O(n)     | O(1) both ends      | O(1) with iterator  | insertion
// map / set        | -               | O(log n) | O(log n)            | O(log n)            | sorted
// unordered_map/set| -               | O(1) avg | O(1) avg            | O(1) avg            | none
//                                       (O(n) worst case for unordered, when many keys collide)
// -----------------------------------------------------------------------------

// Helper: print any container whose elements can be streamed with <<.
// It is a function TEMPLATE (lesson 12): the compiler generates one version
// per container type it is called with.
template <typename Container>
void print(const std::string& label, const Container& c)
{
    std::cout << label << ":";
    for (const auto& element : c) {      // const auto&: no copies, read-only.
        std::cout << ' ' << element;
    }
    std::cout << '\n';
}

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: std::vector - the default container
    // Memory: three pointers on the stack (begin, end, end-of-capacity) and one
    // contiguous block on the heap. When it runs out of capacity it allocates
    // a bigger block (libstdc++ doubles, MSVC grows by 1.5x), MOVES or copies
    // the elements over, and frees the old block. Doubling makes push_back
    // "amortized O(1)": the rare expensive copy is spread over many cheap pushes.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: vector ---\n";
    std::vector<int> v;                               // Empty: no heap allocation yet.
    std::cout << "sizeof(std::vector<int>) = " << sizeof(v) << " (3 pointers)\n";
    std::cout << "capacity growth while pushing 17 ints:";
    std::size_t last_capacity = v.capacity();
    for (int i = 0; i < 17; ++i) {
        v.push_back(i);                               // Append at the end.
        if (v.capacity() != last_capacity) {          // A reallocation happened.
            last_capacity = v.capacity();
            std::cout << ' ' << last_capacity;
        }
    }
    std::cout << '\n';

    std::vector<int> reserved;
    reserved.reserve(1000);                           // ONE allocation up front.
    std::cout << "after reserve(1000): size = " << reserved.size()
              << ", capacity = " << reserved.capacity() << '\n';

    std::vector<std::string> words{"delta", "alpha", "charlie"};
    words.emplace_back("bravo");                      // Constructs the string IN PLACE in the vector.
    words.insert(words.begin(), "zulu");              // O(n): shifts every element right.
    words.erase(words.begin() + 1);                   // O(n): shifts elements left. Removes "delta".
    print("words", words);
    std::sort(words.begin(), words.end());            // Algorithms work on iterator ranges.
    print("sorted", words);

    std::vector<int> evens_removed{1, 2, 3, 4, 5, 6, 7, 8};
    std::erase_if(evens_removed, [](int x) { return x % 2 == 0; }); // C++20: one call, O(n).
    print("erase_if even", evens_removed);
    // Industrial Note: Erasing in a loop one element at a time is O(n^2). Use
    // std::erase / std::erase_if (C++20) or the older erase-remove idiom.

    // -------------------------------------------------------------------------
    // STEP 2: Iterators - the glue between containers and algorithms
    // An iterator is a generalized pointer: *it reads the element, ++it moves
    // to the next. Every container offers begin() (first element) and end()
    // (ONE PAST the last element). The range [begin, end) is "half-open", so
    // an empty container has begin() == end().
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: iterators ---\n";
    std::cout << "manual iteration:";
    for (auto it = v.begin(); it != v.end(); it += 4) {  // Random-access iterators support +=.
        std::cout << ' ' << *it;
        if (v.end() - it <= 4) { break; }             // Avoid stepping beyond end() (UB).
    }
    std::cout << '\n';
    if (auto found = std::find(v.begin(), v.end(), 7); found != v.end()) {
        std::cout << "found 7 at index " << (found - v.begin()) << '\n';
    }

    // ITERATOR INVALIDATION: the #1 container bug. When a vector reallocates,
    // every pointer, reference and iterator to its old block now dangles.
#if 0
    std::vector<int> nums{1, 2, 3};
    int& first = nums[0];
    nums.push_back(4);           // May reallocate: `first` now refers to freed memory.
    std::cout << first;          // UB (AddressSanitizer: heap-use-after-free).

    for (auto it = nums.begin(); it != nums.end(); ++it) {
        if (*it == 2) nums.erase(it);   // `it` is invalid after erase; ++it is UB.
    }                                   // Fix: it = nums.erase(it); and don't ++ in that case.
#endif

    // -------------------------------------------------------------------------
    // STEP 3: std::array - fixed size, zero overhead
    // The size is part of the type and the elements live INSIDE the object
    // (on the stack for a local). No heap, no capacity, same speed as a C
    // array, but it knows its size, can be copied, and works with algorithms.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: array ---\n";
    std::array<double, 4> rgba{0.2, 0.4, 0.6, 1.0};
    std::cout << "sizeof(std::array<double,4>) = " << sizeof(rgba) << " (exactly 4 doubles)\n";
    print("rgba", rgba);
    std::array<double, 4> copy = rgba;                // C arrays cannot be assigned; std::array can.
    std::cout << "copy == rgba ? " << std::boolalpha << (copy == rgba) << '\n';

    // -------------------------------------------------------------------------
    // STEP 4: std::deque - double-ended queue
    // Stored as a sequence of fixed-size chunks plus an index of chunks, so
    // push_front and push_back are both O(1) and never move existing elements
    // (references to elements stay valid on push at either end).
    // Not contiguous: you cannot pass it to C APIs expecting a plain array.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 4: deque ---\n";
    std::deque<int> dq{3, 4};
    dq.push_front(2);
    dq.push_front(1);
    dq.push_back(5);
    print("deque", dq);
    dq.pop_front();
    dq.pop_back();
    print("after pops", dq);

    // -------------------------------------------------------------------------
    // STEP 5: std::list - doubly linked list
    // Each element is a separate heap node with prev/next pointers (16 bytes
    // of overhead per element). O(1) insert/erase anywhere IF you already hold
    // an iterator, and splice() moves nodes between lists without copying.
    // Industrial Note: Rarely the right choice: poor cache behaviour usually
    // makes it slower than vector, even for middle insertions.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: list ---\n";
    std::list<std::string> playlist{"intro", "verse", "outro"};
    auto pos = std::next(playlist.begin(), 2);        // Iterator to "outro" (list iterators can only ++/--).
    playlist.insert(pos, "chorus");                   // O(1): just relinks pointers.
    print("playlist", playlist);

    // -------------------------------------------------------------------------
    // STEP 6: std::map - sorted key/value pairs (a red-black tree)
    // Keys are kept in sorted order (by operator< by default), lookups are
    // O(log n), and iteration visits keys in order.
    // WARNING: map[key] INSERTS a default value if the key is missing. For a
    // pure lookup use find() or contains() (C++20).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: map ---\n";
    std::map<std::string, int> population{{"Lagos", 15}, {"Cairo", 22}};
    population["Tokyo"] = 37;                         // Insert or overwrite.
    population.insert({"Cairo", 99});                 // insert() does NOT overwrite an existing key.
    population.insert_or_assign("Lagos", 16);         // C++17: explicit overwrite.
    for (const auto& [city, millions] : population) { // Structured binding over pair<const Key, Value>.
        std::cout << "  " << city << " -> " << millions << "M\n";  // Alphabetical order.
    }
    std::cout << "contains(\"Paris\") = " << population.contains("Paris") << '\n';
    std::cout << "size before population[\"Paris\"] read: " << population.size();
    [[maybe_unused]] int paris = population["Paris"]; // Oops: inserts {"Paris", 0}!
    std::cout << ", after: " << population.size() << " (operator[] inserted a key)\n";

    // -------------------------------------------------------------------------
    // STEP 7: std::unordered_map - hash table
    // A hash function turns each key into a bucket number; average O(1)
    // lookup. No ordering: iteration order is unspecified and can change after
    // a rehash, so never let program output depend on it (we sort before
    // printing). Worst case O(n) if many keys land in the same bucket.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: unordered_map ---\n";
    std::unordered_map<std::string, int> word_count;
    const std::vector<std::string> text{"to", "be", "or", "not", "to", "be"};
    for (const std::string& w : text) {
        ++word_count[w];                              // Here operator[]'s insert-zero behaviour is exactly what we want.
    }
    std::vector<std::pair<std::string, int>> sorted_counts(word_count.begin(), word_count.end());
    std::sort(sorted_counts.begin(), sorted_counts.end());   // Deterministic output.
    for (const auto& [word, count] : sorted_counts) {
        std::cout << "  " << word << ": " << count << '\n';
    }
    if (auto it = word_count.find("be"); it != word_count.end()) {
        std::cout << "lookup \"be\" -> " << it->second << '\n';
    }

    // -------------------------------------------------------------------------
    // STEP 8: std::set and std::unordered_set - unique keys only
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 8: set ---\n";
    std::set<int> unique_sorted{5, 1, 4, 1, 5, 9, 2, 6, 5};   // Duplicates are dropped.
    print("set", unique_sorted);
    const auto [where, inserted] = unique_sorted.insert(4);   // insert returns {iterator, bool}.
    std::cout << "insert(4) inserted? " << inserted << " (already present: " << *where << ")\n";
    std::cout << "first element >= 3: " << *unique_sorted.lower_bound(3) << " (O(log n) range query)\n";
    std::unordered_set<std::string> seen{"alice", "bob"};
    std::cout << "seen.contains(\"bob\") = " << seen.contains("bob") << '\n';

    // -------------------------------------------------------------------------
    // STEP 9: Container adaptors - restricted interfaces over other containers
    //   stack           LIFO (last in, first out), on top of deque by default.
    //   queue           FIFO (first in, first out), on top of deque.
    //   priority_queue  always pops the LARGEST element; a binary heap in a vector.
    //                   push/pop O(log n), top O(1).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 9: adaptors ---\n";
    std::stack<int> undo;
    undo.push(1); undo.push(2); undo.push(3);
    std::cout << "stack pops:";
    while (!undo.empty()) { std::cout << ' ' << undo.top(); undo.pop(); }
    std::cout << '\n';

    std::queue<std::string> line;
    line.push("first"); line.push("second"); line.push("third");
    std::cout << "queue pops:";
    while (!line.empty()) { std::cout << ' ' << line.front(); line.pop(); }
    std::cout << '\n';

    std::priority_queue<int> urgent;
    for (int p : {3, 9, 1, 7}) { urgent.push(p); }
    std::cout << "priority_queue pops:";
    while (!urgent.empty()) { std::cout << ' ' << urgent.top(); urgent.pop(); }
    std::cout << '\n';

    // -------------------------------------------------------------------------
    // STEP 10: Choosing a container (decision guide)
    //   Need a sequence?                         -> vector.
    //   Size fixed at compile time?              -> array.
    //   Push/pop at BOTH ends?                   -> deque.
    //   Lookup by key, need sorted order/ranges? -> map / set.
    //   Lookup by key, order irrelevant?         -> unordered_map / unordered_set.
    //   Need stable addresses + splicing?        -> list (measure first!).
    // Industrial Note: For a few dozen elements, a linear search through a
    // sorted vector usually beats map and unordered_map because of the cache.
    // -------------------------------------------------------------------------
    std::multimap<int, std::string> by_age{{30, "Ann"}, {25, "Bob"}, {30, "Cid"}};
    std::cout << "\n--- STEP 10: multimap allows duplicate keys ---\n";
    std::cout << "people aged 30:";
    auto [lo, hi] = by_age.equal_range(30);           // All entries with key 30.
    for (auto it = lo; it != hi; ++it) {
        std::cout << ' ' << it->second;
    }
    std::cout << '\n';
    return 0;
}
