#!/usr/bin/env python3
"""What the repair crews of one ship did in runs of the scene repairs (REPAIR-02, -03).

  repair_rates.py RUN_FOLDER...
  repair_rates.py --pair STOCK_FOLDER OURS_FOLDER [--pair ...]

Reads the flying client's "parts" rows about its own ship (Alpha, a Vor'cha) and says for
every step after the firing which damaged parts were healed and how many hit points a
second each got. With --pair, a run of the original and one of ours are judged: the same
parts hurt, the same steps, and each run by the original's rules: the first two of the
repair list are healed; an order sends a part that is being healed to the end of the list
and any other to its front; each gets 32 points a second, shared by two crews, over the
part's complexity. Which part waits at first depends on the order the shots landed, so
that is taken from the run itself. A run in which something judged is missing is refused.

A client is told a part's health in 255ths, so a rate is judged to within that step.
"""
import itertools
import json
import os
import sys

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data",
                    "vanilla-1.1", "ships", "vorcha")
POINTS, CREWS = 32.0, 2
FROM = "beta fire primary 0"    # the firing is over after this step
UNTIL = "leave Beta"
ROOM = 0.10, 1.5                # a gain may be off by this share, and this many 255ths


class Incomplete(Exception):
    pass


def ship():
    """[(name, full hit points, complexity)] in the order of the game's messages."""
    with open(os.path.join(DATA, "serialization.json"), encoding="utf-8") as f:
        order = json.load(f)
    with open(os.path.join(DATA, "subsystems.json"), encoding="utf-8") as f:
        parts = json.load(f)
    order = next(v for v in order.values() if isinstance(v, list)) if isinstance(order, dict) else order
    parts = next(v for v in parts.values() if isinstance(v, list)) if isinstance(parts, dict) else parts
    known = {p["name"]: p for p in parts}
    out = []
    for entry in order:
        for item in [entry] + entry.get("children", []):
            own = known.get(item["name"], {})
            out.append((item["name"], item.get("max_condition", own.get("max_condition")),
                        own.get("repair_complexity", 1.0)))
    return out


def samples(path, parts):
    """[(wall time, [hit points of each part])] of Alpha, as Alpha saw it."""
    out, lines, own = [], {}, None
    with open(path, encoding="latin-1") as log:
        for line in log:
            p = line.rstrip("\n").split("\t")
            if len(p) > 4 and p[2] == "ship" and p[3] == "Alpha":
                own = p[4]
            if len(p) < 6 or p[2] != "parts":
                continue
            lines[p[3]] = lines.get(p[3], "") + p[5]
            if p[4] != "1":
                continue
            text = lines.pop(p[3])
            if p[3] != own:
                continue
            values = [x for x in text.replace("|", ",").split(",") if x]
            if len(values) != len(parts):
                raise Incomplete(f"a report with {len(values)} of {len(parts)} parts")
            out.append((float(p[1]), [full * (1.0 if x == "*" else float(x) / 100)
                                      for x, (_, full, _) in zip(values, parts)]))
    if not out:
        raise Incomplete("no parts rows about Alpha")
    return out


def work(folder):
    """(hurt parts, [(step, {part: rate})]) of one run. Steps under 5 s are left out: a
    change of the queue falls into them."""
    parts = ship()
    seen = samples(os.path.join(folder, "alpha.log"), parts)
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    names = [s["what"] for s in steps]
    if FROM not in names or UNTIL not in names:
        raise Incomplete(f"not a run of the scene repairs: no step {FROM!r} or {UNTIL!r}")
    hurt, out, orders = set(), [], []
    for step in steps[names.index(FROM) + 1:names.index(UNTIL)]:
        if step["what"].startswith("repair "):
            orders.append(step["what"][7:].replace("_", " "))
        if step["ended"] - step["began"] < 5:
            continue
        inside = [(t, v) for t, v in seen if step["began"] + 1 <= t <= step["ended"]]
        if len(inside) < 3:
            raise Incomplete(f"step {step['what']!r} has {len(inside)} reports")
        healed = {}
        for i, (name, full, _) in enumerate(parts):
            if inside[0][1][i] >= full - 0.5:
                continue
            hurt.add(name)
            # up to where it is whole again: after that nothing is added
            rising = [(t, v[i]) for t, v in inside if v[i] < full - 0.5]
            gain = rising[-1][1] - rising[0][1]
            if gain > 0.6 * full / 255:
                healed[name] = gain, rising[-1][0] - rising[0][0], full / 255
        out.append((step["what"], healed, {name for n, (name, full, _) in enumerate(parts)
                                           if inside[-1][1][n] < full - 0.5}, orders))
        orders = []
    if not out:
        raise Incomplete("no step to judge")
    return hurt, out


def rule(name, listed):
    complexity = {n: c for n, _, c in ship()}[name]
    return POINTS / min(listed, CREWS) / complexity


def judge(run):
    """Where a run is not as the rules say, as lines."""
    hurt, steps = run
    wrong = []
    queues = [list(q) for q in itertools.permutations(sorted(hurt))]    # what it may be
    for number, (what, healed, left, orders) in enumerate(steps, 1):
        where = f"step {number} ({what})"
        for queue in queues:
            for name in orders:
                if name not in queue:
                    continue
                busy = queue.index(name) < CREWS
                queue.remove(name)
                queue.insert(len(queue) if busy else 0, name)
        # A part that is whole by the end of the step has left the list during it
        fits = []
        for queue in queues:
            worked = [n for n in queue if n in left][:CREWS]
            if set(worked) <= set(healed) and set(healed) <= set(worked) | (set(queue) - left):
                fits.append([n for n in queue if n in left])
        if not fits:
            wrong.append(f"{where}: healed {sorted(healed)}, which no order of the list gives "
                         f"after the orders {orders}")
            break
        queues = fits
        listed = len(left)
        for name, (gain, span, step) in healed.items():
            if name not in left:
                continue
            want = rule(name, listed) * span
            if abs(gain - want) > ROOM[0] * want + ROOM[1] * step:
                wrong.append(f"{where}: {name} gained {gain:.0f} in {span:.0f} s, "
                             f"the rule says {want:.0f}")
    return wrong


def compare(stock, ours):
    """Where a pair of runs differs, as lines; none if they match."""
    wrong = [f"original: {w}" for w in judge(stock)] + [f"ours: {w}" for w in judge(ours)]
    if len(stock[0]) <= CREWS:
        wrong.append(f"only {len(stock[0])} parts were hurt: nothing had to wait")
    if stock[0] != ours[0]:
        wrong.append(f"hurt: original {sorted(stock[0])}, ours {sorted(ours[0])}")
    if [(s[0], s[3]) for s in stock[1]] != [(s[0], s[3]) for s in ours[1]]:
        wrong.append("the two runs did not do the same steps")
    return wrong


def main():
    args = sys.argv[1:]
    paired = "--pair" in args
    if not args or (paired and (len(args) % 3 or any(a != "--pair" for a in args[::3]))):
        print(__doc__)
        return 2
    folders = [a for a in args if a != "--pair"]
    runs, bad = [], False
    for folder in folders:
        name = os.path.basename(os.path.normpath(folder))
        try:
            runs.append(work(folder))
        except (Incomplete, OSError) as why:
            print(f"{name}: refused, {why}")
            return 1
        print(name + "  hurt: " + ", ".join(sorted(runs[-1][0])))
        for what, healed, _, orders in runs[-1][1]:
            print(f"    {what:8} {', '.join(orders):14} " + ", ".join(
                f"{n} {g / t:.2f}" for n, (g, t, _) in sorted(healed.items())))
    if not paired:
        return 0
    for i in range(0, len(runs), 2):
        wrong = compare(runs[i], runs[i + 1])
        bad = bad or bool(wrong)
        print(f"pair {i // 2 + 1}: " + ("\n  ".join(["DIFFERENT"] + wrong) if wrong else "MATCH"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
