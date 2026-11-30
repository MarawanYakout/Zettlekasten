"""
-----------------------------------------------------------------------------
11_oop_basics.py - Classes, Objects, Attributes and Methods

Concept: Object-Oriented Programming bundles DATA (attributes) with the
         BEHAVIOUR that operates on it (methods). We cover the `class`
         statement, __init__ and `self`, instance vs class attributes (and
         the shared-mutable pitfall), how method binding really works,
         properties for validated attributes, @classmethod alternative
         constructors, @staticmethod, naming conventions for privacy,
         and __slots__.
Use Case: Modelling real-world things (accounts, users, sensors) so that
          the rules protecting their data live in ONE place instead of
          being repeated by every caller.
-----------------------------------------------------------------------------
"""

import sys


class BankAccount:
    """A bank account with a validated, read-only balance.

    Everything indented under `class` is the CLASS BODY. It runs once, when
    the class statement executes, and its names become CLASS ATTRIBUTES.
    """

    # CLASS attributes: one value shared by every instance.
    bank_name = "PyBank"
    interest_rate = 0.02
    _accounts_opened = 0            # leading underscore: "internal, hands off"

    def __init__(self, owner, balance=0):
        """Initialise a NEW instance. Python calls this after creating it.

        `self` is the instance being initialised. The name is a convention,
        but every Python programmer expects it.
        """
        # INSTANCE attributes: stored in this object's own __dict__.
        self.owner = owner
        self._balance = 0           # the real storage behind the property
        self.history = []           # a NEW list per instance (correct!)
        self.deposit(balance)       # reuse validation instead of copying it
        # Update the CLASS attribute through the class, not through self,
        # otherwise we would create an instance attribute that hides it.
        BankAccount._accounts_opened += 1

    # A PROPERTY looks like an attribute to callers (account.balance) but
    # runs a method. Here it is read-only: there is no setter, so
    # `account.balance = 10**9` raises AttributeError.
    @property
    def balance(self):
        """Current balance (read-only)."""
        return self._balance

    def deposit(self, amount):
        """Add money. A METHOD is just a function defined in the class."""
        if amount < 0:
            raise ValueError("deposit must be non-negative")
        self._balance += amount
        self.history.append(("deposit", amount))
        return self             # returning self allows method chaining

    def withdraw(self, amount):
        """Remove money if the balance allows it."""
        if amount > self._balance:
            raise ValueError(f"insufficient funds: {self._balance} < {amount}")
        self._balance -= amount
        self.history.append(("withdraw", amount))
        return self

    def add_interest(self):
        """Uses a class attribute through self - lookups fall back to the
        class when the instance has no attribute of that name."""
        self.deposit(round(self._balance * self.interest_rate, 2))

    # A CLASSMETHOD receives the CLASS (cls) instead of an instance. The
    # classic use is an ALTERNATIVE CONSTRUCTOR. Using cls (not BankAccount)
    # means subclasses calling it get an instance of the subclass.
    @classmethod
    def from_csv_line(cls, line):
        owner, balance = line.split(",")
        return cls(owner.strip(), float(balance))

    @classmethod
    def accounts_opened(cls):
        return cls._accounts_opened

    # A STATICMETHOD receives neither instance nor class. It is a plain
    # function that lives in the class namespace because it belongs there
    # logically.
    @staticmethod
    def is_valid_iban(iban):
        return iban.startswith("DE") and len(iban) == 22

    def __repr__(self):
        """Developer-facing text, used by the REPL and repr(). Lesson 12
        covers these "dunder" (double underscore) methods in depth."""
        return f"BankAccount(owner={self.owner!r}, balance={self._balance})"


class Temperature:
    """Property with a SETTER that validates and converts."""

    def __init__(self, celsius):
        self.celsius = celsius          # goes through the setter below!

    @property
    def celsius(self):
        return self._celsius

    @celsius.setter
    def celsius(self, value):
        if value < -273.15:
            raise ValueError("below absolute zero")
        self._celsius = float(value)

    @property
    def fahrenheit(self):
        """A COMPUTED property: derived on demand, never stored."""
        return self._celsius * 9 / 5 + 32


class Team:
    members = []        # BUG: one list shared by every Team instance

    def __init__(self, name):
        self.name = name

    def add(self, person):
        self.members.append(person)     # mutates the shared class list


class PointWithSlots:
    """__slots__ replaces the per-instance __dict__ with fixed storage."""
    __slots__ = ("x", "y")

    def __init__(self, x, y):
        self.x = x
        self.y = y


class PointWithDict:
    def __init__(self, x, y):
        self.x = x
        self.y = y


def main():
    # -------------------------------------------------------------------------
    # STEP 1: Classes and Instances
    # A CLASS is a blueprint (and itself an object of type `type`). Calling
    # it - BankAccount("Ada") - creates an INSTANCE: Python allocates the
    # object (__new__), then calls __init__(new_object, "Ada").
    # -------------------------------------------------------------------------
    print("=== STEP 1: classes and instances ===")
    ada = BankAccount("Ada", 100)
    bob = BankAccount("Bob")
    print("ada              :", ada)
    print("type(ada)        :", type(ada).__name__)
    print("type(BankAccount):", type(BankAccount).__name__)
    print("isinstance       :", isinstance(ada, BankAccount))
    print("different objects:", ada is not bob)

    # -------------------------------------------------------------------------
    # STEP 2: Methods and `self` Demystified
    # `ada.deposit(50)` is translated to `BankAccount.deposit(ada, 50)`.
    # Accessing a function through an instance creates a BOUND METHOD: a
    # small object remembering both the function and the instance.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: methods and self ===")
    ada.deposit(50)
    BankAccount.deposit(ada, 25)            # exactly the same thing
    print("after two deposits :", ada.balance)
    bound = ada.withdraw
    print("bound method       :", type(bound).__name__,
          "| bound to ada:", bound.__self__ is ada)
    bound(5)
    ada.deposit(10).withdraw(30)            # chaining because we return self
    print("history            :", ada.history)

    # -------------------------------------------------------------------------
    # STEP 3: Instance vs Class Attributes
    # Attribute LOOKUP order for obj.name: the instance __dict__ first, then
    # the class, then its base classes. ASSIGNMENT obj.name = v always
    # writes to the instance __dict__, possibly SHADOWING the class value.
    # Industrial Note: never use a mutable class attribute (list, dict) for
    # per-instance data - every instance shares the same object.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: instance vs class attributes ===")
    print("ada.__dict__ keys     :", sorted(vars(ada)))
    print("ada.bank_name         :", ada.bank_name, "(found on the class)")
    print("'bank_name' in vars(ada):", "bank_name" in vars(ada))
    bob.interest_rate = 0.10                # shadows for bob only
    print("bob/ada interest rate :", bob.interest_rate, ada.interest_rate)
    BankAccount.interest_rate = 0.03        # change for everyone NOT shadowing
    print("after class change    :", bob.interest_rate, ada.interest_rate)
    print("accounts opened       :", BankAccount.accounts_opened())

    red, blue = Team("red"), Team("blue")
    red.add("ana")
    print("blue.members (bug!)   :", blue.members,
          "<- shared list on the class")

    # -------------------------------------------------------------------------
    # STEP 4: Properties - Validation Without Changing the Interface
    # Start with plain attributes. If you later need validation or a
    # computed value, turn the attribute into a @property: callers keep
    # writing obj.attr and nothing breaks. This is why Python code does not
    # need Java-style get_x()/set_x() methods everywhere.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: properties ===")
    try:
        ada.balance = 1_000_000
    except AttributeError as error:
        print("ada.balance = ... ->", type(error).__name__, error)
    try:
        ada.withdraw(10_000)
    except ValueError as error:
        print("overdraw refused    ->", error)
    weather = Temperature(25)
    print("25 C in F           :", weather.fahrenheit)
    weather.celsius = -40
    print("-40 C in F          :", weather.fahrenheit)
    try:
        weather.celsius = -500
    except ValueError as error:
        print("setter validation   ->", error)

    # -------------------------------------------------------------------------
    # STEP 5: classmethod and staticmethod
    # Use @classmethod for alternative constructors and class-wide state.
    # Use @staticmethod for helpers that need no instance or class data.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: classmethod / staticmethod ===")
    cleo = BankAccount.from_csv_line("Cleo, 250.5")
    print("from_csv_line       :", cleo)
    print("valid IBAN?         :",
          BankAccount.is_valid_iban("DE89370400440532013000"),
          BankAccount.is_valid_iban("XX00"))
    cleo.add_interest()
    print("after interest (3%) :", cleo.balance)

    # -------------------------------------------------------------------------
    # STEP 6: Privacy by Convention and Name Mangling
    # Python has no `private` keyword. Conventions:
    #   name     public API
    #   _name    internal: "do not touch from outside" (tools warn)
    #   __name   NAME MANGLING: renamed to _ClassName__name to avoid
    #            accidental clashes in subclasses (not real security)
    #   __name__ dunder: reserved for Python's own protocols
    # Industrial Note: "We are all consenting adults here." Mark internals
    # with one underscore and document the public API.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: privacy conventions ===")

    class Vault:
        def __init__(self):
            self.__secret = "s3cr3t"    # stored as _Vault__secret

    vault = Vault()
    print("attribute names :", list(vars(vault)))
    try:
        vault.__secret
    except AttributeError:
        print("vault.__secret  -> AttributeError (name was mangled)")
    print("but still reachable:", vault._Vault__secret)

    # -------------------------------------------------------------------------
    # STEP 7: Objects Are Dynamic; __slots__ Makes Them Lean
    # Normally each instance carries a __dict__, so you can add attributes
    # at any time (a typo like acount.blance = 5 silently creates a new
    # attribute!). __slots__ declares the allowed attributes up front:
    # instances get no __dict__, use less memory, and typos raise errors.
    # Industrial Note: use __slots__ (or @dataclass(slots=True), lesson 12)
    # when you create millions of small objects.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: dynamic attributes and __slots__ ===")
    free = PointWithDict(1, 2)
    free.z = 3                          # allowed: goes into free.__dict__
    print("dict-based point attrs:", vars(free))
    lean = PointWithSlots(1, 2)
    try:
        lean.z = 3
    except AttributeError as error:
        print("slots point rejects z :", error)
    print("slots point has __dict__:", hasattr(lean, "__dict__"))
    dict_cost = sys.getsizeof(free) + sys.getsizeof(vars(free))
    print("slots instance is smaller:", sys.getsizeof(lean) < dict_cost)
    # getattr/setattr/hasattr access attributes by NAME (a string) - the
    # basis of serializers, ORMs and plugin systems.
    attribute_name = "label"                # e.g. read from a config file
    setattr(free, attribute_name, "origin")
    print("getattr(free, name)   :", getattr(free, attribute_name))
    print("getattr with default  :", getattr(free, "missing", "n/a"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
