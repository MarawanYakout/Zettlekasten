/* -----------------------------------------------------------------------------
 * 01_hello_world.c - The Entry Point of Every Journey
 *
 * Concept: The anatomy of a C program, the four-stage build pipeline
 *          (preprocess -> compile -> assemble -> link), standard streams,
 *          and the exit status a program hands back to the operating system.
 * Use Case: Every C program you will ever write, from a 10-line tool to the
 *          Linux kernel, starts from exactly these building blocks.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/01_hello_world.c -o 01_hello
 *   ./01_hello
 *   echo $?          # prints the exit status the program returned (0 = success)
 * -----------------------------------------------------------------------------
 */

// -----------------------------------------------------------------------------
// WHAT IS C, AND WHY LEARN IT?
//
// A computer's CPU only understands machine code: raw numbers that encode
// instructions such as "add these two registers" or "jump to this address".
// Writing those numbers by hand is miserable, so we write *source code* in a
// human-readable language and let a program called a *compiler* translate it.
//
// C (created by Dennis Ritchie at Bell Labs, 1972) sits just one small step
// above assembly language. Each line of C maps to a handful of machine
// instructions, which is why operating systems (Linux, Windows, macOS
// kernels), databases (SQLite, PostgreSQL), language runtimes (CPython, Lua)
// and embedded firmware are written in it. Learning C teaches you how the
// machine really works: memory, addresses, bytes and the cost of every
// operation. Every higher-level language makes more sense afterwards.
//
// We use the C17 standard (ISO/IEC 9899:2018). A "standard" is the official
// rulebook that every compiler (gcc, clang, MSVC) agrees to follow, so code
// written to the standard runs everywhere.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// THE BUILD PIPELINE: what `gcc file.c -o prog` really does
//
// One gcc command hides FOUR separate programs. You can stop after each one
// and inspect the intermediate result yourself:
//
//   STAGE 1 - Preprocess:  gcc -E src/01_hello_world.c -o 01.i
//     The preprocessor is a text-substitution tool. It pastes the contents
//     of every #include'd header into the file, expands #define macros and
//     strips comments. Open 01.i: it is thousands of lines long, because
//     <stdio.h> alone declares hundreds of functions.
//
//   STAGE 2 - Compile:     gcc -S 01.i -o 01.s
//     The compiler proper (cc1) parses C, checks types, optimises, and emits
//     human-readable *assembly language* for your CPU (x86-64 here). Read
//     01.s and compare it with the Assembly curriculum in this repository:
//     you will see `call puts` and `ret`, the same instructions you wrote
//     by hand there.
//
//   STAGE 3 - Assemble:    gcc -c 01.s -o 01.o
//     The assembler (as) turns assembly text into an *object file*: binary
//     machine code plus a symbol table. The object file is NOT runnable yet,
//     because it still contains holes such as "call puts, address unknown".
//     Inspect it with: nm 01.o   (shows `U puts` = Undefined symbol)
//
//   STAGE 4 - Link:        gcc 01.o -o 01_hello
//     The linker (ld) combines your object file with the C standard library
//     (libc) and the C runtime start-up code (crt1.o), fills in every hole
//     with a real address, and writes an executable file (ELF format on
//     Linux). Only now can the OS load and run it.
//
// Industrial Note: Large projects compile each .c file to a .o separately
// (stage 1-3) and link once at the end (stage 4). When one file changes, only
// that file is recompiled. Build tools such as Make and CMake automate this;
// lesson 17 shows a real Makefile.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// PREPROCESSOR DIRECTIVES
// Lines starting with '#' are instructions to the preprocessor (stage 1),
// not C statements, so they do NOT end with a semicolon.
// -----------------------------------------------------------------------------
#include <stdio.h>   // Standard Input/Output: printf, puts, fprintf, stdout, stderr.
                     // The angle brackets <> mean "search the system include
                     // directories" (e.g. /usr/include), not the current folder.
#include <stdlib.h>  // Standard Library: EXIT_SUCCESS / EXIT_FAILURE constants.

// -----------------------------------------------------------------------------
// FUNCTION: main
// Purpose: The function the C runtime calls after it has set up the process.
//
// Who calls main? In the Assembly curriculum, execution began at the label
// `_start`. A C program also begins at `_start`, but that code lives in
// crt1.o (supplied by the C library). It prepares the stack, the command-line
// arguments and the standard streams, then calls main(). When main returns,
// the runtime flushes output buffers and calls the exit system call with
// main's return value, exactly like `mov rax, 60 / syscall` in assembly.
//
// The two portable signatures allowed by the standard are:
//     int main(void)                       // no command-line arguments needed
//     int main(int argc, char *argv[])     // argc = argument count,
//                                          // argv = array of argument strings
// `int` before main is the return type: main MUST return an int status code.
// `(void)` explicitly says "this function takes no parameters". Writing just
// `()` is an old-style (pre-1989) declaration that means "unspecified
// parameters" in C17, so professionals always write `(void)`.
// -----------------------------------------------------------------------------
int main(int argc, char *argv[])
{
    // -------------------------------------------------------------------------
    // STEP 1: Printing to Standard Output (stdout)
    // printf = "print formatted". Its first argument is a *format string*;
    // the text between the double quotes is a *string literal*.
    // '\n' is an *escape sequence* meaning "newline" (ASCII 10, the same
    // 0xA byte you appended manually in the assembly hello world).
    // Every C statement ends with a semicolon ';'.
    // -------------------------------------------------------------------------
    printf("Hello, C World!\n");             // The classic first program since 1978.

    // puts() prints a string and ALWAYS appends a newline for you.
    // It is simpler and slightly faster than printf because it does not parse
    // a format string, so compilers often turn printf("text\n") into puts.
    puts("puts() adds the newline automatically.");

    // -------------------------------------------------------------------------
    // STEP 2: Format Specifiers - printing values, not just text
    // printf scans its format string for '%' conversions and replaces each one
    // with the next argument, converted to text:
    //   %d  -> int in decimal            %s -> a string (char *)
    //   %c  -> a single character        %f -> a floating-point number
    //   %%  -> a literal percent sign
    // Industrial Note: the number and types of arguments MUST match the
    // specifiers. A mismatch is undefined behaviour (the program may print
    // garbage or crash). -Wall enables -Wformat, which catches most mistakes
    // at compile time, one reason we always compile with warnings on.
    // -------------------------------------------------------------------------
    printf("%s has %d letters, starts with '%c' and is %d%% fun.\n",
           "C", 1, 'C', 100);                // Arguments are consumed left to right.

    // -------------------------------------------------------------------------
    // STEP 3: Escape Sequences
    // Some characters cannot be typed directly inside a string literal, so C
    // uses a backslash to introduce them.
    // -------------------------------------------------------------------------
    printf("Tab:\t[tabbed]\n");              // \t = horizontal tab (ASCII 9)
    printf("Quote: \"C\" and backslash: \\\n"); // \" = double quote, \\ = backslash
    printf("Hex byte \\x41 is: \x41\n");      // \x41 = the byte 0x41 = 'A' in ASCII

    // Adjacent string literals are glued together by the compiler (stage 2),
    // which is the standard way to split a long message over several lines.
    printf("This sentence was written "
           "as two literals.\n");

    // -------------------------------------------------------------------------
    // STEP 4: Which Standard Am I Compiling Against?
    // The compiler predefines the macro __STDC_VERSION__ (a long integer).
    //   199901L = C99, 201112L = C11, 201710L = C17, 202311L = C23.
    // We asked for -std=c17, so this prints 201710.
    // %ld is the specifier for a `long` value (more types in lesson 02).
    // -------------------------------------------------------------------------
    printf("__STDC_VERSION__ = %ld (201710 means C17)\n", (long)__STDC_VERSION__);

    // -------------------------------------------------------------------------
    // STEP 5: Command-Line Arguments
    // argc is always >= 1 because argv[0] holds the program's own name
    // (whatever path you typed to start it). argv[argc] is guaranteed to be
    // a NULL pointer, marking the end of the list.
    // Try it: ./01_hello alpha beta   -> argc becomes 3.
    // -------------------------------------------------------------------------
    printf("argc = %d (number of command-line words, including the program name)\n", argc);
    for (int i = 1; i < argc; i++) {         // Start at 1 to skip the program name.
        printf("  argv[%d] = \"%s\"\n", i, argv[i]); // Loops are covered in lesson 04.
    }

    // -------------------------------------------------------------------------
    // STEP 6: Standard Error (stderr) vs Standard Output (stdout)
    // Every process starts with three open streams (file descriptors):
    //   stdin  (fd 0) - input, usually the keyboard
    //   stdout (fd 1) - normal output, the program's "result"
    //   stderr (fd 2) - diagnostics: errors, warnings, progress logs
    // They both appear on the terminal, but they can be redirected separately:
    //   ./01_hello > out.txt        # stdout goes to the file, stderr still shows
    //   ./01_hello 2> errors.txt    # stderr goes to the file
    // Industrial Note: Never mix diagnostics into stdout. Shell pipelines
    // (prog | grep x) consume stdout, and a stray log line would corrupt them.
    // -------------------------------------------------------------------------
    fprintf(stderr, "[diagnostic] this line went to stderr, not stdout\n");

    // -------------------------------------------------------------------------
    // STEP 7: Output Buffering
    // printf does not call the kernel's write() for every character; that
    // would be slow. stdio collects bytes in a buffer and writes them in bulk:
    //   - stdout to a terminal  -> line-buffered  (flushed at every '\n')
    //   - stdout to a file/pipe -> fully buffered (flushed when ~4 KiB fills)
    //   - stderr                -> unbuffered     (written immediately)
    // fflush(stdout) forces the buffer out right now. Returning from main
    // flushes automatically, which is another reason to always return.
    // -------------------------------------------------------------------------
    printf("Flushing stdout explicitly... ");
    fflush(stdout);                          // Push buffered bytes to the OS now.
    printf("done.\n");

    // -------------------------------------------------------------------------
    // STEP 8: The Exit Status (return code)
    // The int that main returns becomes the process exit status. The shell
    // stores it in $?. By universal convention:
    //   0         = success
    //   non-zero  = failure (1..255; the meaning is program-specific)
    // EXIT_SUCCESS and EXIT_FAILURE from <stdlib.h> are the portable names.
    // Shell scripts, Makefiles and CI pipelines decide what to do next based
    // on this number: `make` stops at the first command that returns non-zero.
    //
    // Industrial Note: Only the low 8 bits survive on POSIX systems, so
    // `return 256;` is seen by the shell as 0, a silent "success". Keep exit
    // codes in 0..125 (126+ are reserved by shells for special meanings).
    //
    // C99 and later say that reaching the closing brace of main without a
    // return statement behaves like `return 0;`. That rule applies ONLY to
    // main, and writing the return explicitly documents intent.
    // -------------------------------------------------------------------------
    puts("Program finished; returning EXIT_SUCCESS (0) to the operating system.");
    return EXIT_SUCCESS;                     // Equivalent to `return 0;`
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Run each pipeline stage by hand (gcc -E, -S, -c, then link) and open the
//    .i and .s files. Find the call to `puts` in the assembly.
// 2. Delete the semicolon after the first printf and read the compiler error.
//    Learning to read compiler messages is a core professional skill.
// 3. Change `return EXIT_SUCCESS;` to `return 3;`, rebuild, run, then
//    `echo $?`. Then try: ./01_hello && echo "it worked"
// 4. Change "%d letters" to "%s letters" and observe the -Wformat warning.
// -----------------------------------------------------------------------------
