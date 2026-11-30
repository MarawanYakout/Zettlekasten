# Python Cheat Sheet (Python 3.10+)

A compact reference for the curriculum in `src/`. Lesson numbers in brackets point to the file that explains each topic in depth.

## Built-in Types [02, 06]

| Type | Example literal | Mutable | Hashable (usable as dict key / set item) |
| :--- | :--- | :---: | :---: |
| `int` | `42`, `0xFF`, `0b1010`, `1_000_000` | no | yes |
| `float` | `3.14`, `1e-9`, `float("inf")` | no | yes |
| `complex` | `2 + 3j` | no | yes |
| `bool` | `True`, `False` (subclass of `int`) | no | yes |
| `NoneType` | `None` | no | yes |
| `str` | `"text"`, `'text'`, `"""multi-line"""`, `r"raw\n"`, `f"{x}"` | no | yes |
| `bytes` | `b"\x00\xff"` | no | yes |
| `bytearray` | `bytearray(b"abc")` | yes | no |
| `tuple` | `(1, 2)`, `(1,)`, `()` | no | yes, if all items are |
| `list` | `[1, 2, 3]`, `[]` | yes | no |
| `dict` | `{"a": 1}`, `{}` | yes | no |
| `set` | `{1, 2}`, `set()` (not `{}`) | yes | no |
| `frozenset` | `frozenset({1, 2})` | no | yes |
| `range` | `range(0, 10, 2)` | no | yes |

Falsy values: `False`, `None`, `0`, `0.0`, `0j`, `""`, `b""`, `[]`, `()`, `{}`, `set()`, `range(0)`. Everything else is truthy.

## String Methods [04]

| Method | Result |
| :--- | :--- |
| `s.strip()` / `lstrip()` / `rstrip()` | Remove surrounding whitespace (or given characters) |
| `s.split(sep=None, maxsplit=-1)` | List of parts; no `sep` means "any whitespace, no empty parts" |
| `sep.join(iterable)` | Join strings: `", ".join(["a", "b"])` gives `"a, b"` |
| `s.replace(old, new, count=-1)` | Replace occurrences |
| `s.find(sub)` / `s.index(sub)` | Position of `sub`; `find` returns `-1`, `index` raises `ValueError` |
| `s.count(sub)` | Number of non-overlapping occurrences |
| `s.startswith(x)` / `s.endswith(x)` | `x` may be a tuple of alternatives |
| `s.upper()` / `lower()` / `title()` / `casefold()` | Case conversion; `casefold()` for case-insensitive comparison |
| `s.partition(sep)` | `(before, sep, after)` split at the first `sep` |
| `s.removeprefix(p)` / `removesuffix(p)` | Remove a fixed prefix/suffix (3.9+) |
| `s.isdigit()` / `isalpha()` / `isalnum()` / `isspace()` | Character class tests |
| `s.zfill(n)` / `center(n)` / `ljust(n)` / `rjust(n)` | Padding |
| `s.encode("utf-8")` / `b.decode("utf-8")` | `str` to `bytes` and back |
| `s.splitlines()` | Split on any line ending |

## List, Dict and Set Methods [06]

| list | dict | set |
| :--- | :--- | :--- |
| `append(x)` | `d[k] = v` / `d[k]` | `add(x)` |
| `extend(iterable)` | `get(k, default)` | `discard(x)` (no error) / `remove(x)` |
| `insert(i, x)` | `setdefault(k, default)` | `pop()` (arbitrary item) |
| `pop()` / `pop(i)` | `pop(k[, default])` | `a \| b` union |
| `remove(x)` (first match) | `popitem()` (last inserted) | `a & b` intersection |
| `index(x)` / `count(x)` | `keys()` / `values()` / `items()` | `a - b` difference |
| `sort(key=, reverse=)` (returns `None`) | `update(other)` / `a \| b` (3.9+) | `a ^ b` symmetric difference |
| `reverse()` | `dict.fromkeys(keys, value)` | `a <= b` subset / `a >= b` superset |
| `copy()` / `clear()` | `copy()` / `clear()` | `copy()` / `clear()` |

Useful built-ins: `len`, `sorted`, `reversed`, `enumerate`, `zip`, `min`, `max`, `sum`, `any`, `all`, `map`, `filter`, `isinstance`, `type`, `id`, `repr`, `hash`, `iter`, `next`, `vars`, `dir`, `help`, `getattr`, `setattr`, `hasattr`, `round`, `abs`, `divmod`, `pow`.

## Slicing [04, 06]

```python
s = "Python"          # indices: P=0 y=1 t=2 h=3 o=4 n=5  (or -6 ... -1)
s[0]      # 'P'          first item
s[-1]     # 'n'          last item
s[1:4]    # 'yth'        start included, stop excluded
s[:2]     # 'Py'         from the beginning
s[2:]     # 'thon'       to the end
s[::2]    # 'Pto'        every second item
s[::-1]   # 'nohtyP'     reversed copy
s[:]      # 'Python'     shallow copy (for lists)
lst[1:3] = ["x"]         # slice assignment replaces a range (lists only)
del lst[::2]             # delete every second item
```

Slices never raise `IndexError`; they clamp to the valid range.

## Comprehensions and Unpacking [06, 13]

```python
[x * x for x in data]                       # list
[x for x in data if x > 0]                  # with a filter
["even" if x % 2 == 0 else "odd" for x in data]   # if/else goes BEFORE for
[(r, c) for r in range(3) for c in range(3)]      # nested: outer loop first
{k: v for k, v in pairs}                    # dict
{x % 3 for x in data}                       # set
(x * x for x in data)                       # generator (lazy)
sum(x * x for x in data)                    # generator as the only argument

a, b = b, a                                 # swap
first, *rest = [1, 2, 3]                    # star capture
merged = [*list_a, *list_b]                 # unpack into a literal
combined = {**defaults, **overrides}        # merge dicts (right side wins)
f(*args, **kwargs)                          # unpack into a call
```

## f-strings and the Format Specification [04]

Pattern: `f"{value!conversion:[[fill]align][sign][#][0][width][grouping][.precision][type]}"`

| Example | Output | Meaning |
| :--- | :--- | :--- |
| `f"{3.14159:.2f}"` | `3.14` | Fixed point, 2 decimals |
| `f"{1234567.8:,.2f}"` | `1,234,567.80` | Thousands separator |
| `f"{1000000:_}"` | `1_000_000` | Underscore separator |
| `f"{0.256:.1%}"` | `25.6%` | Percentage |
| `f"{12345.678:.2e}"` | `1.23e+04` | Scientific notation |
| `f"{42:>8}"` / `f"{42:<8}"` / `f"{42:^8}"` | `      42` / `42      ` / `   42   ` | Right / left / center in width 8 |
| `f"{'ab':*^6}"` | `**ab**` | Fill character `*` |
| `f"{7:03d}"` | `007` | Zero padding |
| `f"{5:+d}"` | `+5` | Always show the sign |
| `f"{255:b}"` / `f"{255:o}"` / `f"{255:x}"` / `f"{255:#x}"` | `11111111` / `377` / `ff` / `0xff` | Binary / octal / hex |
| `f"{name!r}"` | `'Ada'` | Use `repr()` |
| `f"{x=}"` | `x=42` | Self-documenting (3.8+) |
| `f"{value:>{width}}"` | | Nested replacement fields |

## Big-O Cost of Common Operations [06, 16]

`n` is the container size. "Amortized" means occasionally slower, constant on average.

| Operation | list | dict | set | collections.deque |
| :--- | :---: | :---: | :---: | :---: |
| Index / get by key `x[i]`, `d[k]` | O(1) | O(1) avg | n/a | O(1) at the ends, O(n) in the middle |
| Append / add at end | O(1) amortized | O(1) avg | O(1) avg | O(1) |
| Pop from end | O(1) | O(1) (`popitem`) | O(1) | O(1) |
| Insert / pop at front | O(n) | n/a | n/a | O(1) |
| Insert / delete in the middle | O(n) | O(1) avg (by key) | O(1) avg | O(n) |
| Membership `x in c` | O(n) | O(1) avg | O(1) avg | O(n) |
| Iterate over all | O(n) | O(n) | O(n) | O(n) |
| Sort | O(n log n) | n/a | n/a | n/a |
| `len(c)` | O(1) | O(1) | O(1) | O(1) |
| Copy | O(n) | O(n) | O(n) | O(n) |

Also: `heapq.heappush` / `heappop` O(log n), `heap[0]` O(1); `bisect.bisect` O(log n) but `bisect.insort` is O(n) because the list shifts; string concatenation in a loop can be O(n^2), so use `"".join(parts)`.

## Common Standard Library Modules [08]

| Module | Use it for |
| :--- | :--- |
| `pathlib`, `os`, `shutil`, `tempfile` | Paths, environment, copying/moving files, temporary files and directories |
| `sys` | Interpreter details: `argv`, `path`, `exit`, `stdout`, `version_info` |
| `json`, `csv`, `tomllib` (3.11+), `sqlite3` | Data formats and an embedded SQL database |
| `datetime`, `time`, `zoneinfo` | Dates, durations, clocks (`time.perf_counter` for timing), time zones |
| `math`, `statistics`, `decimal`, `fractions`, `random`, `secrets` | Numbers, money, randomness (`secrets` for security tokens) |
| `collections`, `heapq`, `bisect`, `itertools`, `functools`, `operator` | Data structures and functional tools |
| `re` | Regular expressions (always use raw strings `r"\d+"`) |
| `dataclasses`, `enum`, `typing`, `abc` | Modelling data and types |
| `logging`, `argparse`, `warnings` | Diagnostics and command-line interfaces |
| `unittest`, `doctest`, `unittest.mock` | Testing |
| `threading`, `multiprocessing`, `concurrent.futures`, `asyncio`, `queue`, `subprocess` | Concurrency and running other programs |
| `urllib.request`, `http.server`, `socket` | Networking basics |
| `contextlib`, `copy`, `textwrap`, `string`, `pprint` | Utilities |
| `pdb`, `cProfile`, `timeit`, `dis`, `inspect`, `traceback` | Debugging, profiling and introspection |

## Exceptions and Context Managers [09]

```python
try:
    risky()
except (ValueError, KeyError) as error:   # specific types first
    handle(error)
except Exception:
    log.exception("unexpected")           # logs the traceback
    raise                                 # re-raise the same exception
else:
    runs_only_if_no_exception()
finally:
    always_runs()

raise AppError("context") from original   # chain the root cause
with open(path, encoding="utf-8") as f:   # __enter__ / __exit__
    data = f.read()
```

## Common Pitfalls

| Pitfall | Wrong | Right |
| :--- | :--- | :--- |
| Mutable default argument [07] | `def f(items=[]):` | `def f(items=None): items = [] if items is None else items` |
| Identity vs equality [03] | `if x is 1000:` / `if name is "ana":` | `if x == 1000:`; keep `is` for `None`, `True`, `False` |
| Float comparison and money [02] | `0.1 + 0.2 == 0.3`, `price = 0.10` | `math.isclose(a, b)`, `Decimal("0.10")` |
| Aliasing [02, 06] | `b = a` then mutate `b` | `b = a.copy()` or `copy.deepcopy(a)` |
| Grid of lists [06] | `[[0] * 3] * 3` (three references to one row) | `[[0] * 3 for _ in range(3)]` |
| Modifying while iterating [05] | `for x in lst: lst.remove(x)` | `lst = [x for x in lst if keep(x)]` or iterate over `list(lst)` |
| Late-binding closures [07] | `[lambda: i for i in range(3)]` | `[lambda i=i: i for i in range(3)]` |
| Ignoring a return value [04, 06] | `s.upper()`; `lst = lst.sort()` | `s = s.upper()`; `lst.sort()` or `lst = sorted(lst)` |
| Assigning makes a local [07] | Reading a global, then assigning it in a function (`UnboundLocalError`) | Pass values in and return results, or declare `global` / `nonlocal` |
| Bare except [09] | `except:` (also catches Ctrl+C) | `except SpecificError:` |
| Default text encoding [04, 10] | `open(path)` | `open(path, encoding="utf-8")` |
| Exhausted iterator [13] | Looping twice over `map(...)`, a generator or a file | Convert to a `list` if you need several passes |
| `or` as a default [03] | `volume = volume or 50` (turns `0` into `50`) | `volume = 50 if volume is None else volume` |
| Set ordering [06] | Printing a set of strings and expecting a fixed order | `sorted(the_set)` |
| Shadowing modules and built-ins [07, 08] | A file named `random.py`; a variable named `list` or `str` | Choose unique names |
| Integer division [03] | Expecting `-7 // 2 == -3` | `//` floors: `-7 // 2 == -4`; use `int(a / b)` to truncate |
| CPU-bound threads [17] | Threads to speed up pure-Python number crunching | `ProcessPoolExecutor`, or a library that releases the GIL |
| Blocking the event loop [17] | `time.sleep()` / `requests.get()` inside `async def` | `await asyncio.sleep()`, async libraries, or `asyncio.to_thread()` |
