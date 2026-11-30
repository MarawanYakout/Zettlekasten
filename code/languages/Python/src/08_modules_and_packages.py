"""
-----------------------------------------------------------------------------
08_modules_and_packages.py - The Import System, the Standard Library,
                             Virtual Environments and pip

Concept: A MODULE is a .py file; a PACKAGE is a directory of modules. We
         build a real package in a temporary directory and import it to
         see how `import` searches sys.path, executes a module ONCE and
         caches it in sys.modules, how relative imports and __all__ work,
         and where bytecode caches (__pycache__) come from. Then a quick
         tour of the standard library, and a virtual environment created
         programmatically.
Use Case: Splitting a program into files, reusing other people's code
          safely, and keeping each project's dependencies isolated -
          daily work for every professional Python developer.
-----------------------------------------------------------------------------
"""

import datetime
import importlib            # import modules by name at run time
import importlib.util       # helpers such as cache_from_source()
import json
import math
import random
import re
import statistics
import subprocess           # start another program (here: Python itself)
import sys
import tempfile
import textwrap
import venv                 # create virtual environments
from collections import Counter     # `from X import Y` binds just Y
from pathlib import Path

# Source code for a tiny package called `shop`, written to disk in STEP 2.
# textwrap.dedent removes the common leading indentation so the files are
# written flush-left, as Python requires for top-level code.
PACKAGE_FILES = {
    "shop/__init__.py": '''
        """The shop package. This file runs when `import shop` executes."""
        print("    [shop/__init__.py] package initialising")
        from .pricing import total          # relative import: same package
        __all__ = ["total"]                 # what `from shop import *` gives
        ''',
    "shop/pricing.py": '''
        """Pricing rules."""
        from . import util                  # sibling module in the package
        TAX_RATE = 0.2

        def total(prices):
            return util.money(sum(prices) * (1 + TAX_RATE))

        if __name__ == "__main__":          # runs only with `python -m`
            print("pricing run as a program, __name__ =", __name__)
            print("total([10, 5]) =", total([10, 5]))
        ''',
    "shop/util.py": '''
        """Helpers. Names starting with _ are private by convention."""
        def money(value):
            return round(value, 2)

        def _internal():
            return "not exported"
        ''',
}


def write_package(root):
    """Write PACKAGE_FILES under `root` and return nothing."""
    for relative_path, source in PACKAGE_FILES.items():
        path = root / relative_path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(textwrap.dedent(source).lstrip(), encoding="utf-8")


def main():
    # -------------------------------------------------------------------------
    # STEP 1: What `import` Does
    # `import json` performs these steps:
    #   1. Look in sys.modules (a dict cache). If "json" is there, reuse it.
    #   2. Otherwise ask each FINDER to locate "json", searching built-in
    #      modules, then each directory listed in sys.path, in order.
    #   3. Create a module object, EXECUTE the file's code inside it once,
    #      and store it in sys.modules.
    #   4. Bind the name `json` in the importing namespace.
    # sys.path[0] is the directory of the script you ran - that is why a
    # file of yours called `random.py` next to your script SHADOWS the
    # standard library `random` module (a classic beginner trap).
    # Industrial Note: never name your own files after stdlib modules
    # (random.py, email.py, test.py, json.py...).
    # -------------------------------------------------------------------------
    print("=== STEP 1: modules are objects ===")
    print("type(json)             :", type(json).__name__)
    print("json.__name__          :", json.__name__)
    print("json is cached         :", sys.modules["json"] is json)
    print("'sys' is compiled into the interpreter:",
          "sys" in sys.builtin_module_names)
    print("json lives in a file   :", Path(json.__file__).name)
    print("sys.path[0] is this script's folder:",
          Path(sys.path[0]).resolve() == Path(__file__).resolve().parent)
    # sys.stdlib_module_names (3.10+) lists every standard library module.
    print("stdlib module count    :", len(sys.stdlib_module_names))

    with tempfile.TemporaryDirectory() as temp_name:
        root = Path(temp_name)
        write_package(root)

        # ---------------------------------------------------------------------
        # STEP 2: Importing Our Own Package
        # Adding a directory to sys.path makes its modules importable.
        # invalidate_caches() tells finders to rescan directories, needed
        # when files are created AFTER the program started.
        # Industrial Note: editing sys.path by hand is fine for a demo. Real
        # projects install themselves into a venv (`pip install -e .`) so
        # imports work the same everywhere.
        # ---------------------------------------------------------------------
        print("\n=== STEP 2: importing a package ===")
        sys.path.insert(0, str(root))
        importlib.invalidate_caches()
        try:
            import shop                       # runs shop/__init__.py
            import shop                       # noqa: F811 cached: no print
            print("shop.total([10, 5])    :", shop.total([10, 5]))
            print("shop is a package      :", hasattr(shop, "__path__"))
            print("pricing.__name__       :", shop.pricing.__name__)
            print("pricing.__package__    :", shop.pricing.__package__)
            print("modules now cached     :",
                  sorted(n for n in sys.modules if n.startswith("shop")))

            # -----------------------------------------------------------------
            # STEP 3: Import Forms, __all__ and importlib
            #   import a.b.c              -> binds `a`, use a.b.c.name
            #   import a.b.c as abc       -> binds `abc`
            #   from a.b import name      -> binds `name` only
            #   from . import x           -> RELATIVE (inside a package)
            #   from a import *           -> binds names in a.__all__ (or
            #                                all public names): AVOID it in
            #                                real code, it hides origins.
            # importlib.import_module(name) imports from a STRING, which is
            # how plugin systems load code chosen at run time.
            # -----------------------------------------------------------------
            print("\n=== STEP 3: import forms ===")
            from shop.util import money as format_money
            print("from shop.util import money as format_money:",
                  format_money(3.14159))
            star_namespace = {}
            exec("from shop import *", star_namespace)
            print("names from `from shop import *`:",
                  sorted(k for k in star_namespace if k != "__builtins__"))
            util = importlib.import_module("shop.util")
            print("import_module('shop.util') is shop.util:",
                  util is shop.util)

            # -----------------------------------------------------------------
            # STEP 4: Bytecode Caches and reload()
            # When a module is imported, its compiled bytecode is written to
            # __pycache__/NAME.TAG.pyc (TAG like cpython-312). Next time,
            # the .pyc is used if the source's modification time and size
            # still match. Running a file directly as a script never
            # writes a .pyc for that file.
            # importlib.reload(module) re-executes a module in place. Old
            # references (e.g. names already imported with `from`) still
            # point at the OLD objects - reload is a REPL convenience, not
            # a deployment strategy.
            # -----------------------------------------------------------------
            print("\n=== STEP 4: __pycache__ and reload ===")
            # cache_from_source() computes where the .pyc for a source file
            # goes. It respects PYTHONPYCACHEPREFIX (which relocates all
            # caches outside your project), and nothing is written at all
            # when Python runs with -B or PYTHONDONTWRITEBYTECODE=1.
            pricing_file = root / "shop" / "pricing.py"
            cached = Path(importlib.util.cache_from_source(str(pricing_file)))
            print("cache tag              :", sys.implementation.cache_tag)
            print("bytecode cache file    :", cached.name)
            print("it was written to disk :",
                  cached.exists() or sys.dont_write_bytecode)
            # Edit the source: total() now adds a flat shipping fee of 5.
            # (The file size changes too, so the stale .pyc is detected
            # even if the edit happens within the same second.)
            new_source = pricing_file.read_text(encoding="utf-8").replace(
                "(1 + TAX_RATE))", "(1 + TAX_RATE) + 5)")
            pricing_file.write_text(new_source, encoding="utf-8")
            importlib.reload(shop.pricing)
            print("shop.pricing.total([100]):", shop.pricing.total([100]),
                  "(new code: tax + shipping)")
            print("shop.total([100])        :", shop.total([100]),
                  "(stale: __init__ bound the OLD function)")
            print("same function object?    :",
                  shop.total is shop.pricing.total)

            # -----------------------------------------------------------------
            # STEP 5: `python -m` - Running a Module as a Program
            # `python -m package.module` finds the module through sys.path
            # and runs it with __name__ == "__main__", WITH its package
            # context, so relative imports keep working. This is how you
            # run stdlib tools: python -m venv, python -m pip,
            # python -m json.tool, python -m http.server, python -m pdb...
            # -----------------------------------------------------------------
            print("\n=== STEP 5: python -m ===")
            completed = subprocess.run(
                [sys.executable, "-m", "shop.pricing"],
                cwd=root, capture_output=True, text=True, check=True)
            print(textwrap.indent(completed.stdout.rstrip(), "    "))
            pretty = subprocess.run(
                [sys.executable, "-m", "json.tool", "--sort-keys"],
                input='{"b": 1, "a": [1, 2]}', capture_output=True,
                text=True, check=True)
            print("python -m json.tool output:")
            print(textwrap.indent(pretty.stdout.rstrip(), "    "))
        finally:
            # Leave the interpreter as we found it.
            sys.path.remove(str(root))
            for name in [n for n in sys.modules if n.startswith("shop")]:
                del sys.modules[name]

        # ---------------------------------------------------------------------
        # STEP 6: Virtual Environments (venv)
        # Installing packages "globally" mixes every project's dependencies
        # together and can break your operating system's own Python tools
        # (modern Linux distributions refuse with "externally-managed-
        # environment"). A VIRTUAL ENVIRONMENT is a folder with:
        #   pyvenv.cfg          -> points at the base interpreter
        #   bin/python          -> (Scripts\python.exe on Windows)
        #   lib/pythonX.Y/site-packages/ -> where pip installs packages
        # "Activating" it only puts its bin/ first on your PATH.
        # Shell workflow:
        #   python3 -m venv .venv
        #   source .venv/bin/activate        (Windows: .venv\Scripts\activate)
        #   python -m pip install requests   (always `python -m pip` - it
        #                                     guarantees the right pip)
        #   python -m pip freeze > requirements.txt
        #   deactivate
        # Industrial Note: one venv per project, never committed to git
        # (add .venv/ to .gitignore). Record dependencies in pyproject.toml
        # (lesson 18) and pin exact versions with a lock file.
        # ---------------------------------------------------------------------
        print("\n=== STEP 6: a virtual environment ===")
        env_dir = root / "demo-venv"
        # with_pip=False keeps it fast and offline (no pip bootstrap).
        venv.create(env_dir, with_pip=False,
                    symlinks=(sys.platform != "win32"))
        config_text = (env_dir / "pyvenv.cfg").read_text(encoding="utf-8")
        config_keys = [line.split("=")[0].strip()
                       for line in config_text.splitlines() if "=" in line]
        print("pyvenv.cfg keys          :", sorted(config_keys))
        bin_dir = "Scripts" if sys.platform == "win32" else "bin"
        print("has its own interpreter  :",
              any((env_dir / bin_dir).glob("python*")))
        print("THIS program runs inside a venv:",
              sys.prefix != sys.base_prefix)
    # Leaving the `with` block deleted the whole temporary directory.
    print("temporary directory removed:", not root.exists())

    # -------------------------------------------------------------------------
    # STEP 7: A Quick Tour of the Standard Library ("batteries included")
    # Before installing anything, check the stdlib. A few highlights:
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: standard library tour ===")
    print("math.sqrt(2), math.pi   :",
          round(math.sqrt(2), 4), round(math.pi, 4))
    rng = random.Random(42)           # SEEDED generator -> reproducible
    print("random (seed 42)        :", [rng.randint(1, 6) for _ in range(5)])
    launch = datetime.date(2024, 2, 27)
    print("date + 3 days           :", launch + datetime.timedelta(days=3),
          "(leap year handled)")
    print("statistics.median       :", statistics.median([3, 1, 4, 1, 5]))
    print("collections.Counter     :",
          Counter("mississippi").most_common(2))
    print("json.dumps              :", json.dumps({"ok": True, "n": None}))
    print("re.findall digits       :", re.findall(r"\d+", "a1b22c333"))
    print("textwrap.shorten        :",
          textwrap.shorten("The quick brown fox jumps over", width=20))
    # Industrial Note: for security-sensitive randomness (tokens,
    # passwords) use the `secrets` module, never `random`.
    print("\npip in one minute (run these in a shell, not here):")
    for command in ("python3 -m pip install requests==2.32.3",
                    "python3 -m pip list --outdated",
                    "python3 -m pip uninstall requests"):
        print("    $", command)
    return 0


if __name__ == "__main__":
    sys.exit(main())
