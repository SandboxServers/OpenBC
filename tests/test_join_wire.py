#!/usr/bin/env python3
"""Tests of the comparison of two joins."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from join_wire import differences, join                      # noqa: E402


def messages(time="0000803f", answer="aa", player="1", ship="5903"):
    out = []
    for n in ("00", "01", "02", "03", "ff"):
        out += [("S>C", f"20{n}"), ("C>S", f"21{n}{answer}")]
    out += [("S>C", "28"), ("S>C", f"00{time}6100"), ("S>C", "01"), ("C>S", "2a20"),
            ("S>C", "350803"), ("S>C", f"17{ship}")]
    return [f"1.0\t{way}\t{player}\tr\t{data}\n" for way, data in out]


def main():
    results = []

    def check(name, got, want):
        results.append(got == want)
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)

    def told(a, b, players=("1",)):
        lacking, wrong = differences(join(a), join(b), players)
        return (len(lacking), len(wrong))

    check("the same join", told(messages(), messages()), (0, 0))
    check("the game time and what follows the settings may differ",
          told(messages(), messages(time="00004040", ship="ffff")), (0, 0))
    check("another answer to the file check", told(messages(), messages(answer="ab")), (0, 1))
    check("a request short", told(messages(), messages()[2:]), (1, 1))
    bare = [m for m in messages() if m.split("\t")[4][:2] in ("20", "35")]
    check("requests and the mission settings alone are no join", told(bare, bare), (2, 0))
    for kind, what in (("21", "an answer"), ("28", "the end of the check"), ("00", "the settings"),
                       ("01", "the go-ahead"), ("2a", "the player's readiness")):
        lines = messages()
        lines.remove(next(m for m in lines if m.split("\t")[4].startswith(kind)))
        check("not whole without " + what, told(lines, lines), (2, 0))
    def changed(kind, column, value, nth=0):
        lines = messages()
        at = [i for i, m in enumerate(lines) if m.split("\t")[4].startswith(kind)][nth]
        row = lines[at].rstrip("\n").split("\t")
        row[column] = value
        lines[at] = "\t".join(row) + "\n"
        return lines

    for what, lines in (("an answer with another request's number", changed("21", 4, "2100aa", 2)),
                        ("a request out of its number", changed("20", 4, "2003", 1)),
                        ("an answer from the server", changed("21", 1, "S>C")),
                        ("settings from the client", changed("00", 1, "C>S")),
                        ("an answer not sent reliably", changed("21", 3, "u"))):
        check("not whole with " + what, told(lines, lines), (2, 0))
    check("nobody joined on ours", told(messages(), []), (1, 0))
    check("an expected player on neither side", told(messages(), messages(), ("1", "2")), (2, 0))
    check("a player nobody expected",
          told(messages() + messages(player="9"), messages() + messages(player="9")), (2, 0))
    check("a second player is held on their own",
          told(messages() + messages(player="2"), messages() + messages(player="2", answer="ab"),
               ("1", "2")),
          (0, 1))
    two = join(messages(player="0") + messages(player="1"))     # wire_view's numbers
    check("unless named, the lab's two players are expected",
          differences(two, two), ([], []))
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
