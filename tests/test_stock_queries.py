#!/usr/bin/env python3
"""Tests of the comparison of the answers to the browser's questions."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_queries import compare, unnumbered                # noqa: E402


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
    check("a state that was not asked is a difference", (len(lines), held), (2, 2))
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
