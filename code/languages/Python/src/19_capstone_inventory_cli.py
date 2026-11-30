"""
-----------------------------------------------------------------------------
19_capstone_inventory_cli.py - Putting It All Together

Concept: A small but complete command-line inventory manager that combines
         the whole curriculum: dataclasses and enums (12), type hints (15),
         custom exceptions and context managers (09), JSON persistence with
         atomic writes (10), argparse subcommands, logging and unittest
         (18), a decorator-based command registry (14), generators (13),
         Counter/defaultdict/heapq (16), Decimal money (02) and f-string
         tables (04).
Use Case: The shape of countless real tools: parse arguments, load state,
          apply a validated change, save atomically, report, and return a
          meaningful exit code.
-----------------------------------------------------------------------------

Run the scripted demo (uses a temporary directory, leaves nothing behind):
    python3 src/19_capstone_inventory_cli.py

Or use it for real (creates/updates the JSON file you name):
    python3 src/19_capstone_inventory_cli.py --store stock.json add "Pen" \
        --qty 10 --price 1.20 --category office
    python3 src/19_capstone_inventory_cli.py --store stock.json list
    python3 src/19_capstone_inventory_cli.py --help
"""

from __future__ import annotations

import argparse
import contextlib
import heapq
import io
import json
import logging
import os
import sys
import tempfile
import unittest
from collections import Counter, defaultdict
from collections.abc import Callable, Iterator
from dataclasses import dataclass
from decimal import Decimal, InvalidOperation
from enum import Enum
from pathlib import Path
from typing import IO, Any

log = logging.getLogger("inventory")
CENT = Decimal("0.01")


# -----------------------------------------------------------------------------
# STEP 1: The Domain Model
# Pure data and rules, no printing and no file access. Code like this is the
# easiest to test and to reuse (a web API could wrap the same classes).
# -----------------------------------------------------------------------------
class Category(str, Enum):
    """A closed set of allowed values. Mixing in `str` makes members compare
    equal to their string values and serialize naturally to JSON."""
    ELECTRONICS = "electronics"
    OFFICE = "office"
    KITCHEN = "kitchen"
    OTHER = "other"


class InventoryError(Exception):
    """Base class: the CLI catches this one type and reports it nicely."""


class ItemNotFound(InventoryError):
    def __init__(self, sku: str) -> None:
        super().__init__(f"no item with SKU {sku!r}")


class ValidationError(InventoryError):
    """Raised when input breaks a business rule."""


@dataclass
class Item:
    sku: str
    name: str
    quantity: int
    price: Decimal
    category: Category

    def __post_init__(self) -> None:
        # Validate once, at construction: an invalid Item can never exist.
        if not self.name.strip():
            raise ValidationError("name must not be empty")
        if self.quantity < 0:
            raise ValidationError("quantity cannot be negative")
        if self.price < 0:
            raise ValidationError("price cannot be negative")
        self.price = self.price.quantize(CENT)       # normalise to cents

    @property
    def value(self) -> Decimal:
        return self.price * self.quantity

    def to_dict(self) -> dict[str, Any]:
        # Decimal is stored as a STRING so no precision is lost in JSON.
        return {"sku": self.sku, "name": self.name, "quantity": self.quantity,
                "price": str(self.price), "category": self.category.value}

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> Item:
        try:
            return cls(sku=data["sku"], name=data["name"],
                       quantity=int(data["quantity"]),
                       price=Decimal(data["price"]),
                       category=Category(data["category"]))
        except (KeyError, ValueError, InvalidOperation) as error:
            raise ValidationError(f"corrupt record {data!r}") from error


class Inventory:
    """A collection of items keyed by SKU, with all the business rules."""

    def __init__(self, items: list[Item] | None = None) -> None:
        self._items: dict[str, Item] = {item.sku: item for item in items or []}

    def __len__(self) -> int:
        return len(self._items)

    def __iter__(self) -> Iterator[Item]:
        return iter(self._items.values())

    def get(self, sku: str) -> Item:
        try:
            return self._items[sku.upper()]
        except KeyError:
            raise ItemNotFound(sku) from None     # hide the internal KeyError

    def _next_sku(self, category: Category) -> str:
        prefix = category.value[:2].upper()
        used = [int(sku.split("-")[1]) for sku in self._items
                if sku.startswith(prefix + "-")]
        return f"{prefix}-{max(used, default=0) + 1:03d}"

    def add(self, name: str, quantity: int, price: Decimal,
            category: Category) -> Item:
        if quantity < 1:
            raise ValidationError("quantity must be at least 1")
        item = Item(self._next_sku(category), name.strip(), quantity, price,
                    category)
        self._items[item.sku] = item
        log.debug("created %s", item)
        return item

    def remove(self, sku: str, quantity: int) -> Item:
        item = self.get(sku)
        if quantity > item.quantity:
            raise ValidationError(f"cannot remove {quantity} x {item.sku}: "
                                  f"only {item.quantity} in stock")
        item.quantity -= quantity
        return item

    def restock(self, sku: str, quantity: int) -> Item:
        if quantity < 1:
            raise ValidationError("restock quantity must be at least 1")
        item = self.get(sku)
        item.quantity += quantity
        return item

    def delete(self, sku: str) -> Item:
        return self._items.pop(self.get(sku).sku)

    def search(self, term: str) -> Iterator[Item]:
        """Lazily yield items whose name contains `term` (case-insensitive)."""
        needle = term.casefold()
        return (item for item in self if needle in item.name.casefold())

    def low_stock(self, threshold: int) -> Iterator[Item]:
        yield from (item for item in self if item.quantity <= threshold)

    def total_value(self) -> Decimal:
        return sum((item.value for item in self), Decimal("0"))


# -----------------------------------------------------------------------------
# STEP 2: Persistence
# A context manager gives "transaction" semantics: load on entry, save ONLY
# if the block finished without an exception, so a failed command can
# never leave a half-modified file behind. The save itself is atomic.
# -----------------------------------------------------------------------------
class JsonStore:
    def __init__(self, path: Path) -> None:
        self.path = path

    def load(self) -> Inventory:
        if not self.path.exists():
            log.debug("no store yet at %s, starting empty", self.path.name)
            return Inventory()
        try:
            with open(self.path, encoding="utf-8") as handle:
                records = json.load(handle)
        except json.JSONDecodeError as error:
            raise InventoryError(f"{self.path.name} is not valid JSON "
                                 f"(line {error.lineno})") from error
        log.debug("loaded %d items from %s", len(records), self.path.name)
        return Inventory([Item.from_dict(record) for record in records])

    def save(self, inventory: Inventory) -> None:
        data = [item.to_dict() for item in inventory]
        self.path.parent.mkdir(parents=True, exist_ok=True)
        # mkstemp creates a uniquely named file in the SAME directory, so
        # os.replace() is an atomic rename on the same file system.
        fd, temp_name = tempfile.mkstemp(dir=self.path.parent, suffix=".tmp")
        try:
            with os.fdopen(fd, "w", encoding="utf-8") as handle:
                json.dump(data, handle, indent=2)
            os.replace(temp_name, self.path)
        except BaseException:
            os.unlink(temp_name)          # never leave temp files around
            raise
        log.debug("saved %d items to %s", len(data), self.path.name)

    @contextlib.contextmanager
    def transaction(self, write: bool = True) -> Iterator[Inventory]:
        inventory = self.load()
        yield inventory                   # an exception here skips saving
        if write:
            self.save(inventory)


# -----------------------------------------------------------------------------
# STEP 3: Commands, Registered by a Decorator
# Each command receives the inventory and parsed arguments and RETURNS the
# lines to print, which keeps commands easy to test. `mutates` tells the
# dispatcher whether the store must be saved afterwards.
# -----------------------------------------------------------------------------
CommandFunc = Callable[[Inventory, argparse.Namespace], list[str]]
COMMANDS: dict[str, tuple[CommandFunc, bool]] = {}


def command(name: str, *, mutates: bool) -> Callable[[CommandFunc],
                                                      CommandFunc]:
    def register(func: CommandFunc) -> CommandFunc:
        COMMANDS[name] = (func, mutates)
        return func
    return register


def format_table(items: list[Item]) -> list[str]:
    if not items:
        return ["(no items)"]
    header = (f"{'SKU':<8}{'NAME':<22}{'QTY':>5}{'PRICE':>9}{'VALUE':>10}"
              f"  CATEGORY")
    rows = [f"{i.sku:<8}{i.name[:21]:<22}{i.quantity:>5}{i.price:>9}"
            f"{i.value:>10.2f}  {i.category.value}" for i in items]
    return [header, "-" * len(header), *rows]


@command("add", mutates=True)
def cmd_add(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    item = inventory.add(args.name, args.qty, args.price,
                         Category(args.category))
    return [f"added {item.sku} {item.name!r} (qty {item.quantity})"]


@command("remove", mutates=True)
def cmd_remove(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    item = inventory.remove(args.sku, args.qty)
    return [f"removed {args.qty} x {item.sku}, {item.quantity} left"]


@command("restock", mutates=True)
def cmd_restock(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    item = inventory.restock(args.sku, args.qty)
    return [f"restocked {item.sku}, now {item.quantity}"]


@command("delete", mutates=True)
def cmd_delete(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    item = inventory.delete(args.sku)
    return [f"deleted {item.sku} {item.name!r}"]


@command("list", mutates=False)
def cmd_list(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    items = [i for i in inventory
             if args.category is None or i.category.value == args.category]
    sort_keys: dict[str, Callable[[Item], Any]] = {
        "name": lambda i: i.name.casefold(),
        "qty": lambda i: i.quantity,
        "value": lambda i: i.value,
    }
    items.sort(key=sort_keys[args.sort], reverse=args.sort != "name")
    return format_table(items)


@command("search", mutates=False)
def cmd_search(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    log.debug("searching for %r", args.term)
    return format_table(list(inventory.search(args.term)))


@command("low", mutates=False)
def cmd_low(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    low = sorted(inventory.low_stock(args.threshold), key=lambda i: i.quantity)
    return [f"items with quantity <= {args.threshold}:", *format_table(low)]


@command("report", mutates=False)
def cmd_report(inventory: Inventory, args: argparse.Namespace) -> list[str]:
    if not len(inventory):
        return ["(no items)"]
    by_category: defaultdict[str, Decimal] = defaultdict(Decimal)
    for item in inventory:
        by_category[item.category.value] += item.value
    counts = Counter(item.category.value for item in inventory)
    top = heapq.nlargest(3, inventory, key=lambda i: i.value)
    lines = [f"items: {len(inventory)}, units: "
             f"{sum(i.quantity for i in inventory)}, "
             f"total value: {inventory.total_value():,.2f}",
             "value by category:"]
    for name, value in sorted(by_category.items(), key=lambda kv: -kv[1]):
        share = value / inventory.total_value()
        plural = "" if counts[name] == 1 else "s"
        lines.append(f"  {name:<12}{value:>10,.2f}  {share:>6.1%}  "
                     f"({counts[name]} item{plural})")
    lines.append("top items by value: " + ", ".join(
        f"{i.sku} ({i.value:.2f})" for i in top))
    return lines


# -----------------------------------------------------------------------------
# STEP 4: The Command-Line Layer
# main(argv) -> exit code. Nothing above this line knows about sys.argv,
# stdout or exit codes, which is what makes it reusable and testable.
# -----------------------------------------------------------------------------
def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="inventory", description="A tiny JSON-backed inventory manager.")
    parser.add_argument("--store", type=Path, default=Path("inventory.json"),
                        help="JSON file holding the data")
    parser.add_argument("-v", "--verbose", action="store_true",
                        help="show debug logging")
    sub = parser.add_subparsers(dest="command", required=True)
    add = sub.add_parser("add", help="add a new item")
    add.add_argument("name")
    add.add_argument("--qty", type=int, required=True)
    add.add_argument("--price", type=Decimal, required=True)
    add.add_argument("--category", choices=[c.value for c in Category],
                     default=Category.OTHER.value)
    for name in ("remove", "restock"):
        change = sub.add_parser(name, help=f"{name} units of an item")
        change.add_argument("sku")
        change.add_argument("--qty", type=int, default=1)
    sub.add_parser("delete", help="delete an item").add_argument("sku")
    listing = sub.add_parser("list", help="list items")
    listing.add_argument("--sort", choices=["name", "qty", "value"],
                         default="name")
    listing.add_argument("--category", choices=[c.value for c in Category])
    sub.add_parser("search", help="search by name").add_argument("term")
    low = sub.add_parser("low", help="items running out")
    low.add_argument("--threshold", type=int, default=5)
    sub.add_parser("report", help="summary statistics")
    return parser


def configure_logging(verbose: bool, stream: IO[str]) -> None:
    log.handlers.clear()                  # main() may run many times (demo)
    handler = logging.StreamHandler(stream)
    handler.setFormatter(logging.Formatter("  [%(levelname)s] %(message)s"))
    log.addHandler(handler)
    log.setLevel(logging.DEBUG if verbose else logging.WARNING)
    log.propagate = False


def main(argv: list[str] | None = None, *, out: IO[str] | None = None,
         err: IO[str] | None = None) -> int:
    # Defaults are resolved at CALL time, not at def time, so redirections
    # of sys.stdout/sys.stderr (tests, the demo) are respected.
    out = sys.stdout if out is None else out
    err = sys.stderr if err is None else err
    argv = sys.argv[1:] if argv is None else argv
    if not argv:
        return run_demo()
    try:
        args = build_parser().parse_args(argv)
    except SystemExit as exit_request:    # --help (0) or a usage error (2)
        return int(exit_request.code or 0)
    configure_logging(args.verbose, err)
    func, mutates = COMMANDS[args.command]
    try:
        with JsonStore(args.store).transaction(write=mutates) as inventory:
            lines = func(inventory, args)
    except InventoryError as error:
        print(f"error: {error}", file=err)
        return 1                          # nothing was saved
    except OSError as error:              # permissions, full disk, ...
        print(f"error: cannot use store: {error}", file=err)
        return 1
    for line in lines:
        print(line, file=out)
    return 0


# -----------------------------------------------------------------------------
# STEP 5: Scripted Demo and Self-Test
# -----------------------------------------------------------------------------
DEMO_SCRIPT = [
    ["add", "USB-C cable", "--qty", "25", "--price", "3.99",
     "--category", "electronics"],
    ["add", "Mechanical keyboard", "--qty", "4", "--price", "89",
     "--category", "electronics"],
    ["add", "Stapler", "--qty", "10", "--price", "7.50", "--category",
     "office"],
    ["add", "Espresso cups (set)", "--qty", "2", "--price", "19.90",
     "--category", "kitchen"],
    ["add", "Notebook A5", "--qty", "40", "--price", "2.25", "--category",
     "office"],
    ["list"],
    ["remove", "EL-001", "--qty", "5"],
    ["remove", "KI-001", "--qty", "5"],              # fails: not enough stock
    ["restock", "ki-001", "--qty", "6"],              # SKU case is ignored
    ["-v", "search", "NOTE"],                         # -v shows debug logs
    ["list", "--sort", "value", "--category", "office"],
    ["low", "--threshold", "5"],
    ["delete", "OF-001"],
    ["remove", "XX-999"],                             # fails: unknown SKU
    ["report"],
    ["list", "--sort", "price"],                      # usage error: exit 2
]


class InventoryTests(unittest.TestCase):
    def test_add_assigns_sequential_skus(self) -> None:
        inv = Inventory()
        first = inv.add("A", 1, Decimal("1"), Category.OFFICE)
        second = inv.add("B", 1, Decimal("1"), Category.OFFICE)
        self.assertEqual((first.sku, second.sku), ("OF-001", "OF-002"))

    def test_cannot_remove_more_than_stock(self) -> None:
        inv = Inventory()
        item = inv.add("A", 2, Decimal("1"), Category.OTHER)
        with self.assertRaises(ValidationError):
            inv.remove(item.sku, 3)
        self.assertEqual(item.quantity, 2)            # unchanged on failure

    def test_json_round_trip(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            store = JsonStore(Path(folder) / "inv.json")
            with store.transaction() as inv:
                inv.add("Lamp", 3, Decimal("12.5"), Category.OTHER)
            reloaded = store.load().get("OT-001")
            self.assertEqual(reloaded.price, Decimal("12.50"))

    def test_failed_command_does_not_save(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "inv.json"
            silent = io.StringIO()
            main(["--store", str(path), "add", "X", "--qty", "1",
                  "--price", "1"], out=silent, err=silent)
            code = main(["--store", str(path), "remove", "OT-001",
                         "--qty", "9"], out=silent, err=silent)
            self.assertEqual(code, 1)
            self.assertEqual(JsonStore(path).load().get("OT-001").quantity, 1)

    def test_corrupt_record_is_reported(self) -> None:
        with self.assertRaises(ValidationError):
            Item.from_dict({"sku": "X", "name": "y"})


def run_demo() -> int:
    print("Scripted demo: each line below is one run of the CLI.\n")
    with tempfile.TemporaryDirectory(prefix="inventory-demo-") as folder:
        store = Path(folder) / "inventory.json"
        for argv in DEMO_SCRIPT:
            print("$ inventory " + " ".join(
                f'"{a}"' if " " in a else a for a in argv))
            # Send stderr (errors, logs, argparse usage) to stdout so the
            # transcript appears in order.
            with contextlib.redirect_stderr(sys.stdout):
                code = main(["--store", str(store), *argv],
                            out=sys.stdout, err=sys.stdout)
            print(f"[exit code {code}]\n")
        print("store file written by the demo:", store.name,
              f"({len(json.loads(store.read_text(encoding='utf-8')))} items)")
    print("temporary store deleted:", not store.exists())

    suite = unittest.TestLoader().loadTestsFromTestCase(InventoryTests)
    result = unittest.TextTestRunner(stream=io.StringIO()).run(suite)
    print(f"self-test: {result.testsRun} tests, "
          f"{'all passed' if result.wasSuccessful() else 'FAILURES'}")
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    sys.exit(main())
