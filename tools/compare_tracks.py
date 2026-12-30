#!/usr/bin/env python3
"""Read ship tracks written by openbc-server --track and openbc-bot --track.

  compare_tracks.py RUN.tsv                 list every loss of health
  compare_tracks.py SERVER.tsv BOT.tsv      same game: where do the two differ?
  compare_tracks.py --runs OPENBC.tsv STOCK.tsv
                                            two games: how hard did hits land?

The second form checks what players are shown against what the server holds.
The third compares collisions flown against OpenBC and against a stock host;
use bot tracks for both, since a stock host writes none.
"""

import argparse
import bisect
import math
import statistics
import sys

GROUP_MS = 1500         # one collision reaches a client over about this long
# A player sees each part refreshed only every couple of seconds.
SETTLE_MS = 2500
# Health is sent in 255 steps, and may be repaired a little meanwhile.
HEALTH_SLACK = 1.5
POSITION_SLACK = 5.0
STOCK_SLACK = 8.0       # an original game rounds off the turns of others' ships
LATE_MS = 1000          # each game sees the others' ships up to this much later
JUMP = 20.0             # further than any ship flies between two lines
JUMP_MS = 6000          # a stock server glides to a ship that was put elsewhere
SHIELDS = ("front", "rear", "top", "bottom", "left", "right")


def number(text):
    return None if text == "-" else float(text)


def load(path):
    rows = []
    with open(path, encoding="utf-8", errors="replace") as f:
        header = f.readline().rstrip("\n").split("\t")
        if header[:3] != ["wall_ms", "source", "kind"]:
            sys.exit(f"{path}: not a ship track")
        for line in f:
            cells = line.rstrip("\n").split("\t")
            if len(cells) != len(header):
                continue            # the last line of an interrupted run
            r = dict(zip(header, cells))
            r["t"] = int(r["wall_ms"])
            r["pos"] = tuple(float(r[a]) for a in "xyz")
            r["hull"] = number(r["hull"])
            r["shields"] = (None if r["shields"] == "-"
                            else [number(v) for v in r["shields"].split(",")])
            r["parts"] = ([] if r["subsystems"] == "-" else
                          [number(v) for entry in r["subsystems"].split("|")
                           for v in entry.split(",")])
            rows.append(r)
    if not rows:
        sys.exit(f"{path}: no ships in it")
    return rows


def by_ship(rows):
    ships = {}
    for r in rows:
        if r["kind"] in ("ship", "death") and r["detail"] != "wreck":   # a wreck takes no hits
            ships.setdefault(r["ship_id"], []).append(r)
    return ships


def label(r):
    return f"{r['name']} ({r['class']})"


def losses(rows):
    """Groups of falling health: one per hit, as far as the track can tell."""
    found = []
    for ship_id, track in by_ship(rows).items():
        current = None
        for old, new in zip(track, track[1:]):
            drops = {}
            if None not in (old["hull"], new["hull"]) and new["hull"] < old["hull"] - 0.2:
                drops["hull"] = old["hull"] - new["hull"]
            for i, (a, b) in enumerate(zip(old["parts"], new["parts"])):
                if None not in (a, b) and b < a - 0.2:
                    drops[i] = a - b
            if old["shields"] and new["shields"]:
                for name, a, b in zip(SHIELDS, old["shields"], new["shields"]):
                    if None not in (a, b) and b < a - 0.5:
                        drops[name] = a - b
            died = new["kind"] == "death"
            if not drops and not died:
                continue
            if current is None or new["t"] - current["last"] > GROUP_MS:
                current = {"t": new["t"], "ship_id": ship_id, "who": label(new),
                           "class": new["class"], "drops": {}, "died": False,
                           "speed": old["speed"]}
                found.append(current)
            current["last"] = new["t"]
            current["died"] |= died
            for key, value in drops.items():
                current["drops"][key] = current["drops"].get(key, 0.0) + value
    return sorted(found, key=lambda h: h["t"])


def summary(hit):
    d = hit["drops"]
    parts = [v for k, v in d.items() if isinstance(k, int)]
    shields = " ".join(f"{k} -{v:.0f}%" for k, v in d.items() if k in SHIELDS)
    return (f"hull -{d.get('hull', 0.0):5.1f}%  parts hit {len(parts):2}  "
            f"worst part -{max(parts, default=0.0):5.1f}%"
            + (f"  shields {shields}" if shields else "")
            + ("  DESTROYED" if hit["died"] else ""))


def show(path):
    rows = load(path)
    start = rows[0]["t"]
    print(f"{path}: {len(by_ship(rows))} ship(s), "
          f"{(rows[-1]['t'] - start) / 1000:.0f} s")
    events = [(h["t"], f"{h['who']}: {summary(h)}") for h in losses(rows)]
    events += [(r["t"], f"{label(r)}: report {r['detail']}")
               for r in rows if r["kind"] == "hit"]
    events += [(r["t"], f"{label(r)}: appears {r['ship_id']}")
               for r in rows if r["kind"] == "spawn"]
    for t, text in sorted(events):
        print(f"  {(t - start) / 1000:7.1f} s  {text}")


def lasting(problems):
    """Drop differences that are gone again before a full refresh is due."""
    runs, current = [], []
    for t, bad, text in problems:
        if bad:
            current.append((t, text))
            continue
        if current and t - current[0][0] > SETTLE_MS:
            runs.append((current[0][0], t, current[-1][1]))
        current = []
    if current and current[-1][0] - current[0][0] > SETTLE_MS:
        runs.append((current[0][0], current[-1][0], current[-1][1]))
    return runs


def differences(ours, theirs, slack=POSITION_SLACK):
    times = [r["t"] for r in ours]
    place, health = [], []
    before, jumped, dead = None, None, False
    for r in theirs:
        dead |= r["kind"] == "death"
        if r["kind"] != "ship":
            continue
        if before and math.dist(before, r["pos"]) > JUMP:
            jumped = r["t"]
        before = r["pos"]
        i = bisect.bisect_left(times, r["t"])
        near = min(ours[max(0, i - 1):i + 1], key=lambda o: abs(o["t"] - r["t"]),
                   default=None)
        if near is None or abs(near["t"] - r["t"]) > 500:
            continue
        around = ours[bisect.bisect_left(times, r["t"] - LATE_MS):
                      bisect.bisect_right(times, r["t"] + LATE_MS)] + [near]
        gap = min(math.dist(o["pos"], r["pos"]) for o in around)
        # Nobody steers a wreck, so every game lets it drift its own way.
        settled = not dead and (jumped is None or r["t"] - jumped > JUMP_MS)
        place.append((r["t"], settled and gap > slack, f"{gap:.1f} units apart"))
        if len(near["parts"]) != len(r["parts"]):
            health.append((r["t"], True, f"{len(near['parts'])} parts against "
                                         f"{len(r['parts'])}"))
            continue
        since = bisect.bisect_left(times, r["t"] - LATE_MS)
        recent = [o["parts"] for o in ours[since:i + 1]
                  if len(o["parts"]) == len(r["parts"])] + [near["parts"]]
        off = []
        for n, (a, b) in enumerate(zip(near["parts"], r["parts"])):
            if None in (a, b):
                continue
            held = [p[n] for p in recent if p[n] is not None]
            off.append((max(b - max(held), min(held) - b, 0.0), n, a, b))
        gap, n, a, b = max(off, default=(0.0, 0, 0.0, 0.0))
        health.append((r["t"], gap > HEALTH_SLACK,
                       f"part {n} is {a:.1f}% in the first, {b:.1f}% in the second"))
    return place, health


def same_game(path_a, path_b):
    a, b = by_ship(load(path_a)), by_ship(load(path_b))
    start = min(t[0]["t"] for t in list(a.values()) + list(b.values()))
    wrong = compared = 0
    for ship_id in sorted(set(a) | set(b)):
        if ship_id not in a or ship_id not in b:
            only = path_a if ship_id in a else path_b
            print(f"{ship_id} {label((a.get(ship_id) or b[ship_id])[0])}: "
                  f"only in {only}")
            wrong += 1
            continue
        place, health = differences(a[ship_id], b[ship_id])
        compared += len(place)
        runs = [("position", r) for r in lasting(place)]
        runs += [("health", r) for r in lasting(health)]
        print(f"{ship_id} {label(a[ship_id][0])}: {len(place)} moments compared, "
              + ("no lasting difference" if not runs else f"{len(runs)} lasting"))
        for what, (since, until, text) in sorted(runs, key=lambda r: r[1][0]):
            print(f"  {(since - start) / 1000:7.1f} to {(until - start) / 1000:.1f} s"
                  f"  {what}: {text}")
        wrong += len(runs)
    if compared == 0:
        print("These two were not recorded at the same time.")
        return 1
    return 1 if wrong else 0


def two_runs(path_a, path_b):
    print(f"{'ship class':14} {'run':8} {'hits':>4} {'hull lost, median (range)':>28} "
          f"{'parts hit':>9} {'deaths':>6}")
    hits = {"openbc": losses(load(path_a)), "stock": losses(load(path_b))}
    for cls in sorted({h["class"] for run in hits.values() for h in run}):
        for run, found in hits.items():
            mine = [h for h in found if h["class"] == cls]
            if not mine:
                print(f"{cls:14} {run:8} {0:4}")
                continue
            hull = [h["drops"].get("hull", 0.0) for h in mine]
            parts = [sum(isinstance(k, int) for k in h["drops"]) for h in mine]
            spread = f"{statistics.median(hull):.1f}% ({min(hull):.1f}-{max(hull):.1f})"
            print(f"{cls:14} {run:8} {len(mine):4} {spread:>28} "
                  f"{statistics.median(parts):9.0f} {sum(h['died'] for h in mine):6}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("track", nargs="+")
    ap.add_argument("--runs", action="store_true",
                    help="the two files are from different games")
    args = ap.parse_args()
    if len(args.track) > 2 or (args.runs and len(args.track) != 2):
        ap.error("give one track, or two to compare")
    if args.runs:
        return two_runs(*args.track)
    if len(args.track) == 2:
        return same_game(*args.track)
    show(args.track[0])
    return 0


if __name__ == "__main__":
    sys.exit(main())
