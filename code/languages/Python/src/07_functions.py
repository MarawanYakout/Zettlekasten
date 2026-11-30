"""
-----------------------------------------------------------------------------
07_functions.py - Defining, Calling and Understanding Functions

Concept: Functions package logic behind a name. We cover parameters and
         arguments (positional, keyword, defaults, positional-only `/`,
         keyword-only `*`, *args, **kwargs), return values, the mutable
         default argument pitfall, scope (the LEGB rule, global, nonlocal),
         closures, lambda, recursion, and what a call costs in CPython.
Use Case: Designing clear, hard-to-misuse APIs. The signature of a function
          is a contract with every caller; Python gives you precise tools
          to express it.
-----------------------------------------------------------------------------
"""

import inspect      # look inside functions: signatures, parameters
import sys

# A module-level ("global") name, used in the scope demo of STEP 5.
GREETING = "hello from the global scope"
call_count = 0


def area(width, height=1):
    """Return width * height. `height` has a DEFAULT value."""
    # A docstring as the first statement documents the function; help(area)
    # and IDE tooltips display it.
    return width * height


def make_user(name, /, age, *, admin=False):
    """Demonstrate the three parameter kinds.

    name  - POSITIONAL-ONLY (before `/`): callers cannot write name=...,
            so you may rename it later without breaking anyone.
    age   - positional OR keyword (the normal kind).
    admin - KEYWORD-ONLY (after `*`): callers must write admin=True,
            which keeps boolean flags readable at the call site.
    """
    return {"name": name, "age": age, "admin": admin}


def log_everything(*args, **kwargs):
    """Accept any arguments. *args is a tuple, **kwargs is a dict."""
    return f"args={args} kwargs={kwargs}"


def append_buggy(item, bucket=[]):          # noqa: B006 (deliberate bug)
    """THE classic pitfall: the default list is created ONCE."""
    bucket.append(item)
    return bucket


def append_fixed(item, bucket=None):
    """Correct version: use None as a sentinel and build a fresh list."""
    if bucket is None:
        bucket = []
    bucket.append(item)
    return bucket


def make_counter():
    """Return a function that remembers its own private count (a closure)."""
    count = 0                       # lives in make_counter's scope

    def increment():
        nonlocal count              # rebind the ENCLOSING variable
        count += 1
        return count

    return increment                # return the function object itself


def factorial(n):
    """Recursive factorial: a function that calls itself."""
    if n <= 1:                      # BASE CASE stops the recursion
        return 1
    return n * factorial(n - 1)     # RECURSIVE CASE shrinks the problem


def main():
    # -------------------------------------------------------------------------
    # STEP 1: Defining and Calling
    # `def` creates a FUNCTION OBJECT and binds it to a name - it is an
    # executable statement, not a declaration. Calling it with () creates a
    # new FRAME (local variables + instruction pointer), runs the body, and
    # throws the frame away on return - conceptually the same as the stack
    # frame you built by hand with push rbp / mov rbp, rsp in Assembly.
    # Industrial Note: a Python call costs tens of nanoseconds (much more
    # than a C call). That is irrelevant for most code, but in a hot loop
    # running millions of times, calls are a real cost.
    # -------------------------------------------------------------------------
    print("=== STEP 1: def and call ===")
    print("area(3, 4)            :", area(3, 4))
    print("area(5) uses default  :", area(5))
    print("area(height=2, width=7):", area(height=2, width=7))  # any order
    print("functions are objects :", type(area).__name__, area.__name__)
    print("its docstring         :", area.__doc__)
    print("its signature         :", inspect.signature(area))

    # -------------------------------------------------------------------------
    # STEP 2: Parameter Kinds: positional-only, keyword-only
    # Order inside a signature:
    #   def f(pos_only, /, normal, *, kw_only, **kwargs)
    # Industrial Note: make boolean flags and rarely-used options
    # keyword-only. `send(msg, True, False)` is unreadable;
    # `send(msg, urgent=True, retry=False)` documents itself.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: / and * in signatures ===")
    print(make_user("ana", 31))
    print(make_user("ben", age=25, admin=True))
    for bad_call in ("make_user(name='cleo', age=1)",
                     "make_user('cleo', 1, True)"):
        try:
            eval(bad_call)          # eval runs a string of Python code
        except TypeError as error:
            print(f"{bad_call} -> TypeError: {error}")

    # -------------------------------------------------------------------------
    # STEP 3: *args, **kwargs and Unpacking at the Call Site
    # In a DEFINITION, *args gathers extra positional arguments into a
    # tuple and **kwargs gathers extra keyword arguments into a dict.
    # In a CALL, * spreads an iterable into positional arguments and **
    # spreads a dict into keyword arguments.
    # Industrial Note: *args/**kwargs are perfect for wrappers and
    # decorators (lesson 14), but in normal APIs they hide the real
    # parameters from readers and type checkers. Use them sparingly.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: *args and **kwargs ===")
    print(log_everything(1, 2, 3, color="red", size=10))
    dimensions = (6, 7)
    print("area(*dimensions)    :", area(*dimensions))
    options = {"width": 2, "height": 8}
    print("area(**options)      :", area(**options))
    print("max(*[4, 9, 2])      :", max(*[4, 9, 2]))

    # -------------------------------------------------------------------------
    # STEP 4: The Mutable Default Argument Pitfall
    # Default values are evaluated ONCE, when the `def` statement runs, and
    # stored on the function object (in __defaults__). A mutable default
    # is therefore SHARED by every call that uses it.
    # Industrial Note: linters (ruff B006, pylint W0102) flag this. The fix
    # is always the same: default to None and create the object inside.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: mutable default pitfall ===")
    print("append_buggy(1):", append_buggy(1))
    print("append_buggy(2):", append_buggy(2), "<- remembers 1!")
    print("stored default :", append_buggy.__defaults__)
    print("append_fixed(1):", append_fixed(1))
    print("append_fixed(2):", append_fixed(2), "<- independent")

    # -------------------------------------------------------------------------
    # STEP 5: Scope and the LEGB Rule
    # When Python looks up a name it searches, in order:
    #   L - Local:     names assigned inside the current function
    #   E - Enclosing: locals of any outer (enclosing) functions
    #   G - Global:    names at the top level of the module
    #   B - Built-in:  print, len, ValueError... (the builtins module)
    # IMPORTANT: the compiler decides a name is LOCAL if it is ASSIGNED
    # anywhere in the function. Reading it before the assignment then
    # raises UnboundLocalError, even if a global of that name exists.
    # `global x` / `nonlocal x` declare that assignments target the outer
    # variable instead.
    # Industrial Note: avoid `global` in real code; pass values in and
    # return results out. Hidden global state makes code hard to test.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: scope (LEGB) ===")

    def reads_global():
        return GREETING                      # found in G

    def shadows_builtin():
        len = "I am a local named len"       # noqa: F841 shadows B
        return len

    def bump_global():
        global call_count                    # opt in to rebinding global
        call_count += 1
        return call_count

    def unbound_local():
        # The compiler saw `call_count = 0` below, so call_count is LOCAL
        # for the WHOLE function body - including this earlier line.
        print(call_count)
        call_count = 0                       # noqa: F841
    print("reads_global()     :", reads_global())
    print("shadows_builtin()  :", shadows_builtin())
    print("builtin len intact :", len("abc"))
    print("bump_global() twice:", bump_global(), bump_global())
    try:
        unbound_local()
    except UnboundLocalError as error:
        print("UnboundLocalError  :", error)

    # -------------------------------------------------------------------------
    # STEP 6: Closures
    # An inner function that uses variables of its enclosing function
    # keeps those variables alive after the outer function returns. The
    # captured variables live in "cells" attached to the function object
    # (__closure__). Each call to make_counter() creates independent cells.
    # Pitfall: closures capture VARIABLES, not values ("late binding").
    # Lambdas created in a loop all see the loop variable's FINAL value.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: closures ===")
    counter_a = make_counter()
    counter_b = make_counter()
    print("counter_a():", counter_a(), counter_a(), counter_a())
    print("counter_b():", counter_b(), "(independent state)")
    print("captured cell value:", counter_a.__closure__[0].cell_contents)

    late = [lambda: i for i in range(3)]
    print("late binding  :", [f() for f in late], "<- all see i == 2")
    early = [lambda i=i: i for i in range(3)]    # default freezes value
    print("default freeze:", [f() for f in early])

    # -------------------------------------------------------------------------
    # STEP 7: lambda - Small Anonymous Functions
    # `lambda params: expression` creates a function in an expression. The
    # body is ONE expression (no statements) and is implicitly returned.
    # Typical use: short `key=` functions for sorted/min/max.
    # Industrial Note: PEP 8 says do not assign a lambda to a name
    # (`f = lambda x: ...`); use def, which gives a proper __name__ for
    # tracebacks.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: lambda ===")
    people = [("ana", 31), ("ben", 25), ("cleo", 40)]
    print("sorted by age      :", sorted(people, key=lambda p: p[1]))
    print("oldest             :", max(people, key=lambda p: p[1]))
    print("lambda name        :", (lambda: None).__name__)

    # -------------------------------------------------------------------------
    # STEP 8: Recursion and the Call Stack
    # Each call pushes a frame. CPython limits recursion depth (default
    # 1000) to avoid crashing the real C stack; exceeding it raises
    # RecursionError. Python does NOT optimize tail calls.
    # Industrial Note: for deep or unbounded structures (long linked lists,
    # huge trees) prefer an explicit loop with a list as your stack.
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: recursion ===")
    print("factorial(10)      :", factorial(10))
    print("recursion limit    :", sys.getrecursionlimit())

    def infinite(n):
        return infinite(n + 1)
    try:
        infinite(0)
    except RecursionError as error:
        print("RecursionError     :", error)

    def factorial_iterative(n):
        result = 1
        for k in range(2, n + 1):
            result *= k
        return result
    print("iterative == recursive:", factorial_iterative(10) == factorial(10))

    # -------------------------------------------------------------------------
    # STEP 9: Functions Are First-Class Objects
    # You can store functions in variables, lists and dicts, pass them as
    # arguments, and return them. This is the foundation of callbacks,
    # dispatch tables, and decorators (lesson 14).
    # -------------------------------------------------------------------------
    print("\n=== STEP 9: functions as values ===")
    operations = {
        "double": lambda v: v * 2,
        "square": lambda v: v ** 2,
        "negate": lambda v: -v,
    }
    for name, function in operations.items():
        print(f"    {name}(7) = {function(7)}")

    def apply_twice(function, value):
        return function(function(value))
    print("apply_twice(square, 3):", apply_twice(operations["square"], 3))
    params = inspect.signature(make_user).parameters
    for param in params.values():
        print(f"    parameter {param.name!r:<7} kind={param.kind.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
