"""
-----------------------------------------------------------------------------
12_inheritance_and_dunders.py - Inheritance, the MRO, Special Methods,
                                dataclasses and Abstract Base Classes

Concept: Building new classes on top of existing ones (inheritance and
         super()), how Python decides which method to run in multiple
         inheritance (the Method Resolution Order, C3 linearization), and
         "dunder" (double-underscore) methods that let your objects plug
         into Python's syntax: printing, ==, hashing, len(), iteration,
         `in`, +, comparison, truthiness and calling. Then dataclasses,
         which write that boilerplate for you, and abc for interfaces.
Use Case: Making your own types feel like built-ins - usable in sets and
          dict keys, sortable, printable - and sharing behaviour safely.
-----------------------------------------------------------------------------
"""

import abc
import functools
import math
import sys
from dataclasses import asdict, dataclass, field


# -----------------------------------------------------------------------------
# PART A: Inheritance
# -----------------------------------------------------------------------------
class Employee:
    """Base (parent) class."""

    def __init__(self, name, salary):
        self.name = name
        self.salary = salary

    def annual_cost(self):
        return self.salary * 12

    def describe(self):
        # type(self).__name__ gives the ACTUAL class, even in subclasses.
        return f"{type(self).__name__} {self.name}: {self.annual_cost()}/yr"


class Manager(Employee):
    """Derived (child) class: IS-A Employee with extra data and behaviour."""

    def __init__(self, name, salary, reports):
        # super() finds the NEXT class in the MRO and calls its method, so
        # the parent's initialisation logic is reused, not copied.
        super().__init__(name, salary)
        self.reports = reports

    def annual_cost(self):
        # OVERRIDE: replace the parent behaviour but build on it.
        return super().annual_cost() + 1000 * len(self.reports)


# A diamond:      Base
#                /    \
#            Left      Right
#                \    /
#                Bottom
class Base:
    def hello(self):
        return ["Base"]


class Left(Base):
    def hello(self):
        return ["Left"] + super().hello()


class Right(Base):
    def hello(self):
        return ["Right"] + super().hello()


class Bottom(Left, Right):
    def hello(self):
        return ["Bottom"] + super().hello()


# -----------------------------------------------------------------------------
# PART B: Dunder methods on a hand-written class
# total_ordering fills in <=, >, >= from __eq__ and __lt__.
# -----------------------------------------------------------------------------
@functools.total_ordering
class Vector:
    """An immutable 2-D vector that behaves like a built-in value type."""

    __slots__ = ("_x", "_y")

    def __init__(self, x, y):
        self._x = x
        self._y = y

    x = property(lambda self: self._x)      # read-only accessors
    y = property(lambda self: self._y)

    def __repr__(self):
        # Unambiguous; ideally valid Python that recreates the object.
        return f"Vector({self._x!r}, {self._y!r})"

    def __str__(self):
        # Friendly text for end users; print() and f-strings use this.
        return f"<{self._x}, {self._y}>"

    def __eq__(self, other):
        # Return NotImplemented (not False) for unknown types: Python then
        # tries the other operand's __eq__, and finally falls back to `is`.
        if not isinstance(other, Vector):
            return NotImplemented
        return (self._x, self._y) == (other._x, other._y)

    def __hash__(self):
        # Objects that compare equal MUST have equal hashes. Hash the same
        # tuple that __eq__ compares. Only immutable objects should be
        # hashable; a hash that changes breaks every dict/set holding it.
        return hash((self._x, self._y))

    def __lt__(self, other):
        if not isinstance(other, Vector):
            return NotImplemented
        return abs(self) < abs(other)            # order by length

    def __abs__(self):
        return math.hypot(self._x, self._y)

    def __add__(self, other):
        if not isinstance(other, Vector):
            return NotImplemented
        return Vector(self._x + other._x, self._y + other._y)

    def __mul__(self, scalar):                   # vector * 3
        if not isinstance(scalar, (int, float)):
            return NotImplemented
        return Vector(self._x * scalar, self._y * scalar)

    __rmul__ = __mul__                           # 3 * vector (reflected)

    def __bool__(self):
        return bool(self._x or self._y)          # zero vector is falsy

    def __iter__(self):
        # Makes unpacking `x, y = vector` and list(vector) work.
        yield self._x
        yield self._y

    def __len__(self):
        return 2

    def __getitem__(self, index):
        return (self._x, self._y)[index]


class Playlist:
    """A container: __len__, __getitem__, __contains__, __call__."""

    def __init__(self, *songs):
        self._songs = list(songs)

    def __len__(self):
        return len(self._songs)

    def __getitem__(self, index):
        # Supporting ints AND slices for free by delegating to the list.
        return self._songs[index]

    def __contains__(self, song):
        return song.lower() in (s.lower() for s in self._songs)

    def __call__(self, index):
        # Instances become callable like functions: playlist(0).
        return f"now playing: {self._songs[index]}"


# -----------------------------------------------------------------------------
# PART C: dataclasses and abstract base classes
# -----------------------------------------------------------------------------
@dataclass(order=True, frozen=True)
class Version:
    """@dataclass generates __init__, __repr__ and __eq__ from the field
    annotations. order=True adds <, <=, >, >= (comparing fields as a tuple,
    in declaration order). frozen=True makes instances immutable AND
    hashable."""
    major: int
    minor: int = 0
    patch: int = 0


@dataclass
class Order:
    customer: str
    items: list = field(default_factory=list)   # NEVER `items: list = []`
    discount: float = 0.0
    total: float = field(init=False, default=0.0)  # computed, not passed in

    def __post_init__(self):
        # Runs after the generated __init__: validate and derive fields.
        if not 0 <= self.discount < 1:
            raise ValueError("discount must be in [0, 1)")
        self.total = round(sum(self.items) * (1 - self.discount), 2)


class Shape(abc.ABC):
    """An ABSTRACT base class defines an interface. It cannot be
    instantiated until every @abstractmethod has been implemented."""

    @abc.abstractmethod
    def area(self):
        """Return the area of the shape."""

    def describe(self):                 # concrete method shared by all
        return f"{type(self).__name__} with area {self.area():.2f}"


class Circle(Shape):
    def __init__(self, radius):
        self.radius = radius

    def area(self):
        return math.pi * self.radius ** 2


class Square(Shape):
    def __init__(self, side):
        self.side = side

    def area(self):
        return self.side ** 2


def main():
    # -------------------------------------------------------------------------
    # STEP 1: Inheritance and super()
    # A subclass inherits every attribute and method of its parent and can
    # ADD new ones or OVERRIDE existing ones. Code written for Employee
    # works with Manager too (polymorphism).
    # Industrial Note: prefer COMPOSITION ("has-a": an object holding
    # another) over deep inheritance trees ("is-a"). Inherit only when the
    # child truly is a specialised version of the parent.
    # -------------------------------------------------------------------------
    print("=== STEP 1: inheritance ===")
    staff = [Employee("Ana", 3000), Manager("Ben", 5000, ["Ana", "Cleo"])]
    for person in staff:
        print("   ", person.describe())        # same call, different code
    print("Manager is a subclass of Employee:",
          issubclass(Manager, Employee))
    print("isinstance(ben, Employee):", isinstance(staff[1], Employee))

    # -------------------------------------------------------------------------
    # STEP 2: Multiple Inheritance and the MRO
    # Python linearizes the class graph with the C3 algorithm into the
    # Method Resolution Order: children before parents, left before right,
    # each class exactly once. super() means "next in the MRO of the
    # instance", not "my parent" - that is why every class in the diamond
    # runs exactly once.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: MRO ===")
    print("Bottom.__mro__  :", [cls.__name__ for cls in Bottom.__mro__])
    print("Bottom().hello():", Bottom().hello())

    # -------------------------------------------------------------------------
    # STEP 3: Dunder Methods - Plugging Into Python's Syntax
    # Python turns syntax into method calls on the type:
    #   repr(v) -> __repr__    str(v)/print -> __str__   v == w -> __eq__
    #   hash(v) -> __hash__    v < w -> __lt__           abs(v) -> __abs__
    #   v + w   -> __add__     3 * v -> __rmul__ (reflected, when int fails)
    #   bool(v) -> __bool__    iter/for/unpack -> __iter__
    #   len(v)  -> __len__     v[i] -> __getitem__       x in v -> __contains__
    #   v(...)  -> __call__
    # Industrial Note: always implement __repr__ - it is what you see in
    # logs, tracebacks and the debugger.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: dunder methods ===")
    a, b = Vector(3, 4), Vector(1, 1)
    print("repr / str      :", repr(a), "/", a)
    print("a + b           :", a + b)
    print("a * 2, 2 * a    :", a * 2, 2 * a)
    print("abs(a)          :", abs(a))
    print("a == Vector(3,4):", a == Vector(3, 4))
    print("b < a, a >= b   :", b < a, a >= b, "(>= from total_ordering)")
    print("sorted          :", sorted([a, Vector(0, 1), b]))
    print("bool(Vector(0,0)):", bool(Vector(0, 0)))
    x, y = a                                    # __iter__ enables unpacking
    print("unpacked        :", x, y, "| a[1] =", a[1], "| len(a) =", len(a))
    print("usable in a set :", len({a, Vector(3, 4), b}), "unique vectors")
    try:
        a + 5
    except TypeError as error:
        print("a + 5           :", error)

    # Defining __eq__ WITHOUT __hash__ makes a class unhashable: Python
    # sets __hash__ = None to stop you from breaking dicts and sets.
    class OnlyEq:
        def __eq__(self, other):
            return True
    print("OnlyEq hashable?:", OnlyEq.__hash__ is not None)

    playlist = Playlist("Intro", "Verse", "Chorus")
    print("len / [1:] / in :", len(playlist), playlist[1:],
          "chorus" in playlist)
    print("callable object :", playlist(2))
    print("iteration via __getitem__ fallback:", list(playlist))

    # -------------------------------------------------------------------------
    # STEP 4: dataclasses
    # Writing __init__/__repr__/__eq__ by hand is repetitive and error
    # prone. @dataclass reads the class annotations and generates them.
    # Options: frozen (immutable), order (comparisons), slots=True (3.10+),
    # kw_only=True (3.10+). Use field(default_factory=list) for mutable
    # defaults - dataclasses refuse a bare list default for your safety.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: dataclasses ===")
    v1, v2 = Version(1, 4, 2), Version(1, 10)
    print("repr            :", v1)
    print("v1 < v2         :", v1 < v2, "(field-by-field, 4 < 10)")
    print("max version     :", max([v1, v2, Version(0, 99)]))
    try:
        v1.major = 2
    except AttributeError as error:
        print("frozen          :", type(error).__name__, "-", error)
    print("hashable        :", {v1: "current"}[Version(1, 4, 2)])
    order = Order("ana", [10.0, 5.5], discount=0.1)
    print("Order           :", order)
    print("asdict(order)   :", asdict(order))
    try:
        Order("bob", discount=2)
    except ValueError as error:
        print("__post_init__   :", error)
    try:
        @dataclass
        class Broken:
            tags: list = []                  # noqa: RUF012 deliberately bad
    except ValueError as error:
        print("mutable default :", error)

    # -------------------------------------------------------------------------
    # STEP 5: Abstract Base Classes
    # An ABC documents and ENFORCES an interface: forgetting to implement a
    # required method fails at instantiation time, not deep in production.
    # The standard library uses ABCs too: collections.abc.Iterable,
    # Mapping, Sequence... isinstance(x, collections.abc.Iterable) works
    # for any class that implements __iter__.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: abstract base classes ===")
    for shape in (Circle(1), Square(3)):
        print("   ", shape.describe())
    try:
        Shape()
    except TypeError as error:
        print("Shape() ->", error)

    class Triangle(Shape):           # forgot to implement area()
        pass
    try:
        Triangle()
    except TypeError as error:
        print("Triangle() ->", error)
    return 0


if __name__ == "__main__":
    sys.exit(main())
