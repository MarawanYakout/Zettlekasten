// -----------------------------------------------------------------------------
// 01_hello_world.cpp - The Entry Point of Every Journey
//
// Concept: Program structure, the compilation pipeline, <iostream>, namespaces,
//          and how C++ relates to C.
// Use Case: Every C++ program you will ever write starts here. Understanding
//          what the compiler and linker actually do turns mysterious build
//          errors into ordinary, fixable problems.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/01_hello_world.cpp -o 01_hello
// Run:     ./01_hello        (then type `echo $?` to see the exit code, 0)
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// BACKGROUND: WHAT IS A PROGRAM, AND WHAT IS C++?
//
// A CPU only understands machine code: numbers that encode tiny instructions
// such as "add these two registers" or "jump to this address". Writing those
// numbers by hand is what the Assembly curriculum in this repo teaches.
//
// C++ is a *compiled* language. You write human-readable source code (this
// file), and a program called a compiler (g++ or clang++) translates it into
// machine code ahead of time. The result is a standalone executable that runs
// at full hardware speed with no interpreter in between.
//
// A short family history:
//   - 1972: Dennis Ritchie creates C at Bell Labs to write the Unix kernel.
//   - 1979: Bjarne Stroustrup starts "C with Classes", which becomes C++ (1985).
//   - 1998: First ISO standard (C++98). Then C++11 (the "modern C++" revolution),
//           C++14, C++17, C++20 (the baseline of this course), C++23, C++26.
//
// C++ is *almost* a superset of C: most C code compiles as C++, and C++ can
// call any C library directly. On top of C it adds classes, templates,
// references, exceptions, a huge standard library, and much stronger type
// checking. Its guiding rule is the "zero-overhead principle": you do not pay
// (in speed or memory) for features you do not use, and what you do use is as
// fast as if you had hand-written it.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 0: THE COMPILATION PIPELINE (what `g++ file.cpp -o prog` really does)
//
//   01_hello_world.cpp
//        |  1. PREPROCESSOR  (g++ -E)  - pastes #include files, expands macros.
//        v                               Output: one giant "translation unit".
//   translation unit (.ii)
//        |  2. COMPILER      (g++ -S)  - parses C++, type-checks, optimizes,
//        v                               emits assembly for your CPU.
//   assembly (.s)
//        |  3. ASSEMBLER     (g++ -c)  - turns assembly text into machine code.
//        v
//   object file (.o)                    - machine code with "holes" for names
//        |                                defined elsewhere (like std::cout).
//        |  4. LINKER        (ld)      - glues .o files and libraries together
//        v                               and fills in those holes.
//   executable (01_hello)
//
// Try it yourself (in /tmp so you do not litter the repo):
//   g++ -std=c++20 -E src/01_hello_world.cpp | wc -l   -> tens of thousands of lines!
//   g++ -std=c++20 -S -O2 src/01_hello_world.cpp -o /tmp/hello.s
//   g++ -std=c++20 -c src/01_hello_world.cpp -o /tmp/hello.o && nm -C /tmp/hello.o
//
// Industrial Note: "undefined reference to ..." is a LINKER error (step 4):
// the code compiled, but a function was declared and never defined, or a
// library was not linked. "expected ';' before ..." is a COMPILER error
// (step 2). Knowing which stage failed tells you where to look.
// -----------------------------------------------------------------------------

// #include is a preprocessor directive (every line starting with # is one).
// It literally copies the contents of the header file into this file before
// compilation. <iostream> declares the standard stream objects std::cout,
// std::cerr and std::cin. Angle brackets mean "search the system include paths".
#include <iostream>

// <cstdio> is the C++ wrapper around C's <stdio.h>. We include it only to show
// that the whole C standard library is still available from C++.
#include <cstdio>

// <cstdlib> gives us EXIT_SUCCESS / EXIT_FAILURE, portable exit codes.
#include <cstdlib>

// -----------------------------------------------------------------------------
// STEP 1: NAMESPACES
// A namespace is a named "folder" for identifiers. Large programs combine code
// from many libraries; without namespaces, two libraries that both define a
// function called `print` would collide. Everything in the standard library
// lives in the namespace `std`, which is why we write std::cout.
// The `::` operator is the "scope resolution operator": std::cout means
// "the cout that lives inside std".
// -----------------------------------------------------------------------------
namespace course {                  // Open our own namespace called "course".

    // A *declaration* tells the compiler "this function exists, here is its
    // signature". A *definition* also provides the body. A function must be
    // declared before it is called, and defined exactly once in the program
    // (the One Definition Rule, ODR). Here we do both at once.
    void print_banner()             // void = this function returns nothing.
    {
        // std::cout is the "character output" stream, connected to stdout
        // (file descriptor 1, exactly like `mov rdi, 1` in the Assembly course).
        // The << operator "inserts" the value on its right into the stream.
        std::cout << "==============================\n";
        std::cout << "   Hello, C++ World!          \n";
        std::cout << "==============================\n";
    }

    namespace detail {              // Namespaces can nest: course::detail.
        int answer() { return 42; } // A tiny function returning an int.
    }                               // Closing brace: no semicolon needed.

} // namespace course   <- convention: label the closing brace.

// -----------------------------------------------------------------------------
// STEP 2: THE ENTRY POINT
// Every C++ program has exactly one function called main. When you run the
// executable, the operating system loader starts the C runtime's `_start`
// (the same label the Assembly course writes by hand). `_start` sets up the
// stack, constructs global objects such as std::cout, and then calls main().
// When main returns, the runtime flushes output, destroys globals, and calls
// the exit syscall with main's return value as the exit code.
// -----------------------------------------------------------------------------
int main()                          // int: main must return an int exit code.
{
    // -------------------------------------------------------------------------
    // STEP 3: Calling a function from our namespace
    // -------------------------------------------------------------------------
    course::print_banner();         // Fully qualified call: namespace::name.

    // -------------------------------------------------------------------------
    // STEP 4: Chaining output with <<
    // `std::cout << a` returns std::cout itself (by reference), so the next
    // `<< b` is applied to the same stream. That is why chains work:
    //     ((std::cout << "x = ") << 5) << '\n';
    // Strings go in double quotes, single characters in single quotes.
    // -------------------------------------------------------------------------
    std::cout << "The answer is " << course::detail::answer() << '\n';
    std::cout << "2 + 3 * 4 = " << 2 + 3 * 4 << '\n';   // Normal math precedence: 14.
    std::cout << "(2 + 3) * 4 = " << (2 + 3) * 4 << '\n'; // Parentheses first: 20.

    // -------------------------------------------------------------------------
    // STEP 5: '\n' versus std::endl
    // Output to a terminal is *buffered*: characters are collected in memory
    // and written to the OS in batches, because every write() syscall is
    // expensive (a switch into the kernel).
    //   '\n'       just inserts a newline character.
    //   std::endl  inserts a newline AND flushes the buffer (forces a syscall).
    // Industrial Note: In a loop printing a million lines, std::endl can make
    // the program many times slower. Use '\n' by default and flush only when
    // you genuinely need the text to appear right now (e.g. before a crash-
    // prone operation, or when another process is waiting for the output).
    // -------------------------------------------------------------------------
    std::cout << "This line ends with '\\n' (no flush)\n"; // \\ prints one backslash.
    std::cout << "This line ends with std::endl (flush)" << std::endl;

    // -------------------------------------------------------------------------
    // STEP 6: Using-declarations versus `using namespace`
    // Typing std:: everywhere is verbose, so C++ offers two shortcuts:
    //   using std::cout;        // brings ONE name into scope (fine, explicit).
    //   using namespace std;    // brings ALL of std into scope (avoid!).
    // Industrial Note: Never write `using namespace std;` in a header file. Every
    // file that includes your header silently inherits thousands of names and
    // may get ambiguous-call errors (std::count, std::distance, std::data ...).
    // Inside a small function body it is merely discouraged; prefer explicit
    // std:: or targeted using-declarations.
    // -------------------------------------------------------------------------
    {                               // A bare block creates a new, smaller scope.
        using std::cout;            // Only inside these braces, `cout` means std::cout.
        cout << "Inside a scope with 'using std::cout;'\n";
    }                               // The using-declaration ends here.

    // Namespace aliases shorten long nested names without importing them.
    namespace cd = course::detail;  // cd is now another name for course::detail.
    std::cout << "Via a namespace alias: " << cd::answer() << '\n';

    // -------------------------------------------------------------------------
    // STEP 7: C++ still speaks C
    // printf comes from the C standard library. It works in C++, but it is not
    // type-safe: the format string "%d" must match the argument's type, and a
    // mismatch is undefined behaviour that the compiler can only *warn* about.
    // std::cout chooses the right formatting from the type automatically.
    // (Lesson 18 shows std::format, which combines the best of both.)
    // Industrial Note: By default the C and C++ streams are synchronized
    // (std::ios::sync_with_stdio(true)), so printf and cout output appear in
    // the order you wrote them. Turning sync off speeds up cout but then you
    // must not mix the two.
    // -------------------------------------------------------------------------
    std::printf("printf from C says: %d + %d = %d\n", 20, 22, 20 + 22);

    // -------------------------------------------------------------------------
    // STEP 8: Standard error
    // std::cerr writes to stderr (file descriptor 2) and is unbuffered, so
    // error messages appear immediately even if the program crashes right
    // after. Shells can separate the two streams:
    //     ./01_hello 1>out.txt 2>err.txt
    // -------------------------------------------------------------------------
    std::cerr << "(this diagnostic line goes to stderr, not stdout)\n";

    // -------------------------------------------------------------------------
    // STEP 9: Name mangling (why C and C++ need `extern "C"`)
    // In C, the function `answer` becomes the symbol `answer` in the object
    // file. C++ allows overloading (several functions with the same name and
    // different parameters), so the compiler "mangles" the name to encode the
    // namespace and parameter types: course::detail::answer() becomes
    // `_ZN6course6detail6answerEv`. Run `nm 01_hello | grep answer` to see it,
    // and `nm -C` to demangle it back.
    // To call C code (or be called from C), wrap declarations in extern "C" {}
    // which turns mangling off. That is exactly how <cstdio> exposes printf.
    // -------------------------------------------------------------------------
    std::cout << "Mangled name of course::detail::answer(): _ZN6course6detail6answerEv\n";

    // -------------------------------------------------------------------------
    // STEP 10: Returning from main
    // The value returned from main becomes the process exit code. 0 (or
    // EXIT_SUCCESS) means success; any non-zero value signals failure to the
    // shell, to scripts using `&&`, and to CI systems.
    // main is special: if you omit the return statement, it returns 0
    // automatically. No other function has that privilege.
    // -------------------------------------------------------------------------
    std::cout << "Exiting with EXIT_SUCCESS (" << EXIT_SUCCESS << ")\n";
    return EXIT_SUCCESS;            // Hand control back to the C runtime.
}

// -----------------------------------------------------------------------------
// COMMON BEGINNER ERRORS (try introducing them to see the messages)
//   - Forgetting a semicolon:           std::cout << "hi"     -> compiler error.
//   - Forgetting #include <iostream>:   "'cout' is not a member of 'std'".
//   - Misspelling main as mian:         "undefined reference to `main'" (linker!).
//   - Using cout without std::          "'cout' was not declared in this scope".
// -----------------------------------------------------------------------------
