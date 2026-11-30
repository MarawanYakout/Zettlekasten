"""
-----------------------------------------------------------------------------
01_hello_world.py - The Entry Point of Every Journey

Concept: What a Python program is, how the CPython interpreter turns text
         into running behaviour (source -> bytecode -> virtual machine),
         the difference between the interactive REPL and a script, and the
         `if __name__ == "__main__":` guard.
Use Case: Every Python program you will ever write starts here. Knowing
          what the interpreter does with your file explains error messages,
          start-up time, and why professional code is laid out the way it is.
-----------------------------------------------------------------------------

Run it:
    python3 src/01_hello_world.py

Everything between the triple quotes above is a "docstring": a string that
sits as the very first statement of a file. Python stores it in the module's
__doc__ attribute, so tools (help(), IDEs, documentation generators) can show
it. It is not a comment; it is real data attached to the module.
"""

# Lines starting with '#' are comments. The interpreter throws them away
# while reading the file, so they cost nothing at run time. Use them to
# explain WHY the code is written the way it is, not to repeat WHAT it does.

# `import` loads another module (a file of Python code) and gives us a name
# for it. These three ship with every Python installation (the "standard
# library"), so nothing needs to be downloaded.
import dis      # "disassembler": shows the bytecode the interpreter runs
import runpy    # runs a Python file the same way `python3 file.py` does
import sys      # information about the running interpreter itself


# -----------------------------------------------------------------------------
# MODULE-LEVEL CODE
# Code that is not inside a function runs top-to-bottom the moment the file
# is executed OR imported. We print __name__ here so that, in STEP 4, you
# can see this line run twice: once as a script and once as an import.
# -----------------------------------------------------------------------------
print(f"[module level] this file is running with __name__ = {__name__!r}")


def add(a, b):
    """Return a + b. A tiny function we will disassemble in STEP 2."""
    return a + b


def greet(name):
    """Return a greeting. Defining a function does NOT run its body."""
    # The body is compiled to bytecode when the file loads, but it only
    # executes when someone calls greet(...). That is why a typo inside a
    # function you never call does not crash the program (see STEP 5).
    return f"Hello, {name}!"


def main():
    """Program entry point. Returns an exit code for the operating system."""

    # -------------------------------------------------------------------------
    # STEP 1: Printing to Standard Output
    # print() converts each argument to text with str(), joins them with
    # `sep` (default: one space), adds `end` (default: newline "\n"), and
    # writes the result to sys.stdout - the same "file descriptor 1" that
    # the Assembly lesson wrote to with the write syscall.
    # Industrial Note: print() is for program OUTPUT. For diagnostics in
    # real services use the `logging` module (lesson 18), which can be
    # filtered, timestamped and redirected without touching the code.
    # -------------------------------------------------------------------------
    print("\n=== STEP 1: print() ===")
    print("Hello, Python!")                     # the classic first program
    print("one", "two", "three")                # sep=" " is the default
    print("one", "two", "three", sep=" | ")     # custom separator
    print("no newline here -> ", end="")        # replace the trailing "\n"
    print("...continued on the same line")
    result = print("print() itself returns:")   # every call returns a value
    print(repr(result))                         # ...and print returns None

    # sys.stdout is an object with a write() method. print() is a friendly
    # wrapper around it. Writing directly gives you full control (no
    # automatic separators or newline), which is rarely needed but shows
    # that "printing" is really "writing text into a file-like stream".
    sys.stdout.write("written with sys.stdout.write()\n")

    # -------------------------------------------------------------------------
    # STEP 2: What the Interpreter Actually Does
    # "Python" is a language specification. CPython (written in C) is the
    # reference implementation and the one you almost certainly have.
    # Running a file happens in stages:
    #   1. Tokenize: split the text into tokens (names, numbers, symbols).
    #   2. Parse:    build an Abstract Syntax Tree (AST) from the tokens.
    #   3. Compile:  turn the AST into BYTECODE - compact instructions for
    #                a virtual stack machine (not for your real CPU).
    #   4. Execute:  a big C loop (ceval.c) reads one bytecode instruction
    #                at a time and performs it.
    # Compare with the Assembly lesson: there, `nasm` produced real machine
    # code ahead of time. Python defers most work to run time, which is why
    # it is flexible (and slower for tight numeric loops).
    # Industrial Note: imported modules have their bytecode cached in
    # __pycache__/*.pyc files so step 1-3 can be skipped next time. The main
    # script you run directly is always recompiled (it is never cached).
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: source -> bytecode -> execution ===")

    source_text = "x = 60 * 1000\nprint('milliseconds per minute:', x)"
    # compile() performs stages 1-3 and returns a "code object".
    code_object = compile(source_text, "<lesson-01>", "exec")
    print("type of compiled result:", type(code_object).__name__)
    # A code object stores the constants and names it needs. Notice that
    # 60000 is already among the constants: the compiler's optimizer did
    # the multiplication ahead of time ("constant folding"), so it never
    # runs at execution time. (Newer versions may also keep the leftover
    # operand 1000 in the tuple; that is harmless.)
    print("constants stored in it :", code_object.co_consts)
    print("names it refers to     :", code_object.co_names)
    # exec() performs stage 4. We pass a fresh dict as the namespace so the
    # variable x does not leak into this function.
    namespace = {}
    exec(code_object, namespace)
    print("x inside that namespace:", namespace["x"])

    # dis.dis() prints the bytecode for a function. The exact instruction
    # names change between Python versions (3.10 says BINARY_ADD, 3.11+ says
    # BINARY_OP) - bytecode is an internal detail, NOT a stable contract.
    print(f"\nBytecode of add() on Python {sys.version_info.major}."
          f"{sys.version_info.minor}:")
    dis.dis(add)

    # -------------------------------------------------------------------------
    # STEP 3: REPL vs Script
    # REPL = Read-Eval-Print Loop. Type `python3` with no file and you get a
    # `>>>` prompt. It READS one statement, EVALUATES it, PRINTS the repr()
    # of the result if it is an expression, and LOOPS. Great for exploring:
    #     >>> 2 ** 10
    #     1024
    #     >>> help(str.split)      # built-in documentation
    #     >>> dir("text")          # list every attribute of an object
    #     >>> _ * 2                # `_` holds the last printed result
    # A SCRIPT is a file run top-to-bottom. Bare expressions in a script are
    # evaluated and silently discarded - nothing is echoed. You must print.
    # Industrial Note: `python3 -i script.py` runs the script, then drops you
    # into a REPL with all its variables still alive - a cheap debugger.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: REPL vs script ===")
    6 * 7   # in the REPL this would show 42; in a script it is thrown away
    print("interactive mode flag:", sys.flags.interactive)  # 1 with -i
    print("script path (argv[0]) ends with:", sys.argv[0].split("/")[-1])
    print("extra command-line args       :", sys.argv[1:])

    # The REPL echoes repr(value), print() shows str(value). For most
    # objects they are the same, but strings reveal the difference: repr()
    # adds quotes and escapes so you can SEE exactly what is inside.
    text = "tab\there"
    print("str(text) :", str(text))
    print("repr(text):", repr(text))

    # -------------------------------------------------------------------------
    # STEP 4: The `if __name__ == "__main__":` Guard
    # Every module has a global variable __name__.
    #   * When you RUN a file directly, Python sets it to "__main__".
    #   * When another file IMPORTS it, __name__ is the module's name.
    # The guard at the bottom of this file therefore means: "call main()
    # only when I am the program, not when someone imports my functions".
    # We now execute this very file a second time with a different
    # __name__ (exactly what an import does). Watch the module-level print
    # fire again, while main() is NOT called a second time.
    # Industrial Note: without the guard, importing a module would run its
    # whole program - and on Windows/macOS, multiprocessing (lesson 17)
    # re-imports your main file in every worker, causing infinite spawning.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: the __main__ guard ===")
    print("current __name__:", __name__)
    module_globals = runpy.run_path(__file__, run_name="lesson01_as_import")
    # run_path returns the namespace of the executed file. Its functions are
    # available for reuse even though its main() never ran.
    print("greet() from the imported copy:",
          module_globals["greet"]("importer"))

    # -------------------------------------------------------------------------
    # STEP 5: Compile-time Errors vs Run-time Errors
    # A SyntaxError is found while compiling (stage 2), BEFORE any line of
    # the file runs. A NameError/TypeError is found only when the faulty
    # line actually executes. Python is "dynamically typed": it checks
    # names and types at the last possible moment.
    # Industrial Note: this is why tests (lesson 18) and type checkers
    # (lesson 15) matter so much in Python - a bug in a rarely executed
    # branch will hide until production hits that branch.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: when do errors appear? ===")
    try:
        compile("print('unclosed'", "<broken>", "exec")
    except SyntaxError as error:
        print("SyntaxError caught at compile time:", error.msg)

    # This function contains a typo (undefined_name) but defining it is
    # fine. Only calling it fails.
    def buggy():
        return undefined_name  # noqa: F821  (deliberate bug for the demo)

    print("buggy() was defined without complaint")
    try:
        buggy()
    except NameError as error:
        print("NameError caught at run time    :", error)

    # -------------------------------------------------------------------------
    # STEP 6: Exit Codes
    # Like `mov rdi, 0; syscall` in the Assembly lesson, a process reports
    # success (0) or failure (non-zero) to whoever started it (your shell,
    # a CI system, a container orchestrator). `sys.exit(main())` below
    # forwards main()'s return value. In a shell, `echo $?` shows it.
    # Industrial Note: always return a meaningful exit code from CLI tools;
    # scripts and pipelines rely on it to detect failure.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: interpreter facts ===")
    print("implementation :", sys.implementation.name)
    print("version tuple  :", tuple(sys.version_info[:3]))
    print("dev mode (-X dev) enabled:", bool(sys.flags.dev_mode))
    print("main() is about to return exit code 0")
    return 0


# Only run the program when this file is executed directly.
if __name__ == "__main__":
    # sys.exit raises SystemExit; the interpreter catches it at the top,
    # cleans up (flushes stdout, runs atexit handlers) and exits with the
    # given status. Returning normally from the file would also give 0.
    sys.exit(main())
