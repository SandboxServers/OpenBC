#!/usr/bin/env python3
"""Ship by ship: is a build better, the same or worse than the last on the roster scenes?

    python tools/roster_table.py --original RUN... --before RUN... --after RUN... [-v]

RUN is a run folder of stock_controls.py for a scene roster1..roster4: the original's,
ours on the last batch and ours on the new one, three or more of each per scene. A
reading (hull, a shield face, a system's health; at one step) differs when three in four
of our runs (all of three) lie beyond every one of the original's on the same side: with
many runs, a difference most of them show is not hidden by one that does not. A reading
at least a third of ours (three or more) lie beyond, short of that, is listed as
"at times": no verdict, but worth a look (the Keldon's Engine 3 was 9 of 16). Each ship's
part of a scene is the steps during which it is Beta. Exit 1 if any ship is worse or mixed.
"""
import argparse
import json
import os
import sys

NAMES = ["akira", "ambassador", "galaxy", "nebula", "sovereign", "birdofprey", "vorcha",
         "warbird", "marauder", "galor", "keldon", "cardhybrid", "kessokheavy",
         "kessoklight", "shuttle"]
# What may lie between the two before it counts: the logs round, and a shield recharges
# between the ticks two games read it at.
SLACK = {"hull": 0.5, "part": 0.5, "shield": 1.5}
# Where more may lie between them, and why. (scene, step, reading): slack.
# roster4 step 6: what a held phaser still owes at its release follows the frame rate,
# three 0.39 steps of the Sovereign's hull (check BEAM-03). The hull is its part 0.0.
EXPLAINED = {("roster4", 6, "Alpha hull"): 1.2, ("roster4", 6, "Alpha part 0.0"): 1.2}


def number(text):
    return 100.0 if text == "*" else float(text)


def load(folder):
    """A run: its scene, its steps, and each player's own ship's health at each step's end."""
    with open(os.path.join(folder, "run.json")) as f:
        scene = json.load(f)["scene"].split()[0]
    with open(os.path.join(folder, "steps.json")) as f:
        steps = json.load(f)
    health = {}
    for who in ("Alpha", "Beta"):
        rows = []
        with open(os.path.join(folder, who.lower() + ".log"), errors="replace") as f:
            for line in f:
                p = line.rstrip("\r\n").split("\t")
                if len(p) > 5 and p[2] == "parts":
                    rows.append((float(p[1]), p[3], p[5]))
        at, last, out = 0, {}, []
        for step in steps:
            while at < len(rows) and rows[at][0] <= step["ended"]:
                last[rows[at][1]] = rows[at][2]
                at += 1
            ship = step.get(who.lower(), {}).get("ships", {}).get(who, {})
            out.append(last.get(str(ship.get("id"))))
        health[who] = out
    return {"scene": scene, "steps": steps, "health": health, "folder": folder}


def readings(run, i):
    """{reading: value} at one step: hull and shields as Alpha sees them, systems as the
    ship's own player has them."""
    out = {}
    if i >= len(run["steps"]):
        return out
    for who in ("Alpha", "Beta"):
        ship = run["steps"][i].get("alpha", {}).get("ships", {}).get(who, {})
        try:
            out[who + " hull"] = number(ship["hull"])
            for k, v in enumerate(ship["shields"].split(",")):
                out["%s shield %d" % (who, k)] = number(v)
        except (KeyError, ValueError, AttributeError):
            pass                                    # gone, or not seen
        health = run["health"][who][i]
        if health:
            for g, group in enumerate(health.split("|")):
                for k, v in enumerate(group.split(",")):
                    if v:
                        out["%s part %d.%d" % (who, g, k)] = number(v)
    return out


def blocks(steps, scene):
    """[(ship, the steps during which it is Beta)]"""
    cuts = [0] + [i for i, s in enumerate(steps) if s["what"].startswith("ship Beta")]
    first = 4 * (int(scene.removeprefix("roster")) - 1)
    ends = cuts[1:] + [len(steps)]
    return [(NAMES[first + k], range(a, b)) for k, (a, b) in enumerate(zip(cuts, ends))]


def most(beyond, runs):
    return 4 * beyond >= 3 * runs


def at_times(beyond, runs):
    return not most(beyond, runs) and beyond >= 3 and 3 * beyond >= runs


def differing(original, ours, block, counts=most):
    """{(step, reading): (the original's values, ours)} where `counts` says enough of
    ours lie beyond."""
    found = {}
    for i in block:
        theirs = [readings(r, i) for r in original]
        mine = [readings(r, i) for r in ours]
        for key in theirs[0]:
            o = [t[key] for t in theirs if key in t]
            g = [m[key] for m in mine if key in m]
            if len(o) < len(theirs) or len(g) < len(mine):
                continue
            slack = EXPLAINED.get((original[0]["scene"], i, key), SLACK[key.split()[1]])
            beyond = max(sum(x < min(o) - slack for x in g), sum(x > max(o) + slack for x in g))
            if counts(beyond, len(g)):
                found[i, key] = (o, g)
    return found


def verdict(before, after):
    new, gone = set(after) - set(before), set(before) - set(after)
    if new and gone:
        return "mixed"
    return "worse" if new else "better" if gone else "same"


def table(original, before, after):
    """[(ship, verdict, differing before, differing after, the new ones, runs of each)]"""
    out = []
    for scene in sorted({r["scene"] for r in after}):
        o, b, a = ([r for r in runs if r["scene"] == scene]
                   for runs in (original, before, after))
        if not o or not b:
            sys.exit("no %s run of the original, or of the build before" % scene)
        for ship, block in blocks(o[0]["steps"], scene):
            was, now = differing(o, b, block), differing(o, a, block)
            new = {k: now[k] for k in sorted(set(now) - set(was))}
            out.append((ship, verdict(was, now), len(was), len(now), new,
                        (len(o), len(b), len(a))))
    return out


def sometimes(original, after):
    """[(ship, reading, first step, how many of ours lie beyond there, of how many)]"""
    out = []
    for scene in sorted({r["scene"] for r in after}):
        o, a = ([r for r in runs if r["scene"] == scene] for runs in (original, after))
        for ship, block in blocks(o[0]["steps"], scene):
            seen = set()
            for (i, key), (was, now) in sorted(differing(o, a, block, at_times).items()):
                if key not in seen:
                    seen.add(key)
                    slack = EXPLAINED.get((scene, i, key), SLACK[key.split()[1]])
                    n = max(sum(x < min(was) - slack for x in now),
                            sum(x > max(was) + slack for x in now))
                    out.append((ship, key, i, n, len(now)))
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("--original", "--before", "--after"):
        ap.add_argument(name, nargs="+", required=True, metavar="RUN")
    ap.add_argument("-v", action="store_true", help="list the new differences")
    a = ap.parse_args(argv)
    original, before, after = ([load(f) for f in runs]
                               for runs in (a.original, a.before, a.after))
    rows = table(original, before, after)
    print("%-12s %-7s %s" % ("ship", "verdict", "readings beyond the original, before -> after"))
    for ship, word, was, now, new, runs in rows:
        print("%-12s %-7s %d -> %d%s" % (ship, word, was, now,
              "" if min(runs) >= 3 else "   (only %d/%d/%d runs)" % runs))
        if a.v:
            first = {}
            for (i, key), values in new.items():
                first.setdefault(key, (i, values))
            for key, (i, (o, g)) in first.items():
                print("      new: %-16s step %-3d original %s ours %s" % (key, i, o, g))
    for ship, key, i, n, of in sometimes(original, after):
        print("at times: %-12s %-16s step %-3d %d of %d" % (ship, key, i, n, of))
    return 1 if any(word in ("worse", "mixed") for _, word, *_ in rows) else 0


if __name__ == "__main__":
    sys.exit(main())
