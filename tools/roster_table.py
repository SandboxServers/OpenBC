#!/usr/bin/env python3
"""Ship by ship: is a build better, the same or worse than the last on the roster scenes?

    python tools/roster_table.py --original RUN... --before RUN... --after RUN... [-v]

RUN is a run folder of stock_controls.py for a scene roster1..roster4: the original's,
ours on the last batch and ours on the new one, three or more of each per scene. A
reading (hull, a shield face, a system's health; at one step) differs when three in four
of our runs (all of three) lie beyond every one of the original's on the same side: with
many runs, a difference most of them show is not hidden by one that does not. Each ship's part of a scene is the
steps during which it is Beta. A ship that has died, or come back under another number
without the scene asking for it, is not read any further: that it died is a reading of its
own. Exit 1 if any ship is worse or mixed.
"""
import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scenes  # noqa: E402

NAMES = ["akira", "ambassador", "galaxy", "nebula", "sovereign", "birdofprey", "vorcha",
         "warbird", "marauder", "galor", "keldon", "cardhybrid", "kessokheavy",
         "kessoklight", "shuttle"]
# What may lie between the two before it counts: the logs round, and a shield recharges
# between the ticks two games read it at.
SLACK = {"hull": 0.5, "part": 0.5, "shield": 1.5, "died": 0.5}
# The steps at which a player may come in with a new ship.
NEW_SHIP = ("ship ", "join ", "leave ", "beta selfdestruct")
# Where more may lie between them, and why. (scene, step, reading): slack.
# roster4 step 6: what a held phaser still owes at its release follows the frame rate,
# three 0.39 steps of the Sovereign's hull (check BEAM-03). The hull is its part 0.0.
EXPLAINED = {("roster4", 6, "Alpha hull"): 1.2, ("roster4", 6, "Alpha part 0.0"): 1.2}


def number(text):
    return 100.0 if text == "*" else float(text)


def load(folder):
    """A run: its scene, its steps, and each player's own ship's health at each step's end."""
    with open(os.path.join(folder, "run.json")) as f:
        about = json.load(f)
    scene = about["scene"].split()[0]
    with open(os.path.join(folder, "steps.json")) as f:
        steps = json.load(f)
    health = {}
    for who in ("Alpha", "Beta"):
        rows = []
        # who leaves and comes back writes alpha2.log and on (stock_controls.log_of)
        own = re.compile(who.lower() + r"\d*\.log$")
        for name in sorted(n for n in os.listdir(folder) if own.match(n)):
            partial = {}
            with open(os.path.join(folder, name), errors="replace") as f:
                for line in f:
                    p = line.rstrip("\r\n").split("\t")
                    if len(p) > 5 and p[2] == "parts":
                        # one look at a ship comes in several rows; the last says 1
                        partial[p[3]] = partial.get(p[3], "") + p[5]
                        if p[4] == "1":
                            rows.append((float(p[1]), p[3], partial.pop(p[3])))
        rows.sort(key=lambda row: row[0])
        at, last, out = 0, {}, []
        for step in steps:
            while at < len(rows) and rows[at][0] <= step["ended"]:
                last[rows[at][1]] = rows[at][2]
                at += 1
            ship = step.get(who.lower(), {}).get("ships", {}).get(who, {})
            out.append(last.get(str(ship.get("id"))))
        health[who] = out
    return {"scene": scene, "about": about, "steps": steps, "health": health, "folder": folder,
            "died": {who: died(steps, who) for who in ("Alpha", "Beta")}}


def died(steps, who):
    """At each step's end: whether who's ship has died since the scene last gave a new one.
    A new ship shows at the step that asks for it or the one after."""
    out, gone, last, asked = [], False, None, False
    for step in steps:
        ship = step.get("alpha", {}).get("ships", {}).get(who, {})
        asks = step.get("what", "").startswith(NEW_SHIP)
        number_, was = ship.get("id"), last
        if asks or asked:
            gone, was = False, None
        if ship.get("dead") == "1" or (number_ and was and number_ != was):
            gone = True
        last, asked = number_ or last, asks
        out.append(gone)
    return out


def readings(run, i):
    """{reading: value} at one step: hull and shields as Alpha sees them, systems as the
    ship's own player has them."""
    out = {}
    if i >= len(run["steps"]):
        return out
    for who in ("Alpha", "Beta"):
        ship = run["steps"][i].get("alpha", {}).get("ships", {}).get(who, {})
        out[who + " died"] = float(run["died"][who][i])
        if run["died"][who][i]:
            continue                                # a wreck, or another ship than before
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


def whole(runs):
    """Every run of a scene has to have run to its end: what a broken one lacks would
    otherwise pass as agreement."""
    for r in runs:
        # what its own version of the scene asks for, not what the other runs got to
        try:
            steps = [s["do"] for s in scenes.find(r["about"]["scene"])["steps"]]
        except ValueError as error:
            sys.exit("%s: %s" % (r["folder"], error))
        why = r["about"].get("spoiled") and "is spoiled" \
            or r["about"].get("server stopped") and "lost its server" \
            or [s["what"] for s in r["steps"]] != steps and \
            "has %d of %d steps, or other ones" % (len(r["steps"]), len(steps))
        if why:
            sys.exit("%s %s: leave it out, or fly it again" % (r["folder"], why))


def differing(original, ours, block, unread=None):
    """{(step, reading): (the original's values, ours)} where enough of ours lie beyond.
    unread collects the readings every original has and not every run of ours."""
    found = {}
    for i in block:
        theirs = [readings(r, i) for r in original]
        mine = [readings(r, i) for r in ours]
        for key in theirs[0]:
            o = [t[key] for t in theirs if key in t]
            g = [m[key] for m in mine if key in m]
            if len(o) < len(theirs) or len(g) < len(mine):
                if unread is not None and len(o) == len(theirs):
                    unread.add((i, key))
                continue
            slack = EXPLAINED.get((original[0]["scene"], i, key), SLACK[key.split()[1]])
            beyond = max(sum(x < min(o) - slack for x in g), sum(x > max(o) + slack for x in g))
            if 4 * beyond >= 3 * len(g):
                found[i, key] = (o, g)
    return found


def verdict(before, after):
    new, gone = set(after) - set(before), set(before) - set(after)
    if new and gone:
        return "mixed"
    return "worse" if new else "better" if gone else "same"


def table(original, before, after):
    """[(ship, verdict, differing before, differing after, the new ones, runs of each,
    readings that differed before and could not be read after)]"""
    out = []
    for scene in sorted({r["scene"] for r in after}):
        o, b, a = ([r for r in runs if r["scene"] == scene]
                   for runs in (original, before, after))
        if not o or not b:
            sys.exit("no %s run of the original, or of the build before" % scene)
        whole(o + b + a)
        for ship, block in blocks(o[0]["steps"], scene):
            unread = set()
            was, now = differing(o, b, block), differing(o, a, block, unread)
            new = {k: now[k] for k in sorted(set(now) - set(was))}
            lost = set(was) & unread        # not read is not gone
            out.append((ship, verdict({k: v for k, v in was.items() if k not in lost}, now),
                        len(was), len(now), new, (len(o), len(b), len(a)), len(lost)))
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("--original", "--before", "--after"):
        ap.add_argument(name, nargs="+", required=True, metavar="RUN")
    ap.add_argument("-v", action="store_true", help="list the new differences")
    a = ap.parse_args(argv)
    rows = table(*([load(f) for f in runs] for runs in (a.original, a.before, a.after)))
    print("%-12s %-7s %s" % ("ship", "verdict", "readings beyond the original, before -> after"))
    for ship, word, was, now, new, runs, lost in rows:
        print("%-12s %-7s %d -> %d%s%s" % (ship, word, was, now,
              "" if min(runs) >= 3 else "   (only %d/%d/%d runs)" % runs,
              "   (%d of them not read after)" % lost if lost else ""))
        if a.v:
            first = {}
            for (i, key), values in new.items():
                first.setdefault(key, (i, values))
            for key, (i, (o, g)) in first.items():
                print("      new: %-16s step %-3d original %s ours %s" % (key, i, o, g))
    return 1 if any(word in ("worse", "mixed") for _, word, *_ in rows) else 0


if __name__ == "__main__":
    sys.exit(main())
