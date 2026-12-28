#!/usr/bin/env python3
"""Tests of the look for the server's answer to a connect: python tests/test_stock_seats.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_seats import answered                             # noqa: E402
from wire_view import decrypt                                # noqa: E402


def line(way, host, kind):
    plain = bytes([1, 1, kind, 6, 0, 0, 0, 2])
    return f"1.0\t{way}\t{host}:5000\t{decrypt(plain, sealing=True).hex()}\n"


def main():
    results = []

    def check(name, ok):
        results.append(ok)
        print("ok  " if ok else "FAIL", name)

    check("the answer to that client", answered([line("S>C", "127.0.0.2", 3)], "127.0.0.2"))
    check("not one to another", not answered([line("S>C", "127.0.0.1", 3)], "127.0.0.2"))
    check("nor the client's own connect",
          not answered([line("C>S", "127.0.0.2", 3)], "127.0.0.2"))
    check("nor a line half written", not answered(["1.0\tS>C"], "127.0.0.2"))
    check("nor one with no packet yet",
          not answered(["1.0\tS>C\t127.0.0.2:5000\t\n"], "127.0.0.2"))
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
