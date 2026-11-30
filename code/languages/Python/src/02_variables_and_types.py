"""
-----------------------------------------------------------------------------
02_variables_and_types.py - Names, Objects and the Built-in Types

Concept: In Python a "variable" is a NAME that points at an OBJECT living in
         memory. Every object has an identity (id), a type, and a value.
         We cover int (arbitrary precision), float (IEEE-754 doubles and
         their rounding errors), bool, None, str, and the crucial split
         between mutable and immutable objects.
Use Case: Almost every confusing bug a beginner meets ("why did my list
          change over there?", "why is 0.1 + 0.2 not 0.3?") comes from
          the ideas in this file.
-----------------------------------------------------------------------------
"""

import decimal      # exact base-10 arithmetic (money!)
import fractions    # exact rational numbers like 1/3
import math         # math.isclose, math.inf, math.nan ...
import sys          # sys.getsizeof, sys.float_info, sys.maxsize


def main():
    # -------------------------------------------------------------------------
    # STEP 1: Names Point at Objects
    # `x = 42` does NOT put 42 "into a box called x". It:
    #   1. creates (or reuses) an int object whose value is 42,
    #   2. binds the name x to that object in the current namespace.
    # A namespace is literally a dictionary from names to objects.
    # Two names can point at the SAME object; then id() is equal and the
    # `is` operator returns True.
    # Industrial Note: in CPython, id() is the object's memory address. The
    # number changes on every run, so never store or compare it across runs.
    # -------------------------------------------------------------------------
    print("=== STEP 1: names and objects ===")
    x = 42
    y = x                       # y now points at the very same object
    print("x == y (same value?)   :", x == y)
    print("x is y (same object?)  :", x is y)
    print("id(x) == id(y)         :", id(x) == id(y))
    print("type(x)                :", type(x))
    print("'x' in locals()        :", "x" in locals())   # namespace = dict

    # Rebinding a name never affects other names. y still points at 42.
    x = "now a string"          # the name x is re-pointed; types belong to
    print("after rebinding x, y is:", y)  # OBJECTS, not to names
    print("type(x) is now         :", type(x).__name__)

    # -------------------------------------------------------------------------
    # STEP 2: Mutable vs Immutable Objects
    # IMMUTABLE objects can never change after creation: int, float, bool,
    #   str, tuple, frozenset, bytes, None.
    # MUTABLE objects can be changed in place: list, dict, set, bytearray,
    #   and most objects of classes you write.
    # When two names share a mutable object, a change made "through" one
    # name is visible through the other. This is called ALIASING.
    # Industrial Note: aliasing is the #1 source of "spooky action at a
    # distance" bugs. Copy explicitly (lesson 06) when you need independence.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: mutability and aliasing ===")
    shopping = ["milk", "eggs"]
    also_shopping = shopping            # alias, NOT a copy
    also_shopping.append("bread")       # mutate the shared list
    print("shopping       :", shopping)  # it changed too!
    print("same object?   :", shopping is also_shopping)

    # Strings are immutable: "changing" one really creates a new object
    # and rebinds the name. The old object is untouched.
    greeting = "hello"
    original = greeting
    greeting += " world"                # builds a NEW string object
    print("greeting       :", greeting)
    print("original       :", original)  # unchanged
    print("same object?   :", greeting is original)

    # `+=` behaves differently depending on mutability: for a list it
    # mutates in place (same id); for a tuple it builds a new object.
    numbers_list = [1, 2]
    list_id_before = id(numbers_list)
    numbers_list += [3]
    numbers_tuple = (1, 2)
    tuple_id_before = id(numbers_tuple)
    numbers_tuple += (3,)
    print("list kept identity after += :", id(numbers_list) == list_id_before)
    print("tuple kept identity after +=:",
          id(numbers_tuple) == tuple_id_before)

    # -------------------------------------------------------------------------
    # STEP 3: Integers Have Arbitrary Precision
    # In C or Assembly an integer is a fixed 64-bit register and overflows.
    # A Python int grows as needed: internally it is an array of 30-bit
    # "digits" stored on the heap. You can never overflow, but bigger
    # numbers cost more memory and more time per operation.
    # Industrial Note: since Python 3.10.7/3.11, converting an int with more
    # than 4300 decimal digits to str raises ValueError (protection against
    # denial-of-service). sys.set_int_max_str_digits() changes the limit.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: arbitrary-precision integers ===")
    big = 2 ** 100
    print("2 ** 100            :", big)
    print("2 ** 64 (overflows a CPU register, not Python):", 2 ** 64)
    print("sys.maxsize (largest list index on this machine):", sys.maxsize)
    print("bit length of 2**100:", big.bit_length())
    # Sizes are implementation details and differ between versions; what
    # matters is the trend: more digits -> more bytes.
    small_size = sys.getsizeof(1)
    big_size = sys.getsizeof(2 ** 1000)
    print(f"getsizeof(1) = {small_size} bytes, "
          f"getsizeof(2**1000) = {big_size} bytes")
    # Integer literals may contain underscores for readability, and can be
    # written in binary, octal or hexadecimal.
    print("1_000_000 =", 1_000_000, "| 0b1010 =", 0b1010,
          "| 0o17 =", 0o17, "| 0xFF =", 0xFF)
    print("int('ff', 16) =", int("ff", 16), "| bin(10) =", bin(10),
          "| hex(255) =", hex(255))

    # CPython pre-creates the integers -5..256 and always reuses them (the
    # "small int cache"). Bigger ints are usually fresh objects. This is
    # why `is` must NEVER be used to compare numbers - use ==.
    a, b = int("256"), int("256")       # built at run time, not literals
    c, d = int("257"), int("257")
    print("256 is 256 (cached)     :", a is b)
    print("257 is 257 (not cached) :", c is d, "<- but == gives", c == d)

    # -------------------------------------------------------------------------
    # STEP 4: Floats Are Binary Approximations
    # float is an IEEE-754 double: 53 bits of precision, like the `double`
    # type in C and the xmm registers in Assembly. Most decimal fractions
    # (0.1, 0.2...) have no exact binary representation, exactly like 1/3
    # has no exact decimal one. Tiny rounding errors are normal.
    # Industrial Note: NEVER use float for money. Use decimal.Decimal (or
    # integer cents). NEVER compare floats with ==; use math.isclose().
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: floating point ===")
    print("0.1 + 0.2           :", 0.1 + 0.2)
    print("0.1 + 0.2 == 0.3    :", 0.1 + 0.2 == 0.3)
    print("math.isclose(...)   :", math.isclose(0.1 + 0.2, 0.3))
    print("exact stored value of 0.1:", decimal.Decimal(0.1))
    print("float digits of precision:", sys.float_info.dig)
    print("largest float       :", sys.float_info.max)
    print("1e308 * 10          :", 1e308 * 10)        # overflows to inf
    nan = math.nan
    print("nan == nan          :", nan == nan)        # NaN equals nothing
    print("math.isnan(nan)     :", math.isnan(nan))
    print("int(3.99) truncates :", int(3.99), "| round(2.5) =", round(2.5),
          "(banker's rounding: ties go to the even neighbour)")

    # Decimal: exact base-10 maths. Build it from a STRING, never from a
    # float (that would copy the float's error in, as printed above).
    price = decimal.Decimal("0.10")
    print("Decimal('0.10') * 3 :", price * 3)
    print("Decimal sum == 0.3  :",
          decimal.Decimal("0.1") + decimal.Decimal("0.2")
          == decimal.Decimal("0.3"))
    # Fraction: exact rational numbers.
    third = fractions.Fraction(1, 3)
    print("Fraction(1,3) * 3   :", third * 3)

    # -------------------------------------------------------------------------
    # STEP 5: bool and None
    # bool has exactly two objects, True and False. bool is a SUBCLASS of
    # int: True behaves like 1 and False like 0 in arithmetic.
    # None is the single object of type NoneType. It means "no value here"
    # and is what functions return when they have no `return` statement.
    # Industrial Note: test for None with `is None` / `is not None`. It is a
    # singleton, `is` is faster and cannot be fooled by a custom __eq__.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: bool and None ===")
    print("isinstance(True, int):", isinstance(True, int))
    print("True + True          :", True + True)
    print("sum([True, False, True]) counts Trues:", sum([True, False, True]))
    result = None
    print("result is None       :", result is None)
    print("type(None)           :", type(None).__name__)

    def no_return():
        pass                       # `pass` means "do nothing"
    print("a function without return gives:", no_return())

    # -------------------------------------------------------------------------
    # STEP 6: Converting Between Types
    # Python is STRONGLY typed (it will not silently turn "3" into 3) but
    # DYNAMICALLY typed (names can point at any type over time). You
    # convert explicitly by calling the type like a function.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: explicit conversion ===")
    print("int('42') + 1   :", int("42") + 1)
    print("float('3.5')    :", float("3.5"))
    print("str(99) + '!'   :", str(99) + "!")
    print("bool('')        :", bool(""), "| bool('no') :", bool("no"))
    print("list('abc')     :", list("abc"))
    try:
        print("1" + 1)
    except TypeError as error:
        print("'1' + 1 raises TypeError:", error)
    try:
        int("forty-two")
    except ValueError as error:
        print("int('forty-two') raises ValueError:", error)

    # -------------------------------------------------------------------------
    # STEP 7: Multiple Assignment, Unpacking and Naming Rules
    # The right-hand side is evaluated FIRST, completely, then bound to the
    # names on the left. That makes swapping two values a one-liner.
    # Naming rules: letters, digits, underscore; cannot start with a digit;
    # case-sensitive. Conventions (PEP 8): snake_case for variables and
    # functions, UPPER_CASE for constants, PascalCase for classes.
    # Industrial Note: Python has no real constants. UPPER_CASE is a promise
    # between programmers; typing.Final (lesson 15) lets tools enforce it.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: assignment forms ===")
    left, right = "L", "R"
    left, right = right, left                  # swap via tuple packing
    print("after swap      :", left, right)
    first, *middle, last = [1, 2, 3, 4, 5]     # star collects the rest
    print("first/middle/last:", first, middle, last)
    p = q = []                                 # chained: ONE shared list!
    p.append("surprise")
    print("q after p.append:", q)
    MAX_RETRIES = 3                            # constant by convention
    print("MAX_RETRIES     :", MAX_RETRIES)

    # The `del` statement removes a NAME (not necessarily the object). The
    # object is freed only when no names or containers refer to it any
    # more - CPython tracks this with a per-object REFERENCE COUNT, plus a
    # cycle-detecting garbage collector for objects that point at each other.
    temporary = [1, 2, 3]
    keeper = temporary
    del temporary
    print("'temporary' still defined?:", "temporary" in locals())
    print("object survives via keeper:", keeper)
    return 0


if __name__ == "__main__":
    sys.exit(main())
