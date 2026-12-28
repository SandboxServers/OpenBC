#!/usr/bin/env python3
"""What the slow link lets through, by its seed: python tests/test_slow_link.py"""
import os
import random
import socket
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import slow_link  # noqa: E402


def through(ways="C>S", count=4000, **how):
    """(which of so many packets got through, how many came out), in turn by the ways."""
    link = slow_link.Link(0, 1, 0, 0, **how)
    try:
        got = []
        for i in range(count):
            before = link.passed
            link.later(None, b"x", None, ways.split()[i % len(ways.split())], None)
            got.append(link.passed - before)
        return got
    finally:
        link.front.close()


def arriving(cut):
    """How many of one packet, queued before the break, reach the other end."""
    other = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    other.bind(("127.0.0.1", 0))
    other.settimeout(0.5)
    link = slow_link.Link(0, 1, 0, 0)
    try:
        link.later(link.front, b"x", other.getsockname(), "S>C", None)
        link.cut = cut
        link.deliver()
        try:
            other.recvfrom(10)
            return 1
        except socket.timeout:
            return 0
    finally:
        link.front.close()
        other.close()


def main():
    results = []

    def check(name, ok):
        results.append(ok)
        print("ok  " if ok else "FAIL", name)

    one = random.Random(1)
    want = []
    for _ in range(100):                # as before there were directions: one for both
        lost = one.random() < 0.1
        want.append(0 if lost else 1)
        if not lost:
            one.uniform(0, 0)
    check("seed 1 is the control runs had before", through("C>S S>C", 100, lose=0.1) == want)
    check("the same seed, the same losses",
          through(seed=(101, 201), lose=0.1) == through(seed=(101, 201), lose=0.1))
    check("another seed, others", through(seed=(101, 201), lose=0.1)
          != through(seed=(102, 201), lose=0.1))
    check("each direction has its own",
          through("C>S S>C", seed=(101, 201), lose=0.1)[::2]
          == through("C>S S>C", seed=(101, 999), lose=0.1)[::2])
    for burst in (1, 5):
        got = through(count=40000, seed=(101, 201), lose=0.1, burst=burst)
        lost = got.count(0)
        runs = sum(x == 0 and (i == 0 or got[i - 1] != 0) for i, x in enumerate(got))
        check(f"a tenth lost, in runs of {burst}: {lost / 400:.1f} %, {lost / runs:.1f}",
              abs(lost / 40000 - 0.1) < 0.01 and abs(lost / runs - burst / (1 if burst > 1 else 0.9))
              < 0.6)
    check("some twice", 300 < through(dup=0.1).count(2) < 500)
    check("nothing in a break", through(count=10, cut=(0, 60)) == [0] * 10)
    check("and all before it", through(count=10, cut=(60, 1)) == [1] * 10)
    check("all lost, also in runs", through(count=10, lose=1.0, burst=2) == [0] * 10)
    check("more loss than such runs can hold is refused", not slow_link.possible(0.9, 2)
          and slow_link.possible(0.9, 9) and slow_link.possible(0.1, 2))
    check("nothing on its way arrives in a break", arriving(cut=None) == 1
          and arriving(cut=(0, 60)) == 0)
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
