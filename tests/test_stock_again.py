#!/usr/bin/env python3
"""python tests/test_stock_again.py"""

import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_again import first_heard, let_in                 # noqa: E402

results = []
with tempfile.TemporaryDirectory() as d:
    path = os.path.join(d, "heard.tsv")
    for name, text, want in (
            ("the first thing the server said", "0.000\tC>S\t0\tr\t00\n"
             "1.500\tS>C\t0\tr\t20\n2.000\tS>C\t0\tr\t28\n", 1.5),
            ("only what the client said", "0.000\tC>S\t0\tr\t00\n", None),
            ("nothing", "", None)):
        with open(path, "w", encoding="ascii") as f:
            f.write(text)
        results.append((name, first_heard(path) == want))
    results.append(("no file", first_heard(path + ".gone") is None))
    for name, text, want in (
            ("the mission's settings", "1.500\tS>C\t0\tr\t28\n3.0\tS>C\t0\tr\t3508\n", True),
            ("heard, but not them", "1.500\tS>C\t0\tr\t28\n2.0\tS>C\t0\tr\t01\n", False),
            ("only said by the client", "1.500\tC>S\t0\tr\t35\n", False)):
        with open(path, "w", encoding="ascii") as f:
            f.write(text)
        results.append((name, let_in(path) is want))
    results.append(("no file, not in", let_in(path + ".gone") is False))
for name, ok in results:
    print("ok  " if ok else "FAIL", name)
good = sum(ok for _, ok in results)
print(f"{good}/{len(results)} passed")
sys.exit(0 if good == len(results) else 1)
