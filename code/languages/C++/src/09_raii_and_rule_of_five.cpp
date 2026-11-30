// -----------------------------------------------------------------------------
// 09_raii_and_rule_of_five.cpp - Resources That Clean Up After Themselves
//
// Concept: Destructors and deterministic object lifetime, RAII (Resource
//          Acquisition Is Initialization), the special member functions
//          (copy/move constructor, copy/move assignment, destructor), the Rule
//          of Three, the Rule of Five, the Rule of Zero, copy-and-swap,
//          = default / = delete, and why move operations must be noexcept.
// Use Case: Every resource - memory, files, sockets, locks, GPU buffers,
//          database transactions - must be released exactly once. RAII makes
//          that automatic and exception-safe. It is THE central idiom of C++
//          and the main reason C++ needs no garbage collector.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/09_raii_and_rule_of_five.cpp -o 09_raii
// Run:     ./09_raii
// -----------------------------------------------------------------------------

#include <algorithm>  // std::copy.
#include <cstdio>     // std::FILE, std::tmpfile, std::fputs, std::fgets, std::fclose.
#include <cstddef>    // std::size_t.
#include <iostream>   // std::cout.
#include <string>     // std::string.
#include <utility>    // std::exchange, std::move, std::swap.
#include <vector>     // std::vector.

// -----------------------------------------------------------------------------
// STEP 1: DESTRUCTORS AND LIFETIME
// A destructor (~ClassName) runs AUTOMATICALLY when an object's lifetime ends:
//   - a local variable: at the closing brace of its scope,
//   - a member: when the enclosing object is destroyed,
//   - a heap object: when it is deleted (or its smart pointer lets go).
// Objects are destroyed in the REVERSE order of construction, like a stack of
// plates. Destructors also run while an exception propagates ("stack
// unwinding"), which is what makes RAII exception-safe.
// -----------------------------------------------------------------------------
class Tracer {
public:
    explicit Tracer(std::string name) : name_{std::move(name)}
    {
        std::cout << "  + construct " << name_ << '\n';
    }
    ~Tracer()                                   // No parameters, no return type, never overloaded.
    {
        std::cout << "  - destroy   " << name_ << '\n';
    }
    // This class only prints; copying it would print confusing duplicates,
    // so we DELETE the copy operations. Any attempt to copy is a compile error.
    Tracer(const Tracer&) = delete;
    Tracer& operator=(const Tracer&) = delete;
private:
    std::string name_;
};

class Car {
public:
    Car() { std::cout << "  * Car body runs (members already built)\n"; }
    ~Car() { std::cout << "  * Car destructor body runs (members still alive)\n"; }
private:
    Tracer engine_{"engine (member 1)"};        // Members are built in declaration order...
    Tracer wheels_{"wheels (member 2)"};        // ...and destroyed in reverse after ~Car's body.
};

// -----------------------------------------------------------------------------
// STEP 2: RAII - wrap a C resource in a class
// The C API for files is: FILE* f = fopen(...); ...; fclose(f);
// If any code path forgets fclose (an early return, an exception), the file
// handle leaks. RAII ties the release to the destructor so it CANNOT be forgotten.
// std::tmpfile() creates an anonymous temporary file that the OS deletes when
// it is closed, so this demo leaves nothing on disk.
// -----------------------------------------------------------------------------
class TempFile {
public:
    TempFile() : handle_{std::tmpfile()}       // ACQUIRE in the constructor.
    {
        std::cout << "  TempFile opened: " << (handle_ != nullptr ? "ok" : "failed") << '\n';
    }
    ~TempFile()                                 // RELEASE in the destructor.
    {
        if (handle_ != nullptr) {
            std::fclose(handle_);
            std::cout << "  TempFile closed automatically\n";
        }
    }
    TempFile(const TempFile&) = delete;         // Two owners of one FILE* would double-close.
    TempFile& operator=(const TempFile&) = delete;

    bool write_then_read(const char* text, std::string& out)
    {
        if (handle_ == nullptr) { return false; }
        std::fputs(text, handle_);              // Write...
        std::rewind(handle_);                   // ...seek back to the start...
        char line[64]{};
        if (std::fgets(line, sizeof line, handle_) == nullptr) { return false; } // ...read it back.
        out = line;
        return true;
    }
private:
    std::FILE* handle_;
};

// -----------------------------------------------------------------------------
// STEP 3: THE RULE OF THREE / FIVE - a class that owns raw memory
// The compiler can generate five "special member functions" for you:
//   T(const T&)              copy constructor      (make a new object as a copy)
//   T& operator=(const T&)   copy assignment       (overwrite an existing object)
//   T(T&&)                   move constructor      (new object stealing resources)
//   T& operator=(T&&)        move assignment       (existing object steals)
//   ~T()                     destructor
// The generated versions copy/move each member. For a raw pointer member that
// means copying the ADDRESS (a "shallow copy"): two objects then own the same
// block, and both destructors delete it -> double free.
// RULE OF THREE (C++98): if you need a custom destructor, copy constructor OR
// copy assignment, you almost certainly need all three.
// RULE OF FIVE (C++11): ...and also the two move operations, for performance.
// -----------------------------------------------------------------------------
class Buffer {
public:
    explicit Buffer(std::size_t size)
        : size_{size}, data_{size > 0 ? new int[size]{} : nullptr} // Zero-filled block.
    {
    }

    ~Buffer() { delete[] data_; }               // 1. Destructor: release the block.

    Buffer(const Buffer& other)                 // 2. Copy constructor: DEEP copy.
        : size_{other.size_}, data_{other.size_ > 0 ? new int[other.size_] : nullptr}
    {
        std::copy(other.data_, other.data_ + other.size_, data_);
        ++copies;
    }

    Buffer& operator=(const Buffer& other)      // 3. Copy assignment: COPY-AND-SWAP idiom.
    {
        Buffer temp{other};                     // Copy first: if `new` throws, *this is untouched.
        swap(temp);                             // Then swap in the new state (cannot fail)...
        return *this;                           // ...and temp's destructor frees our OLD block.
    }                                           // Self-assignment is safe automatically.

    Buffer(Buffer&& other) noexcept             // 4. Move constructor: STEAL the block.
        : size_{std::exchange(other.size_, 0)},       // Take its size, leave 0 behind.
          data_{std::exchange(other.data_, nullptr)}  // Take its pointer, leave nullptr.
    {
        ++moves;                                // No allocation, no copying: O(1).
    }

    Buffer& operator=(Buffer&& other) noexcept  // 5. Move assignment.
    {
        if (this != &other) {                   // Guard: a = std::move(a) must not free our own data.
            delete[] data_;                     // Release what we had...
            size_ = std::exchange(other.size_, 0);        // ...then steal.
            data_ = std::exchange(other.data_, nullptr);
            ++moves;
        }
        return *this;
    }

    void swap(Buffer& other) noexcept
    {
        std::swap(size_, other.size_);
        std::swap(data_, other.data_);
    }

    std::size_t size() const { return size_; }
    int& operator[](std::size_t i) { return data_[i]; }   // Indexing (lesson 11).

    inline static int copies = 0;               // Statistics for the demo.
    inline static int moves = 0;

private:
    std::size_t size_;
    int* data_;                                 // OWNING raw pointer: the reason for all of the above.
};

// -----------------------------------------------------------------------------
// STEP 4: THE RULE OF ZERO (what you should actually write)
// If every member already manages itself (std::string, std::vector,
// std::unique_ptr...), the compiler-generated special members are correct and
// optimal. Write NONE of them. This is the modern default (Core Guideline C.20).
// Only "resource handle" classes like Buffer above should ever need the Rule
// of Five, and the standard library already provides most of them.
// -----------------------------------------------------------------------------
struct Student {                                // Rule of zero: no special members written.
    std::string name;                           // Copies, moves, destroys itself.
    std::vector<int> grades;                    // Same.
};

// -----------------------------------------------------------------------------
// STEP 5: WHY MOVE OPERATIONS MUST BE noexcept
// When a vector grows it relocates its elements to the new block. If moving
// could throw halfway, the old block would be half-emptied and the vector
// could not offer the "strong guarantee" (lesson 16). So std::vector only
// MOVES elements if the move constructor is noexcept; otherwise it COPIES.
// Forgetting noexcept silently turns cheap moves into expensive copies.
// -----------------------------------------------------------------------------
template <bool IsNoexcept>
struct Widget {
    std::string payload;
    explicit Widget(std::string p) : payload{std::move(p)} {}
    Widget(const Widget& other) : payload{other.payload} { ++copies; }
    Widget(Widget&& other) noexcept(IsNoexcept) : payload{std::move(other.payload)} { ++moves; }
    Widget& operator=(const Widget&) = default;
    Widget& operator=(Widget&&) = default;
    ~Widget() = default;
    inline static int copies = 0;
    inline static int moves = 0;
};

template <bool IsNoexcept>
void grow_vector(const char* label)
{
    std::vector<Widget<IsNoexcept>> v;          // No reserve: forces reallocations.
    for (int i = 0; i < 5; ++i) {
        v.emplace_back("item-" + std::to_string(i)); // Constructed in place: no copy/move here.
    }
    std::cout << "  " << label << ": relocations used " << Widget<IsNoexcept>::moves
              << " moves and " << Widget<IsNoexcept>::copies << " copies\n";
}

int main()
{
    std::cout << "--- STEP 1: lifetime and destruction order ---\n";
    {
        Tracer first{"first"};
        {
            Tracer inner{"inner"};
        }                                       // inner dies HERE, at its closing brace.
        Tracer second{"second"};
    }                                           // second, then first (reverse order).
    std::cout << "members:\n";
    {
        Car car;
    }

    std::cout << "\n--- STEP 2: RAII wrapper around a C file handle ---\n";
    {
        TempFile file;
        std::string read_back;
        if (file.write_then_read("hello from RAII", read_back)) {
            std::cout << "  read back: \"" << read_back << "\"\n";
        }
    }                                           // fclose happens here, guaranteed.

    std::cout << "\n--- STEP 3: rule of five in action ---\n";
    Buffer original{4};
    original[0] = 42;
    Buffer deep_copy = original;                // Copy constructor: new block, same contents.
    deep_copy[0] = 7;                           // Independent: original is unaffected.
    std::cout << "  original[0] = " << original[0] << ", deep_copy[0] = " << deep_copy[0] << '\n';

    Buffer stolen = std::move(deep_copy);       // Move constructor: takes the block.
    std::cout << "  stolen.size() = " << stolen.size()
              << ", moved-from deep_copy.size() = " << deep_copy.size() << '\n';

    Buffer target{1};
    target = original;                          // Copy assignment (copy-and-swap).
    Buffer& alias = target;
    target = alias;                             // Self-assignment through an alias: still safe.
    target = Buffer{10};                        // Move assignment from a temporary.
    std::cout << "  target.size() = " << target.size() << '\n';
    std::cout << "  totals: " << Buffer::copies << " copies, " << Buffer::moves << " moves\n";
    // A moved-from object is in a "valid but unspecified" state: you may
    // destroy it or assign a new value to it, but do not rely on its contents.
    // (Our Buffer documents a stronger promise: it becomes empty.)

    std::cout << "\n--- STEP 4: rule of zero ---\n";
    Student ada{"Ada", {90, 95, 100}};
    Student copy_of_ada = ada;                  // Generated copy: deep copies string + vector.
    copy_of_ada.name += " (copy)";              // Change the copy...
    copy_of_ada.grades[0] = 50;
    std::cout << "  " << ada.name << " first grade " << ada.grades[0] << "; "  // ...the original is untouched.
              << copy_of_ada.name << " first grade " << copy_of_ada.grades[0] << '\n';

    std::cout << "\n--- STEP 5: noexcept moves and vector growth ---\n";
    grow_vector<true>("noexcept move   ");
    grow_vector<false>("throwing move   ");

    std::cout << "\n--- end of main: remaining locals are destroyed now ---\n";
    return 0;
}

// -----------------------------------------------------------------------------
// WHAT THE COMPILER GENERATES (simplified)
//   You declare...        | default ctor | dtor  | copy ops  | move ops
//   ----------------------+--------------+-------+-----------+-----------------
//   nothing               | yes          | yes   | yes       | yes
//   any constructor       | NO           | yes   | yes       | yes
//   destructor            | yes          | -     | yes (deprecated!) | NO (falls back to copy)
//   copy ctor or copy op= | yes*         | yes   | (other one deprecated) | NO
//   move ctor or move op= | yes*         | yes   | DELETED   | (other one not generated)
//   (* default ctor only if you declared no constructor at all)
// Practical rule: write all five or none. Use `= default` to explicitly ask
// for the generated version and `= delete` to forbid an operation.
//
// THE CLASSIC BUG THIS LESSON PREVENTS (never executed):
#if 0
struct Naive {
    int* data = new int[10];
    ~Naive() { delete[] data; }      // Custom destructor, but generated copy...
};
void bug() {
    Naive a;
    Naive b = a;                     // ...copies the POINTER: a.data == b.data.
}                                    // b deletes it, then a deletes it again: double free.
#endif
// -----------------------------------------------------------------------------
