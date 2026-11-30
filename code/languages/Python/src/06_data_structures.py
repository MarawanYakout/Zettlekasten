"""
-----------------------------------------------------------------------------
06_data_structures.py - list, tuple, dict, set, Comprehensions and Copying

Concept: The four built-in containers, how CPython implements them (dynamic
         arrays and hash tables), what each operation COSTS (Big-O),
         comprehension syntax, and the difference between aliasing, a
         shallow copy and a deep copy.
Use Case: Choosing the right container is the single biggest performance
          decision in everyday Python. A membership test that is O(n) on a
          list is O(1) on a set - the difference between milliseconds and
          hours on real data.
-----------------------------------------------------------------------------
"""

import copy         # shallow and deep copies
import sys
import timeit       # tiny benchmarks


def main():
    # -------------------------------------------------------------------------
    # STEP 1: list - an Ordered, Mutable, Dynamic Array
    # Under the hood a list is a C array of POINTERS to objects (so a list
    # can mix types). CPython over-allocates spare slots, so append() is
    # "amortized O(1)": usually instant, occasionally it reallocates and
    # copies, but averaged over many appends the cost is constant.
    # Costs:  index/assign O(1) | append/pop() at END O(1)
    #         insert/pop(0)/remove at FRONT or middle O(n) (shifts items)
    #         `x in list` O(n) (scans) | sort O(n log n)
    # Industrial Note: if you pop from the front a lot, use
    # collections.deque (lesson 16) - O(1) at both ends.
    # -------------------------------------------------------------------------
    print("=== STEP 1: list ===")
    tasks = ["write", "test"]
    tasks.append("ship")              # add to the end
    tasks.insert(0, "plan")           # add at an index (shifts the rest)
    tasks.extend(["rest", "repeat"])  # append every item of an iterable
    print("tasks          :", tasks)
    print("tasks[1:3]     :", tasks[1:3])       # slicing works like strings
    print("pop()          :", tasks.pop())      # remove + return last
    print("pop(0)         :", tasks.pop(0))     # remove + return first
    tasks.remove("rest")                        # remove first equal value
    print("after removes  :", tasks)
    print("index('test')  :", tasks.index("test"))
    tasks[0] = "WRITE"                          # lists are mutable
    print("after tasks[0]=:", tasks)
    scores = [70, 95, 82]
    print("len/min/max/sum:", len(scores), min(scores), max(scores),
          sum(scores))
    # sort() sorts IN PLACE and returns None; sorted() returns a NEW list.
    result = scores.sort(reverse=True)
    print("scores.sort() returned:", result, "| scores now:", scores)
    # Growth in action: the allocated size jumps in steps, not one by one.
    growing, sizes = [], []
    for item in range(10):
        growing.append(item)
        sizes.append(sys.getsizeof(growing))
    print("getsizeof while appending 10 items:", sizes)

    # -------------------------------------------------------------------------
    # STEP 2: tuple - an Ordered, IMMUTABLE Sequence
    # Use tuples for fixed-shape records (a coordinate, a database row) and
    # as dictionary keys. The COMMA makes a tuple, not the parentheses:
    # (5) is just the int 5, (5,) is a one-item tuple.
    # Industrial Note: a tuple's immutability is shallow - a tuple holding
    # a list can still see that list change, and such a tuple is unhashable.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: tuple ===")
    point = (3, 4)
    x, y = point                              # unpacking
    print("point, x, y    :", point, x, y)
    print("type((5))      :", type((5)).__name__,
          "| type((5,)):", type((5,)).__name__)
    try:
        point[0] = 10
    except TypeError as error:
        print("assignment fails:", error)
    tricky = ([1], 2)
    tricky[0].append(99)                      # the inner list is mutable
    print("tuple holding a list after append:", tricky)
    try:
        hash(tricky)
    except TypeError as error:
        print("hash(tricky)    :", error)

    # -------------------------------------------------------------------------
    # STEP 3: dict - a Hash Table Mapping Keys to Values
    # A dict computes hash(key) to find a slot directly, so lookup, insert
    # and delete are O(1) on average. Keys must be HASHABLE (immutable
    # types: str, int, float, tuple of hashables, frozenset...). Since
    # Python 3.7, dicts remember INSERTION ORDER (a language guarantee).
    # Industrial Note: d[key] raises KeyError for a missing key; use
    # d.get(key, default) when absence is normal, d[key] when absence is a bug.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: dict ===")
    ages = {"ana": 31, "ben": 25}
    ages["cleo"] = 40                          # insert
    ages["ana"] = 32                           # update existing key
    print("ages            :", ages)
    print("ages['ben']     :", ages["ben"])
    print("ages.get('zed') :", ages.get("zed"), "| with default:",
          ages.get("zed", 0))
    try:
        ages["zed"]
    except KeyError as error:
        print("ages['zed'] raises KeyError:", error)
    print("'ana' in ages   :", "ana" in ages)   # checks KEYS, O(1)
    print("keys/values     :", list(ages.keys()), list(ages.values()))
    for name, age in ages.items():
        print(f"    {name} -> {age}")
    removed = ages.pop("ben")
    print("pop('ben')      :", removed, "| left:", ages)
    # setdefault: insert a default only if the key is missing, return value.
    groups = {}
    for word in ["apple", "avocado", "banana"]:
        groups.setdefault(word[0], []).append(word)
    print("grouped by first letter:", groups)
    # Merging (3.9+): `|` makes a new dict, right side wins on conflicts.
    defaults = {"color": "blue", "size": "M"}
    overrides = {"size": "L"}
    print("defaults | overrides:", defaults | overrides)
    try:
        {["unhashable"]: 1}
    except TypeError as error:
        print("list as key     :", error)

    # -------------------------------------------------------------------------
    # STEP 4: set - Unordered Collection of Unique, Hashable Items
    # A set is a dict with keys only. Membership tests are O(1). Sets
    # support mathematical operations: | union, & intersection,
    # - difference, ^ symmetric difference.
    # Industrial Note: iteration order of a set of STRINGS changes from run
    # to run (string hashes are randomized per process for security).
    # Always sort a set before printing or comparing output.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: set ===")
    backend = {"python", "go", "sql"}
    frontend = {"javascript", "css", "sql"}
    print("union       :", sorted(backend | frontend))
    print("intersection:", sorted(backend & frontend))
    print("difference  :", sorted(backend - frontend))
    print("symmetric   :", sorted(backend ^ frontend))
    print("dedupe a list (order lost):", sorted(set([3, 1, 3, 2, 1])))
    print("dedupe keeping order      :", list(dict.fromkeys([3, 1, 3, 2, 1])))
    empty = set()                 # NOTE: {} is an empty DICT, not a set
    print("type({})    :", type({}).__name__, "| type(set()):",
          type(empty).__name__)
    frozen = frozenset({"read", "write"})   # immutable, hashable set
    permissions_by_role = {frozen: "editor"}
    print("frozenset as a dict key:", permissions_by_role[frozen])

    # -------------------------------------------------------------------------
    # STEP 5: Measuring the Cost - list vs set Membership
    # timeit runs a statement many times and returns the total seconds.
    # Exact timings vary by machine, so we print only the comparison.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: Big-O you can feel ===")
    haystack_list = list(range(100_000))
    haystack_set = set(haystack_list)
    needle = 99_999                                  # worst case for a list
    list_time = timeit.timeit(lambda: needle in haystack_list, number=200)
    set_time = timeit.timeit(lambda: needle in haystack_set, number=200)
    print("set membership faster than list membership:", set_time < list_time)
    print("rule of thumb: list scan is O(n), set/dict lookup is O(1)")

    # -------------------------------------------------------------------------
    # STEP 6: Comprehensions
    # A compact, fast way to BUILD a container from an iterable:
    #   [expr for item in iterable if condition]          list
    #   {key_expr: value_expr for item in iterable}       dict
    #   {expr for item in iterable}                       set
    #   (expr for item in iterable)                       generator (lazy,
    #                                                     lesson 13)
    # Nested `for` clauses read left-to-right like nested loops.
    # Industrial Note: if a comprehension needs more than two clauses or
    # does side effects (printing, writing), use a normal loop instead.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: comprehensions ===")
    squares = [n * n for n in range(6)]
    evens = [n for n in range(10) if n % 2 == 0]
    labels = ["even" if n % 2 == 0 else "odd" for n in range(4)]
    word_lengths = {word: len(word) for word in ["hi", "hello", "hey"]}
    initials = {name[0] for name in ["ana", "alex", "ben"]}
    pairs = [(row, col) for row in range(2) for col in range(3)]
    matrix = [[1, 2, 3], [4, 5, 6]]
    transposed = [[row[i] for row in matrix] for i in range(3)]
    flattened = [value for row in matrix for value in row]
    print("squares    :", squares)
    print("evens      :", evens)
    print("labels     :", labels)
    print("dict comp  :", word_lengths)
    print("set comp   :", sorted(initials))
    print("pairs      :", pairs)
    print("transposed :", transposed)
    print("flattened  :", flattened)
    inverted = {value: key for key, value in word_lengths.items()}
    print("inverted   :", inverted)

    # -------------------------------------------------------------------------
    # STEP 7: Aliasing vs Shallow Copy vs Deep Copy
    #   alias   b = a               same object
    #   shallow copy.copy(a), a[:], list(a), a.copy(), dict(a)
    #           NEW outer container, but the SAME inner objects
    #   deep    copy.deepcopy(a)    new container AND new copies of every
    #                               nested object (recursively)
    # Industrial Note: deepcopy is slow and copies everything; prefer
    # designing data so a shallow copy suffices (or use immutable types).
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: copying ===")
    original = [[1, 2], [3, 4]]
    alias = original
    shallow = copy.copy(original)
    deep = copy.deepcopy(original)
    original[0].append("X")          # mutate an INNER list
    original.append([5])             # mutate the OUTER list
    print("original:", original)
    print("alias   :", alias, "(everything shared)")
    print("shallow :", shallow, "(outer copied, inner shared)")
    print("deep    :", deep, "(fully independent)")

    # The famous grid pitfall: `*` repeats REFERENCES, not copies.
    bad_grid = [[0] * 3] * 3          # three references to ONE row
    bad_grid[0][0] = 9
    print("bad grid :", bad_grid)
    good_grid = [[0] * 3 for _ in range(3)]   # a new row each time
    good_grid[0][0] = 9
    print("good grid:", good_grid)

    # -------------------------------------------------------------------------
    # STEP 8: Choosing a Container (summary)
    #   Need order + duplicates + change?       -> list
    #   Fixed record / dict key / never changes -> tuple
    #   Look things up by a key?                -> dict
    #   Uniqueness / fast "is it in there?"     -> set (frozenset if hashable
    #                                              needed)
    #   Queue/stack at both ends                -> collections.deque
    #   Counting                                -> collections.Counter
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: unpacking and nesting together ===")
    users = [
        {"name": "ana", "langs": ["python", "sql"]},
        {"name": "ben", "langs": ["go"]},
    ]
    all_langs = sorted({lang for user in users for lang in user["langs"]})
    print("all languages known by the team:", all_langs)
    by_name = {user["name"]: user for user in users}
    print("ben knows:", by_name["ben"]["langs"])
    head, *tail = all_langs
    print("head/tail unpacking:", head, tail)
    merged = [*all_langs, "rust"]                # unpack into a new list
    print("star-unpacked into a list:", merged)
    return 0


if __name__ == "__main__":
    sys.exit(main())
