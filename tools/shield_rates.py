#!/usr/bin/env python3
"""How fast each shield facing of a Vor'cha fills again, in runs of the scene underfire
(SHIELD-03).

  shield_rates.py RUN_FOLDER...
  shield_rates.py --pair STOCK_FOLDER OURS_FOLDER [--pair ...]

For every quiet step it gives, for each facing that is not full, how many percent a second
it gained, on Alpha's own screen (alpha) and on the other player's (beta); and how low
each facing was after each burst. The rule of the original, with the shields' power at
100%: recharge * 0.85 / strength. With --pair, ours have to fill as fast as the original
in the same step, and as fast as the rule says. A run that lacks what is judged is refused.
"""
import json
import os
import sys

SHIP = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data",
                    "vanilla-1.1", "ships", "vorcha", "ship.json")
FACES = ("front", "rear", "top", "bottom", "left", "right")
EFFICIENCY = 0.85
QUIET = "fly 0"
SETTLE = 3.0        # seconds of a quiet step left out: shots may still be on their way
FULL = 99.5
ROOM = 0.15, 0.01   # a rate may be this share off, or this many percent a second


class Incomplete(Exception):
    pass


def rule():
    with open(SHIP, encoding="utf-8") as f:
        ship = json.load(f)
    return [100.0 * EFFICIENCY * r / h for r, h in zip(ship["shield_recharge"],
                                                       ship["shield_hp"])]


def seen(path):
    """[(wall time, [percent of each facing])] of Alpha, as this player saw it."""
    out = []
    with open(path, encoding="latin-1") as log:
        for line in log:
            p = line.rstrip("\n").split("\t")
            if len(p) > 14 and p[2] == "ship" and p[3] == "Alpha":
                values = [float(x) for x in p[13].split(",")]
                if len(values) != len(FACES):
                    raise Incomplete(f"a report with {len(values)} shield facings")
                out.append((float(p[1]), values))
    if not out:
        raise Incomplete(f"no rows about Alpha in {os.path.basename(path)}")
    return out


def rate(points):
    t = sum(x for x, _ in points) / len(points)
    c = sum(y for _, y in points) / len(points)
    return sum((x - t) * (y - c) for x, y in points) / sum((x - t) ** 2 for x, _ in points)


def fills(folder):
    """({(step number, screen, facing): percent a second}, {(step, screen): lowest facings})"""
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    rates, low = {}, {}
    for screen in ("alpha", "beta"):
        rows = seen(os.path.join(folder, screen + ".log"))
        for number, step in enumerate(steps, 1):
            if step["what"] != QUIET:
                continue
            inside = [(t, v) for t, v in rows
                      if step["began"] + SETTLE <= t <= step["ended"]]
            if len(inside) < 8:
                raise Incomplete(f"{screen}, step {number}: {len(inside)} reports")
            low[number, screen] = inside[0][1]
            for i, name in enumerate(FACES):
                points = [(t, v[i]) for t, v in inside if v[i] < FULL]
                if len(points) >= 8:
                    rates[number, screen, name] = rate(points)
    if not rates:
        raise Incomplete("no facing was filling in any quiet step")
    return rates, low


def close(a, b):
    return abs(a - b) <= max(ROOM[0] * abs(b), ROOM[1])


def compare(stock, ours):
    """Where a pair of runs differs, as lines; none if they match."""
    wrong, per_second = [], dict(zip(FACES, rule()))
    for key in sorted(set(stock[0]) | set(ours[0])):
        number, screen, name = key
        where = f"step {number}, {screen}, {name}"
        if key not in stock[0] or key not in ours[0]:
            wrong.append(f"{where}: filling only in {'ours' if key in ours[0] else 'the original'}")
            continue
        one, two = stock[0][key], ours[0][key]
        if not close(two, one):
            wrong.append(f"{where}: original {one:.3f} %/s, ours {two:.3f}")
        for side, got in (("original", one), ("ours", two)):
            if not close(got, per_second[name]):
                wrong.append(f"{where}: {side} {got:.3f} %/s, the rule says {per_second[name]:.3f}")
    return wrong


def main():
    args = sys.argv[1:]
    paired = "--pair" in args
    if not args or (paired and (len(args) % 3 or any(a != "--pair" for a in args[::3]))):
        print(__doc__)
        return 2
    runs, bad = [], False
    print("rule: " + ", ".join(f"{n} {r:.3f}" for n, r in zip(FACES, rule())))
    for folder in (a for a in args if a != "--pair"):
        name = os.path.basename(os.path.normpath(folder))
        try:
            runs.append(fills(folder))
        except (Incomplete, OSError) as why:
            print(f"{name}: refused, {why}")
            return 1
        print(name)
        for (number, screen), values in sorted(runs[-1][1].items()):
            filling = ", ".join(f"{f} {r:.3f}" for (n, s, f), r in sorted(runs[-1][0].items())
                                if (n, s) == (number, screen))
            print(f"    step {number:2} {screen:5} at {' '.join(f'{v:5.1f}' for v in values)}"
                  f"  %/s: {filling or '-'}")
    if not paired:
        return 0
    for i in range(0, len(runs), 2):
        wrong = compare(runs[i], runs[i + 1])
        bad = bad or bool(wrong)
        print(f"pair {i // 2 + 1}: " + ("\n  ".join(["DIFFERENT"] + wrong) if wrong else "MATCH"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
