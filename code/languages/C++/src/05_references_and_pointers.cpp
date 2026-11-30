// -----------------------------------------------------------------------------
// 05_references_and_pointers.cpp - Addresses, Aliases and Memory
//
// Concept: Memory addresses, pointers (&, *, ->, nullptr), pointer arithmetic
//          and arrays, references as aliases, const correctness, the process
//          memory layout (stack vs heap), raw new/delete and the bugs they cause.
// Use Case: Pointers are how C++ talks about memory directly: data structures,
//          operating systems, drivers, game engines and every C library rely
//          on them. References are how modern C++ passes objects efficiently.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/05_references_and_pointers.cpp -o 05_pointers
// Run:     ./05_pointers
// -----------------------------------------------------------------------------

#include <cstddef>    // std::ptrdiff_t: the signed type of "pointer minus pointer".
#include <iostream>   // std::cout.
#include <string>     // std::string.

// -----------------------------------------------------------------------------
// BACKGROUND: THE MEMORY LAYOUT OF A RUNNING PROCESS (Linux x86_64)
//
//   high addresses  +---------------------------+
//                   |  STACK  (grows downward)  |  local variables, return addresses.
//                   |            |              |  Automatic: freed when a function returns.
//                   |            v              |  Small (8 MiB by default), very fast.
//                   |                           |
//                   |            ^              |
//                   |            |              |
//                   |  HEAP   (grows upward)    |  `new`/malloc. Lives until you free it.
//                   +---------------------------+  Large, slower to allocate.
//                   |  .bss   zero-initialized globals
//                   |  .data  initialized globals
//                   |  .rodata string literals, constants
//   low addresses   |  .text  your machine code
//                   +---------------------------+
//
// Every byte in this picture has an address (a 64-bit number). A POINTER is
// simply a variable that stores such an address. Addresses change on every
// run because of ASLR (Address Space Layout Randomization, a security
// feature), so this program never prints raw addresses: the output would not
// be reproducible. It prints *differences* between addresses instead.
// -----------------------------------------------------------------------------

struct Point {           // A tiny struct used to demonstrate the -> operator.
    int x;
    int y;
};

// Takes a pointer: the caller passes an address, nullptr means "no point".
void print_point(const Point* p)
{
    if (p == nullptr) {                       // ALWAYS check a pointer that may be null.
        std::cout << "(no point)\n";
        return;
    }
    std::cout << "(" << p->x << ", " << p->y << ")\n"; // p->x is shorthand for (*p).x.
}

// Takes a reference: there is always a real Point, no null check needed.
void move_right(Point& p, int distance)
{
    p.x += distance;                          // Changes the caller's Point.
}

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: Address-of (&) and dereference (*)
    //   &variable   -> "the address of variable"           (produces a pointer)
    //   *pointer    -> "the object living at that address" (follows the pointer)
    // The type `int*` reads as "pointer to int".
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: pointers ---\n";
    int score = 10;
    int* ptr = &score;                        // ptr holds the address of score.
    std::cout << "score = " << score << ", *ptr = " << *ptr << '\n';
    *ptr = 99;                                // Write THROUGH the pointer...
    std::cout << "after *ptr = 99, score = " << score << '\n'; // ...changes score.
    std::cout << "sizeof(ptr) = " << sizeof(ptr) << " bytes (an address, regardless of what it points to)\n";

    // -------------------------------------------------------------------------
    // STEP 2: nullptr
    // A pointer that points nowhere should hold nullptr (C++11). Dereferencing
    // a null pointer is undefined behaviour; on Linux it usually crashes with
    // "Segmentation fault" because page 0 is never mapped.
    // Industrial Note: Never use NULL or 0 for pointers in C++. NULL is just the
    // integer 0, so f(NULL) can call an f(int) overload instead of f(int*).
    // nullptr has its own type (std::nullptr_t) and only converts to pointers.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: nullptr ---\n";
    Point origin{0, 0};
    Point* maybe_point = nullptr;             // Explicitly "points to nothing".
    print_point(maybe_point);                 // Safe: the function checks for null.
    maybe_point = &origin;
    print_point(maybe_point);
    if (maybe_point) {                        // A pointer converts to bool: non-null == true.
        std::cout << "maybe_point is non-null now\n";
    }

    // -------------------------------------------------------------------------
    // STEP 3: Arrays and pointer arithmetic
    // A C array is a contiguous block of elements. In most expressions its name
    // "decays" to a pointer to the first element. Adding N to a pointer moves
    // it by N *elements* (N * sizeof(element) bytes), not N bytes.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: arrays and pointer arithmetic ---\n";
    int numbers[5] = {10, 20, 30, 40, 50};
    int* first = numbers;                     // Decay: same as &numbers[0].
    int* third = first + 2;                   // Moves 2 ints = 8 bytes forward.
    std::cout << "*third = " << *third << '\n';
    std::cout << "numbers[3] == *(numbers + 3): " << numbers[3] << " == " << *(numbers + 3) << '\n';
    const std::ptrdiff_t distance = third - first; // Difference measured in elements.
    std::cout << "third - first = " << distance << " elements = "
              << distance * static_cast<std::ptrdiff_t>(sizeof(int)) << " bytes\n";
    std::cout << "sizeof(numbers) = " << sizeof(numbers) << " (whole array) but sizeof(first) = "
              << sizeof(first) << " (just a pointer)\n";

    std::cout << "walk with a pointer:";
    for (const int* p = numbers; p != numbers + 5; ++p) { // numbers + 5 is "one past the end": legal to form, illegal to dereference.
        std::cout << ' ' << *p;
    }
    std::cout << '\n';
    // Industrial Note: C arrays forget their size when passed to a function
    // (they decay to a pointer), which is the root of countless buffer
    // overflows. In C++ use std::array (fixed size), std::vector (dynamic),
    // and std::span (a non-owning view, lesson 18) instead.

    // -------------------------------------------------------------------------
    // STEP 4: References
    // A reference is an ALIAS: a second name for an existing object.
    //   - It must be initialized when declared.
    //   - It can never be "reseated" to refer to another object.
    //   - There is no such thing as a null reference.
    // The compiler usually implements a reference as a pointer under the hood,
    // but the language hides the address, so you use it like the object itself.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 4: references ---\n";
    int original = 5;
    int& alias = original;                    // alias IS original.
    alias = 50;                               // Assigns to original.
    std::cout << "original = " << original << " (changed through the alias)\n";
    int other = 7;
    alias = other;                            // NOT a reseat! Copies 7 into original.
    std::cout << "after alias = other: original = " << original << ", other = " << other << '\n';
    std::cout << "&alias == &original ? " << std::boolalpha << (&alias == &original) << '\n';

    Point pt{1, 2};
    move_right(pt, 10);                       // Passed by reference: pt changes.
    std::cout << "pt after move_right: ";
    print_point(&pt);

    // -------------------------------------------------------------------------
    // STEP 5: Pointer versus reference - when to use which
    //   Reference: the object must exist; you will not change what it refers to.
    //              Default choice for parameters.
    //   Pointer:   "maybe no object" (nullptr is meaningful), you need to
    //              re-point it, or you do arithmetic over an array.
    // -------------------------------------------------------------------------

    // -------------------------------------------------------------------------
    // STEP 6: const correctness with pointers
    // Read the declaration from RIGHT TO LEFT:
    //   const int* p        "p is a pointer to an int that is const"
    //                       -> cannot change *p, CAN change p.
    //   int* const p        "p is a const pointer to an int"
    //                       -> CAN change *p, cannot change p.
    //   const int* const p  neither can change.
    // Industrial Note: Make everything const that does not need to change.
    // The compiler then enforces your intent, and readers instantly know which
    // functions can modify which data. This is "const correctness".
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: const correctness ---\n";
    int a = 1;
    int b = 2;
    const int* pointer_to_const = &a;         // Read-only view of a.
    // *pointer_to_const = 10;                // ERROR: assignment of read-only location.
    pointer_to_const = &b;                    // OK: the pointer itself may move.
    int* const const_pointer = &a;            // Fixed to a forever.
    *const_pointer = 10;                      // OK: the pointee may change.
    // const_pointer = &b;                    // ERROR: assignment of read-only variable.
    const int* const fully_const = &b;        // Nothing may change.
    std::cout << "*pointer_to_const = " << *pointer_to_const
              << ", a = " << a << ", *fully_const = " << *fully_const << '\n';

    const std::string title = "C++";
    const std::string& view = title;          // const& can refer to const objects...
    const std::string& temp = std::string("temporary"); // ...and even extend a temporary's life!
    std::cout << view << " / " << temp << " (lifetime-extended temporary)\n";
    // std::string& bad = title;              // ERROR: would allow modifying a const object.

    // -------------------------------------------------------------------------
    // STEP 7: Pointers to pointers
    // A pointer is itself a variable with an address, so you can point to it.
    // C uses this for "out" pointer parameters and for argv (char**).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: pointer to pointer ---\n";
    int value = 1;
    int* p1 = &value;
    int** p2 = &p1;                           // p2 -> p1 -> value.
    **p2 = 2;                                 // Follow two hops and write.
    std::cout << "value = " << value << " (written through int**)\n";

    // -------------------------------------------------------------------------
    // STEP 8: The heap with raw new and delete
    // `new T` allocates memory on the heap AND constructs a T there, returning
    // a pointer. The object lives until YOU call `delete`, which runs the
    // destructor and frees the memory. Arrays use new[] / delete[] (never mix!).
    // This is shown so you understand what smart pointers automate; modern code
    // should almost never contain a naked `new` or `delete` (see lesson 14).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 8: raw heap memory (the old way) ---\n";
    int* heap_int = new int{42};              // One int on the heap.
    std::cout << "*heap_int = " << *heap_int << '\n';
    delete heap_int;                          // Free it. The pointer still holds the old address!
    heap_int = nullptr;                       // Defensive: a null pointer cannot be accidentally reused.

    const std::size_t count = 4;
    int* heap_array = new int[count]{1, 2, 3, 4}; // Runtime-sized block of 4 ints.
    int total = 0;
    for (std::size_t i = 0; i < count; ++i) {
        total += heap_array[i];               // Pointer indexing works like an array.
    }
    std::cout << "sum of heap array = " << total << '\n';
    delete[] heap_array;                      // MUST be delete[] for new[].

    // -------------------------------------------------------------------------
    // STEP 9: The classic memory bugs (shown, NEVER executed - all are UB)
    // Compile real code with -fsanitize=address to detect every one of these.
    // -------------------------------------------------------------------------
#if 0
    // 1. Memory leak: the only pointer to the block is lost, it is never freed.
    int* leak = new int{1};
    leak = nullptr;                           // 4 bytes leaked forever.

    // 2. Dangling pointer / use-after-free: the memory was freed, the pointer remains.
    int* dangling = new int{1};
    delete dangling;
    *dangling = 5;                            // Writes into memory you no longer own.

    // 3. Double free: corrupts the allocator's bookkeeping; exploitable.
    int* twice = new int{1};
    delete twice;
    delete twice;

    // 4. Returning a reference (or pointer) to a local variable.
    int& broken() { int local = 3; return local; } // local dies when broken() returns.

    // 5. Mismatched forms.
    int* arr = new int[10];
    delete arr;                               // Must be delete[]: undefined behaviour.

    // 6. Out-of-bounds access: reads/writes a neighbour's memory.
    numbers[5] = 0;                           // Valid indexes are 0..4.
#endif
    std::cout << "\nAll pointer demos finished without touching invalid memory.\n";
    return 0;
}
