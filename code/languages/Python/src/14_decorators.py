"""
-----------------------------------------------------------------------------
14_decorators.py - Functions That Wrap Functions

Concept: Because functions are first-class objects, a function can take a
         function and return a new one. A DECORATOR is exactly that, applied
         with the `@` syntax. We build decorators step by step: the plain
         wrapper, functools.wraps, decorators with parameters, stacking,
         stateful and class-based decorators, class decorators, and the
         standard library's caching decorators (lru_cache, cache).
Use Case: Adding cross-cutting behaviour - logging, timing, retries,
          caching, access control, registration - without editing the
          wrapped function. Web frameworks (Flask/FastAPI routes), test
          frameworks and CLI libraries are built on decorators.
-----------------------------------------------------------------------------
"""

import functools
import sys
import time

# A registry filled by the @register decorator in STEP 6.
COMMANDS = {}


# -----------------------------------------------------------------------------
# STEP 1 helpers: a decorator WITHOUT functools.wraps (the naive version)
# -----------------------------------------------------------------------------
def shout_naive(func):
    def wrapper(*args, **kwargs):
        return func(*args, **kwargs).upper()
    return wrapper


# -----------------------------------------------------------------------------
# STEP 2: the canonical decorator template
# -----------------------------------------------------------------------------
def shout(func):
    """Decorator: upper-case the string returned by `func`."""
    @functools.wraps(func)          # copy __name__, __doc__, etc. to wrapper
    def wrapper(*args, **kwargs):   # accept ANY arguments...
        result = func(*args, **kwargs)  # ...forward them unchanged
        return result.upper()           # ...and post-process the result
    return wrapper


def trace(func):
    """Decorator: print every call with its arguments and return value."""
    @functools.wraps(func)
    def wrapper(*args, **kwargs):
        shown = [repr(a) for a in args]
        shown += [f"{k}={v!r}" for k, v in kwargs.items()]
        print(f"    -> {func.__name__}({', '.join(shown)})")
        result = func(*args, **kwargs)
        print(f"    <- {func.__name__} returned {result!r}")
        return result
    return wrapper


# -----------------------------------------------------------------------------
# STEP 3: decorators with PARAMETERS need one more level of nesting:
#   retry(times=3)       -> returns the real decorator
#   decorator(func)      -> returns the wrapper
#   wrapper(*a, **kw)    -> runs on every call
# -----------------------------------------------------------------------------
def retry(times, exceptions=(Exception,), delay=0.0):
    """Decorator factory: re-run the function if it raises `exceptions`."""
    def decorator(func):
        @functools.wraps(func)
        def wrapper(*args, **kwargs):
            for attempt in range(1, times + 1):
                try:
                    return func(*args, **kwargs)
                except exceptions as error:
                    print(f"    attempt {attempt}/{times} failed: {error}")
                    if attempt == times:
                        raise               # out of attempts: propagate
                    time.sleep(delay)       # real code: exponential backoff
        return wrapper
    return decorator


# -----------------------------------------------------------------------------
# STEP 4: stateful decorators - state lives on the wrapper function or in a
# class instance.
# -----------------------------------------------------------------------------
def count_calls(func):
    @functools.wraps(func)
    def wrapper(*args, **kwargs):
        wrapper.calls += 1                  # functions can have attributes
        return func(*args, **kwargs)
    wrapper.calls = 0
    return wrapper


class Timed:
    """A CLASS used as a decorator: __init__ receives the function, and
    __call__ runs on every call. Handy when the state is complex."""

    def __init__(self, func):
        functools.update_wrapper(self, func)   # the class version of wraps
        self.func = func
        self.total_seconds = 0.0
        self.calls = 0

    def __call__(self, *args, **kwargs):
        start = time.perf_counter()            # monotonic, high resolution
        try:
            return self.func(*args, **kwargs)
        finally:
            self.total_seconds += time.perf_counter() - start
            self.calls += 1


# -----------------------------------------------------------------------------
# STEP 6: registration decorators return the function UNCHANGED - they only
# record it somewhere. This is how @app.route("/") works in Flask.
# -----------------------------------------------------------------------------
def register(name):
    def decorator(func):
        COMMANDS[name] = func
        return func                         # no wrapper at all
    return decorator


@register("greet")
def greet_command(who):
    return f"hello, {who}"


@register("add")
def add_command(a, b):
    return a + b


# -----------------------------------------------------------------------------
# STEP 7: a CLASS decorator receives a class and returns a (modified) class.
# -----------------------------------------------------------------------------
def auto_repr(cls):
    """Add a __repr__ built from the instance's attributes."""
    def __repr__(self):
        fields = ", ".join(f"{k}={v!r}" for k, v in vars(self).items())
        return f"{cls.__name__}({fields})"
    cls.__repr__ = __repr__
    return cls


@auto_repr
class Server:
    def __init__(self, host, port):
        self.host = host
        self.port = port


def main():
    # -------------------------------------------------------------------------
    # STEP 1: The Idea, Without Any Magic
    #     @shout
    #     def hello(): ...
    # is EXACTLY the same as:
    #     def hello(): ...
    #     hello = shout(hello)
    # The decorator runs ONCE, at definition time, and the name is rebound
    # to whatever it returns (usually a wrapper function).
    # Without functools.wraps, the wrapper hides the original's identity:
    # wrong __name__ and no docstring in help(), tracebacks and logs.
    # -------------------------------------------------------------------------
    print("=== STEP 1: decorating by hand ===")

    def hello(name):
        """Return a greeting."""
        return f"hello {name}"

    loud_hello = shout_naive(hello)          # what @ does behind the scenes
    print("result      :", loud_hello("ada"))
    print("__name__    :", loud_hello.__name__, "<- identity lost")
    print("__doc__     :", loud_hello.__doc__)

    # -------------------------------------------------------------------------
    # STEP 2: @ Syntax and functools.wraps
    # Industrial Note: ALWAYS use functools.wraps in decorators. It also sets
    # __wrapped__, so tools (inspect.signature, debuggers, pytest) can reach
    # the original function.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: @ and wraps ===")

    @shout
    def welcome(name):
        """Return a welcome message."""
        return f"welcome, {name}"

    print("result      :", welcome("grace"))
    print("__name__    :", welcome.__name__)
    print("__doc__     :", welcome.__doc__)
    print("original    :", welcome.__wrapped__("grace"))

    @trace
    def multiply(a, b=2):
        return a * b

    multiply(3, b=5)

    # -------------------------------------------------------------------------
    # STEP 3: Decorators With Arguments
    # @retry(times=3) first CALLS retry(times=3), which returns the actual
    # decorator; that decorator is then applied to the function.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: parametrised decorator ===")
    outcomes = iter([ConnectionError("reset"), ConnectionError("timeout"),
                     "payload"])

    @retry(times=3, exceptions=(ConnectionError,))
    def flaky_fetch():
        outcome = next(outcomes)            # deterministic "flakiness"
        if isinstance(outcome, Exception):
            raise outcome
        return outcome

    print("    final result:", flaky_fetch())

    @retry(times=2, exceptions=(ValueError,))
    def always_fails():
        raise ValueError("bad input")
    try:
        always_fails()
    except ValueError as error:
        print("    gave up, re-raised:", error)

    # -------------------------------------------------------------------------
    # STEP 4: Stacking and Order
    # Decorators apply BOTTOM-UP (the one nearest the def wraps first) and
    # their wrappers run TOP-DOWN when called:
    #     @a
    #     @b
    #     def f(): ...      ==  f = a(b(f))
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: stacking ===")

    @trace          # outermost: sees the upper-cased result
    @shout          # innermost: wraps the original first
    def name_tag(name):
        return f"i am {name}"

    name_tag("linus")

    # -------------------------------------------------------------------------
    # STEP 5: Stateful Decorators (function attributes and classes)
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: stateful decorators ===")

    @count_calls
    def ping():
        return "pong"

    for _ in range(3):
        ping()
    print("ping.calls      :", ping.calls)

    @Timed
    def busy_sum(n):
        return sum(range(n))

    busy_sum(10_000)
    busy_sum(20_000)
    print("busy_sum.calls  :", busy_sum.calls, "| name kept:",
          busy_sum.__name__)
    print("time was measured:", busy_sum.total_seconds > 0)

    # -------------------------------------------------------------------------
    # STEP 6: Registration Decorators
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: registration ===")
    print("registered commands:", sorted(COMMANDS))
    for name, args in (("greet", ["world"]), ("add", [2, 3])):
        shown = ", ".join(repr(arg) for arg in args)
        print(f"    {name}({shown}) -> {COMMANDS[name](*args)}")

    # -------------------------------------------------------------------------
    # STEP 7: Class Decorators
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: class decorator ===")
    print("auto repr:", Server("localhost", 8080))

    # -------------------------------------------------------------------------
    # STEP 8: Caching with functools.lru_cache / functools.cache
    # MEMOIZATION stores results keyed by the arguments, so repeated calls
    # are dictionary lookups. Naive recursive Fibonacci makes ~2^n calls;
    # cached, it makes n. Arguments must be hashable.
    # Industrial Note: an unbounded cache (@cache, or maxsize=None) never
    # forgets - a memory leak in a long-running server. Choose a maxsize,
    # and never cache functions whose result depends on time or I/O.
    # Caching METHODS with lru_cache keeps `self` alive; prefer
    # functools.cached_property for per-instance values.
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: lru_cache ===")
    calls = {"plain": 0}

    def fib_plain(n):
        calls["plain"] += 1
        return n if n < 2 else fib_plain(n - 1) + fib_plain(n - 2)

    @functools.lru_cache(maxsize=128)
    def fib_cached(n):
        return n if n < 2 else fib_cached(n - 1) + fib_cached(n - 2)

    print("fib_plain(20)  :", fib_plain(20), f"({calls['plain']} calls)")
    print("fib_cached(20) :", fib_cached(20))
    print("cache_info     :", fib_cached.cache_info())
    print("fib_cached(200):", fib_cached(200))   # instant
    fib_cached.cache_clear()
    print("after clear    :", fib_cached.cache_info())

    class Report:
        def __init__(self, rows):
            self.rows = rows

        @functools.cached_property
        def total(self):
            print("    (computing total once)")
            return sum(self.rows)

    report = Report([5, 10, 20])
    print("report.total   :", report.total)
    print("report.total   :", report.total, "(served from the instance)")

    # -------------------------------------------------------------------------
    # STEP 9: Decorators Everywhere, and singledispatch
    # You have already used many standard decorators:
    # @property, @classmethod, @staticmethod (lesson 11),
    # @dataclass, @functools.total_ordering (lesson 12),
    # @contextlib.contextmanager (lesson 9), @abc.abstractmethod (lesson 12)
    # They all follow the same rule: name = decorator(original).
    # functools.singledispatch turns a function into a "generic function"
    # that picks an implementation based on the TYPE of the first argument
    # - Python's answer to function overloading. The `.register` method is
    # itself a decorator that reads the parameter annotation.
    # -------------------------------------------------------------------------
    print("\n=== STEP 9: singledispatch (type-based overloading) ===")

    @functools.singledispatch
    def describe(value):
        return f"something: {value!r}"

    @describe.register
    def _(value: int):                      # chosen by the annotation
        return f"an int, doubled: {value * 2}"

    @describe.register
    def _(value: list):
        return f"a list of {len(value)} items"

    for value in (21, [1, 2, 3], "text"):
        print("   ", describe(value))
    return 0


if __name__ == "__main__":
    sys.exit(main())
