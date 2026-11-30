"""
-----------------------------------------------------------------------------
13_iterators_and_generators.py - Lazy Sequences of Values

Concept: The iterator protocol (__iter__ / __next__ / StopIteration) that
         powers every `for` loop; writing iterators as classes and, far more
         easily, as GENERATOR functions with `yield`; generator state,
         send(), close() and clean-up; delegation with `yield from`;
         generator expressions; building lazy data pipelines; and the
         itertools toolbox.
Use Case: Processing data that is too big for memory (log files, database
          cursors, network streams) or even infinite, one item at a time,
          with constant memory and composable stages.
-----------------------------------------------------------------------------
"""

import inspect
import itertools
import sys


class Countdown:
    """A hand-written ITERATOR: an object with __iter__ and __next__."""

    def __init__(self, start):
        self.current = start

    def __iter__(self):
        # An iterator returns ITSELF from __iter__, so it can be used
        # directly in a for loop.
        return self

    def __next__(self):
        if self.current <= 0:
            # StopIteration is the protocol's "no more items" signal; the
            # for loop catches it silently and ends.
            raise StopIteration
        value = self.current
        self.current -= 1
        return value


def countdown(start):
    """The same thing as a GENERATOR function - note how much shorter."""
    # Any function containing `yield` is a generator function. Calling it
    # does NOT run the body; it returns a generator object. Each next()
    # runs the body until the next `yield`, hands out the value, and
    # FREEZES the frame (local variables + position) until the next call.
    while start > 0:
        yield start
        start -= 1


def fibonacci():
    """An INFINITE generator. Safe, because values are made on demand."""
    a, b = 0, 1
    while True:
        yield a
        a, b = b, a + b


def running_average():
    """A coroutine-style generator that RECEIVES values via send()."""
    total = count = 0
    average = None
    while True:
        value = yield average          # yield sends out, send() sends in
        total += value
        count += 1
        average = total / count


def read_records():
    """Generator with clean-up: finally runs on exhaustion OR close()."""
    print("    [open resource]")
    try:
        for record in ("r1", "r2", "r3"):
            yield record
    finally:
        print("    [close resource]")


def subtask(name):
    yield f"{name}-step1"
    yield f"{name}-step2"
    return f"{name} done"              # becomes the value of `yield from`


def pipeline_task():
    # `yield from` delegates to another generator: every value it yields
    # passes straight through, and its `return` value comes back here.
    result_a = yield from subtask("A")
    result_b = yield from subtask("B")
    yield f"results: {result_a}, {result_b}"


# --- A lazy data pipeline: each stage pulls one item at a time -------------
LOG_LINES = [
    "INFO user=ana action=login",
    "ERROR user=bob action=pay code=402",
    "INFO user=cleo action=logout",
    "ERROR user=ana action=upload code=500",
    "ERROR user=dan action=pay code=402",
]


def lines(source):
    for line in source:
        print(f"      read: {line[:10]}...")      # proves laziness
        yield line


def only_errors(records):
    return (r for r in records if r.startswith("ERROR"))


def parse(records):
    for record in records:
        level, *pairs = record.split()
        yield dict(pair.split("=") for pair in pairs)


def main():
    # -------------------------------------------------------------------------
    # STEP 1: Iterables vs Iterators
    # ITERABLE: anything you can loop over; iter(obj) gives an iterator
    #           (lists, strings, dicts, files, ranges...).
    # ITERATOR: the object that actually produces items, one per next(),
    #           and raises StopIteration at the end. It is single-use.
    # A `for` loop is exactly:
    #     it = iter(iterable)
    #     while True:
    #         try: item = next(it)
    #         except StopIteration: break
    #         <body>
    # -------------------------------------------------------------------------
    print("=== STEP 1: the iterator protocol ===")
    colors = ["red", "green"]
    it = iter(colors)
    print("type(iter(list)):", type(it).__name__)
    print("next, next      :", next(it), next(it))
    print("next with default when exhausted:", next(it, "<done>"))
    print("Countdown(3)    :", list(Countdown(3)))
    print("a list is NOT its own iterator:", iter(colors) is not colors)

    # Pitfall: an iterator can be consumed only ONCE.
    squares = map(lambda n: n * n, [1, 2, 3])     # map returns an iterator
    print("first pass      :", list(squares))
    print("second pass     :", list(squares), "<- already exhausted")

    # -------------------------------------------------------------------------
    # STEP 2: Generator Functions
    # Generators give you iterators with ordinary control flow. Their frame
    # is suspended between values, so they hold state with no class needed.
    # Industrial Note: generators are how you stream a 10 GB file or a
    # paginated API: memory stays constant no matter the size.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: generators ===")
    gen = countdown(3)
    print("calling returned:", type(gen).__name__, "(body not run yet)")
    print("state           :", inspect.getgeneratorstate(gen))
    print("next(gen)       :", next(gen))
    print("state           :", inspect.getgeneratorstate(gen))
    print("rest            :", list(gen))
    print("state           :", inspect.getgeneratorstate(gen))
    print("first 10 Fibonacci:", list(itertools.islice(fibonacci(), 10)))

    # -------------------------------------------------------------------------
    # STEP 3: send(), close() and Clean-up
    # gen.send(value) resumes the generator AND makes the paused `yield`
    # expression evaluate to `value`. The first call must be next(gen) (or
    # send(None)) to advance to the first yield - "priming".
    # gen.close() raises GeneratorExit inside the generator so its
    # `finally` blocks run. Garbage collection also calls close().
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: send() and close() ===")
    averager = running_average()
    next(averager)                         # prime it
    for reading in (10, 20, 60):
        print(f"    send({reading}) -> average {averager.send(reading)}")
    records = read_records()
    print("    first record:", next(records))
    records.close()                        # stop early: finally still runs
    print("    state after close:", inspect.getgeneratorstate(records))

    # -------------------------------------------------------------------------
    # STEP 4: yield from - Delegating to Sub-generators
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: yield from ===")
    for step in pipeline_task():
        print("   ", step)
    print("    flatten nested lists:", list(flatten([1, [2, [3, [4]], 5]])))

    # -------------------------------------------------------------------------
    # STEP 5: Generator Expressions and Memory
    # (expr for x in it) is the lazy cousin of a list comprehension. It
    # produces values on demand, so its size does not depend on the input.
    # When it is the only argument, the extra parentheses can be dropped:
    #     sum(x * x for x in range(10))
    # Industrial Note: use a list when you need random access, len(), or
    # several passes; use a generator for a single streaming pass.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: generator expressions ===")
    as_list = [n * n for n in range(100_000)]
    as_gen = (n * n for n in range(100_000))
    print("list size in bytes     :", sys.getsizeof(as_list))
    print("generator size in bytes:", sys.getsizeof(as_gen),
          "(constant, whatever the range)")
    print("same sum               :", sum(as_list) == sum(as_gen))
    print("any() stops early      :", any(n > 2 for n in itertools.count()))

    # -------------------------------------------------------------------------
    # STEP 6: Lazy Pipelines
    # Chaining generators builds a pipeline where each item flows through
    # ALL stages before the next item is read - like Unix pipes. Watch the
    # "read:" lines interleave with results, and notice that reading stops
    # as soon as we have the two results we asked for.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: a lazy pipeline ===")
    stream = parse(only_errors(lines(LOG_LINES)))
    for event in itertools.islice(stream, 2):
        print(f"    -> {event['user']} failed {event['action']} "
              f"({event['code']})")

    # -------------------------------------------------------------------------
    # STEP 7: The itertools Toolbox
    # Fast, C-implemented building blocks for iterators.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: itertools ===")
    take = lambda n, it: list(itertools.islice(it, n))   # noqa: E731
    print("count(10, 5)       :", take(4, itertools.count(10, 5)))
    print("cycle('AB')        :", take(5, itertools.cycle("AB")))
    print("repeat('x', 3)     :", list(itertools.repeat("x", 3)))
    print("chain              :", list(itertools.chain([1, 2], (3,), "ab")))
    print("accumulate (sum)   :", list(itertools.accumulate([1, 2, 3, 4])))
    print("accumulate max     :",
          list(itertools.accumulate([3, 1, 5, 2], max)))
    print("pairwise (3.10+)   :", list(itertools.pairwise([1, 4, 9, 16])))
    print("takewhile < 4      :",
          list(itertools.takewhile(lambda n: n < 4, [1, 3, 5, 2])))
    print("dropwhile < 4      :",
          list(itertools.dropwhile(lambda n: n < 4, [1, 3, 5, 2])))
    print("zip_longest        :",
          list(itertools.zip_longest("abc", [1], fillvalue="-")))
    print("product (2x2)      :", list(itertools.product("ab", [0, 1])))
    print("permutations of 3, size 2:",
          ["".join(p) for p in itertools.permutations("abc", 2)])
    print("combinations, size 2     :",
          ["".join(c) for c in itertools.combinations("abcd", 2)])
    # groupby groups CONSECUTIVE equal keys - sort by the same key first!
    words = ["apple", "bean", "avocado", "blueberry", "cherry"]
    unsorted_groups = [key for key, _ in
                       itertools.groupby(words, key=lambda w: w[0])]
    print("groupby unsorted keys:", unsorted_groups, "<- 'a' appears twice")
    for letter, group in itertools.groupby(sorted(words), key=lambda w: w[0]):
        print(f"    {letter}: {list(group)}")
    first, second = itertools.tee(iter([1, 2, 3]))    # split one iterator
    print("tee                :", list(first), list(second))
    if hasattr(itertools, "batched"):                 # added in 3.12
        print("batched (3.12+)    :", list(itertools.batched(range(7), 3)))
    else:
        chunks = iter(range(7))
        manual = list(iter(lambda: tuple(itertools.islice(chunks, 3)), ()))
        print("batched (manual)   :", manual)
    return 0


def flatten(items):
    """Recursively flatten nested lists with `yield from`."""
    for item in items:
        if isinstance(item, list):
            yield from flatten(item)
        else:
            yield item


if __name__ == "__main__":
    sys.exit(main())
