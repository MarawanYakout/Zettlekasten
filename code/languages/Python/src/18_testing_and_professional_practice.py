"""
-----------------------------------------------------------------------------
18_testing_and_professional_practice.py - Tests, Logging, CLIs, Packaging

Concept: The habits that make code trustworthy and maintainable: doctest
         and unittest (with mocks), run programmatically inside this file;
         the logging module instead of print(); command-line interfaces
         with argparse; warnings; and how a real project is laid out and
         described by pyproject.toml.
Use Case: Everything you ship to colleagues or customers. Tests let you
          change code without fear, logs let you debug production, a
          proper CLI and package let others install and run your work.
-----------------------------------------------------------------------------

In a real project the tests live in tests/ and you run them from a shell:
    python3 -m unittest discover -s tests -v     (standard library)
    python3 -m pytest                            (pytest: the de facto
                                                  standard, third-party)
    python3 -m doctest -v src/module.py
"""

import argparse
import contextlib
import doctest
import io
import logging
import re
import sys
import unittest
import warnings
from decimal import Decimal
from unittest import mock


# =============================================================================
# CODE UNDER TEST
# =============================================================================
def slugify(title):
    """Turn a title into a URL-friendly slug.

    Examples in a docstring double as tests (doctest runs them):

    >>> slugify("Hello, World!")
    'hello-world'
    >>> slugify("  Python   3.10 is here ")
    'python-3-10-is-here'
    >>> slugify("!!!")
    Traceback (most recent call last):
        ...
    ValueError: title must contain letters or digits
    """
    words = re.findall(r"[a-z0-9]+", title.lower())
    if not words:
        raise ValueError("title must contain letters or digits")
    return "-".join(words)


def parse_price(text):
    """Parse a price such as '12.50 EUR' or '$3' into a Decimal.

    >>> parse_price("12.50 EUR")
    Decimal('12.50')
    >>> parse_price("$3")
    Decimal('3')
    """
    match = re.search(r"\d+(?:\.\d+)?", text)
    if match is None:
        raise ValueError(f"no number in {text!r}")
    return Decimal(match.group())


def current_year():
    """Something that changes over time - tests must replace (mock) it."""
    import datetime
    return datetime.date.today().year


def copyright_line(owner):
    return f"(c) {current_year()} {owner}"


class Cart:
    """A shopping cart. The tax service is INJECTED (passed in) instead of
    created inside, so tests can substitute a fake: "dependency injection"."""

    def __init__(self, tax_service):
        self._tax_service = tax_service
        self._lines = {}

    def add(self, name, price, quantity=1):
        if quantity < 1:
            raise ValueError("quantity must be at least 1")
        _, old_quantity = self._lines.get(name, (price, 0))
        self._lines[name] = (price, old_quantity + quantity)

    def subtotal(self):
        return sum((p * q for p, q in self._lines.values()), Decimal("0"))

    def total(self, country):
        rate = self._tax_service.rate_for(country)   # an external call
        return (self.subtotal() * (1 + rate)).quantize(Decimal("0.01"))


def old_api():
    """A function scheduled for removal: it emits a DeprecationWarning."""
    warnings.warn("old_api() is deprecated; use slugify()",
                  DeprecationWarning, stacklevel=2)
    return "still works"


# =============================================================================
# TESTS (unittest)
# A test case is a class inheriting unittest.TestCase. Every method whose
# name starts with `test` is one test. Each test should check ONE behaviour,
# be independent of the others, and be fast and deterministic.
# Structure every test as Arrange -> Act -> Assert.
# =============================================================================
class TestSlugify(unittest.TestCase):
    def test_basic_title(self):
        self.assertEqual(slugify("Hello, World!"), "hello-world")

    def test_many_inputs(self):
        cases = {"A  B": "a-b", "x_y": "x-y", "Café 2": "caf-2"}
        for given, expected in cases.items():
            with self.subTest(given=given):      # reports each case alone
                self.assertEqual(slugify(given), expected)

    def test_rejects_symbols_only(self):
        with self.assertRaises(ValueError) as context:
            slugify("???")
        self.assertIn("letters or digits", str(context.exception))


class TestCart(unittest.TestCase):
    def setUp(self):
        # Runs before EACH test: a fresh fixture, so tests cannot leak
        # state into each other. tearDown() would run after each test.
        self.tax = mock.Mock()                    # a fake tax service
        self.tax.rate_for.return_value = Decimal("0.19")
        self.cart = Cart(self.tax)

    def test_subtotal_sums_quantities(self):
        self.cart.add("pen", Decimal("1.50"), quantity=2)
        self.cart.add("pen", Decimal("1.50"))
        self.assertEqual(self.cart.subtotal(), Decimal("4.50"))

    def test_total_uses_tax_service(self):
        self.cart.add("book", Decimal("10.00"))
        self.assertEqual(self.cart.total("DE"), Decimal("11.90"))
        # A Mock records every call, so we can verify the interaction.
        self.tax.rate_for.assert_called_once_with("DE")

    def test_invalid_quantity(self):
        with self.assertRaises(ValueError):
            self.cart.add("pen", Decimal("1"), quantity=0)

    def test_copyright_with_patched_clock(self):
        # patch.object temporarily replaces an attribute and restores it
        # afterwards - even if the test fails.
        module = sys.modules[__name__]
        with mock.patch.object(module, "current_year", return_value=1999):
            self.assertEqual(copyright_line("ACME"), "(c) 1999 ACME")

    def test_deprecation_warning(self):
        with self.assertWarns(DeprecationWarning):
            old_api()

    @unittest.expectedFailure
    def test_known_bug(self):
        # Documents a known bug without breaking the build. When someone
        # fixes it, this "unexpected success" tells them to update the test.
        self.assertEqual(slugify("C++"), "c-plus-plus")

    @unittest.skipIf(sys.platform == "win32", "POSIX-only behaviour")
    def test_platform_specific(self):
        self.assertTrue(True)


class OneLineFormatter(logging.Formatter):
    """Log aggregators prefer one line per event: squash tracebacks."""

    def formatException(self, exc_info):
        # Called to render exc_info; the default returns the full traceback.
        exc_type, exc_value, _ = exc_info
        return f"{exc_type.__name__}: {exc_value}"

    def format(self, record):
        # The base class appends "\n" + exception text; keep it on one line.
        return super().format(record).replace("\n", " | ")


def build_parser():
    """Return the argument parser for an imaginary `inventory` tool."""
    parser = argparse.ArgumentParser(
        prog="inventory", description="Track stock from the command line.")
    parser.add_argument("-v", "--verbose", action="count", default=0,
                        help="more output (repeat: -vv)")
    subcommands = parser.add_subparsers(dest="command", required=True)
    add = subcommands.add_parser("add", help="add an item")
    add.add_argument("name", help="item name")
    add.add_argument("--qty", type=int, default=1, help="quantity")
    add.add_argument("--price", type=Decimal, default=Decimal("0"))
    listing = subcommands.add_parser("list", help="show items")
    listing.add_argument("--sort", choices=["name", "qty"], default="name")
    listing.add_argument("--json", action="store_true", help="JSON output")
    return parser


PYPROJECT_TOML = """
[build-system]
requires = ["setuptools>=69"]
build-backend = "setuptools.build_meta"

[project]
name = "inventory-cli"
version = "0.1.0"
description = "Track stock from the command line"
requires-python = ">=3.10"
dependencies = []

[project.optional-dependencies]
dev = ["pytest>=8", "mypy>=1.10", "ruff>=0.5"]

[project.scripts]
inventory = "inventory.cli:main"

[tool.ruff]
line-length = 88

[tool.mypy]
strict = true
"""

PROJECT_TREE = """\
inventory-cli/
|-- pyproject.toml      metadata, dependencies, tool settings
|-- README.md
|-- src/
|   `-- inventory/
|       |-- __init__.py
|       |-- __main__.py   makes `python -m inventory` work
|       |-- cli.py        argparse layer: main(argv) -> exit code
|       `-- store.py      business logic, no printing, easy to test
`-- tests/
    |-- test_cli.py
    `-- test_store.py"""


def main():
    # -------------------------------------------------------------------------
    # STEP 1: doctest - Examples That Are Also Tests
    # doctest scans docstrings for `>>>` lines, runs them, and compares the
    # output with the text below them. Great for keeping documentation
    # honest; too limited for complex test suites.
    # -------------------------------------------------------------------------
    print("=== STEP 1: doctest ===")
    doctest_result = doctest.testmod()       # tests this very module
    print(f"doctest: {doctest_result.attempted} examples, "
          f"{doctest_result.failed} failed")

    # -------------------------------------------------------------------------
    # STEP 2: unittest, Run Programmatically
    # Normally `python -m unittest` discovers and runs tests. Here we load
    # the TestCase classes ourselves and capture the report in a StringIO
    # so we can print it without the timing line (which differs per run).
    # Mocks replace slow, random or external dependencies (network, clock,
    # payment providers) with predictable fakes.
    # Industrial Note: tests run on every commit in CI. A flaky test (one
    # that sometimes fails) is a bug - fix it or delete it.
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: unittest ===")
    loader = unittest.TestLoader()
    suite = unittest.TestSuite()
    for case in (TestSlugify, TestCart):
        suite.addTests(loader.loadTestsFromTestCase(case))
    report = io.StringIO()
    result = unittest.TextTestRunner(stream=report, verbosity=2).run(suite)
    for line in report.getvalue().splitlines():
        if line.strip() and not line.startswith(("Ran ", "---")):
            print("   ", line)
    print(f"tests run: {result.testsRun}, failures: {len(result.failures)}, "
          f"errors: {len(result.errors)}, "
          f"expected failures: {len(result.expectedFailures)}, "
          f"success: {result.wasSuccessful()}")

    # -------------------------------------------------------------------------
    # STEP 3: logging Instead of print()
    # Loggers are named hierarchically ("app", "app.db"); records PROPAGATE
    # up to parent loggers' HANDLERS (where output goes) which use
    # FORMATTERS (how it looks). Levels filter noise:
    #   DEBUG < INFO < WARNING < ERROR < CRITICAL
    # Pass arguments separately - logger.info("user %s", name) - so the
    # string is only built if the record is actually emitted.
    # Industrial Note: libraries only call logging.getLogger(__name__) and
    # never configure handlers; the APPLICATION configures logging once at
    # start-up (logging.basicConfig or dictConfig). Real formats include
    # %(asctime)s - we omit it here so the output is identical every run.
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: logging ===")
    app_logger = logging.getLogger("app")
    handler = logging.StreamHandler(sys.stdout)
    handler.setFormatter(
        OneLineFormatter("    %(levelname)-8s %(name)-7s %(message)s"))
    app_logger.addHandler(handler)
    app_logger.setLevel(logging.INFO)          # DEBUG is filtered out
    app_logger.propagate = False               # do not also hit the root
    db_logger = logging.getLogger("app.db")    # child: propagates to "app"
    app_logger.debug("cache contents: %s", {"hidden": True})
    app_logger.info("server starting on port %d", 8080)
    db_logger.warning("slow query took %.1f s", 2.5)
    try:
        parse_price("free")
    except ValueError:
        app_logger.exception("could not parse price")   # adds exc_info
    app_logger.removeHandler(handler)

    # -------------------------------------------------------------------------
    # STEP 4: Command-Line Interfaces with argparse
    # argparse turns sys.argv into a Namespace, validates types and
    # choices, and generates --help. The professional pattern is
    #     def main(argv=None) -> int: args = parser.parse_args(argv) ...
    #     if __name__ == "__main__": sys.exit(main())
    # so tests can call main(["add", "x"]) directly - exactly what we do
    # here with hard-coded lists instead of the real command line.
    # Exit codes: 0 success, 1 general failure, 2 usage error (argparse).
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: argparse ===")
    parser = build_parser()
    for argv in (["-vv", "add", "apple", "--qty", "3", "--price", "0.40"],
                 ["list", "--sort", "qty", "--json"]):
        args = parser.parse_args(argv)
        print(f"    {' '.join(argv):<45} -> {vars(args)}")
    errors = io.StringIO()
    with contextlib.redirect_stderr(errors):
        try:
            parser.parse_args(["list", "--sort", "price"])
        except SystemExit as exit_signal:
            print("    invalid choice -> SystemExit code", exit_signal.code)
    print("    argparse said:", errors.getvalue().strip().splitlines()[-1])
    print("    usage line   :", parser.format_usage().strip())

    # -------------------------------------------------------------------------
    # STEP 5: Warnings
    # warnings.warn() signals "this works, but you should change it" (e.g.
    # deprecated APIs) without stopping the program. By default many are
    # hidden; `python -X dev` shows them and `-W error` turns them into
    # exceptions - a great setting for test suites.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: warnings ===")
    with warnings.catch_warnings(record=True) as caught:
        warnings.simplefilter("always")       # record, do not raise
        old_api()
    print("    captured:", caught[0].category.__name__, "-",
          caught[0].message)

    # -------------------------------------------------------------------------
    # STEP 6: Project Layout and pyproject.toml
    # The "src layout" keeps importable code under src/ so tests run
    # against the INSTALLED package, not files that happen to sit in the
    # current directory. pyproject.toml (PEP 517/518/621) is the single
    # standard file describing the project:
    #   [build-system]   which tool builds the wheel (setuptools, hatchling)
    #   [project]        name, version, Python requirement, dependencies
    #   [project.scripts] console commands created on install
    #   [tool.*]         settings for ruff, mypy, pytest...
    # Typical workflow:
    #   python -m venv .venv && source .venv/bin/activate
    #   python -m pip install -e ".[dev]"     editable install + dev tools
    #   ruff check . && ruff format .         lint and format
    #   mypy src                              type-check
    #   pytest                                test
    #   python -m build                       produce dist/*.whl to publish
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: project layout and pyproject.toml ===")
    print(PROJECT_TREE)
    try:
        import tomllib                       # standard library since 3.11
    except ModuleNotFoundError:
        print("tomllib needs Python 3.11+ (on 3.10: pip install tomli)")
    else:
        config = tomllib.loads(PYPROJECT_TOML)
        project = config["project"]
        print("parsed project :", project["name"], project["version"],
              "| requires-python", project["requires-python"])
        print("console script :", config["project"]["scripts"])
        print("dev extras     :", project["optional-dependencies"]["dev"])
    return 0 if result.wasSuccessful() and not doctest_result.failed else 1


if __name__ == "__main__":
    sys.exit(main())
