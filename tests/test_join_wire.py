#!/usr/bin/env python3
"""Tests of the comparison of two joins."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from join_wire import differences, join                      # noqa: E402


def messages(time="0000803f", answer="aa", player="1", ship="5903"):
    out = []
    for n in range(5):
        out += [("S>C", f"20{n:02x}"), ("C>S", f"21{n:02x}{answer}")]
    out += [("S>C", "28"), ("S>C", f"00{time}6100"), ("S>C", "01"), ("C>S", "2a20"),
            ("S>C", "350803"), ("S>C", f"17{ship}")]
    return [f"1.0\t{way}\t{player}\tr\t{data}\n" for way, data in out]


def main():
    results = []

    def check(name, got, want):
        results.append(got == want)
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)

    def told(a, b):
        lacking, wrong = differences(join(a), join(b))
        return (len(lacking), len(wrong))

    check("the same join", told(messages(), messages()), (0, 0))
    check("the game time and what follows the settings may differ",
          told(messages(), messages(time="00004040", ship="ffff")), (0, 0))
    check("another answer to the file check", told(messages(), messages(answer="ab")), (0, 1))
    check("a request short", told(messages(), messages()[2:]), (1, 1))
    check("nobody joined on ours", told(messages(), []), (1, 0))
    check("a second player is held on their own",
          told(messages() + messages(player="2"), messages() + messages(player="2", answer="ab")),
          (0, 1))
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
