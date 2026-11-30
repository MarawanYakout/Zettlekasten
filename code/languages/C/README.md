# C Language Curriculum (C17, Linux)

This directory contains a progressive series of C programs that take you from "I have never programmed" to writing professional, production-quality C. Every lesson is a single, runnable program in which nearly every line is commented to explain *why* it is written that way, not only *what* it does. Read a lesson top to bottom, build it, run it, and compare the output with the comments.

All programs follow the C17 standard (ISO/IEC 9899:2018). They compile with zero warnings under strict flags on both gcc and clang, run cleanly under AddressSanitizer and UndefinedBehaviorSanitizer, need no user input, and print output that demonstrates every concept they teach. Wherever a lesson discusses undefined behaviour or a bug, the dangerous code sits inside a comment or an `#if 0` block, so you can read it without ever executing it.

## Prerequisites

You need a C compiler, a debugger and (optionally) a second compiler and a memory checker.

1.  **Debian / Ubuntu:**
    ```bash
    sudo apt update
    sudo apt install build-essential gdb clang valgrind manpages-dev
    ```
    `build-essential` installs `gcc`, `make` and the C library headers. `manpages-dev` gives you `man 3 printf` and friends offline.
2.  **Arch Linux:**
    ```bash
    sudo pacman -S --needed base-devel gdb clang valgrind man-pages
    ```
    `base-devel` installs `gcc`, `make` and `binutils`.
3.  **Check the install:**
    ```bash
    gcc --version && clang --version && gdb --version
    ```

A text editor with C syntax highlighting is enough. No IDE is required.

## Compilation Workflow

Every single-file lesson is built and run with two commands:

1.  **Compile** (preprocess, compile, assemble and link in one step):
    ```bash
    gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/01_hello_world.c -o 01_hello
    ```
2.  **Run** and inspect the exit status:
    ```bash
    ./01_hello
    echo $?        # 0 means success
    ```

What each flag does:

| Flag | Meaning |
| :--- | :--- |
| `-std=c17` | Compile strictly against the C17 standard, not a compiler dialect. |
| `-Wall -Wextra` | Turn on the large, useful set of warnings. Treat every warning as a bug report. |
| `-Wpedantic` | Warn about anything the ISO standard does not allow (GNU extensions). |
| `-O2` | Optimise. Some warnings (uninitialised use, overflows) are only detected when the optimiser runs. |
| `-g` | Include debug symbols so `gdb` and sanitizers can show file names and line numbers. |
| `-o name` | Name of the output executable (the default is `a.out`). |

Special cases:

-   **Lesson 17 (multi-file program)** has its own `Makefile`:
    ```bash
    make -C src/17_multi_file run                         # build into src/17_multi_file/build/ and run
    make -C src/17_multi_file clean                       # delete everything make created
    make -C src/17_multi_file BUILD_DIR=/tmp/c17 run      # or keep build output outside the repository
    ```
-   **Lesson 19 (concurrency)** must be linked with the POSIX threads library:
    ```bash
    gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g -pthread src/19_concurrency.c -o 19_threads
    ```
-   **Lessons 11 and 19** use POSIX functions (`mkstemp`, `fdopen`, pthreads) in addition to ISO C. They define `_POSIX_C_SOURCE 200809L` at the top so those declarations stay visible under strict `-std=c17`. They run on Linux and macOS, not natively on Windows.
-   **Memory-safety build** (use this whenever you experiment, it catches bugs the moment they happen):
    ```bash
    gcc -std=c17 -Wall -Wextra -g -fsanitize=address,undefined src/09_dynamic_memory.c -o 09_asan
    ```

To see the four stages of the build pipeline individually (explained in lesson 01):

```bash
gcc -std=c17 -E src/01_hello_world.c -o 01.i   # 1. preprocess: expand #include and macros
gcc -std=c17 -S 01.i -o 01.s                   # 2. compile: C -> assembly text
gcc -c 01.s -o 01.o                            # 3. assemble: assembly -> machine-code object file
gcc 01.o -o 01_hello                           # 4. link: object file + C library -> executable
```

To build every lesson at once into a scratch directory (so binaries never end up in the repository):

```bash
mkdir -p /tmp/c-lessons
for f in src/*.c; do
    gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g -pthread "$f" -o "/tmp/c-lessons/$(basename "$f" .c)"
done
```

## Curriculum Overview

| File | Primary Topic |
| :--- | :--- |
| `01_hello_world.c` | Program structure, the build pipeline (preprocess, compile, assemble, link), stdout vs stderr, exit codes |
| `02_variables_and_types.c` | Variables, integer and floating types, `sizeof`, `<stdint.h>`, `<limits.h>`, `<float.h>`, format specifiers |
| `03_operators_and_expressions.c` | Arithmetic, integer division, promotions and conversions, casts, signed overflow (UB) vs unsigned wraparound |
| `04_control_flow.c` | `if`/`else`, `switch`, `while`, `do`-`while`, `for`, `break`/`continue`, classic loop algorithms |
| `05_functions.c` | Prototypes, pass-by-value, recursion, the call stack, scope, storage classes and `static` |
| `06_arrays.c` | Arrays, 2D arrays and row-major layout, array decay, passing lengths, searching and sorting |
| `07_pointers.c` | Addresses, dereferencing, pointer arithmetic, `NULL`, pass-by-reference, pointer-to-pointer, `const` pointers, `void *`, `restrict` |
| `08_strings.c` | The null terminator, `<string.h>`, safe `snprintf`, hand-written `strlen`/`strcmp`, `strtol` parsing |
| `09_dynamic_memory.c` | Stack vs heap, `malloc`/`calloc`/`realloc`/`free`, a growing array, leaks, AddressSanitizer |
| `10_structs_unions_enums.c` | `struct`, `typedef`, designated initializers, padding and alignment, unions, enums, bitfields |
| `11_file_io.c` | `FILE *` streams, text and binary I/O, `fgets`/`fread`/`fwrite`, `errno`/`perror`, secure temp files |
| `12_preprocessor_and_macros.c` | Macros and their pitfalls, include guards, conditional compilation, X-macros, `_Static_assert`, `_Generic` |
| `13_function_pointers.c` | Function pointer syntax, callbacks with a `void *` context, `qsort`/`bsearch`, dispatch tables, state machines, vtables |
| `14_bit_manipulation.c` | Bitwise operators, masks and flags, packed fields, shift pitfalls, bit tricks (popcount, power of two, alignment), endianness, bitsets |
| `15_data_structures.c` | Linked list, array-backed stack, ring-buffer queue with BFS, chained hash table with resizing, Big-O trade-offs |
| `16_error_handling.c` | Status codes, out-parameters, `errno`/`perror`, `assert`, variadic logging, the goto-cleanup pattern, checked arithmetic, `setjmp`/`longjmp` |
| `17_multi_file/` | Headers vs sources, include guards, `extern` vs `static` linkage, opaque pointers, the linker and `nm`, a Makefile with automatic dependencies |
| `18_memory_layout_and_ub.c` | Process memory layout, lifetimes, alignment, byte representation, strict aliasing, `restrict`, `volatile`, a catalogue of undefined behaviour |
| `19_concurrency.c` | POSIX threads, data races, mutexes and deadlock, condition variables, C11 `<stdatomic.h>`, `_Thread_local`, false sharing |
| `20_capstone_calculator.c` | Capstone: a tokenizer, recursive-descent parser, arena allocator, hash table and evaluator in one program |

How to study each lesson:

1.  Read the header block (`Concept` and `Use Case`) to know what you are about to learn.
2.  Read the code from top to bottom. Each `STEP N` block introduces one idea; each `Industrial Note` tells you how professionals apply it.
3.  Build and run it, then match every printed line with the code that produced it.
4.  Do the `TRY IT YOURSELF` exercises at the bottom of the file. Break things on purpose and read the compiler's messages.

## Debugging Tips

To see what is happening inside a running C program:

1.  **Compile with debug symbols and without optimisation** so the source maps 1:1 to the machine code:
    ```bash
    gcc -std=c17 -Wall -Wextra -g -O0 src/07_pointers.c -o 07_dbg
    ```
2.  **Run it under GDB:** `gdb ./07_dbg`
3.  **Inside GDB, use:**
    -   `break main` (or `b file.c:42`): stop at a function or a line.
    -   `run` (`r`): start the program; add arguments after it, e.g. `run alpha beta`.
    -   `next` (`n`): run the current line, stepping *over* function calls.
    -   `step` (`s`): run the current line, stepping *into* function calls.
    -   `finish`: run until the current function returns and show its return value.
    -   `continue` (`c`): run until the next breakpoint.
    -   `print expr` (`p`): evaluate any C expression, e.g. `p *ptr`, `p arr[3]`, `p/x flags`.
    -   `ptype var`: show the full type of a variable or struct.
    -   `info locals` / `info args`: list the current function's variables and parameters.
    -   `backtrace` (`bt`): show the call stack, the first command to run after a crash.
    -   `frame N`: jump to stack frame N from the backtrace to inspect its variables.
    -   `watch var`: stop whenever `var` changes, which is ideal for "who overwrote this?".
    -   `x/16xb ptr`: examine 16 raw bytes of memory at `ptr` in hex.
    -   `layout src` / `layout asm`: split-screen view of source or assembly (the Assembly curriculum's `layout regs` works too).
4.  **Catch memory and UB bugs at the moment they happen** with sanitizers (your first tool for any crash):
    ```bash
    gcc -std=c17 -g -fsanitize=address,undefined -fno-omit-frame-pointer prog.c -o prog
    ./prog
    ```
    -   **AddressSanitizer** reports out-of-bounds accesses, use-after-free, double free and (via LeakSanitizer) memory leaks, with the exact line and a stack trace.
    -   **UndefinedBehaviorSanitizer** reports signed overflow, invalid shifts, misaligned access, null dereference and more.
    -   **ThreadSanitizer** finds data races. It cannot be combined with ASan, so use a separate build: `gcc -g -fsanitize=thread -pthread src/19_concurrency.c -o 19_tsan`.
    -   Useful options: `ASAN_OPTIONS=detect_leaks=1` and `UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`.
5.  **Valgrind** finds the same class of memory bugs without recompiling (slower, but works on any binary). Do not combine it with sanitizer builds:
    ```bash
    valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./07_dbg
    ```
6.  **Crashes and core dumps:** after a segfault, `coredumpctl gdb` (systemd distributions such as Arch) or `ulimit -c unlimited` then `gdb ./prog core` opens the crash in GDB; type `bt`.
7.  **Look under the hood:**
    -   `gcc -fanalyzer`: gcc's built-in static analyser finds leaks and null dereferences at compile time.
    -   `objdump -d -M intel ./prog`: disassemble a binary (compare with the Assembly curriculum).
    -   `nm ./prog`: list symbols; `readelf -S ./prog`: list sections (`.text`, `.data`, `.bss`).
    -   `strace ./prog`: show every system call the program makes (`write`, `openat`, `brk`, `mmap`).
    -   [Compiler Explorer](https://godbolt.org) shows the assembly for any C snippet as you type.

## Industrial Best Practices

-   **Warnings are errors:** Build with `-Wall -Wextra -Wpedantic` and add `-Werror` in CI. Code in this repository is held to that standard on both gcc and clang.
-   **Sanitizers in every test run:** Run your test suite under `-fsanitize=address,undefined` (and `-fsanitize=thread` for threaded code). Most production C security bugs would have been caught this way.
-   **No undefined behaviour, ever:** Signed overflow, out-of-bounds access, use-after-free and uninitialised reads are not "rare bugs"; the optimiser is allowed to assume they never happen and will miscompile your code if they do. Check before you compute.
-   **Check every return value:** `malloc` can return `NULL`, `fopen` can fail, `fclose` can lose data, `snprintf` can truncate, `pthread_create` can fail. Handle or report every failure, and release resources on every path (the goto-cleanup pattern, lesson 16).
-   **Document ownership:** For every pointer a function returns or receives, state who frees it. Set pointers to `NULL` after `free` and keep one owner per allocation.
-   **Use the right types:** `size_t` for sizes and indexes, `<stdint.h>` fixed-width types for file formats and protocols, `bool` for flags, and `const` for everything that should not change.
-   **Bounded string handling:** Never use `gets` (removed from the language) or unbounded `sprintf`/`strcpy`/`strcat` on untrusted input. Use `snprintf` and check its result, and always pass buffer sizes alongside buffers.
-   **Encapsulate:** Give file-private functions and globals `static` linkage, expose only what callers need in headers, and use opaque pointers to hide struct internals (lesson 17).
-   **Keep it portable:** Stick to the ISO standard unless you have a reason not to, isolate platform-specific code behind one interface, and never depend on struct padding, endianness or `char` signedness in data that leaves the process.
-   **Automate the boring parts:** Use a build system (Make, CMake, Meson), a formatter (`clang-format`), static analysis (`gcc -fanalyzer`, `clang-tidy`, `cppcheck`) and fuzzing (libFuzzer, AFL++) for code that parses untrusted input.
-   **Follow a published standard for safety-critical work:** the SEI CERT C Coding Standard and MISRA C codify the rules taught throughout these lessons.

## Further Reading

-   *Modern C* by Jens Gustedt (free PDF from the author), a rigorous, up-to-date book on C17 and C23.
-   *Effective C* by Robert C. Seacord, focused on writing safe and correct C.
-   *The C Programming Language* (K&R, 2nd edition), the classic. It predates C99, so prefer modern idioms from these lessons where they differ.
-   [cppreference.com C reference](https://en.cppreference.com/w/c) for exact library and language rules.
-   The companion [Assembly curriculum](../Assembly/x86_64_linux/README.md) in this repository, to see what your C turns into.
