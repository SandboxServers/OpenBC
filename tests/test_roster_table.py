#!/usr/bin/env python3
"""tools/roster_table.py on made-up runs: a ship that got worse, one that got better,
and runs that lie within the original's."""
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import roster_table  # noqa: E402


def run(root, name, hulls, part="100.00"):
    """A roster1 run of two ships, one step each, with Alpha's hull at each."""
    folder = os.path.join(root, name)
    os.makedirs(folder)
    steps = []
    for n, hull in enumerate(hulls):
        ship = {"id": 7, "hull": hull, "shields": "100.00," * 5 + "100.00"}
        steps.append({"what": "ship Beta 2" if n else "order Beta phasers Alpha",
                      "ended": 10.0 * (n + 1), "alpha": {"ships": {"Alpha": ship}},
                      "beta": {"ships": {}}})
    for file, content in (("run.json", json.dumps({"scene": "roster1 2 abc"})),
                          ("steps.json", json.dumps(steps)),
                          ("alpha.log", "x\t5.0\tparts\t7\t1\t100.00|%s\n" % part),
                          ("beta.log", "")):
        with open(os.path.join(folder, file), "w") as f:
            f.write(content)
    return roster_table.load(folder)


def main():
    # the made-up runs' scene: two steps
    roster_table.scenes.find = lambda name: {"steps": [{"do": "order Beta phasers Alpha"},
                                                       {"do": "ship Beta 2"}]}
    results = []
    with tempfile.TemporaryDirectory() as root:
        original = [run(root, "o%d" % n, ("99.60", "90.00")) for n in range(3)]
        before = [run(root, "b%d" % n, ("*", "70.00")) for n in range(3)]
        after = [run(root, "a%d" % n, ("98.00", "90.20")) for n in range(3)]
        rows = roster_table.table(original, before, after)
        found = [(ship, word, was, now) for ship, word, was, now, *_ in rows]
        wanted = [("akira", "worse", 0, 1), ("ambassador", "better", 1, 0)]
        results.append(found == wanted)
        if not results[-1]:
            print("wanted", wanted, "found", found)
        # One of our runs among the original's: nothing is shown to differ.
        mixed = after[:2] + [run(root, "a3", ("99.60", "90.00"))]
        found = [word for _, word, *_ in roster_table.table(original, original, mixed)]
        results.append(found == ["same", "same"])
        if not results[-1]:
            print("one run within", found)
        # A system's health counts as the hull does, from the player's own log.
        hurt = [run(root, "p%d" % n, ("99.60", "90.00"), part="92.00") for n in range(3)]
        new = roster_table.table(original, original, hurt)[0][4]
        results.append(list(new) == [(0, "Alpha part 1.0")])
        if not results[-1]:
            print("parts", list(new))
        # Six of eight runs show it: two that do not may not hide it. Five do not count.
        for runs_hurt, wanted_words in ((6, ["worse", "same"]), (5, ["same", "same"])):
            eight = [run(root, "e%d_%d" % (runs_hurt, n),
                         ("95.00" if n < runs_hurt else "99.60", "90.00")) for n in range(8)]
            found = [word for _, word, *_ in roster_table.table(original, original, eight)]
            results.append(found == wanted_words)
            if not results[-1]:
                print(runs_hurt, "of eight", found)
        # One look in two rows, the last saying 1: the first row's systems stay in place.
        split = run(root, "s0", ("99.60", "90.00"))
        with open(os.path.join(split["folder"], "alpha.log"), "w") as f:
            f.write("x\t5.0\tparts\t7\t0\t92.00|\nx\t5.0\tparts\t7\t1\t*|\n")
        health = roster_table.load(split["folder"])["health"]["Alpha"]
        results.append(health == ["92.00|*|"] * 2)
        if not results[-1]:
            print("split rows", health)
        # A run that broke off is not agreement.
        short = [run(root, "t%d" % n, ("*",)) for n in range(3)]
        try:
            roster_table.table(original, before, short)
            results.append(False)
            print("a run that broke off was taken")
        except SystemExit:
            results.append(True)
        # Nor is a reading that cannot be had any more.
        gone = [run(root, "g%d" % n, ("99.60", "?")) for n in range(3)]
        word = [r[1] for r in roster_table.table(original, before, gone)][1]
        results.append(word == "same")
        if not results[-1]:
            print("unread reading counted as", word)
        # What Alpha writes after coming back is read too.
        again = run(root, "r0", ("99.60", "90.00"))
        with open(os.path.join(again["folder"], "alpha2.log"), "w") as f:
            f.write("x\t15.0\tparts\t7\t1\t50.00|\n")
        health = roster_table.load(again["folder"])["health"]["Alpha"]
        results.append(health == ["100.00|100.00", "50.00|"])
        if not results[-1]:
            print("after a rejoin", health)
        # All broken off at one step is not complete.
        short = [run(root, "u%d" % n, ("*",)) for n in range(3)]
        try:
            roster_table.table(short, short, short)
            results.append(False)
            print("runs that all broke off were taken")
        except SystemExit:
            results.append(True)
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
