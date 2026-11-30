// -----------------------------------------------------------------------------
// 14_smart_pointers.cpp - Automatic, Explicit Ownership of Heap Objects
//
// Concept: Ownership, std::unique_ptr (sole ownership, zero overhead,
//          move-only), std::make_unique, custom deleters, std::shared_ptr
//          (shared ownership, reference counting, the control block),
//          std::make_shared, std::weak_ptr (non-owning observers, breaking
//          cycles), and the rules for passing smart pointers to functions.
// Use Case: Trees and graphs, polymorphic objects, caches, plugin registries,
//          any object whose lifetime is not tied to a single scope. Modern C++
//          code should contain essentially no naked `new` / `delete`.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/14_smart_pointers.cpp -o 14_smart
// Run:     ./14_smart
// -----------------------------------------------------------------------------

#include <cstdio>    // std::FILE, std::tmpfile, std::fclose, std::fputs.
#include <iostream>  // std::cout.
#include <memory>    // std::unique_ptr, std::shared_ptr, std::weak_ptr, std::make_*.
#include <string>    // std::string.
#include <utility>   // std::move.
#include <vector>    // std::vector.

// -----------------------------------------------------------------------------
// BACKGROUND: OWNERSHIP
// Every heap object needs exactly one answer to "who deletes this, and when?".
// With raw pointers the answer lives only in comments and programmers' heads,
// which is how leaks, double frees and use-after-free bugs are born
// (lesson 05). A smart pointer is a small RAII class (lesson 09) whose
// destructor performs the delete, so the answer is written in the TYPE:
//   std::unique_ptr<T>  "I am the one and only owner."
//   std::shared_ptr<T>  "I am one of several owners; the last one deletes."
//   std::weak_ptr<T>    "I observe a shared object but do not keep it alive."
//   T* / T&             "I merely use it; someone else owns it." (non-owning)
// -----------------------------------------------------------------------------

class Resource {
public:
    explicit Resource(std::string name) : name_{std::move(name)}
    {
        std::cout << "    acquire " << name_ << '\n';
    }
    ~Resource() { std::cout << "    release " << name_ << '\n'; }
    const std::string& name() const { return name_; }
private:
    std::string name_;
};

// A FACTORY returns unique_ptr: the caller receives ownership, visibly.
std::unique_ptr<Resource> open_resource(const std::string& name)
{
    return std::make_unique<Resource>(name);     // Moved (or elided) out: no copy needed.
}

// -----------------------------------------------------------------------------
// PASSING SMART POINTERS (C++ Core Guidelines R.30-R.37)
//   void use(const Resource& r);              just uses it   -> plain reference
//   void maybe_use(const Resource* r);        may be absent  -> raw pointer (non-owning)
//   void take(std::unique_ptr<Resource> r);   takes ownership-> unique_ptr BY VALUE
//   void share(std::shared_ptr<Resource> r);  keeps a share  -> shared_ptr BY VALUE
// Passing smart pointers when the function does not care about ownership
// needlessly restricts callers (they must have a smart pointer) and, for
// shared_ptr, costs atomic reference-count updates.
// -----------------------------------------------------------------------------
void use(const Resource& r) { std::cout << "    using " << r.name() << '\n'; }

void take(std::unique_ptr<Resource> r)
{
    std::cout << "    take() now owns " << r->name() << '\n';
}                                                 // r is destroyed here -> Resource released.

// A stateless custom deleter: closing a C FILE* instead of calling delete.
struct FileCloser {
    void operator()(std::FILE* f) const noexcept
    {
        std::fclose(f);
        std::cout << "    FileCloser closed the FILE*\n";
    }
};
using UniqueFile = std::unique_ptr<std::FILE, FileCloser>;

void close_with_function(std::FILE* f) { std::fclose(f); }

// -----------------------------------------------------------------------------
// Types for the cycle demonstration (STEP 5).
// -----------------------------------------------------------------------------
struct Child;
struct Parent {
    std::shared_ptr<Child> child;
    ~Parent() { std::cout << "    ~Parent\n"; }
};
struct Child {
    std::shared_ptr<Parent> strong_parent;       // BAD: strong back-pointer creates a cycle.
    std::weak_ptr<Parent> weak_parent;           // GOOD: observing back-pointer.
    ~Child() { std::cout << "    ~Child\n"; }
};

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: std::unique_ptr - sole ownership
    // It holds just the raw pointer, so sizeof(unique_ptr<T>) == sizeof(T*) and
    // operator-> compiles to the same instruction as a raw pointer: ZERO
    // overhead. Copying is deleted (two sole owners is a contradiction);
    // ownership moves with std::move.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: unique_ptr ---\n";
    {
        std::unique_ptr<Resource> first = std::make_unique<Resource>("texture");
        std::cout << "  first->name() = " << first->name() << '\n';
        use(*first);                              // Pass the object itself to non-owning code.

        // std::unique_ptr<Resource> copy = first; // ERROR: copy constructor is deleted.
        std::unique_ptr<Resource> second = std::move(first); // Transfer ownership.
        std::cout << "  after move: first is " << (first ? "non-null" : "null")
                  << ", second owns " << second->name() << '\n';

        Resource* observer = second.get();        // Non-owning raw pointer: fine for USING.
        std::cout << "  observer sees " << observer->name() << '\n';

        second = std::make_unique<Resource>("replacement"); // Move-assign: the old "texture" is deleted.
        // (reset(p) does the same for a raw pointer; second.reset() alone deletes and leaves null.)
        std::cout << "  leaving scope:\n";
    }                                             // "replacement" released automatically.

    std::cout << "  factory + transfer into a function:\n";
    auto from_factory = open_resource("socket");
    take(std::move(from_factory));                // Ownership moves into take(), freed there.
    std::cout << "  back in main, from_factory is " << (from_factory ? "non-null" : "null") << '\n';

    std::cout << "  unique_ptr to an array:\n";
    auto numbers = std::make_unique<int[]>(5);    // Value-initialized: all zeros. Uses delete[].
    numbers[2] = 42;
    std::cout << "  numbers[2] = " << numbers[2] << ", numbers[0] = " << numbers[0] << '\n';

    // -------------------------------------------------------------------------
    // STEP 2: Why make_unique instead of `new`?
    //   - No naked `new` to audit; type written once: auto p = make_unique<T>(...).
    //   - Exception safety: before C++17, f(unique_ptr<A>(new A), g()) could leak
    //     if g() threw between `new A` and the unique_ptr's construction.
    // -------------------------------------------------------------------------

    // -------------------------------------------------------------------------
    // STEP 3: Custom deleters - RAII for any C resource
    // The deleter is part of the unique_ptr TYPE. A stateless function object
    // costs nothing (empty base optimization); a function POINTER deleter must
    // be stored, doubling the size.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: custom deleters ---\n";
    std::cout << "  sizeof(unique_ptr<int>)                     = " << sizeof(std::unique_ptr<int>) << '\n';
    std::cout << "  sizeof(unique_ptr<FILE, FileCloser>)        = " << sizeof(UniqueFile) << '\n';
    std::cout << "  sizeof(unique_ptr<FILE, void(*)(FILE*)>)    = "
              << sizeof(std::unique_ptr<std::FILE, void (*)(std::FILE*)>) << '\n';
    {
        UniqueFile file{std::tmpfile()};          // Owns the FILE*; closes it at scope exit.
        if (file) {
            std::fputs("temporary data", file.get());
            std::cout << "  wrote to a temporary file\n";
        }
        std::unique_ptr<std::FILE, void (*)(std::FILE*)> other{std::tmpfile(), close_with_function};
        std::cout << "  second file open: " << std::boolalpha << (other != nullptr) << '\n';
    }

    // -------------------------------------------------------------------------
    // STEP 4: std::shared_ptr - shared ownership via reference counting
    // Each shared_ptr is two pointers (16 bytes): one to the object and one to
    // a CONTROL BLOCK holding the strong count, the weak count and the deleter.
    // Copying a shared_ptr increments the strong count ATOMICALLY (thread-safe,
    // but a locked CPU instruction, noticeably slower than a plain add).
    // When the strong count reaches zero, the object is destroyed.
    // make_shared allocates the object and control block in ONE allocation.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 4: shared_ptr ---\n";
    std::cout << "  sizeof(shared_ptr<int>) = " << sizeof(std::shared_ptr<int>) << '\n';
    {
        std::shared_ptr<Resource> owner1 = std::make_shared<Resource>("config");
        std::cout << "  use_count after make_shared: " << owner1.use_count() << '\n';
        {
            std::shared_ptr<Resource> owner2 = owner1;        // Copy: count 2.
            std::vector<std::shared_ptr<Resource>> cache{owner1, owner2}; // Count 4.
            std::cout << "  use_count with 2 locals + 2 in a vector: " << owner1.use_count() << '\n';
        }                                                     // owner2 and the vector die: count 1.
        std::cout << "  use_count after inner scope: " << owner1.use_count() << '\n';
        std::shared_ptr<Resource> stolen = std::move(owner1); // Move: no count change, owner1 now null.
        std::cout << "  after move, use_count = " << stolen.use_count() << '\n';
        std::cout << "  last owner leaves scope:\n";
    }

    // -------------------------------------------------------------------------
    // STEP 5: Reference cycles and std::weak_ptr
    // If A owns B and B owns A through shared_ptrs, neither count can ever
    // reach zero: both objects leak even after every outside pointer is gone.
    // The fix: back-pointers (child -> parent, observer -> subject) use
    // weak_ptr, which does not contribute to the strong count. To use the
    // object, call lock(): it returns a shared_ptr (null if already destroyed).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: cycles and weak_ptr ---\n";
    {
        auto parent = std::make_shared<Parent>();
        parent->child = std::make_shared<Child>();
        parent->child->strong_parent = parent;              // Cycle: Parent <-> Child.
        std::cout << "  with a strong cycle, parent.use_count() = " << parent.use_count()
                  << " (it would never reach 0 -> leak)\n";
        parent->child->strong_parent.reset();               // We break the cycle by hand for this demo.
        std::cout << "  cycle broken manually; leaving scope:\n";
    }
    {
        auto parent = std::make_shared<Parent>();
        parent->child = std::make_shared<Child>();
        parent->child->weak_parent = parent;                // Observer: count stays 1.
        std::cout << "  with weak_ptr, parent.use_count() = " << parent.use_count() << '\n';
        if (std::shared_ptr<Parent> locked = parent->child->weak_parent.lock()) {
            std::cout << "  child locked its parent successfully (count now "
                      << locked.use_count() << ")\n";
        }
        std::weak_ptr<Parent> watcher = parent;
        std::cout << "  dropping the last strong owner frees both objects:\n";
        parent.reset();                                     // Strong count 1 -> 0.
        std::cout << "  watcher.expired() = " << watcher.expired() << '\n';
    }

    // -------------------------------------------------------------------------
    // STEP 6: Choosing
    //   Default: unique_ptr. It is free and it documents single ownership.
    //   shared_ptr only when ownership is GENUINELY shared and lifetimes cannot
    //   be ordered (caches, async callbacks, graph nodes with several parents).
    //   A unique_ptr converts to shared_ptr (shared_ptr<T> s = std::move(u);),
    //   so starting with unique_ptr never paints you into a corner.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: unique_ptr upgrades to shared_ptr ---\n";
    std::unique_ptr<Resource> solo = std::make_unique<Resource>("upgradable");
    std::shared_ptr<Resource> shared = std::move(solo);
    std::cout << "  now shared, use_count = " << shared.use_count() << '\n';
    std::cout << "  end of main:\n";
    return 0;
}

// -----------------------------------------------------------------------------
// BUGS (never executed)
#if 0
Resource* raw = new Resource("r");
std::shared_ptr<Resource> a{raw};
std::shared_ptr<Resource> b{raw};   // TWO control blocks for one object -> double delete.
                                    // Always create shared ownership ONCE (make_shared),
                                    // then copy the shared_ptr.

std::shared_ptr<Resource> from_this_wrong() { return std::shared_ptr<Resource>(this); } // Same bug.
// Fix: derive from std::enable_shared_from_this<T> and call shared_from_this().

Resource* dangling = std::make_unique<Resource>("tmp").get(); // unique_ptr temporary dies at ';'.
dangling->name();                                            // Use-after-free.
#endif
// -----------------------------------------------------------------------------
