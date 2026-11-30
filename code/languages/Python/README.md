# Python Curriculum: Zero to Hero

This directory contains a progressive series of Python programs that take you from "I have never programmed" to the habits and knowledge of a professional Python developer. Every file is a complete, runnable program. Read it from top to bottom, run it, compare the output with the code, then change things and run it again.

Each lesson follows the same layout as the Assembly curriculum in this repository:

- A **header docstring** with the file name, a title, the `Concept:` it teaches and a `Use Case:` explaining why it matters.
- **`STEP N` blocks**, separated by `# ---` comment dividers, that build the topic up one idea at a time.
- **`Industrial Note:` callouts** describing how professionals use (or avoid) a feature in real code.
- Comments on nearly every line that explain **why**, not only what, including how CPython works under the hood and what things cost.

All programs use only the standard library, need no input from you, are deterministic, and clean up any temporary files they create.

## Prerequisites

You need **Python 3.10 or newer**. Check what you have first:

```bash
python3 --version        # Windows: py --version
```

If the version is lower than 3.10, or the command is not found, install Python:

1.  **Debian / Ubuntu:**
    ```bash
    sudo apt update
    sudo apt install python3 python3-venv python3-pip
    ```
    Older Ubuntu releases may ship an older Python. The `deadsnakes` PPA (`sudo add-apt-repository ppa:deadsnakes/ppa`) provides newer versions such as `python3.12`.
2.  **Arch Linux:**
    ```bash
    sudo pacman -S python python-pip
    ```
3.  **macOS:** install [Homebrew](https://brew.sh), then:
    ```bash
    brew install python
    ```
    (The installer from [python.org/downloads](https://www.python.org/downloads/) also works.)
4.  **Windows:** download the installer from [python.org/downloads](https://www.python.org/downloads/), and tick **"Add python.exe to PATH"** on the first screen. Then use the `py` launcher in place of `python3` in every command below (`py src\01_hello_world.py`). Lesson 04 prints characters such as `€`; if your console shows encoding errors, run `set PYTHONUTF8=1` first.

Any text editor works. Visual Studio Code with the official Python extension, or PyCharm Community Edition, gives you syntax highlighting, autocompletion and a graphical debugger.

## Run Workflow

All commands are run from this directory (`code/languages/Python`).

1.  **Run a lesson:**
    ```bash
    python3 src/01_hello_world.py
    ```
    Python reads the file, compiles it to bytecode, and executes it (lesson 01 explains each stage). There is no separate compile or link step as there is in C or Assembly.

2.  **Experiment in the interactive REPL** (Read-Eval-Print Loop):
    ```bash
    python3
    >>> 2 ** 100
    1267650600228229401496703205376
    >>> help(str.split)     # built-in documentation (press q to leave)
    >>> dir([])             # every attribute of a list
    >>> exit()              # or Ctrl+D (Ctrl+Z then Enter on Windows)
    ```
    To run a lesson and then stay inside the REPL with all of its variables still available:
    ```bash
    python3 -i src/06_data_structures.py
    ```

3.  **Create a virtual environment** (needed once you install third-party packages, see lesson 08):
    ```bash
    python3 -m venv .venv
    source .venv/bin/activate          # Windows: .venv\Scripts\activate
    python -m pip install --upgrade pip
    python -m pip install mypy pytest ruff   # optional tools used in 15 and 18
    deactivate                          # leave the environment
    ```
    Never commit `.venv/` to git.

4.  **Run every lesson in strict mode**, exactly as they were verified:
    ```bash
    for f in src/*.py; do
        python3 -X dev -W error "$f" > /dev/null || echo "FAILED: $f"
    done
    ```
    `-X dev` enables extra runtime checks and shows hidden warnings, and `-W error` turns every warning into an exception.

5.  **Use the capstone as a real tool:**
    ```bash
    python3 src/19_capstone_inventory_cli.py                  # scripted demo
    python3 src/19_capstone_inventory_cli.py --store stock.json add "Pen" --qty 10 --price 1.20 --category office
    python3 src/19_capstone_inventory_cli.py --store stock.json report
    python3 src/19_capstone_inventory_cli.py --help
    ```

## Curriculum Overview

| File | Primary Topic | Highlights |
| :--- | :--- | :--- |
| `01_hello_world.py` | Programs and the interpreter | `print`, source to bytecode to VM, `dis`, REPL vs script, `__name__ == "__main__"`, exit codes |
| `02_variables_and_types.py` | Names, objects and built-in types | `id`/`type`/`is`, mutability and aliasing, arbitrary-precision `int`, float error, `Decimal`, `None`, `bool` |
| `03_operators.py` | Operators and truthiness | `/` vs `//` vs `%`, `**`, comparison chaining, `is` vs `==`, short-circuiting, walrus `:=`, bitwise flags |
| `04_strings.py` | Text processing | Slicing, string methods, f-string format spec, Unicode normalization, `str` vs `bytes`, encodings |
| `05_control_flow.py` | Decisions and loops | `if`/`elif`, `match`/`case` patterns, `for`/`while`, loop `else`, `range`/`enumerate`/`zip(strict=True)` |
| `06_data_structures.py` | Containers and their costs | `list`, `tuple`, `dict`, `set`, comprehensions, shallow vs deep copy, Big-O you can measure |
| `07_functions.py` | Functions and scope | Positional-only `/`, keyword-only `*`, `*args`/`**kwargs`, mutable default pitfall, LEGB, closures, `lambda`, recursion |
| `08_modules_and_packages.py` | Code organization | The import system, `sys.path`, packages, relative imports, `__pycache__`, `python -m`, `venv`, `pip`, stdlib tour |
| `09_exceptions.py` | Error handling | Exception hierarchy, `try`/`except`/`else`/`finally`, custom exceptions, `raise ... from`, `with`, `contextlib` |
| `10_file_io.py` | Files and data formats | `pathlib`, open modes, encodings, streaming lines, binary and `struct`, `csv`, `json`, atomic writes |
| `11_oop_basics.py` | Classes and objects | `self`, instance vs class attributes, bound methods, `@property`, `@classmethod`, `@staticmethod`, `__slots__` |
| `12_inheritance_and_dunders.py` | Inheritance and the data model | `super()`, MRO, `__repr__`/`__eq__`/`__hash__`/`__iter__`..., `@dataclass`, abstract base classes |
| `13_iterators_and_generators.py` | Lazy iteration | Iterator protocol, `yield`, `send`, `yield from`, generator expressions, pipelines, `itertools` |
| `14_decorators.py` | Functions that wrap functions | `functools.wraps`, parametrised and class decorators, registries, `lru_cache`, `cached_property`, `singledispatch` |
| `15_type_hints.py` | Static typing | Annotations, `X \| None`, generics, `Protocol`, `TypedDict`, `Literal`, `overload`, runtime introspection, mypy |
| `16_functional_and_collections.py` | Functional tools and containers | `map`/`filter`/`reduce`, `operator`, `partial`, `Counter`, `defaultdict`, `deque`, `namedtuple`, `heapq`, `bisect` |
| `17_concurrency.py` | Doing several things at once | The GIL, threads and locks, a deterministic race condition, thread and process pools, `queue`, `asyncio` |
| `18_testing_and_professional_practice.py` | Professional habits | `doctest`, `unittest` and mocks, `logging`, `argparse`, warnings, project layout, `pyproject.toml` |
| `19_capstone_inventory_cli.py` | Capstone project | A complete JSON-backed inventory CLI combining everything above, with a scripted demo and self-tests |

**Suggested pace:** one lesson per study session. After each lesson, try to write a small program of your own that uses its ideas before moving on. Lessons 01 to 07 are the foundation; do not skip them even if they look easy.

## Debugging Tips

1.  **Read the traceback from the bottom up.** The last line names the exception and the message. The lines above it show the chain of calls, ending with the exact file and line that failed. Since Python 3.11, carets (`^^^^`) point at the failing expression inside the line.
    ```
    Traceback (most recent call last):
      File "app.py", line 8, in <module>
        main()
      File "app.py", line 5, in main
        total = price * quantity
                ~~~~~~^~~~~~~~~~
    TypeError: can't multiply sequence by non-int of type 'str'
    ```
2.  **Print with `repr` and the `=` specifier.** `print(f"{value=}")` prints both the expression and its `repr()`, which exposes hidden whitespace, quotes and types: `value='42 '`.
3.  **Pause inside your program with `breakpoint()`.** Insert the line `breakpoint()` where you want to stop and run the program normally. Python opens `pdb`, the built-in debugger. Set the environment variable `PYTHONBREAKPOINT=0` to disable every `breakpoint()` without editing the code.
4.  **Run a whole script under the debugger:** `python3 -m pdb src/07_functions.py`. It stops before the first line. If the program crashes, pdb stops at the crash ("post-mortem") so you can inspect the variables. Useful commands:

    | Command | Meaning |
    | :--- | :--- |
    | `l` / `ll` | List source around the current line / the whole function |
    | `n` | Next line (step **over** function calls) |
    | `s` | Step **into** a function call |
    | `c` | Continue until the next breakpoint |
    | `r` | Run until the current function returns |
    | `b 42` / `b func` | Set a breakpoint at line 42 / at a function |
    | `p expr` / `pp expr` | Print / pretty-print an expression |
    | `w` / `u` / `d` | Show the call stack / move up / move down a frame |
    | `interact` | Open a full Python REPL in the current scope |
    | `q` | Quit |

5.  **Development mode:** `python3 -X dev script.py` shows `ResourceWarning`s for unclosed files and sockets, `DeprecationWarning`s, asyncio debugging, and crashes with a C-level traceback (`faulthandler`). Add `-W error` to make every warning fail loudly.
6.  **Stay in the REPL after a run:** `python3 -i script.py`. After a crash, `import pdb; pdb.pm()` opens the debugger at the point of failure.
7.  **Use logging for long-running programs.** `logging.basicConfig(level=logging.DEBUG)` turns on diagnostic messages that you can later silence with a single line instead of deleting `print` calls (lesson 18).

## Industrial Best Practices

- **PEP 8 style:** follow the official style guide (`snake_case` functions and variables, `PascalCase` classes, `UPPER_CASE` constants, 4-space indentation). Let a tool do it for you: `ruff format` (or `black`) formats, `ruff check` lints. Consistent style makes code reviews about logic, not whitespace.
- **Type hints and a type checker:** annotate public functions and run `mypy` or `pyright` in CI. Hints that nobody checks drift out of date (lesson 15).
- **One virtual environment per project:** never `sudo pip install`. Describe dependencies in `pyproject.toml`, pin exact versions with a lock file, and recreate environments from scratch in CI (lessons 08 and 18).
- **Automated tests:** write tests next to the code (`pytest` or `unittest`), run them on every commit, and keep them fast and deterministic. A bug fix should come with a test that would have caught it (lesson 18).
- **The `main()` guard:** put program logic in `def main() -> int` and finish with `if __name__ == "__main__": sys.exit(main())`. Modules stay importable and testable, and multiprocessing works on every OS (lessons 01 and 17).
- **Handle errors deliberately:** catch the narrowest exception you can actually handle, never use a bare `except:`, chain with `raise ... from ...`, and release resources with `with` (lesson 09).
- **Text and files:** always pass `encoding="utf-8"`, use `pathlib.Path`, write important files atomically (temporary file plus `os.replace`), and decode bytes at the edges of your program (lessons 04 and 10).
- **Logging, not print, for diagnostics:** libraries call `logging.getLogger(__name__)`; only the application configures handlers (lesson 18).
- **Avoid the classic traps:** no mutable default arguments, no `is` to compare numbers or strings, no `float` for money (use `Decimal`), no modifying a collection while iterating over it (lessons 02, 03, 05 and 07).
- **Security basics:** never `eval()`/`exec()` untrusted input, never unpickle untrusted data, use the `secrets` module (not `random`) for tokens, and keep credentials out of source code and git.
- **Measure before optimizing:** pick the right data structure first (lesson 06), then profile (`python3 -m cProfile -s cumtime script.py`, `timeit`) before rewriting anything for speed.
