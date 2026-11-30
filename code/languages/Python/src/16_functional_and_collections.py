"""
-----------------------------------------------------------------------------
16_functional_and_collections.py - Functional Tools and Specialised
                                   Containers

Concept: The functional toolbox (map, filter, functools.reduce, partial,
         the operator module, any/all, key functions) and the
         `collections`, `heapq` and `bisect` modules: Counter, defaultdict,
         OrderedDict, deque, namedtuple, ChainMap, priority queues and
         binary search on sorted lists - including what each costs.
Use Case: Clean data transformations and the right data structure for the
          job: counting words, grouping records, sliding windows, LRU
          caches, task schedulers, leaderboards and range lookups.
-----------------------------------------------------------------------------
"""

import bisect
import functools
import heapq
import operator
import sys
from collections import (ChainMap, Counter, OrderedDict, defaultdict, deque,
                         namedtuple)

ORDERS = [
    {"id": 1, "customer": "ana", "total": 120.0, "city": "Berlin"},
    {"id": 2, "customer": "ben", "total": 35.5, "city": "Paris"},
    {"id": 3, "customer": "ana", "total": 60.0, "city": "Berlin"},
    {"id": 4, "customer": "cleo", "total": 250.0, "city": "Rome"},
    {"id": 5, "customer": "ben", "total": 15.0, "city": "Paris"},
]


class LRUCache:
    """Least-Recently-Used cache built on OrderedDict: O(1) get and put."""

    def __init__(self, capacity):
        self.capacity = capacity
        self._data = OrderedDict()

    def get(self, key):
        if key not in self._data:
            return None
        self._data.move_to_end(key)          # mark as most recently used
        return self._data[key]

    def put(self, key, value):
        self._data[key] = value
        self._data.move_to_end(key)
        if len(self._data) > self.capacity:
            self._data.popitem(last=False)   # evict the LEAST recently used

    def keys(self):
        return list(self._data)


def main():
    # -------------------------------------------------------------------------
    # STEP 1: map, filter, reduce
    #   map(f, it)        -> lazily yields f(x) for each x
    #   filter(pred, it)  -> lazily yields x where pred(x) is truthy
    #   reduce(f, it, init) -> folds: f(f(f(init, x1), x2), x3)...
    # Industrial Note: in Python, comprehensions are usually clearer than
    # map/filter with a lambda. map shines with an EXISTING function:
    # map(str.strip, lines), map(int, fields). Guido moved reduce into
    # functools because an explicit loop is often more readable.
    # -------------------------------------------------------------------------
    print("=== STEP 1: map / filter / reduce ===")
    raw = ["  3", "14 ", " 15", "nine", "26"]
    cleaned = map(str.strip, raw)                 # nothing computed yet
    digits_only = filter(str.isdigit, cleaned)    # still lazy
    numbers = list(map(int, digits_only))         # pulls everything through
    print("parsed numbers   :", numbers)
    print("comprehension    :", [int(s) for s in map(str.strip, raw)
                                 if s.isdigit()])
    product = functools.reduce(operator.mul, numbers, 1)
    print("reduce(mul)      :", product)
    longest = functools.reduce(lambda a, b: a if len(a) >= len(b) else b,
                               ["fig", "banana", "kiwi"])
    print("reduce(longest)  :", longest)
    print("sum / min / max  :", sum(numbers), min(numbers), max(numbers))
    print("any > 20, all > 0:", any(n > 20 for n in numbers),
          all(n > 0 for n in numbers))

    # -------------------------------------------------------------------------
    # STEP 2: operator, partial and Key Functions
    # operator.itemgetter / attrgetter build fast key functions (written
    # in C, faster than an equivalent lambda). functools.partial "freezes"
    # some arguments of a function, producing a simpler function.
    # Python's sort is STABLE (equal keys keep their order), so you can
    # sort by several keys in passes: least important key first.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: key functions and partial ===")
    by_total = sorted(ORDERS, key=operator.itemgetter("total"), reverse=True)
    print("ids by total desc:", [o["id"] for o in by_total])
    by_city_then_total = sorted(ORDERS, key=lambda o: (o["city"], -o["total"]))
    print("by city, total   :",
          [(o["city"], o["total"]) for o in by_city_then_total])
    top = max(ORDERS, key=operator.itemgetter("total"))
    print("biggest order    :", top["id"], top["customer"])
    get_id_and_customer = operator.itemgetter("id", "customer")
    print("itemgetter pairs :", [get_id_and_customer(o) for o in ORDERS[:2]])
    parse_binary = functools.partial(int, base=2)
    print("partial(int, base=2)('1011'):", parse_binary("1011"))
    print("str.lower as key :", sorted(["b", "C", "a"], key=str.lower))

    # -------------------------------------------------------------------------
    # STEP 3: Counter - Counting Hashable Things
    # A dict subclass mapping item -> count. Missing items count as 0
    # instead of raising KeyError. Supports + - & | between counters.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: Counter ===")
    text = "the cat and the hat and the bat"
    words = Counter(text.split())
    print("most_common(2)   :", words.most_common(2))
    print("count of 'dog'   :", words["dog"], "(no KeyError)")
    words.update(["cat", "cat"])                 # add more counts
    print("cat after update :", words["cat"])
    monday = Counter(apples=3, pears=1)
    tuesday = Counter(apples=1, kiwis=4)
    print("monday + tuesday :", dict(monday + tuesday))
    print("monday - tuesday :", dict(monday - tuesday), "(drops <= 0)")
    print("orders per city  :", dict(Counter(o["city"] for o in ORDERS)))
    print("total count      :", sum(words.values()))

    # -------------------------------------------------------------------------
    # STEP 4: defaultdict - Automatic Values for Missing Keys
    # defaultdict(factory) calls factory() to create a value the first
    # time a missing key is ACCESSED. Perfect for grouping and nesting.
    # Pitfall: merely reading d[missing] inserts the key. Use `in` or
    # .get() for read-only checks.
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: defaultdict ===")
    spend = defaultdict(float)
    orders_by_customer = defaultdict(list)
    for order in ORDERS:
        spend[order["customer"]] += order["total"]
        orders_by_customer[order["customer"]].append(order["id"])
    print("spend per customer :", dict(spend))
    print("orders per customer:", dict(orders_by_customer))
    print("reading a missing key inserts it:", spend["zoe"],
          "->", "zoe" in spend)
    tree = lambda: defaultdict(tree)             # noqa: E731 infinite nesting
    config = tree()
    config["db"]["primary"]["host"] = "10.0.0.1"
    print("auto-vivified nesting:", config["db"]["primary"]["host"])

    # -------------------------------------------------------------------------
    # STEP 5: deque - Double-Ended Queue
    # O(1) append/pop at BOTH ends (a list is O(n) at the front). With
    # maxlen it becomes a fixed-size ring buffer that drops old items:
    # ideal for "last N events" and sliding windows.
    # Costs: indexing the middle of a deque is O(n) - use a list for that.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: deque ===")
    queue = deque(["a", "b"])
    queue.append("c")            # enqueue right
    queue.appendleft("z")        # push left
    print("deque            :", list(queue))
    print("popleft (FIFO)   :", queue.popleft(), "| pop (LIFO):", queue.pop())
    queue.rotate(1)
    print("after rotate(1)  :", list(queue))
    recent = deque(maxlen=3)
    for event in ["login", "view", "click", "buy", "logout"]:
        recent.append(event)
    print("last 3 events    :", list(recent))
    window, averages = deque(maxlen=3), []
    for value in [10, 20, 30, 40, 50]:
        window.append(value)
        averages.append(sum(window) / len(window))
    print("moving average   :", averages)

    # -------------------------------------------------------------------------
    # STEP 6: namedtuple, OrderedDict, ChainMap
    # namedtuple: a tuple subclass with named fields - immutable, light,
    #   and readable (p.x instead of p[0]). Use @dataclass when you need
    #   mutability, defaults with logic, or methods.
    # OrderedDict: plain dicts are ordered since 3.7, but OrderedDict adds
    #   move_to_end() and popitem(last=False) - the LRU-cache toolkit.
    # ChainMap: look up keys through several dicts in order WITHOUT
    #   copying them (CLI args > environment > defaults).
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: namedtuple / OrderedDict / ChainMap ===")
    Point = namedtuple("Point", ["x", "y"])
    p = Point(3, 4)
    print("namedtuple       :", p, "| p.x =", p.x, "| p[1] =", p[1])
    print("_replace         :", p._replace(x=10), "(new object)")
    print("_asdict          :", p._asdict())
    cache = LRUCache(capacity=2)
    cache.put("a", 1)
    cache.put("b", 2)
    cache.get("a")                # 'a' is now the most recently used
    cache.put("c", 3)             # evicts 'b', the least recently used
    print("LRU keys         :", cache.keys())
    defaults = {"color": "blue", "size": "M", "debug": False}
    environment = {"size": "L"}
    command_line = {"debug": True}
    settings = ChainMap(command_line, environment, defaults)
    print("ChainMap lookup  :", settings["color"], settings["size"],
          settings["debug"])

    # -------------------------------------------------------------------------
    # STEP 7: heapq - Priority Queues
    # A binary MIN-heap stored inside a plain list: heap[0] is always the
    # smallest item. push/pop are O(log n); peeking is O(1). Store
    # (priority, counter, item) tuples so ties never compare the items.
    # nlargest/nsmallest beat sorting when k is much smaller than n.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: heapq ===")
    tasks = []
    for counter, (priority, name) in enumerate(
            [(3, "write docs"), (1, "fix outage"), (2, "review PR"),
             (1, "call customer")]):
        heapq.heappush(tasks, (priority, counter, name))
    print("smallest (peek)  :", tasks[0][2])
    while tasks:
        priority, _, name = heapq.heappop(tasks)
        print(f"    priority {priority}: {name}")
    totals = [o["total"] for o in ORDERS]
    print("nlargest(2)      :", heapq.nlargest(2, totals))
    print("nsmallest(2)     :", heapq.nsmallest(2, totals))
    print("merge sorted     :", list(heapq.merge([1, 4, 9], [2, 3, 10])))

    # -------------------------------------------------------------------------
    # STEP 8: bisect - Binary Search on Sorted Lists
    # O(log n) search for the insertion point that keeps a list sorted.
    # insort inserts at that point (the search is O(log n), but shifting
    # the list is still O(n)). Classic use: mapping scores to grades.
    # The key= parameter was added in Python 3.10.
    # -------------------------------------------------------------------------
    print("\n=== STEP 8: bisect ===")
    breakpoints, grades = [60, 70, 80, 90], "FDCBA"
    for score in (33, 60, 77, 95):
        grade = grades[bisect.bisect(breakpoints, score)]
        print(f"    score {score} -> grade {grade}")
    leaderboard = [10, 25, 40]
    bisect.insort(leaderboard, 30)
    print("insort keeps order:", leaderboard)
    index = bisect.bisect_left(leaderboard, 25)
    found = index < len(leaderboard) and leaderboard[index] == 25
    print("binary search 25 :", found, "at index", index)
    by_total_sorted = sorted(ORDERS, key=operator.itemgetter("total"))
    pos = bisect.bisect_left(by_total_sorted, 100,
                             key=operator.itemgetter("total"))
    print("orders >= 100    :", [o["id"] for o in by_total_sorted[pos:]])
    return 0


if __name__ == "__main__":
    sys.exit(main())
