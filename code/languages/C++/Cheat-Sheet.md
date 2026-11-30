---
title: 'C++20 Cheat Sheet (with C++23 notes)'
---

# C++ Cheat Sheet

A compact reference for the lessons in `src/`. Lesson numbers are given in brackets, for example [L07].

## Fundamental Types (x86_64 Linux, LP64)

| Type | Bytes | Range / precision | Notes |
| :--- | :--- | :--- | :--- |
| `bool` | 1 | `true` / `false` | |
| `char` | 1 | -128 .. 127 here (signedness is platform-defined) | Use `unsigned char` for raw bytes. |
| `short` | 2 | -32 768 .. 32 767 | |
| `int` | 4 | about ±2.1 billion | Default integer. |
| `long` | 8 | about ±9.2 x 10^18 | Only 4 bytes on 64-bit Windows. |
| `long long` | 8 | about ±9.2 x 10^18 | At least 64 bits everywhere. |
| `float` | 4 | about 7 significant digits | Suffix `f`: `3.14f`. |
| `double` | 8 | about 15-16 significant digits | Default floating-point type. |
| `std::size_t` | 8 | 0 .. 2^64 - 1 | Sizes and indexes (`<cstddef>`). |
| `std::int32_t`, `std::uint64_t`, ... | exact | exact width | `<cstdint>`: use when the width matters. |
| `T*`, `T&` | 8 | an address | A reference is usually a pointer underneath. |

- **Signed overflow is undefined behaviour**; unsigned arithmetic wraps modulo 2^N. [L02]
- Mixing signed and unsigned converts the signed value: `-1 < 0u` is `false`. Use `std::cmp_less`. [L02]
- Never compare floating-point values with `==`; never store money in a `double`. [L02, L20]

**Literals:** `42` int, `42u` unsigned, `42L` long, `42LL` long long, `42uz` size_t (C++23), `0x2A` hex, `0b101010` binary, `052` octal (trap!), `1'000'000` digit separators, `'A'` char, `"text"` `const char[5]`, `"text"s` `std::string`, `"text"sv` `std::string_view`, `R"(raw\text)"` raw string.

## Variables and Initialization [L02]

```cpp
int a = 1;          // copy-initialization
int b(2);           // direct-initialization
int c{3};           // brace initialization: preferred, rejects narrowing
int d{};            // value-initialized: 0
int e;              // UNINITIALIZED local: reading it is undefined behaviour
auto f = 4.5;       // deduced: double (auto drops top-level const and &)
```

| Keyword | Meaning |
| :--- | :--- |
| `const` | Cannot be modified after initialization; value may come from runtime. |
| `constexpr` | Value known at compile time (variables); may run at compile time (functions). |
| `consteval` | Function **must** run at compile time (C++20). |
| `constinit` | Static/global **must** be initialized at compile time, but may change later (C++20). |
| `static` (local) | Created once, lives until program end, keeps its value between calls. |
| `inline` (variable/function) | May be defined in several translation units (headers) without violating the ODR. |

Pointer constness reads right to left: `const int* p` (pointee is const), `int* const p` (pointer is const), `const int* const p` (both). [L05]

## Parameter Passing [L04, L13]

| Intent | Signature |
| :--- | :--- |
| Read a cheap value (<= ~16 bytes) | `f(T x)` |
| Read an expensive object | `f(const T& x)` |
| Read any text | `f(std::string_view s)` |
| Read any contiguous sequence | `f(std::span<const T> s)` |
| Modify the caller's object | `f(T& x)` |
| Store / take ownership of the argument | `f(T x)` then `member = std::move(x);` |
| Optional object | `f(const T* x)` (`nullptr` = absent) |
| Produce a result | return it: `T f()` (copy elision makes it free) |
| Forward arguments generically | `template <class... A> f(A&&... a)` + `std::forward<A>(a)...` |

## STL Containers and Complexity [L07]

| Container | Index | Find | Insert/erase end | Insert/erase middle | Order | Memory |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `vector<T>` | O(1) | O(n) | O(1) amortized | O(n) | insertion | contiguous |
| `array<T, N>` | O(1) | O(n) | fixed size | fixed size | insertion | contiguous, inline |
| `deque<T>` | O(1) | O(n) | O(1) both ends | O(n) | insertion | chunks |
| `list<T>` | - | O(n) | O(1) both ends | O(1) at iterator | insertion | one node per element |
| `map<K,V>` / `set<K>` | - | O(log n) | O(log n) | O(log n) | sorted | red-black tree nodes |
| `unordered_map<K,V>` / `unordered_set<K>` | - | O(1) avg, O(n) worst | O(1) avg | O(1) avg | none | hash buckets |
| `flat_map<K,V>` (C++23) | - | O(log n) | O(n) | O(n) | sorted | two sorted vectors |
| `stack`, `queue` | - | - | O(1) | - | LIFO / FIFO | adaptor over `deque` |
| `priority_queue` | top O(1) | - | push/pop O(log n) | - | max-heap | adaptor over `vector` |

**Choosing:** default to `vector`; `array` for compile-time sizes; `unordered_map` for key lookup without order; `map` when you need sorted keys or range queries; `deque` for both ends; `list` almost never.

**Pitfalls:**
- `map[key]` **inserts** a default value when the key is missing; use `find()` / `contains()` to look up.
- Iteration order of `unordered_*` containers is unspecified.
- **Iterator invalidation:** `vector`/`string` growth invalidates all iterators, pointers and references; `erase` invalidates from the erased position onward (use `it = v.erase(it)`). `map`/`set`/`list` only invalidate iterators to erased elements.
- Use `reserve(n)` when the final size is known; use `std::erase_if(c, pred)` (C++20) instead of erasing in a loop.

## Ownership and Smart Pointers [L14]

| Need | Use |
| :--- | :--- |
| Single owner (the default) | `std::unique_ptr<T>`, created with `std::make_unique<T>(args...)` |
| Several owners, unpredictable lifetimes | `std::shared_ptr<T>`, created with `std::make_shared<T>(args...)` |
| Observe a shared object without keeping it alive / break a cycle | `std::weak_ptr<T>`, use with `lock()` |
| Just use an object someone else owns | `T&` or `T*` (non-owning) |
| Own a C resource (`FILE*`, handles) | `std::unique_ptr<T, Deleter>` |
| Dynamic array | `std::vector<T>` (or `std::make_unique<T[]>(n)`) |

- `sizeof(unique_ptr<T>)` = one pointer (zero overhead); `sizeof(shared_ptr<T>)` = two pointers plus a heap control block with atomic reference counts.
- `unique_ptr` is move-only: transfer with `std::move`. It converts to `shared_ptr`, never the reverse.
- Never create two `shared_ptr`s from the same raw pointer (double delete). Never write naked `new` / `delete`.

## Special Member Functions: Rule of 0 / 3 / 5 [L09]

```cpp
class T {
public:
    ~T();                          // destructor
    T(const T&);                   // copy constructor
    T& operator=(const T&);        // copy assignment
    T(T&&) noexcept;               // move constructor
    T& operator=(T&&) noexcept;    // move assignment
};
```

- **Rule of Zero:** if every member manages itself (`string`, `vector`, `unique_ptr`...), declare none of them. Preferred.
- **Rule of Three:** if you write a destructor, copy constructor or copy assignment, you need all three.
- **Rule of Five:** ...and the two move operations as well. Mark moves `noexcept` or `vector` will copy instead.
- `= default` requests the generated version; `= delete` forbids the operation (e.g. non-copyable types).
- Declaring a destructor or a copy operation suppresses the implicit **move** operations.
- Copy assignment idiom: **copy-and-swap** (strong guarantee, self-assignment safe).
- Polymorphic base classes: `virtual ~Base() = default;` and delete the copy operations to prevent slicing. [L10]

## Classes and Polymorphism Quick Reference [L08, L10, L11]

- Members are initialized in **declaration order**, not initializer-list order.
- `explicit` on single-argument constructors; `const` on every member function that does not modify the object.
- `virtual f() = 0` makes a class abstract; use `override` on every override and `final` to forbid further overriding.
- A virtual call costs a vptr load, a vtable load and an indirect call; each polymorphic object carries an 8-byte vptr.
- Operator canon: `+=` as a member returning `*this`, `+` as a non-member built on `+=`, `<<` as a (hidden) friend, `bool operator==(const T&) const = default;` and `auto operator<=>(const T&) const = default;` (C++20).

## Casts [L02, L10, L18]

| Cast | Use for | Checked? |
| :--- | :--- | :--- |
| `static_cast<T>(x)` | Well-defined conversions: numeric types, up/down casts you are *sure* about, `void*` to `T*` | Compile time only |
| `dynamic_cast<T*>(p)` | Safe downcast in a polymorphic hierarchy; `nullptr` (or `std::bad_cast` for references) on failure | Runtime (RTTI) |
| `const_cast<T>(x)` | Remove `const` to call legacy APIs; modifying a truly const object is UB | No |
| `reinterpret_cast<T>(x)` | Reinterpret bits/addresses (pointer to integer, hardware registers) | No, easy UB |
| `std::bit_cast<T>(x)` | Copy the object representation into another type of the same size (C++20) | Compile time |
| `(T)x` C-style cast | Never in new code: silently picks any of the above, including the dangerous ones | No |

## Lambdas [L15]

```cpp
[captures](params) -> ReturnType { body }
```

| Capture | Meaning |
| :--- | :--- |
| `[]` | Nothing. |
| `[x]` / `[&x]` | `x` by copy / by reference. |
| `[=]` / `[&]` | Everything used, by copy / by reference (prefer explicit lists). |
| `[y = std::move(z)]` | Init-capture: a new member (move-only types). |
| `[this]` / `[*this]` | The object pointer / a copy of the object. |

`mutable` allows modifying by-copy captures; `[](const auto& x)` is generic; `[]<typename T>(T x)` is a template lambda (C++20); `std::function<R(Args...)>` stores any callable (type erasure, possible heap allocation). Reference captures must not outlive the captured variables.

## Common Algorithms [L15]

| Task | Classic (`<algorithm>`, `<numeric>`) | C++20 ranges |
| :--- | :--- | :--- |
| Sort | `std::sort(v.begin(), v.end())` | `std::ranges::sort(v)` |
| Sort by member | comparator lambda | `std::ranges::sort(v, {}, &T::member)` |
| Stable sort | `std::stable_sort(...)` | `std::ranges::stable_sort(v)` |
| Find | `std::find(b, e, x)`, `std::find_if(b, e, pred)` | `std::ranges::find(v, x)` |
| Count | `std::count_if(b, e, pred)` | `std::ranges::count_if(v, pred)` |
| Test | `std::any_of / all_of / none_of` | `std::ranges::any_of(v, pred)` |
| Sum / fold | `std::accumulate(b, e, init)`, `std::reduce` | `std::ranges::fold_left(v, init, op)` (C++23) |
| Transform | `std::transform(b, e, out, f)` | `v \| std::views::transform(f)` (lazy) |
| Filter | `std::copy_if(b, e, out, pred)` | `v \| std::views::filter(pred)` (lazy) |
| Remove | `std::erase_if(v, pred)` (C++20) | |
| Deduplicate | `std::sort` then `v.erase(std::unique(...), v.end())` | |
| Min / max | `std::minmax_element(b, e)` | `std::ranges::max_element(v, {}, proj)` |
| Binary search (sorted) | `std::lower_bound`, `std::binary_search` | `std::ranges::lower_bound(v, x)` |
| k-th element | `std::nth_element` | `std::ranges::nth_element` |
| Fill with 0, 1, 2... | `std::iota(b, e, 0)` | `std::views::iota(0, n)` |
| Materialize a view | | `std::ranges::to<std::vector>()` (C++23) |

Comparators must be a **strict weak ordering** (behave like `<`, never `<=`), otherwise `sort` has undefined behaviour.

## Error Handling [L16, L19]

| Situation | Tool |
| :--- | :--- |
| "No result" is normal | `std::optional<T>`: `if (opt)`, `*opt`, `opt.value_or(d)` |
| Failure with a reason, handled by the caller | `std::expected<T, E>` (C++23): `and_then`, `transform`, `error()` |
| Rare failure handled far away | `throw` an exception derived from `std::exception` |
| Programmer bug / broken invariant | `assert(cond)` (disabled by `NDEBUG`), `static_assert` at compile time |

Throw by value, catch by `const&`, most specific handler first. `throw;` rethrows the original object. Destructors are `noexcept`; throwing out of a `noexcept` function calls `std::terminate`. Guarantees: **no-throw** > **strong** (commit or rollback) > **basic** (no leaks, valid state).

## Concurrency [L17]

| Need | Tool |
| :--- | :--- |
| Run a function on another thread | `std::jthread t{f, args...};` (auto-joins, supports `std::stop_token`) |
| Protect shared data | `std::mutex m;` + `std::lock_guard lock{m};` |
| Lock several mutexes without deadlock | `std::scoped_lock lock{m1, m2};` |
| Wait for a condition | `std::condition_variable` + `std::unique_lock` + predicate |
| Lock-free counter / flag | `std::atomic<T>` (`fetch_add`, `load`, `store`) |
| One-shot "N things finished" | `std::latch` (C++20); reusable phases: `std::barrier` |
| Task with a result (or exception) | `std::async(std::launch::async, f)` returns `std::future<T>` |
| Hand a value across threads | `std::promise<T>` / `std::future<T>` |

A **data race** (two threads, same memory, at least one writes, no synchronization) is undefined behaviour. Detect races with `-fsanitize=thread`. Pass references to threads with `std::ref`. Destroying a joinable `std::thread` calls `std::terminate`.

## std::format Specification [L18]

`{[index]:[fill][align][sign][#][0][width][.precision][type]}`

| Example | Output |
| :--- | :--- |
| `std::format("{:>8}", "hi")` | `      hi` |
| `std::format("{:*^8}", "hi")` | `***hi***` |
| `std::format("{:.2f}", 3.14159)` | `3.14` |
| `std::format("{:+}", 7)` | `+7` |
| `std::format("{:#x} {:#010b}", 255, 5)` | `0xff 0b00000101` |
| `std::format("{1} {0}", "a", "b")` | `b a` |

C++23: `std::println("x = {}", x);` prints directly and can format whole ranges: `std::println("{}", vec);`.

## g++ / clang++ Flags

| Flag | Purpose |
| :--- | :--- |
| `-std=c++20` / `-std=c++23` | Language standard. |
| `-Wall -Wextra -Wpedantic` | Essential warnings; `-Werror` turns them into errors. |
| `-Wconversion -Wsign-conversion -Wshadow` | Stricter warnings worth enabling in real projects. |
| `-O0` / `-O2` / `-O3` / `-Os` | No optimization (debugging) / standard release / aggressive / small code. |
| `-g` | Debug information for gdb. |
| `-fsanitize=address,undefined` | Memory errors, leaks and undefined behaviour at runtime. |
| `-fsanitize=thread` | Data races (cannot be combined with `address`). |
| `-D_GLIBCXX_ASSERTIONS` | Cheap bounds checks inside libstdc++. |
| `-pthread` | Thread support. |
| `-E` / `-S` / `-c` | Stop after preprocessing / compiling to assembly / assembling to `.o`. |
| `-I dir` / `-L dir` / `-l name` | Header search path / library search path / link a library. |
| `-march=native` | Use every instruction set of this CPU (binary may not run elsewhere). |
| `-flto` | Link-time optimization across translation units. |
| `-fno-exceptions` / `-fno-rtti` | Disable exceptions / RTTI (embedded, games). |

## GDB Essentials

| Command | Action |
| :--- | :--- |
| `break main` / `break file.cpp:42` | Set a breakpoint. |
| `run` / `continue` | Start / resume. |
| `next` / `step` / `finish` | Over / into / out of a function. |
| `print expr` / `info locals` | Inspect values. |
| `backtrace` | Show the call stack. |
| `watch var` | Stop when `var` changes. |
| `catch throw` | Stop when an exception is thrown. |
| `layout src` / `layout asm` | Source or assembly view. |
