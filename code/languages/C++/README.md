# C++ Curriculum (C++20, Linux)

This directory contains a progressive series of C++ programs designed to take you from "I have never written code" to professional-level C++. Every lesson is a single, standalone `.cpp` file that compiles with zero warnings, runs in well under a second, and prints output that demonstrates each concept it teaches. The comments are the textbook: nearly every line explains *why* it is written that way, not only *what* it does, and they go down to what the compiler generates, how objects are laid out in memory, what things cost, and the bugs that professionals actually hit.

The baseline language standard is **C++20**. Lesson 19 is the single exception: it previews **C++23** and must be compiled with `-std=c++23`.

If you have done the [x86_64 Assembly curriculum](../Assembly/x86_64_linux/README.md), you will recognise the structure: the same header blocks (`Concept:`, `Use Case:`), the same `STEP N` dividers and the same `Industrial Note:` callouts. Several lessons point back to it to show what the C++ compiles down to.

## Prerequisites

You need a C++ compiler, a debugger, and (optionally) a second compiler to cross-check your code. GCC 14+ or Clang 19+ is required for every lesson to build (C++20 `<format>` needs GCC 13+, and lesson 19's `<print>`, `<generator>` and `std::ranges::to` need GCC 14+). The lessons were verified with g++ 16 and clang++ 23.

**Debian / Ubuntu**
```bash
sudo apt update
sudo apt install build-essential g++ gdb clang
```

**Arch Linux**
```bash
sudo pacman -S gcc gdb clang
```

Check your versions with `g++ --version` and `clang++ --version`. On older distributions, install a newer toolchain (for example `sudo apt install g++-14`) and call `g++-14` instead of `g++`.

## Compilation Workflow

Every program in this series is compiled and run with two commands.

1.  **Compile:** Converts `.cpp` (source) directly into an executable. Behind the scenes `g++` runs the preprocessor, the compiler, the assembler and the linker (lesson 01 explains each stage).
    ```bash
    g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/01_hello_world.cpp -o 01_hello
    ```
2.  **Run:**
    ```bash
    ./01_hello
    ```

What each flag means:

| Flag | Purpose |
| :--- | :--- |
| `-std=c++20` | Use the C++20 language standard (use `-std=c++23` for lesson 19). |
| `-Wall -Wextra` | Turn on the large, useful sets of warnings. Treat every warning as a bug report. |
| `-Wpedantic` | Reject compiler-specific extensions, so the code is portable ISO C++. |
| `-O2` | Optimize. This is what production builds use; some bugs only appear with optimization. |
| `-g` | Include debug information so `gdb` can show source lines and variable names. |
| `-o 01_hello` | Name of the output executable. |

Special cases:

- **Lessons 17 and 20** use threads. Add `-pthread`:
  ```bash
  g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g -pthread src/17_concurrency.cpp -o 17_threads
  ```
- **Lesson 19** is the C++23 lesson:
  ```bash
  g++ -std=c++23 -Wall -Wextra -Wpedantic -O2 -g src/19_cpp23_expected_and_print.cpp -o 19_cpp23
  ```
- To compile with Clang instead, replace `g++` with `clang++`; the flags are the same.
- Add `-Werror` to turn warnings into errors, which is how continuous-integration (CI) builds usually run.

To see the individual pipeline stages yourself (write the outputs to `/tmp` so they do not end up in the repository):
```bash
g++ -std=c++20 -E src/01_hello_world.cpp -o /tmp/hello.ii      # 1. preprocess only
g++ -std=c++20 -S -O2 src/01_hello_world.cpp -o /tmp/hello.s    # 2. compile to assembly
g++ -std=c++20 -c src/01_hello_world.cpp -o /tmp/hello.o        # 3. assemble to an object file
g++ /tmp/hello.o -o /tmp/hello                                  # 4. link
```

To build and run every lesson in one go (binaries go to `/tmp/cpp-build`, outside the repository):
```bash
mkdir -p /tmp/cpp-build
for f in src/*.cpp; do
  std=c++20; grep -q 'REQUIRES: -std=c++23' "$f" && std=c++23
  name=$(basename "$f" .cpp)
  g++ -std=$std -Wall -Wextra -Wpedantic -O2 -g -pthread "$f" -o "/tmp/cpp-build/$name" && "/tmp/cpp-build/$name" > /dev/null && echo "ok   $name"
done
```

Please do not commit compiled binaries or `.o` files to the repository.

## Curriculum Overview

| File | Primary Topic |
| :--- | :--- |
| `01_hello_world.cpp` | Program structure, the compile pipeline (preprocess, compile, assemble, link), `<iostream>`, namespaces, how C++ relates to C, name mangling |
| `02_types_and_variables.cpp` | Fundamental types and sizes, literals, initialization forms, brace init and narrowing, `auto`, `const` vs `constexpr`, conversions and overflow |
| `03_control_flow.cpp` | `if`/`switch` with initializers, `enum class`, loops, range-based `for` (with C++20 init-statement), `break`/`continue`, `[[likely]]` |
| `04_functions.cpp` | The call stack, pass by value / reference / const reference, overloading, default arguments, `constexpr`/`consteval`, recursion, `[[nodiscard]]` |
| `05_references_and_pointers.cpp` | Process memory layout, pointers, `nullptr`, pointer arithmetic, references, const correctness, raw `new`/`delete` and its bugs |
| `06_strings_and_string_view.cpp` | C strings, `std::string` and SSO, searching and editing, number conversion, `std::string_view`, raw literals, UTF-8 |
| `07_stl_containers.cpp` | `vector`, `array`, `deque`, `list`, `map`, `unordered_map`, `set`, adaptors, iterators, Big-O complexity, iterator invalidation |
| `08_classes_and_objects.cpp` | Classes vs structs, invariants, constructors and initializer lists, `explicit`, `const` methods, static members, padding and layout |
| `09_raii_and_rule_of_five.cpp` | Destructors and lifetime, RAII, the Rule of Zero / Three / Five, copy-and-swap, why moves must be `noexcept` |
| `10_inheritance_and_polymorphism.cpp` | Inheritance, `virtual`/`override`/`final`, abstract classes, virtual destructors, slicing, vtables, `dynamic_cast` |
| `11_operator_overloading.cpp` | Canonical operators, `<<`, `[]`, `()`, `++`, explicit conversions, C++20 `<=>` and defaulted `==`, user-defined literals |
| `12_templates_and_concepts.cpp` | Function and class templates, specialization, variadic templates and folds, C++20 concepts and `requires` |
| `13_move_semantics.cpp` | Value categories, rvalue references, `std::move`, copy elision, sink parameters, perfect forwarding |
| `14_smart_pointers.cpp` | Ownership, `unique_ptr`, custom deleters, `shared_ptr` and the control block, `weak_ptr` and reference cycles |
| `15_lambdas_and_algorithms.cpp` | Lambdas and captures, `std::function`, `<algorithm>`/`<numeric>`, comparators, C++20 ranges and views |
| `16_exceptions_and_error_handling.cpp` | `throw`/`try`/`catch`, stack unwinding, custom exceptions, `noexcept`, exception-safety guarantees, `std::optional`, `assert` |
| `17_concurrency.cpp` | `std::thread`/`std::jthread`, data races, `mutex`/`lock_guard`/`scoped_lock`, `atomic`, `condition_variable`, `latch`, `async`/`future` |
| `18_modern_features.cpp` | Structured bindings, `std::variant`/`std::visit`, `std::span`, `if constexpr`, `std::format`, `<bit>`, `source_location` |
| `19_cpp23_expected_and_print.cpp` | **C++23 (needs `-std=c++23`)**: `std::print`, `std::expected`, deducing `this`, new views, `std::generator`, `mdspan`, `flat_map` |
| `20_capstone_inventory_system.cpp` | Capstone: a thread-safe inventory system combining parsing, invariants, polymorphism, variants, transactions, threads and reports |

Suggested way to study each lesson:
1. Read the file top to bottom before running it, predicting the output.
2. Compile and run it, and compare with your predictions.
3. Change things: uncomment the lines marked `// ERROR:` to read real compiler errors, and edit values to see what changes.
4. The `#if 0 ... #endif` blocks contain deliberate bugs (dangling pointers, data races, slicing...). They are disabled because running undefined behaviour is never safe. Copy one into a scratch file, compile it with the sanitizers below, and read the report.

## Debugging Tips

To see what is happening inside a running program:
1.  Compile without optimization and with debug symbols, so variables are not optimized away:
    ```bash
    g++ -std=c++20 -O0 -g src/09_raii_and_rule_of_five.cpp -o 09_raii
    ```
2.  Run with GDB: `gdb ./09_raii`
3.  Inside GDB, use:
    -   `break main` (or `break 09_raii_and_rule_of_five.cpp:120`): stop at a function or line.
    -   `run`: start the program.
    -   `next` / `step`: execute one line, stepping over / into function calls.
    -   `finish`: run until the current function returns.
    -   `print variable` and `info locals`: inspect values (`print *this` inside member functions).
    -   `backtrace`: show the chain of function calls that led here (the call stack from lesson 04).
    -   `watch variable`: stop whenever the variable changes.
    -   `catch throw`: stop at the moment an exception is thrown (lesson 16).
    -   `layout src`, `layout asm`: view the source or the generated assembly side by side.

**Sanitizers** instrument your program to catch memory and undefined-behaviour bugs at the moment they happen, with a precise report:
```bash
# AddressSanitizer + UndefinedBehaviorSanitizer: out-of-bounds access, use-after-free,
# double free, memory leaks, signed overflow, null dereference, misaligned access...
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined src/05_references_and_pointers.cpp -o 05_asan
./05_asan

# ThreadSanitizer: data races and lock-order problems. Use it for lesson 17 and 20.
# It cannot be combined with AddressSanitizer, so build it separately.
g++ -std=c++20 -Wall -Wextra -g -O1 -fsanitize=thread -pthread src/17_concurrency.cpp -o 17_tsan
./17_tsan
```
Every lesson in this directory runs cleanly under these sanitizers. If you modify one and a sanitizer starts reporting, you have found a real bug.

More tools worth knowing:
-   `-D_GLIBCXX_ASSERTIONS`: turns on cheap bounds checks in the standard library (for example `vector::operator[]`).
-   `valgrind ./program`: an alternative memory checker that needs no recompilation (slower than ASan).
-   [Compiler Explorer](https://godbolt.org): paste code and see the generated assembly for any compiler and flags. Ideal for lessons 04, 10 and 13.
-   `nm -C ./program` and `objdump -d -C ./program`: list symbols and disassemble a binary.

## Industrial Best Practices

These lessons follow the spirit of the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines) (written by Bjarne Stroustrup and Herb Sutter). The most important ideas:

- **RAII for every resource (R.1):** Memory, files, locks and sockets are owned by objects whose destructors release them. Cleanup is automatic and exception-safe (lessons 09, 14, 17).
- **No naked `new` and `delete` (R.11):** Use containers, `std::make_unique` and `std::make_shared`. Ownership is visible in the type: `unique_ptr` (sole), `shared_ptr` (shared), raw pointer or reference (non-owning) (lesson 14).
- **Rule of Zero (C.20):** Build classes from members that manage themselves, so you never write a destructor or copy/move operations. If you must, write all five (lesson 09).
- **Const correctness (Con.1 - Con.4):** Make variables, parameters and member functions `const` unless they must change; prefer `constexpr` for compile-time values (lessons 02, 05, 08).
- **Pass parameters by intent (F.15 - F.21):** cheap types by value, large read-only objects by `const&`, outputs as return values, sinks by value plus `std::move` (lessons 04, 13).
- **Always initialize; prefer brace initialization (ES.20, ES.23):** Uninitialized variables and silent narrowing are classic sources of bugs (lesson 02).
- **Type safety:** `enum class` over plain enums (Enum.3), `explicit` single-argument constructors (C.46), named casts instead of C-style casts (ES.48, ES.49), `std::variant` over unions, `std::span` over pointer-and-length pairs.
- **Polymorphic base classes** have a public virtual or protected non-virtual destructor (C.35), use `override` on every override (C.128), and are not copied by value (C.67).
- **Constrain templates with concepts (T.10):** clearer interfaces and readable error messages (lesson 12).
- **Errors:** throw exceptions derived from `std::exception`, catch by `const&`, keep destructors and moves `noexcept`, aim for the strong guarantee for operations that modify several things (lesson 16). Use `std::optional` / `std::expected` when "no value" or "failed" is a normal outcome.
- **Concurrency (CP.*):** never allow a data race (CP.2), lock with RAII (`lock_guard`, `scoped_lock`, CP.20), prefer `std::jthread` and tasks over raw threads, share as little as possible (lesson 17).
- **Tooling:** compile with `-Wall -Wextra -Wpedantic -Werror` in CI, run tests under the sanitizers, use `clang-tidy` for static analysis and `clang-format` for consistent formatting, and use a real build system (CMake) once a project has more than one file.
- **Measure before optimizing:** profile with `perf` or a sampling profiler. Most "slow" code is slow because of memory access patterns and allocations, not arithmetic (lesson 07).
