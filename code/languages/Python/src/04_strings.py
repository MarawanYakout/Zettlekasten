"""
-----------------------------------------------------------------------------
04_strings.py - Text, f-strings, Slicing, Unicode and Bytes

Concept: A Python `str` is an immutable sequence of Unicode CODE POINTS.
         We cover literals and escapes, indexing and slicing, the most used
         string methods, f-strings with the format-specification
         mini-language, and the boundary between text (str) and raw
         data (bytes) that every file, socket and API crosses.
Use Case: Parsing input, building reports, handling names in any human
          language, and avoiding the classic "UnicodeDecodeError".
-----------------------------------------------------------------------------
"""

import sys
import unicodedata  # names and normalization of Unicode characters


def main():
    # -------------------------------------------------------------------------
    # STEP 1: String Literals
    # Single and double quotes are identical; pick one and be consistent
    # (PEP 8 does not choose; tools like `black` choose double).
    # Backslash starts an ESCAPE: \n newline, \t tab, \\ backslash,
    # \' quote, \u00e9 a Unicode code point by number.
    # A RAW string r"..." keeps backslashes literally - essential for
    # regular expressions and Windows paths.
    # Triple quotes span multiple lines.
    # Industrial Note: an unknown escape like "\d" is a SyntaxWarning since
    # 3.12 and will become an error. Use r"\d" for regex patterns.
    # -------------------------------------------------------------------------
    print("=== STEP 1: literals and escapes ===")
    print('single', "double", "it's easy", 'say "hi"')
    print("tab:\t| newline escape shown via repr:", repr("a\nb"))
    print("unicode escape \\u00e9 ->", "\u00e9")
    print("raw string r'C:\\new\\table' ->", r"C:\new\table")
    poem = """Roses are red,
    violets are blue."""            # the indentation is PART of the text
    print(poem)
    # Adjacent literals are joined at compile time - nice for long lines.
    message = ("This sentence is split "
               "across two source lines.")
    print(message)

    # -------------------------------------------------------------------------
    # STEP 2: Indexing and Slicing
    # Strings are SEQUENCES: s[i] gives one character (a str of length 1;
    # Python has no separate char type). Indices start at 0. Negative
    # indices count from the end: s[-1] is the last character.
    # Slicing s[start:stop:step] returns a NEW string from start up to but
    # NOT including stop. Omitted parts default to "the whole way".
    # Slices never raise IndexError; they clamp to the valid range.
    #
    #      P   y   t   h   o   n
    #      0   1   2   3   4   5      <- positive index
    #     -6  -5  -4  -3  -2  -1      <- negative index
    # -------------------------------------------------------------------------
    print("\n=== STEP 2: indexing and slicing ===")
    word = "Python"
    print("word[0], word[-1] :", word[0], word[-1])
    print("word[1:4]         :", word[1:4])     # 'yth'
    print("word[:2], word[2:]:", word[:2], word[2:])  # split point at 2
    print("word[::2]         :", word[::2])     # every second char
    print("word[::-1]        :", word[::-1])    # reversed copy
    print("word[2:100]       :", word[2:100])   # clamped, no error
    try:
        word[100]
    except IndexError as error:
        print("word[100] raises  :", error)
    try:
        word[0] = "J"                           # immutable!
    except TypeError as error:
        print("word[0] = 'J' raises:", error)
    print("build a new one instead:", "J" + word[1:])

    # -------------------------------------------------------------------------
    # STEP 3: Common Methods
    # Methods never modify the string (it is immutable); they RETURN a new
    # one. Forgetting to use the return value is a common beginner bug:
    #     name.upper()        # result thrown away, name unchanged
    #     name = name.upper() # correct
    # -------------------------------------------------------------------------
    print("\n=== STEP 3: methods ===")
    raw = "   Alice,Bob,,Charlie  \n"
    cleaned = raw.strip()                    # remove surrounding whitespace
    print("strip()       :", repr(cleaned))
    parts = cleaned.split(",")               # split on a separator
    print("split(',')    :", parts)          # note the empty string
    print("filter empties:", [p for p in parts if p])
    print("' a  b '.split() (any whitespace, no empties):", " a  b ".split())
    print("' + '.join(...)  :", " + ".join(["1", "2", "3"]))
    print("replace       :", "2024-01-31".replace("-", "/"))
    print("upper/lower/title:", "hello world".upper(),
          "HeLLo".lower(), "hello world".title())
    print("startswith/endswith:", "report.pdf".endswith((".pdf", ".doc")))
    print("find (-1 if absent) :", "banana".find("na"), "banana".find("x"))
    print("count               :", "banana".count("a"))
    print("partition           :", "key=value=x".partition("="))
    print("removeprefix (3.9+) :", "v1.2.3".removeprefix("v"))
    print("isdigit / isalpha   :", "123".isdigit(), "abc".isalpha())
    print("zfill / center      :", "7".zfill(3), "|" + "hi".center(8) + "|")
    # casefold() is a stronger lower() for case-INSENSITIVE comparison.
    # The German sharp s 'ß' lower-cases to itself but casefolds to 'ss'.
    print("'Straße'.lower() == 'STRASSE'.lower()  :",
          "Straße".lower() == "STRASSE".lower())
    print("'Straße'.casefold() == 'STRASSE'.casefold():",
          "Straße".casefold() == "STRASSE".casefold())

    # -------------------------------------------------------------------------
    # STEP 4: f-strings and the Format Specification Mini-Language
    # f"...{expression}..." evaluates the expression and inserts str() of
    # it. After a colon you add a FORMAT SPEC:
    #     [[fill]align][sign][#][0][width][,|_][.precision][type]
    #   align: < left, > right, ^ center, = pad after sign
    #   type : d int, f fixed-point, e scientific, % percent,
    #          b binary, o octal, x hex, s string
    # Conversions: !r uses repr(), !s uses str(), !a uses ascii().
    # The `=` specifier (3.8+) prints "expr=value" - perfect for debugging.
    # Industrial Note: for logging use %-style lazy formatting instead
    # (logger.info("x=%s", x)) so the string is only built if the message
    # is actually emitted (lesson 18).
    # -------------------------------------------------------------------------
    print("\n=== STEP 4: f-strings ===")
    name, balance, ratio, count = "Ada", 1234567.891, 0.4567, 42
    print(f"Hello {name}, 2 + 3 = {2 + 3}, upper: {name.upper()}")
    print(f"thousands + 2 decimals : {balance:,.2f}")
    print(f"underscore grouping    : {1000000:_}")
    print(f"percent                : {ratio:.1%}")
    print(f"scientific             : {balance:.3e}")
    print(f"right-align width 10   : [{count:>10}]")
    print(f"left-align, fill with *: [{name:*<10}]")
    print(f"center                 : [{name:^10}]")
    print(f"zero-padded            : {count:05d}")
    print(f"always show sign       : {count:+d} {-count:+d}")
    print(f"binary/octal/hex       : {count:b} {count:o} {count:x} {count:#x}")
    print(f"repr conversion        : {name!r}")
    print(f"self-documenting       : {count=}, {ratio * 100 = :.1f}")
    width = 12
    print(f"nested width           : [{name:>{width}}]")
    # Older styles you will meet in existing code:
    print("str.format()           : {} is {:.1f}".format(name, 3.14159))
    print("%%-formatting           : %s has %d items" % (name, count))
    # A little table - format specs make aligned reports trivial.
    rows = [("apples", 3, 0.5), ("watermelon", 1, 3.25), ("figs", 12, 0.2)]
    print(f"{'item':<12}{'qty':>5}{'price':>8}")
    for item, qty, price in rows:
        print(f"{item:<12}{qty:>5}{price:>8.2f}")

    # -------------------------------------------------------------------------
    # STEP 5: Unicode - Characters Are Code Points
    # Unicode assigns every character a number (code point). ord() goes
    # from character to number, chr() goes back. len() counts code points,
    # NOT bytes and NOT what a human would call "letters": 'é' can be one
    # code point (U+00E9) or two ('e' + combining accent U+0301). They look
    # identical but compare unequal until NORMALIZED.
    # Industrial Note: normalize user input (NFC is the common choice)
    # before comparing or storing usernames, search keys, etc.
    # -------------------------------------------------------------------------
    print("\n=== STEP 5: Unicode ===")
    print("ord('A') =", ord("A"), "| chr(9731) =", chr(9731),
          "| ord('€') =", hex(ord("€")))
    print("name of '€':", unicodedata.name("€"))
    composed = "caf\u00e9"            # é as ONE code point
    decomposed = "cafe\u0301"         # e + COMBINING ACUTE ACCENT
    print("composed, decomposed  :", composed, decomposed)
    print("lengths               :", len(composed), len(decomposed))
    print("equal?                :", composed == decomposed)
    nfc = unicodedata.normalize("NFC", decomposed)
    print("equal after NFC?      :", composed == nfc)
    print("emoji length len('👍') :", len("👍"), "(one code point)")

    # -------------------------------------------------------------------------
    # STEP 6: str vs bytes - Text vs Raw Data
    # Computers store and transmit BYTES (numbers 0-255). Text must be
    # ENCODED into bytes (str.encode) and DECODED back (bytes.decode)
    # using an ENCODING - nearly always UTF-8 today. UTF-8 uses 1 byte for
    # ASCII, 2-4 bytes for everything else.
    # The rule of thumb is the "Unicode sandwich": decode bytes to str as
    # early as possible (on input), work with str inside your program,
    # encode back to bytes as late as possible (on output).
    # Industrial Note: always pass encoding="utf-8" when opening text files.
    # The default depends on the OS locale (Windows often uses cp1252), so
    # code that works on Linux can corrupt data on Windows.
    # -------------------------------------------------------------------------
    print("\n=== STEP 6: str vs bytes ===")
    text = "naïve €"
    data = text.encode("utf-8")
    print("text            :", text, "| len =", len(text))
    print("utf-8 bytes     :", data, "| len =", len(data))
    print("each byte value :", list(data))
    print("decoded back    :", data.decode("utf-8"))
    print("latin-1 cannot encode '€':", end=" ")
    try:
        text.encode("latin-1")
    except UnicodeEncodeError as error:
        print("UnicodeEncodeError at position", error.start)
    broken = b"caf\xe9"                # latin-1 bytes, NOT valid UTF-8
    try:
        broken.decode("utf-8")
    except UnicodeDecodeError as error:
        print("decoding wrong bytes ->", type(error).__name__)
    print("errors='replace' ->", broken.decode("utf-8", errors="replace"))
    print("right encoding   ->", broken.decode("latin-1"))
    # bytes literals hold only ASCII characters; indexing gives ints.
    print("b'ABC'[0] =", b"ABC"[0], "(an int, not a str)")
    # bytearray is the MUTABLE sibling of bytes - useful for buffers.
    buffer = bytearray(b"hello")
    buffer[0] = ord("J")
    print("bytearray edited:", bytes(buffer))

    # -------------------------------------------------------------------------
    # STEP 7: Performance Notes
    # Because strings are immutable, `s += piece` in a loop may copy the
    # whole string each time -> O(n^2) total work. CPython has an
    # optimization that sometimes avoids it, but you cannot rely on it
    # (other interpreters such as PyPy do not have it).
    # Industrial Note: collect pieces in a list and call "".join(pieces)
    # once - guaranteed linear time, and the idiom every reviewer expects.
    # -------------------------------------------------------------------------
    print("\n=== STEP 7: building strings efficiently ===")
    pieces = []
    for number in range(5):
        pieces.append(f"item{number}")
    print(", ".join(pieces))
    # Identical short strings that look like identifiers are often
    # "interned" (stored once). sys.intern() forces it, which can save
    # memory and speed up dict lookups for millions of repeated keys.
    key_a = sys.intern("".join(["user", "_id"]))
    key_b = sys.intern("user_id")
    print("interned strings share one object:", key_a is key_b)
    return 0


if __name__ == "__main__":
    sys.exit(main())
