#!/usr/bin/env python3
"""Tests of the comparison of the answers to the browser's questions."""
import contextlib
import io
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_lab import set_options                            # noqa: E402
from stock_queries import compare, main as queries, unnumbered   # noqa: E402


def main():
    results = []

    def check(name, got, want):
        results.append(got == want)
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)

    check("the number of the question goes, that of the part stays",
          unnumbered(["\\final\\\\queryid\\7.2"]), ["\\final\\\\queryid\\N.2"])
    stock = {"answers": {"empty": {"basic": ["a"], "rules": ["b"]}}}
    check("the same answers", compare(stock, stock), ([], 2))
    lines, held = compare(stock, {"answers": {"empty": {"basic": ["a"], "rules": ["c"]}}})
    check("one answer differs", (len(lines), held), (1, 2))
    lines, held = compare(stock, {"answers": {}})
    check("a state that was not asked is a difference", (len(lines), held), (2, 0))
    lines, held = compare({"answers": {}}, stock)
    check("one the original was not asked is one too", (len(lines), held), (2, 0))
    lines, held = compare(stock, {"answers": {"empty": {"basic": ["a"]}}})
    check("and a question left out", (len(lines), held), (1, 1))
    failed = {"one.log got in": False, **stock}
    lines, held = compare(failed, failed)
    check("a run whose player did not get in does not pass", len(lines), 2)
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "queries.json"), "w", encoding="utf-8") as f:
            json.dump({"answers": {}}, f)
        with contextlib.redirect_stdout(io.StringIO()):
            code = queries(["--compare", folder, folder])
    check("nothing held against nothing does not pass", code, 1)
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "options.cfg")
        with open(path, "wb") as f:
            f.write(b"A|1\r\nGame Name-M\x00y\x00\r\nPlayer Name-A\x00\r\n")
        set_options(path, {b"Game Name-": "Z\u00e9".encode("utf-16-le")})
        with open(path, "rb") as f:
            check("the game's name is written two bytes a letter, the rest stays", f.read(),
                  b"A|1\r\nGame Name-Z\x00\xe9\x00\r\nPlayer Name-A\x00\r\n")
        with open(path, "wb") as f:
            f.write(b"nothing of it\r\n")
        try:
            set_options(path, {b"Game Name-": b"Z\x00"})
            refused = False
        except ValueError:
            refused = True
        check("an options file without a game name is refused", refused, True)
        with open(path, "rb") as f:
            check("and left whole", f.read(), b"nothing of it\r\n")
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
