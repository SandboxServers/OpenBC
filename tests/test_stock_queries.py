#!/usr/bin/env python3
"""Tests of the comparison of the answers to the browser's questions."""
import contextlib
import io
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_queries import compare, main as queries, name_set, named, unnumbered   # noqa: E402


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
    options = b"A|1\r\nGame Name-M\x00y\x00\r\nPlayer Name-A\x00\r\n"
    check("the game's name is written two bytes a letter, the rest stays",
          name_set(options, "Z\u00e9"),
          b"A|1\r\nGame Name-Z\x00\xe9\x00\r\nPlayer Name-A\x00\r\n")
    with tempfile.TemporaryDirectory() as lab:
        os.mkdir(os.path.join(lab, "dedi"))
        path = os.path.join(lab, "dedi", "options.cfg")
        with open(path, "wb") as f:
            f.write(b"nothing of it\r\n")
        try:
            with named(lab, "Z"):
                pass
        except ValueError:
            pass
        with open(path, "rb") as f:
            check("an options file without a game name is left whole", f.read(),
                  b"nothing of it\r\n")
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
