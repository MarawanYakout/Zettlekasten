"""
-----------------------------------------------------------------------------
05_control_flow.py - Decisions and Loops

Concept: Changing the order in which statements run: if/elif/else, the
         conditional expression, structural pattern matching (match/case,
         Python 3.10+), `for` and `while` loops, break/continue, the
         little-known loop `else` clause, and the iteration helpers
         range(), enumerate(), zip(), reversed() and sorted().
Use Case: Every non-trivial program decides and repeats. In Assembly this
          was `cmp` + conditional jumps; Python gives you structured,
          readable forms that compile down to those same kinds of jumps.
-----------------------------------------------------------------------------
"""

import sys


# -----------------------------------------------------------------------------
# A tiny class used by the class pattern in STEP 2. A class describes a new
# kind of object (lesson 11). __match_args__ tells `match` which attributes
# map to positional sub-patterns like Point(x, y).
# -----------------------------------------------------------------------------
class Point:
    __match_args__ = ("x", "y")

    def __init__(self, x, y):
        self.x = x
        self.y = y


def classify_temperature(celsius):
    """Return a word describing a temperature, using if/elif/else."""
    # Conditions are tested top to bottom; the FIRST true branch runs and
    # the rest are skipped. Order therefore matters: test the narrowest
    # or most extreme case first.
    if celsius < 0:
        return "freezing"
    elif celsius < 15:          # we already know celsius >= 0 here
        return "cold"
    elif celsius < 25:
        return "pleasant"
    else:                       # optional catch-all
        return "hot"


def describe_command(command):
    """Interpret a command with structural pattern matching (3.10+).

    `match` compares the SHAPE of data, not just its value: sequences,
    mappings, class instances, with capture variables and guards.
    """
    match command:
        # Literal pattern: matches when command == "quit".
        case "quit" | "exit":               # `|` means "or" in patterns
            return "leaving the program"
        # Sequence pattern: a list/tuple of exactly two items whose first
        # is "go". The second item is CAPTURED into the name `direction`.
        case ["go", direction]:
            return f"walking {direction}"
        # Star captures the rest, like in unpacking.
        case ["take", *items] if items:     # `if` = GUARD condition
            return f"taking {', '.join(items)}"
        # Mapping pattern: a dict that has at least these keys.
        case {"action": "say", "text": str(text)}:  # str(text) checks type
            return f"saying {text!r}"
        # Class pattern: an instance of Point with x == 0.
        case Point(0, y):
            return f"a point on the y-axis at y={y}"
        case Point(x, y) if x == y:
            return f"a point on the diagonal at {x}"
        case Point():
            return "some other point"
        # Wildcard `_` matches anything and binds nothing (like `default`).
        case _:
            return f"unknown command {command!r}"


def main():
    # -------------------------------------------------------------------------
    # STEP 1: if / elif / else and the Conditional Expression
    # Python marks blocks by INDENTATION (4 spaces by convention), not by
    # braces. The colon `:` opens a block. Mixing tabs and spaces is an
    # error in Python 3.
    # The conditional expression `A if condition else B` is an EXPRESSION
    # (it produces a value) and fits inside other expressions.
    # Industrial Note: prefer early `return`s ("guard clauses") over deeply
    # nested if-blocks; flat code is easier to read and test.
    # -------------------------------------------------------------------------
    print("=== STEP 1: if / elif / else ===")
    for celsius in (-5, 10, 20, 31):
        print(f"    {celsius:>3} C -> {classify_temperature(celsius)}")
    stock = 0
    label = "in stock" if stock > 0 else "sold out"
    print("    conditional expression:", label)

    # -------------------------------------------------------------------------
    # STEP 2: Structural Pattern Matching (match / case)
    # Added in Python 3.10. Not just a C-style switch: it DESTRUCTURES data.
    # Important pitfall: a bare name in a case CAPTURES, it does not compare.
    #     case RED:      # binds anything to a new variable called RED!
    #     case Color.RED # dotted names ARE compared (constants/enums)
    # Industrial Note: match shines for parsing commands, ASTs, JSON
    # messages and protocol frames. For simple value checks, if/elif or a
    # dict lookup is often clearer.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: match / case ===")
    commands = [
        "quit",
        ["go", "north"],
        ["take", "lamp", "key"],
        ["take"],                               # guard fails -> falls through
        {"action": "say", "text": "hello", "volume": 3},  # extra keys OK
        Point(0, 7),
        Point(4, 4),
        Point(1, 2),
        42,
    ]
    for command in commands:
        print(f"    {describe_command(command)}")

    # -------------------------------------------------------------------------
    # STEP 3: for Loops Iterate Over ITEMS, Not Indices
    # `for item in iterable:` asks the iterable for one item at a time
    # (the iterator protocol, lesson 13) and binds it to `item`. Lists,
    # strings, dicts, files, ranges... are all iterable.
    # range(stop) / range(start, stop[, step]) produces integers lazily:
    # range(10**9) does not allocate a billion numbers.
    # Industrial Note: `for i in range(len(items)): items[i]` is a code
    # smell in Python. Iterate directly, or use enumerate() if you also
    # need the position.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: for loops ===")
    for letter in "abc":
        print("    letter:", letter)
    print("    range(5)        :", list(range(5)))
    print("    range(2, 10, 3) :", list(range(2, 10, 3)))
    print("    range(5, 0, -1) :", list(range(5, 0, -1)))
    print("    len(range(10**9)) without memory cost:", len(range(10 ** 9)))
    # A dict iterates over its KEYS; use .items() for key/value pairs.
    prices = {"tea": 2.5, "cake": 3.0}
    for product, price in prices.items():     # tuple unpacking in the loop
        print(f"    {product} costs {price}")

    # -------------------------------------------------------------------------
    # STEP 4: enumerate(), zip(), reversed(), sorted()
    #   enumerate(it, start=0) -> (index, item) pairs
    #   zip(a, b, ...)         -> tuples taking one item from each, stopping
    #                             at the SHORTEST input (silently!)
    #   zip(..., strict=True)  -> 3.10+: raises if lengths differ
    #   reversed(seq)          -> lazy reverse iterator
    #   sorted(it, key=, reverse=) -> NEW sorted list (stable sort)
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: iteration helpers ===")
    runners = ["Ana", "Ben", "Cleo"]
    for place, runner in enumerate(runners, start=1):
        print(f"    #{place}: {runner}")
    times = [9.8, 10.1, 10.4]
    for runner, time_s in zip(runners, times):
        print(f"    {runner} ran {time_s}s")
    print("    zip stops at shortest:", list(zip([1, 2, 3], "ab")))
    try:
        list(zip([1, 2, 3], "ab", strict=True))
    except ValueError as error:
        print("    strict=True raises   :", error)
    print("    reversed:", list(reversed(runners)))
    print("    sorted by length, then alphabetically:",
          sorted(["pear", "fig", "apple", "kiwi"], key=lambda w: (len(w), w)))
    # "Unzipping": zip(*pairs) transposes rows into columns.
    names, ages = zip(*[("ann", 31), ("bob", 25)])
    print("    unzipped:", names, ages)

    # -------------------------------------------------------------------------
    # STEP 5: while Loops, break and continue
    # `while condition:` repeats as long as the condition is truthy. Use it
    # when you do not know in advance how many iterations you need.
    #   break    -> leave the innermost loop immediately
    #   continue -> skip to the next iteration
    # Industrial Note: every while loop needs an obvious way to finish.
    # For retry loops, cap the attempts so a failing dependency cannot hang
    # your program forever.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: while, break, continue ===")
    # Collatz sequence: famous because nobody has proved it always ends.
    n, steps = 27, 0
    while n != 1:
        n = n // 2 if n % 2 == 0 else 3 * n + 1
        steps += 1
    print("    Collatz(27) reaches 1 after", steps, "steps")

    odd_numbers = []
    for number in range(20):
        if number % 2 == 0:
            continue              # skip evens
        if number > 9:
            break                 # stop completely
        odd_numbers.append(number)
    print("    odd numbers below 10:", odd_numbers)

    # The "loop and a half": `while True` with a break in the middle.
    queue = ["task-a", "task-b", "STOP", "task-c"]
    while True:
        job = queue.pop(0)
        if job == "STOP":
            break
        print("    processing", job)

    # -------------------------------------------------------------------------
    # STEP 6: The Loop `else` Clause
    # A for/while loop may have an `else:` block. It runs when the loop
    # finishes NORMALLY (exhausted), and is SKIPPED if the loop exits via
    # `break`. Read it as "no break". Perfect for search loops.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: for ... else ===")
    for candidate in (15, 17):
        for divisor in range(2, candidate):
            if candidate % divisor == 0:
                print(f"    {candidate} is divisible by {divisor}")
                break
        else:
            print(f"    {candidate} is prime (loop ended without break)")

    # -------------------------------------------------------------------------
    # STEP 7: Breaking Out of Nested Loops and Mutating While Iterating
    # `break` only leaves the innermost loop. The clean solution is to move
    # the nested loops into a function and `return`.
    # Never add/remove items of a list or dict WHILE iterating over it:
    # lists skip elements silently; dicts raise RuntimeError. Iterate over
    # a copy, or build a new collection.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: nested loops and safe mutation ===")

    def find_pair(numbers, target):
        for i, first in enumerate(numbers):
            for second in numbers[i + 1:]:
                if first + second == target:
                    return first, second     # exits BOTH loops at once
        return None

    print("    pair summing to 10:", find_pair([1, 4, 6, 8], 10))

    values = [1, 2, 2, 3]
    for value in values:              # BUG: modifies the list being looped
        if value == 2:
            values.remove(value)
    print("    remove-while-iterating left:", values, "<- a 2 survived!")
    values = [1, 2, 2, 3]
    values = [v for v in values if v != 2]   # correct: build a new list
    print("    list comprehension result  :", values)

    inventory = {"apple": 0, "pear": 4}
    try:
        for fruit in inventory:
            if inventory[fruit] == 0:
                del inventory[fruit]
    except RuntimeError as error:
        print("    dict changed during iteration ->", error)
    inventory = {"apple": 0, "pear": 4}
    for fruit in list(inventory):      # iterate over a snapshot of keys
        if inventory[fruit] == 0:
            del inventory[fruit]
    print("    inventory after safe delete:", inventory)
    return 0


if __name__ == "__main__":
    sys.exit(main())
