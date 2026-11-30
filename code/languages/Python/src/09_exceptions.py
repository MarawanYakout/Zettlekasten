"""
-----------------------------------------------------------------------------
09_exceptions.py - Errors, Exception Handling and Context Managers

Concept: How Python signals and handles errors: the exception hierarchy,
         try/except/else/finally, raising and re-raising, custom exception
         classes, exception chaining (`raise ... from ...`), reading a
         traceback, and context managers (`with`, __enter__/__exit__,
         contextlib) that guarantee clean-up.
Use Case: Real programs meet missing files, bad input and dead networks.
          Handling failure deliberately - and releasing resources no matter
          what - is what separates a script from a professional service.
-----------------------------------------------------------------------------
"""

import contextlib
import io
import sys
import traceback


# -----------------------------------------------------------------------------
# A custom exception hierarchy for an imaginary payments application.
# Industrial Note: give every library/application ONE base exception
# (here PaymentError). Callers can then catch "anything from this library"
# with a single except clause, or specific subclasses when they care.
# -----------------------------------------------------------------------------
class PaymentError(Exception):
    """Base class for every error raised by the payment code."""


class InsufficientFunds(PaymentError):
    """Raised when an account balance is too low."""

    def __init__(self, balance, amount):
        # Always call the parent __init__ so str(error) and error.args work.
        super().__init__(f"balance {balance} is less than {amount}")
        self.balance = balance          # extra data for programmatic use
        self.amount = amount


class GatewayUnavailable(PaymentError):
    """Raised when the external payment provider cannot be reached."""


def withdraw(balance, amount):
    """Return the new balance, or raise if the withdrawal is invalid."""
    if amount <= 0:
        # ValueError: right type, wrong value. Reuse built-ins when they fit.
        raise ValueError(f"amount must be positive, got {amount}")
    if amount > balance:
        raise InsufficientFunds(balance, amount)
    return balance - amount


def charge_card(card_number):
    """Simulate a low-level network failure deep inside a library."""
    raise ConnectionError(f"timeout talking to bank for card {card_number}")


def pay(card_number):
    """Translate a low-level error into our domain error, keeping the cause."""
    try:
        charge_card(card_number)
    except ConnectionError as error:
        # `from error` stores the original in __cause__, so the traceback
        # shows BOTH: what went wrong at our level and the root cause.
        raise GatewayUnavailable("payment provider unreachable") from error


class ManagedResource:
    """A class-based context manager that logs its life cycle."""

    def __init__(self, name, swallow=False):
        self.name = name
        self.swallow = swallow

    def __enter__(self):
        # The return value is bound to the `as` target.
        print(f"    open  {self.name}")
        return self

    def __exit__(self, exc_type, exc_value, tb):
        # Called on EVERY exit from the with-block: normal, return, break,
        # or exception. If an exception happened, its details are passed in.
        status = "error: " + exc_type.__name__ if exc_type else "ok"
        print(f"    close {self.name} ({status})")
        # Returning True SUPPRESSES the exception; False/None propagates it.
        return self.swallow


@contextlib.contextmanager
def indented_section(title):
    """A generator-based context manager: code before `yield` is __enter__,
    code after it is __exit__. The try/finally guarantees the clean-up."""
    print(f"    begin {title}")
    try:
        yield title.upper()            # value bound by `as`
    finally:
        print(f"    end   {title}")


def main():
    # -------------------------------------------------------------------------
    # STEP 1: What an Exception Is
    # When an operation fails, Python creates an EXCEPTION OBJECT and
    # "raises" it: normal execution stops and the interpreter unwinds the
    # call stack, frame by frame, looking for a matching `except`. If none
    # is found, the program dies and prints a TRACEBACK.
    # All exceptions are classes in one hierarchy:
    #   BaseException
    #    +-- SystemExit, KeyboardInterrupt, GeneratorExit  (not errors!)
    #    +-- Exception                    <- catch THIS family, not Base
    #         +-- ArithmeticError -> ZeroDivisionError, OverflowError
    #         +-- LookupError     -> IndexError, KeyError
    #         +-- OSError         -> FileNotFoundError, PermissionError...
    #         +-- ValueError, TypeError, RuntimeError, ...
    # -------------------------------------------------------------------------
    print("=== STEP 1: the hierarchy ===")
    for cls in (ZeroDivisionError, KeyError, FileNotFoundError,
                KeyboardInterrupt):
        chain = " -> ".join(c.__name__ for c in cls.__mro__)
        print(f"    {chain}")

    # -------------------------------------------------------------------------
    # STEP 2: try / except / else / finally
    #   try:     code that might fail
    #   except:  runs only if a MATCHING exception was raised in try
    #   else:    runs only if try finished WITHOUT an exception
    #   finally: ALWAYS runs (success, failure, return, break) - clean-up
    # Except clauses are checked top to bottom; put specific ones first.
    # Industrial Note: never write a bare `except:` or `except
    # BaseException:` - it also catches Ctrl+C (KeyboardInterrupt) and
    # sys.exit(). Catch the narrowest exception you can actually handle.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: try/except/else/finally ===")
    for raw in ("10", "zero", "0"):
        try:
            value = 100 / int(raw)
        except ValueError:
            print(f"    {raw!r}: not a number")
        except ZeroDivisionError as error:     # `as` binds the object
            print(f"    {raw!r}: {type(error).__name__}: {error}")
        else:
            print(f"    {raw!r}: result {value}")
        finally:
            print(f"    {raw!r}: finally always runs")

    # One clause can catch several types with a tuple.
    try:
        {}["missing"]
    except (KeyError, IndexError) as error:
        print("    caught a LookupError subclass:", repr(error))

    # -------------------------------------------------------------------------
    # STEP 3: Raising Exceptions and Custom Classes
    # `raise SomeError("message")` signals a problem you cannot handle
    # where you are. Callers decide what to do.
    # Exceptions are ordinary objects: they can carry data (attributes).
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: raise and custom exceptions ===")
    for amount in (30, 500, -5):
        try:
            print(f"    withdraw {amount}: new balance", withdraw(100, amount))
        except InsufficientFunds as error:
            print(f"    withdraw {amount}: refused ({error}); "
                  f"short by {error.amount - error.balance}")
        except PaymentError:
            print("    some other payment problem")      # not reached
        except ValueError as error:
            print(f"    withdraw {amount}: invalid ({error})")
    print("    InsufficientFunds is a PaymentError:",
          issubclass(InsufficientFunds, PaymentError))

    # -------------------------------------------------------------------------
    # STEP 4: Chaining - raise ... from ...
    # Inside an except block, raising a new exception automatically links
    # the old one as __context__ ("During handling ... another exception
    # occurred"). `raise New(...) from old` makes the link EXPLICIT
    # (__cause__, "The above exception was the direct cause...").
    # `raise New(...) from None` hides the original (use rarely, e.g. to
    # avoid leaking secrets).
    # Industrial Note: translate low-level errors into your domain's
    # errors at module boundaries, but ALWAYS keep the cause for debugging.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: exception chaining ===")
    try:
        pay("4111-xxxx")
    except GatewayUnavailable as error:
        print("    caught      :", repr(error))
        print("    __cause__   :", repr(error.__cause__))
        # Print the full chained traceback into a string so we can show it
        # without crashing. We keep only the lines that describe errors,
        # because file paths differ between machines.
        text = "".join(traceback.format_exception(error))
        for line in text.splitlines():
            if not line.startswith(" "):
                print("    |", line)

    # A bare `raise` inside except re-raises the CURRENT exception with its
    # original traceback - log and pass it on.
    def risky():
        try:
            return 1 / 0
        except ZeroDivisionError:
            print("    logging the problem, then re-raising")
            raise
    try:
        risky()
    except ZeroDivisionError as error:
        print("    re-raised and caught again:", error)

    # -------------------------------------------------------------------------
    # STEP 5: EAFP vs LBYL
    # LBYL = "Look Before You Leap": check first (if key in d: ...).
    # EAFP = "Easier to Ask Forgiveness than Permission": just try it and
    # handle the exception. Python culture prefers EAFP: it avoids race
    # conditions (a file can vanish between the check and the open) and
    # does one lookup instead of two.
    # Industrial Note: exceptions are cheap to set up in CPython 3.11+
    # ("zero-cost" try) but RAISING is relatively expensive. Do not use
    # exceptions for a branch that is taken most of the time.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: EAFP vs LBYL ===")
    config = {"port": "8080"}
    if "host" in config:                       # LBYL
        host = config["host"]
    else:
        host = "localhost"
    try:                                       # EAFP
        port = int(config["port"])
    except (KeyError, ValueError):
        port = 80
    print(f"    host={host} port={port}")

    # -------------------------------------------------------------------------
    # STEP 6: Context Managers and the `with` Statement
    # `with EXPR as name:` calls EXPR.__enter__() on entry and
    # EXPR.__exit__(...) on exit - GUARANTEED, even on exceptions. It is a
    # reusable try/finally. Files, locks, database transactions, network
    # connections and temporary directories all use it.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: context managers ===")
    with ManagedResource("database") as resource:
        print(f"    using {resource.name}")
    try:
        with ManagedResource("socket"):
            raise TimeoutError("peer went silent")
    except TimeoutError:
        print("    TimeoutError propagated out of the with-block")
    with ManagedResource("cache", swallow=True):
        raise KeyError("ignored on purpose")
    print("    execution continues: __exit__ returned True")
    with indented_section("report") as title:
        print(f"    body sees {title!r}")

    # -------------------------------------------------------------------------
    # STEP 7: The contextlib Toolbox
    #   suppress(*exceptions)  -> ignore specific exceptions in a block
    #   redirect_stdout(file)  -> temporarily capture print() output
    #   ExitStack()            -> manage a DYNAMIC number of context managers
    #   closing(obj)           -> call obj.close() on exit
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: contextlib ===")
    cache = {"a": 1}
    with contextlib.suppress(KeyError):
        del cache["not-there"]
    print("    suppress(KeyError) swallowed the missing key")
    buffer = io.StringIO()
    with contextlib.redirect_stdout(buffer):
        print("this went into a buffer")
    print("    captured:", repr(buffer.getvalue()))
    with contextlib.ExitStack() as stack:
        resources = [stack.enter_context(ManagedResource(f"conn-{i}"))
                     for i in range(3)]
        print(f"    holding {len(resources)} connections")
    # ExitStack closed them in REVERSE order, like nested with-blocks.

    # -------------------------------------------------------------------------
    # STEP 8: assert, and Newer Features (guarded by version)
    # `assert condition, message` raises AssertionError if the condition is
    # false. It documents INTERNAL assumptions. Asserts are REMOVED when
    # Python runs with -O, so never use them to validate user input.
    # Python 3.11 added ExceptionGroup (several errors at once, used by
    # asyncio.TaskGroup), the `except*` syntax, and error.add_note(). This
    # curriculum targets 3.10, so we use them only when available. (The
    # `except*` syntax itself cannot even be parsed by 3.10, so it is only
    # described here.)
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: assert and 3.11+ extras ===")
    try:
        assert 2 + 2 == 5, "arithmetic is broken"
    except AssertionError as error:
        print("    AssertionError:", error)
    if sys.version_info >= (3, 11):
        group = ExceptionGroup("batch failed", [   # noqa: F821 (3.11+)
            ValueError("bad row 3"), KeyError("id"), ValueError("bad row 9")])
        value_errors, rest = group.split(ValueError)
        print("    ValueErrors in group:",
              [str(e) for e in value_errors.exceptions])
        print("    the rest            :", [repr(e) for e in rest.exceptions])
        note_error = RuntimeError("upload failed")
        note_error.add_note("hint: check the network")
        print("    notes               :", note_error.__notes__)
    else:
        print("    ExceptionGroup / add_note need Python 3.11+ (skipped)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
