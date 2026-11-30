"""
-----------------------------------------------------------------------------
10_file_io.py - Files, Paths, CSV and JSON

Concept: Working with the file system: pathlib.Path for paths, open() with
         explicit modes and encodings, text vs binary files, reading large
         files line by line, buffering and flushing, CSV and JSON formats,
         and the atomic-write pattern. Everything happens inside a
         temporary directory that is deleted at the end.
Use Case: Configuration files, data exports, logs, reports - nearly every
          program reads or writes files, and subtle mistakes (wrong
          encoding, half-written files, Windows newlines) corrupt data.
-----------------------------------------------------------------------------
"""

import csv
import json
import os
import shutil
import struct           # pack numbers into raw bytes (binary formats)
import sys
import tempfile
from datetime import date
from pathlib import Path


def atomic_write_text(path, text):
    """Write `text` to `path` so readers never see a half-written file.

    We write to a temporary file in the SAME directory, flush it all the
    way to disk, then os.replace() it over the target. os.replace is atomic
    on POSIX and Windows when both paths are on the same file system: other
    processes see either the old file or the new one, never a mix.
    """
    temp_path = path.with_name(path.name + ".tmp")
    with open(temp_path, "w", encoding="utf-8") as handle:
        handle.write(text)
        handle.flush()               # Python buffer -> operating system
        os.fsync(handle.fileno())    # operating system cache -> the disk
    os.replace(temp_path, path)


def main():
    # tempfile.TemporaryDirectory creates a unique, private directory and
    # deletes it (with everything inside) when the with-block ends - even
    # if an exception happens. Tests and demos should never litter the
    # user's disk.
    with tempfile.TemporaryDirectory(prefix="lesson10-") as temp_name:
        base = Path(temp_name)

        # ---------------------------------------------------------------------
        # STEP 1: pathlib.Path - Paths as Objects
        # A Path knows how to join (`/` operator), split, and inspect itself
        # on every operating system (/ on Linux/macOS, \ on Windows).
        # Industrial Note: prefer pathlib over string concatenation and the
        # older os.path functions; it is clearer and handles separators.
        # ---------------------------------------------------------------------
        print("=== STEP 1: pathlib ===")
        report = base / "reports" / "2024" / "summary.final.txt"
        print("name     :", report.name)
        print("stem     :", report.stem)          # name without last suffix
        print("suffix   :", report.suffix, "| suffixes:", report.suffixes)
        print("parent   :", report.parent.relative_to(base))
        print("parts    :", report.relative_to(base).parts)
        print("exists?  :", report.exists())
        report.parent.mkdir(parents=True, exist_ok=True)  # like mkdir -p
        print("dir made :", report.parent.is_dir())
        print("renamed  :", report.with_suffix(".md").name)

        # ---------------------------------------------------------------------
        # STEP 2: open() Modes and Encodings
        #   "r" read (default)   "w" write (TRUNCATES!)   "a" append
        #   "x" create, fail if the file exists   "+" read and write
        #   "t" text (default)   "b" binary
        # TEXT mode decodes bytes to str using an ENCODING and translates
        # newlines; BINARY mode gives you raw bytes untouched.
        # Always use `with open(...)`: the file is closed even on errors.
        # An unclosed file leaks a file descriptor (a limited OS resource)
        # and may lose buffered data. (-X dev warns about it.)
        # Industrial Note: ALWAYS pass encoding="utf-8" in text mode. The
        # default comes from the OS locale and differs on Windows.
        # ---------------------------------------------------------------------
        print("\n=== STEP 2: writing and reading text ===")
        with open(report, "w", encoding="utf-8") as handle:
            handle.write("line 1: résumé\n")         # write() adds no newline
            print("line 2: via print(file=...)", file=handle)
            handle.writelines(["line 3\n", "line 4\n"])
        with open(report, "a", encoding="utf-8") as handle:
            handle.write("line 5: appended\n")
        with open(report, encoding="utf-8") as handle:
            content = handle.read()                   # whole file -> str
        print(content, end="")
        print("characters:", len(content), "| bytes on disk:",
              report.stat().st_size, "(é takes 2 bytes in UTF-8)")
        try:
            with open(report, "x", encoding="utf-8"):
                pass
        except FileExistsError:
            print("mode 'x' refused to overwrite an existing file")
        try:
            open(base / "missing.txt", encoding="utf-8")
        except FileNotFoundError as error:
            print("FileNotFoundError, errno =", error.errno)
        # Path has shortcuts for small files (they open and close for you).
        notes = base / "notes.txt"
        notes.write_text("quick note\n", encoding="utf-8")
        print("read_text():", repr(notes.read_text(encoding="utf-8")))

        # ---------------------------------------------------------------------
        # STEP 3: Reading Large Files Line by Line
        # A file object is an ITERATOR over lines. `for line in handle`
        # reads one buffered chunk at a time, so a 50 GB log uses only a few
        # kilobytes of memory. read() / readlines() load EVERYTHING at once.
        # ---------------------------------------------------------------------
        print("\n=== STEP 3: streaming lines ===")
        log = base / "server.log"
        log.write_text("".join(
            f"{'ERROR' if n % 4 == 0 else 'INFO'} request {n}\n"
            for n in range(1, 13)), encoding="utf-8")
        error_count = 0
        with open(log, encoding="utf-8") as handle:
            for line_number, line in enumerate(handle, start=1):
                if line.startswith("ERROR"):
                    error_count += 1
                    print(f"    line {line_number}: {line.rstrip()}")
        print("errors found:", error_count)
        # tell() / seek() move the file position (offsets in BYTES).
        with open(log, "rb") as handle:
            handle.seek(5)                      # skip the first 5 bytes
            print("after seek(5) read(7):", handle.read(7),
                  "| tell():", handle.tell())

        # ---------------------------------------------------------------------
        # STEP 4: Binary Files
        # Images, audio, compressed archives and network protocols are
        # bytes, not text. Open them with "b" and you get `bytes` objects.
        # struct converts numbers to/from fixed-size binary layouts - the
        # same little-endian layouts you used with `dd`/`dq` in Assembly.
        #   "<" little-endian, "I" unsigned 32-bit, "h" signed 16-bit,
        #   "d" 64-bit float
        # ---------------------------------------------------------------------
        print("\n=== STEP 4: binary data ===")
        record = struct.pack("<Ihd", 4096, -2, 3.5)
        print("packed bytes:", record.hex(" "), f"({len(record)} bytes)")
        blob = base / "record.bin"
        blob.write_bytes(record)
        print("unpacked    :", struct.unpack("<Ihd", blob.read_bytes()))
        with open(blob, "rb") as handle:
            magic = handle.read(4)
        print("first 4 bytes as int:", int.from_bytes(magic, "little"))

        # ---------------------------------------------------------------------
        # STEP 5: CSV - Comma-Separated Values
        # Never split CSV lines with str.split(","): quoted fields may
        # contain commas and newlines. The csv module handles quoting.
        # Open CSV files with newline="" so the csv module controls line
        # endings itself (otherwise Windows gets blank lines between rows).
        # ---------------------------------------------------------------------
        print("\n=== STEP 5: CSV ===")
        people_csv = base / "people.csv"
        rows = [
            {"name": "Ada Lovelace", "city": "London", "born": 1815},
            {"name": "Grace Hopper", "city": "New York, NY", "born": 1906},
        ]
        with open(people_csv, "w", encoding="utf-8", newline="") as handle:
            writer = csv.DictWriter(handle,
                                    fieldnames=["name", "city", "born"])
            writer.writeheader()
            writer.writerows(rows)
        print(people_csv.read_text(encoding="utf-8"), end="")
        with open(people_csv, encoding="utf-8", newline="") as handle:
            for row in csv.DictReader(handle):
                # Every CSV value comes back as a STRING - convert yourself.
                century = int(row["born"]) // 100 + 1
                print(f"    {row['name']} ({row['city']}) "
                      f"born in the {century}th century")

        # ---------------------------------------------------------------------
        # STEP 6: JSON - JavaScript Object Notation
        # The lingua franca of web APIs and config files. Mapping:
        #   dict <-> object, list <-> array, str <-> string,
        #   int/float <-> number, True/False <-> true/false, None <-> null
        # Tuples become arrays (and come back as LISTS); sets, dates and
        # Decimals are not supported unless you supply `default=`.
        # Industrial Note: json.loads of untrusted input is safe (it only
        # builds data). pickle is NOT safe: unpickling runs arbitrary code.
        # ---------------------------------------------------------------------
        print("\n=== STEP 6: JSON ===")
        settings = {"version": 2, "debug": False, "ports": (80, 443),
                    "owner": None, "since": date(2024, 1, 15)}

        def to_json_friendly(value):
            """Called by json for objects it does not know how to encode."""
            if isinstance(value, date):
                return value.isoformat()
            raise TypeError(f"cannot serialise {type(value).__name__}")

        config_file = base / "config.json"
        with open(config_file, "w", encoding="utf-8") as handle:
            json.dump(settings, handle, indent=2, sort_keys=True,
                      default=to_json_friendly)
        print(config_file.read_text(encoding="utf-8"))
        with open(config_file, encoding="utf-8") as handle:
            loaded = json.load(handle)
        print("ports came back as:", type(loaded["ports"]).__name__)
        print("date came back as :", type(loaded["since"]).__name__)
        print("round trip in one line:", json.loads(json.dumps([1, "a"])))
        try:
            json.dumps({"tags": {"a", "b"}})
        except TypeError as error:
            print("sets are rejected :", error)
        try:
            json.loads("{'single': 'quotes'}")
        except json.JSONDecodeError as error:
            print("invalid JSON      :", error.msg)

        # ---------------------------------------------------------------------
        # STEP 7: Atomic Writes, Copying and Listing
        # If a program crashes halfway through "w" mode, the file is left
        # truncated. Writing to a temporary file and renaming it (see
        # atomic_write_text above) is the standard protection.
        # ---------------------------------------------------------------------
        print("\n=== STEP 7: atomic write, copy, list ===")
        state = base / "state.json"
        atomic_write_text(state, json.dumps({"counter": 1}))
        atomic_write_text(state, json.dumps({"counter": 2}))
        print("state after two atomic writes:",
              state.read_text(encoding="utf-8"))
        backup = shutil.copy(state, base / "state.backup.json")
        print("copied to:", Path(backup).name)
        print("all .json files :", sorted(p.name for p in base.glob("*.json")))
        print("recursive *.txt :",
              sorted(str(p.relative_to(base)) for p in base.rglob("*.txt")))
        (base / "notes.txt").unlink()            # delete one file
        print("notes.txt deleted:", not (base / "notes.txt").exists())

    # The with-block is over: the whole directory tree is gone.
    print("\ntemporary directory cleaned up:", not base.exists())
    return 0


if __name__ == "__main__":
    sys.exit(main())
