"""
-----------------------------------------------------------------------------
15_type_hints.py - Static Typing in a Dynamic Language

Concept: Type hints (PEP 484 and friends) are ANNOTATIONS: metadata that
         the interpreter stores but does not enforce. Separate tools (mypy,
         pyright, your IDE) read them to find bugs before the code runs.
         We cover basic and container annotations, `X | None`, Callable and
         the collections.abc types, generics with TypeVar and Generic,
         structural typing with Protocol, TypedDict, Literal, Final,
         NewType, overload, cast, TYPE_CHECKING, and reading annotations at
         run time.
Use Case: Large codebases and teams. Types are checked documentation: they
          make refactoring safe, power autocompletion, and catch whole
          classes of bugs (None where a value was expected, wrong argument
          order) in CI instead of production.
-----------------------------------------------------------------------------

How to type-check this file (mypy is a third-party tool, not needed to RUN
the lessons):
    python3 -m venv .venv && source .venv/bin/activate
    python -m pip install mypy
    mypy --strict src/15_type_hints.py
"""

from __future__ import annotations    # store annotations as strings (lazy)

import sys
from collections.abc import Callable, Iterable, Iterator, Mapping, Sequence
from dataclasses import dataclass
from typing import (TYPE_CHECKING, Any, ClassVar, Final, Generic, Literal,
                    NewType, Optional, Protocol, TypeAlias, TypedDict,
                    TypeVar, Union, cast, get_args, get_origin,
                    get_type_hints, overload, runtime_checkable)

if TYPE_CHECKING:
    # TYPE_CHECKING is False at run time and True for type checkers. Imports
    # needed ONLY for annotations go here: no run-time cost, and no
    # circular-import problems between modules that reference each other.
    from decimal import Decimal

# --- Type aliases and constants ---------------------------------------------
# An alias gives a long type a meaningful name. (3.12+ adds the shorter
# `type Matrix = list[list[float]]` statement; we stay 3.10 compatible.)
Matrix: TypeAlias = list[list[float]]
MAX_USERS: Final = 100          # a checker reports any reassignment
Mode = Literal["r", "w", "a"]   # only these exact values are allowed

# NewType creates a DISTINCT type for the checker with zero run-time cost:
# a UserId is an int, but a plain int (or an OrderId) is not a UserId.
UserId = NewType("UserId", int)
OrderId = NewType("OrderId", int)

# A TypeVar is a placeholder: "some type, the same everywhere it appears".
T = TypeVar("T")
Number = TypeVar("Number", int, float)          # constrained to these


def add(a: int, b: int) -> int:
    """Parameters and return value annotated with `: type` and `-> type`."""
    return a + b


def find_user(user_id: UserId, users: Mapping[UserId, str]) -> str | None:
    """`str | None` (3.10+) == Optional[str]: the result may be missing."""
    return users.get(user_id)


def first(items: Sequence[T]) -> T:
    """Generic function: returns the same type the sequence contains."""
    return items[0]


def biggest(a: Number, b: Number) -> Number:
    return a if a > b else b


def apply_all(funcs: Iterable[Callable[[int], int]], value: int) -> list[int]:
    """Callable[[arg types], return type] describes a function parameter."""
    return [func(value) for func in funcs]


def numbers_up_to(limit: int) -> Iterator[int]:
    """A generator is annotated as an Iterator of what it yields."""
    yield from range(limit)


def open_file(path: str, mode: Mode = "r") -> str:
    return f"opening {path} in mode {mode!r}"


class Stack(Generic[T]):
    """A GENERIC class: Stack[int], Stack[str]... share one implementation.
    (3.12+ syntax: `class Stack[T]:`.)"""

    def __init__(self) -> None:
        self._items: list[T] = []          # annotate attributes on creation

    # The return annotation names the class being defined. Without the
    # __future__ import (in Python < 3.14) it must be quoted: "Stack[T]".
    def push(self, item: T) -> Stack[T]:
        self._items.append(item)
        return self

    def pop(self) -> T:
        return self._items.pop()

    def __len__(self) -> int:
        return len(self._items)


@runtime_checkable
class SupportsClose(Protocol):
    """STRUCTURAL typing ("static duck typing"): any class with a matching
    close() method satisfies this Protocol - no inheritance required."""

    def close(self) -> None: ...


class DatabaseConnection:                 # does NOT inherit SupportsClose
    def close(self) -> None:
        print("    database connection closed")


class TempFile:
    def close(self) -> None:
        print("    temp file closed")


def close_all(resources: Iterable[SupportsClose]) -> None:
    for resource in resources:
        resource.close()


class Movie(TypedDict):
    """TypedDict: the exact keys and value types of a plain dict (great for
    JSON). These keys are required."""
    title: str
    year: int


class MovieExtras(Movie, total=False):
    """total=False makes these extra keys OPTIONAL."""
    rating: float


@dataclass
class Config:
    host: str
    port: int
    debug: bool = False
    instances: ClassVar[int] = 0          # class-level, not a dataclass field


@overload
def double(value: int) -> int: ...
@overload
def double(value: str) -> str: ...
def double(value: int | str) -> int | str:    # the real implementation
    """overload tells the checker that int -> int and str -> str exactly,
    which a single `int | str -> int | str` signature cannot express."""
    return value * 2


def validate(instance: Any) -> list[str]:
    """Use annotations at RUN TIME: compare dataclass field values with
    their declared (simple) types. Frameworks like pydantic do this
    properly; this sketch shows that annotations are just data."""
    problems = []
    for name, expected in get_type_hints(type(instance)).items():
        if get_origin(expected) is ClassVar:
            continue
        value = getattr(instance, name)
        if not isinstance(value, expected):
            problems.append(f"{name}={value!r} is not {expected.__name__}")
    return problems


def main() -> int:
    # -------------------------------------------------------------------------
    # STEP 1: Annotations Are Not Enforced
    # CPython stores annotations and otherwise ignores them. A wrong call
    # still runs (here "a" + "b" happily concatenates). A type checker
    # would reject it BEFORE running. `# type: ignore[code]` silences the
    # checker on one line when you really mean it.
    # Industrial Note: run mypy or pyright in CI on every commit; hints
    # that nobody checks slowly rot into lies.
    # -------------------------------------------------------------------------
    print("=== STEP 1: hints are metadata ===")
    print("add(2, 3)        :", add(2, 3))
    print("add('a', 'b')    :", add("a", "b"),  # type: ignore[arg-type]
          "<- runs anyway; mypy would flag it")
    # The __future__ import at the top stores annotations as STRINGS (no
    # evaluation cost at import, forward references just work).
    # get_type_hints() evaluates them into real objects when needed.
    print("raw annotations  :", add.__annotations__)
    print("resolved hints   :", get_type_hints(add))

    # -------------------------------------------------------------------------
    # STEP 2: Containers, Optional and Union
    # Since 3.9 the built-in types are generic: list[int], dict[str, int],
    # tuple[int, str] (fixed length), tuple[int, ...] (any length).
    # Since 3.10 `A | B` replaces Union[A, B], and `X | None` replaces
    # Optional[X]. A checker FORCES you to handle the None case before
    # using the value - eliminating the most common crash in Python code.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: containers and Optional ===")
    users: dict[UserId, str] = {UserId(1): "ana", UserId(2): "ben"}
    for raw_id in (1, 99):
        name = find_user(UserId(raw_id), users)
        if name is None:                     # "narrowing" str | None -> str
            print(f"    user {raw_id}: not found")
        else:
            print(f"    user {raw_id}: {name.upper()}")
    print("Optional[int] == int | None:", Optional[int] == (int | None))
    print("Union[int, str] == int | str:", Union[int, str] == (int | str))
    print("get_args(dict[str, int])   :", get_args(dict[str, int]))
    print("get_origin(list[float])    :", get_origin(list[float]))
    grid: Matrix = [[1.0, 0.0], [0.0, 1.0]]
    print("Matrix alias value         :", grid)

    # -------------------------------------------------------------------------
    # STEP 3: Callables and Abstract Collection Types
    # Accept the most GENERAL type you need (Iterable, Sequence, Mapping)
    # and return the most SPECIFIC one (list, dict). Callers can then pass
    # lists, tuples, generators... and still get a precise result type.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: Callable and collections.abc ===")
    print("apply_all       :",
          apply_all([lambda v: v + 1, lambda v: v * 10, abs], -4))
    print("numbers_up_to(4):", list(numbers_up_to(4)))
    print("open_file       :", open_file("data.txt", "a"))

    # -------------------------------------------------------------------------
    # STEP 4: Generics
    # TypeVar links types together: first(list[str]) is known to return
    # str. Generic classes are parametrised when used: Stack[int]().
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: generics ===")
    print("first(['x', 'y']):", first(["x", "y"]))
    print("biggest(3, 7)    :", biggest(3, 7))
    numbers: Stack[int] = Stack[int]()
    numbers.push(1).push(2).push(3)
    print("Stack[int] pop   :", numbers.pop(), "| size now", len(numbers))

    # -------------------------------------------------------------------------
    # STEP 5: Protocols - Structural Typing
    # Nominal typing asks "do you INHERIT from X?"; structural typing asks
    # "do you HAVE the right methods?" - Python's duck typing, made
    # checkable. @runtime_checkable allows isinstance(), which only checks
    # that the method NAMES exist (not their signatures).
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: Protocol ===")
    close_all([DatabaseConnection(), TempFile()])
    print("isinstance(TempFile(), SupportsClose):",
          isinstance(TempFile(), SupportsClose))
    print("isinstance(42, SupportsClose)        :",
          isinstance(42, SupportsClose))

    # -------------------------------------------------------------------------
    # STEP 6: TypedDict, Literal, Final, ClassVar, NewType
    # At run time a TypedDict IS a dict and a NewType IS the base type -
    # the extra precision exists only for the checker.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: precise data types ===")
    movie: MovieExtras = {"title": "Arrival", "year": 2016}
    print("TypedDict value     :", movie, "| type:", type(movie).__name__)
    print("required keys       :", sorted(MovieExtras.__required_keys__))
    print("optional keys       :", sorted(MovieExtras.__optional_keys__))
    print("Literal values      :", get_args(Mode))
    uid = UserId(42)
    print("UserId(42)          :", uid, "| runtime type:", type(uid).__name__)
    print("MAX_USERS (Final)   :", MAX_USERS)

    # -------------------------------------------------------------------------
    # STEP 7: overload, cast, Any and TYPE_CHECKING
    #   Any    - opt OUT of checking (everything is allowed). Contagious;
    #            use sparingly. `object` is the safe "anything" type: you
    #            must check what it is before using it.
    #   cast() - tell the checker "trust me, this is a T". It does NOTHING
    #            at run time and can hide bugs - prefer isinstance checks.
    #   reveal_type(x) - ask mypy what it thinks x is (checker-only).
    # 3.11+ adds typing.Self, Never, LiteralString, Required/NotRequired.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: overload and cast ===")
    print("double(21)      :", double(21))
    print("double('ab')    :", double("ab"))
    loaded: object = {"title": "Dune", "year": 2021}
    film = cast(Movie, loaded)           # no conversion, no check!
    print("cast(Movie, ...):", film["title"], "| still a", type(film).__name__)
    price: Decimal | None = None         # Decimal imported only for checkers
    print("annotation using a TYPE_CHECKING import works:", price is None)
    if sys.version_info >= (3, 11):
        print("typing.Self available:", hasattr(sys.modules["typing"], "Self"))
    else:
        print("typing.Self needs 3.11+ (use a TypeVar bound to the class)")

    # -------------------------------------------------------------------------
    # STEP 8: Reading Annotations at Run Time
    # get_type_hints() resolves string annotations into real objects. This
    # is how dataclasses, FastAPI, pydantic and typer turn type hints into
    # behaviour (validation, CLI parsing, JSON schemas).
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: annotations at run time ===")
    good = Config("localhost", 8080)
    bad = Config("localhost", "8080")  # type: ignore[arg-type]
    print("Config hints     :", {k: getattr(v, "__name__", str(v))
                                 for k, v in get_type_hints(Config).items()})
    print("validate(good)   :", validate(good))
    print("validate(bad)    :", validate(bad))
    return 0


if __name__ == "__main__":
    sys.exit(main())
