"""
-----------------------------------------------------------------------------
03_operators.py - Arithmetic, Comparison, Logic and Truthiness

Concept: Operators are the verbs of expressions. We cover arithmetic
         (/, //, %, ** and their sign rules), comparison chaining,
         identity (`is`) vs equality (`==`), truthiness, short-circuit
         evaluation, the walrus operator, bitwise operators and precedence.
Use Case: Writing correct conditions and calculations, and reading other
          people's compact Python idioms (`x or default`, `a < b < c`).
-----------------------------------------------------------------------------
"""

import operator     # every operator is also available as a function
import sys


def loud(value, label):
    """Return `value` unchanged, but announce that it was evaluated.

    Used in STEP 5 to prove which operands are skipped by short-circuiting.
    """
    print(f"    (evaluated {label})")
    return value


def main():
    # -------------------------------------------------------------------------
    # STEP 1: Arithmetic Operators
    #   +  -  *       the usual
    #   /             TRUE division: always returns a float (7 / 2 == 3.5)
    #   //            FLOOR division: rounds DOWN toward negative infinity
    #   %             modulo: the remainder that matches //
    #   **            power (right-associative: 2 ** 3 ** 2 == 2 ** 9)
    # The invariant that ties // and % together is:
    #       (a // b) * b + (a % b) == a
    # Because // floors, the result of % always has the SIGN OF THE
    # DIVISOR. This differs from C/Java/Assembly `idiv`, which truncate
    # toward zero - a classic porting bug.
    # -------------------------------------------------------------------------
    print("=== STEP 1: arithmetic ===")
    print("7 / 2   =", 7 / 2, "  | 6 / 2 =", 6 / 2, "(still a float)")
    print("7 // 2  =", 7 // 2, "    | -7 // 2 =", -7 // 2, "(floors, not -3)")
    print("7 % 3   =", 7 % 3, "    | -7 % 3  =", -7 % 3, "(sign of divisor)")
    a, b = -7, 3
    print("invariant (a//b)*b + a%b == a:", (a // b) * b + a % b == a)
    print("divmod(17, 5) =", divmod(17, 5), "(quotient, remainder) at once")
    print("2 ** 10 =", 2 ** 10, "| 2 ** -1 =", 2 ** -1,
          "| 2 ** 3 ** 2 =", 2 ** 3 ** 2)
    # Precedence trap: ** binds tighter than unary minus.
    print("-2 ** 2 =", -2 ** 2, "  but (-2) ** 2 =", (-2) ** 2)
    # Three-argument pow does modular exponentiation efficiently, the
    # building block of RSA cryptography.
    print("pow(3, 200, 7) =", pow(3, 200, 7))
    # Modulo is everywhere: even/odd tests, wrapping around a clock or a
    # ring buffer, hashing into buckets.
    hour = 22
    print("6 hours after 22:00 is", (hour + 6) % 24, "o'clock")

    # -------------------------------------------------------------------------
    # STEP 2: Comparison Operators and Chaining
    # ==  !=  <  <=  >  >=  return bool.
    # Python lets you CHAIN them: `a < b < c` means `a < b and b < c`,
    # except that b is evaluated only once.
    # Industrial Note: mixing incomparable types is an error in Python 3:
    # `3 < "4"` raises TypeError instead of guessing (Python 2 guessed).
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: comparisons ===")
    age = 25
    print("18 <= age < 65  :", 18 <= age < 65)
    print("1 < 2 > 1.5     :", 1 < 2 > 1.5, "(legal but confusing - avoid)")
    print("'apple' < 'banana' (compares code points):", "apple" < "banana")
    print("'Zebra' < 'apple' (uppercase sorts first):", "Zebra" < "apple")
    print("[1, 2, 3] < [1, 3] (element by element) :", [1, 2, 3] < [1, 3])
    try:
        print(3 < "4")
    except TypeError as error:
        print("3 < '4' raises TypeError:", error)

    # -------------------------------------------------------------------------
    # STEP 3: Identity (`is`) vs Equality (`==`)
    # `==` asks "do these have the same VALUE?" It calls the __eq__ method,
    #      which each type defines (lesson 12).
    # `is` asks "are these the very SAME OBJECT?" It compares identities
    #      (memory addresses in CPython) and cannot be overridden.
    # Industrial Note: use `is` ONLY for singletons: None, True, False, and
    # sentinel objects you create yourself. Using `is` on numbers or strings
    # "works" sometimes due to caching, then fails in production.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: is vs == ===")
    list_one = [1, 2, 3]
    list_two = [1, 2, 3]
    list_alias = list_one
    print("list_one == list_two :", list_one == list_two)    # same value
    print("list_one is list_two :", list_one is list_two)    # 2 objects
    print("list_one is alias    :", list_one is list_alias)  # 1 object
    nothing = None
    print("nothing is None      :", nothing is None)
    # A sentinel: a unique object used to mean "argument not supplied",
    # useful when None is itself a valid value.
    MISSING = object()
    supplied = MISSING
    print("supplied is MISSING  :", supplied is MISSING)

    # -------------------------------------------------------------------------
    # STEP 4: Truthiness
    # Any object can be used where a bool is expected (if, while, and, or,
    # not). Python calls bool(obj), which uses __bool__ or, failing that,
    # __len__. The FALSY values are:
    #     False, None, 0, 0.0, 0j, "" (empty str), [], (), {}, set(),
    #     range(0), and any object whose __len__ returns 0.
    # Everything else is TRUTHY - including "0", "False", [0] and -1.
    # Industrial Note: `if items:` is idiomatic for "non-empty". But when 0
    # or "" are VALID values, test explicitly: `if count is not None:`.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: truthiness ===")
    samples = [False, None, 0, 0.0, "", [], (), {}, set(), range(0),
               True, 1, -1, "0", "False", [0], " ", 0.0001]
    for sample in samples:
        print(f"    bool({sample!r:<8}) -> {bool(sample)}")

    # -------------------------------------------------------------------------
    # STEP 5: Boolean Operators and Short-Circuiting
    # `and`, `or`, `not`. Two surprising facts:
    #   1. They SHORT-CIRCUIT: the right side is evaluated only if needed.
    #      `False and X` never evaluates X; `True or X` never evaluates X.
    #   2. `and`/`or` return one of the OPERANDS, not necessarily a bool:
    #      `a or b`  -> a if a is truthy, else b
    #      `a and b` -> a if a is falsy,  else b
    #   `not` always returns a real bool.
    # Industrial Note: short-circuiting is how you guard expensive or
    # dangerous checks: `if user is not None and user.is_admin:` never
    # touches .is_admin on None.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: and / or / not ===")
    print("False and loud(...):")
    print("    result:", False and loud(True, "right side of and"))
    print("True and loud(...):")
    print("    result:", True and loud("R", "right side of and"))
    print("True or loud(...):")
    print("    result:", True or loud(True, "right side of or"))
    print("'' or 'default'  ->", repr("" or "default"))
    print("'set' or 'default' ->", repr("set" or "default"))
    print("0 and 1/0  ->", 0 and 1 / 0, "(division never happens)")
    print("not []     ->", not [])

    # The `or` default idiom has a famous trap: valid-but-falsy values.
    def describe_volume(volume=None):
        buggy = volume or 50                         # 0 becomes 50!
        correct = 50 if volume is None else volume   # only None -> 50
        return buggy, correct
    print("volume=0 -> (buggy, correct):", describe_volume(0))

    # -------------------------------------------------------------------------
    # STEP 6: Assignment Expressions (the "walrus" operator :=)
    # := assigns AND returns the value, inside an expression. It avoids
    # computing something twice (once to test, once to use).
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: walrus := ===")
    readings = [3, 9, 14, 2, 20]
    if (count := len(readings)) > 3:
        print(f"    {count} readings is more than 3")
    # Common in comprehensions: compute once, filter and keep.
    doubled_big = [d for r in readings if (d := r * 2) > 10]
    print("    doubled values above 10:", doubled_big)

    # -------------------------------------------------------------------------
    # STEP 7: Bitwise Operators (on integers)
    #   &  AND     |  OR      ^  XOR     ~  NOT (~x == -x - 1)
    #   << left shift (x * 2**n)         >> right shift (x // 2**n)
    # These map directly to the AND/OR/XOR/SHL/SAR instructions you saw in
    # the Assembly bitwise lesson. Typical uses: flags, permissions,
    # protocols, hashing.
    # Industrial Note: `&`/`|` do NOT short-circuit and have HIGHER
    # precedence than comparisons: `x & 1 == 0` means `x & (1 == 0)`.
    # Always parenthesize: `(x & 1) == 0`.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: bitwise ===")
    READ, WRITE, EXECUTE = 0b100, 0b010, 0b001       # unix-style flags
    permissions = READ | WRITE                        # combine flags
    print(f"    permissions = {permissions:03b}")
    print("    can write?   :", bool(permissions & WRITE))
    print("    can execute? :", bool(permissions & EXECUTE))
    permissions ^= WRITE                              # toggle a flag off
    print(f"    after ^= WRITE: {permissions:03b}")
    print("    5 << 3 =", 5 << 3, "| 40 >> 3 =", 40 >> 3, "| ~5 =", ~5)
    print("    is 12 even? (12 & 1) == 0 ->", (12 & 1) == 0)
    print("    popcount of 255 (bit_count, 3.10+):", (255).bit_count())

    # -------------------------------------------------------------------------
    # STEP 8: Augmented Assignment, Precedence, and the operator Module
    # `x += 1` is shorthand for `x = x + 1`, but for mutable objects it may
    # mutate in place (lesson 02). Python has no ++ or --.
    # Precedence (high to low, abbreviated):
    #   **  >  unary -x ~x  >  * / // %  >  + -  >  << >>  >  &  >  ^  >  |
    #   >  comparisons, is, in  >  not  >  and  >  or  >  if/else  >  :=
    # Industrial Note: when in doubt, add parentheses. Code is read far more
    # often than it is written; clarity beats cleverness.
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: precedence and operator functions ===")
    counter = 10
    counter += 5
    counter *= 2
    counter //= 3
    print("    10 -> +=5 -> *=2 -> //=3 :", counter)
    print("    2 + 3 * 4     =", 2 + 3 * 4)
    print("    (2 + 3) * 4   =", (2 + 3) * 4)
    print("    not 1 == 2    =", not 1 == 2, "(== runs before not)")
    # The operator module exposes operators as functions; handy for
    # sorting keys and functional code (lesson 16).
    print("    operator.add(2, 3) =", operator.add(2, 3))
    print("    operator.mul(4, 5) =", operator.mul(4, 5))
    # Membership: `in` and `not in` work on any container (lesson 06).
    print("    'ell' in 'hello' :", "ell" in "hello")
    print("    4 not in [1,2,3] :", 4 not in [1, 2, 3])
    return 0


if __name__ == "__main__":
    sys.exit(main())
