"""MOTION-03 and the field kinds of VIEW-07, by the rules of docs/validation/m2-open-checks.md.

python tools/m2_judge.py motion --stock RUN RUN RUN --ours RUN RUN RUN   (scene m2engines)
python tools/m2_judge.py kinds --stock RUN RUN RUN --ours RUN RUN RUN    (scene m2damaged, tapped)

A flight that did not do its steps is left out, and counts neither way.
m2engines from version 3 is judged by the page's rule of 1 January for new flights.

Exit code 0 the same, 1 different, 2 more flights needed or not to be told."""
import argparse
import csv
import json
import math
import os
import statistics
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import update_rates                                         # noqa: E402
import view_packets                                         # noqa: E402
import wire_view                                            # noqa: E402

# The six parts of m2engines in the order flown; the second is the whole ship's.
PARTS = ("tractor on it", "whole", "asked 125%", "asked 25%", "damaged to 60%",
         "disabled at 10%")
WHOLE_SHIP = 1
# reading: (what it is called, margin as a part of the value, margin at least)
READINGS = {"top": ("top speed", 0.02, 0.1), "accel": ("speed 3 s after fly 100", 0.10, 0.3),
            "brake": ("speed 3 s after fly 0", 0.10, 0.3), "turn": ("rate of turn", 0.05, 1.0)}
COARSE = ("accel", "brake")
OTHER_MARGIN = 0.05
NEW_RULE_FROM = 3           # the scene version the rule for new flights applies to
RAMP_AFTER = 8.0            # a ramp is followed this long past its step's watch
RATES = {"accel_rate": "speed gained a second", "brake_rate": "speed lost a second"}
KINDS = ((view_packets.WHOLE, "place"), (view_packets.OFFSET, "place change"),
         (view_packets.FORWARD, "forward"), (view_packets.UP, "up"),
         (view_packets.SPEED, "speed"), (view_packets.SYSTEMS, "systems"),
         (view_packets.WEAPONS, "weapons"), (view_packets.CLOAK, "cloak"))
DIRECTIONS = ("owner to server", "server to owner", "server to other")
STILL = "still"             # the turn rate of a ship that did not move
SCENES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "validation",
                      "scenes.json")


def rows_of(path, ship):
    """[(seconds, speed, (x, y, z))] of the named ship in a pilot's table."""
    out = []
    with open(path, encoding="utf-8", errors="replace", newline="") as f:
        for row in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
            if row["kind"] == "ship" and row["name"] == ship:
                out.append((int(row["wall_ms"]) / 1000.0, float(row["speed"]),
                            (float(row["x"]), float(row["y"]), float(row["z"]))))
    return out


def between(rows, first, last):
    return [r for r in rows if first <= r[0] <= last]


def speed_at(rows, when):
    """The speed in the row nearest to `when`; None without one within a second."""
    near = min(rows, key=lambda r: abs(r[0] - when), default=None)
    return near[1] if near and abs(near[0] - when) <= 1.0 else None


def top_speed(rows, step):
    speeds = [r[1] for r in between(rows, step["ended"] - 5.0, step["ended"])]
    return statistics.median(speeds) if speeds else None


def turn_rate(rows, step):
    """Degrees a second the direction of travel turns over the step's last 4 s; STILL
    for a ship the rows show not moving, None where they do not say."""
    window = between(rows, step["ended"] - 5.0, step["ended"])
    if len(window) >= 4 and all(math.dist(a[2], b[2]) < 0.05
                                for a, b in zip(window, window[1:])):
        return STILL
    ways = []
    for (t0, _, a), (t1, _, b) in zip(window, window[1:]):
        way = tuple(q - p for p, q in zip(a, b))
        length = math.sqrt(sum(c * c for c in way))
        if length < 0.05 or t1 <= t0:
            return None
        ways.append(((t0 + t1) / 2.0, tuple(c / length for c in way)))
    if len(ways) < 3:
        return None
    turned = sum(math.degrees(math.acos(max(-1.0, min(1.0, sum(p * q for p, q in zip(a, b))))))
                 for (_, a), (_, b) in zip(ways, ways[1:]))
    return turned / (ways[-1][0] - ways[0][0])


def rate(rows, step, top, later=()):
    """Speed gained or lost a second between the first and last rows, from the order to
    8 s past the step but not past the next 'fly' order among the later steps, with a
    speed between 5 and 95 percent of the run's top; None with
    fewer than two."""
    if not top:
        return STILL if top == 0 else None
    ramp = [r for r in between(rows, step["began"], min(
        [step["ended"] + RAMP_AFTER] +
        [s["began"] for s in later if s["what"].startswith("fly ")]))
            if 0.05 * top < r[1] < 0.95 * top]
    if len(ramp) < 2 or ramp[-1][0] <= ramp[0][0]:
        return None
    return abs(ramp[-1][1] - ramp[0][1]) / (ramp[-1][0] - ramp[0][0])


def motion_of(steps, own, other):
    """One run's six parts: [{"top", "accel", "brake", "turn", "other"}]."""
    starts = [i for i, s in enumerate(steps) if s["what"] == "fly 100"]
    if len(starts) != len(PARTS):
        raise ValueError(f"{len(starts)} times 'fly 100', not {len(PARTS)}")
    out = []
    for i in starts:
        ahead, turn, _, stop = steps[i:i + 4]
        if (turn["what"], stop["what"]) != ("turn 0 0 100", "fly 0"):
            raise ValueError(f"step {i}: not the steps of m2engines")
        top, seen = top_speed(own, ahead), top_speed(other, ahead)
        out.append({"accel_rate": rate(own, ahead, top, steps[i + 1:]),
                    "brake_rate": rate(own, stop, top, steps[i + 4:]),
                    "ratio": STILL if top == 0 and seen == 0 else
                    seen / top if top and seen is not None else None,
                    "top": top, "accel": speed_at(own, ahead["began"] + 3.0),
                    "brake": speed_at(own, stop["began"] + 3.0), "turn": turn_rate(own, turn),
                    "other": seen})
    return out


def margin(value, share, least):
    return max(abs(value) * share, least)


def range_of(runs, part, reading):
    """(lowest, highest) of the runs' values, None where a run has none; None if none."""
    values = [run[part][reading] for run in runs]
    if values and all(v == STILL for v in values):
        return STILL
    if not values or any(v is None or v == STILL for v in values):
        return None
    return min(values), max(values)


def median_within(stock, ours, part, reading, share, add):
    """(verdict, what was found): ours' median within the original's range, widened."""
    theirs, mine = range_of(stock, part, reading), range_of(ours, part, reading)
    if theirs == STILL and mine == STILL:
        return "same", "neither moves"
    if not isinstance(theirs, tuple) or not isinstance(mine, tuple):
        return "not told", (f"original {[r[part][reading] for r in stock]}, "
                            f"ours {[r[part][reading] for r in ours]}")
    middle = statistics.median(run[part][reading] for run in ours)
    good = theirs[0] * (1 - share) - add <= middle <= theirs[1] * (1 + share) + add
    return "same" if good else "different", (f"original {theirs[0]:.3f}..{theirs[1]:.3f}, "
                                             f"ours' median {middle:.3f}")


def judge_motion(stock, ours, new=False):
    """[(part, reading, "same" | "different" | "more flights" | "not told" |
    "shows nothing", what was found)]."""
    out = []
    for part, name in enumerate(PARTS):
        for reading, (_, share, least) in READINGS.items():
            if new and reading in COARSE:
                continue
            theirs, mine = range_of(stock, part, reading), range_of(ours, part, reading)
            if theirs == STILL and mine == STILL:
                out.append((name, reading, "same", "neither moves"))
                continue
            if not isinstance(theirs, tuple) or not isinstance(mine, tuple):
                out.append((name, reading, "not told",
                            f"original {[r[part][reading] for r in stock]}, "
                            f"ours {[r[part][reading] for r in ours]}"))
                continue
            low = theirs[0] - margin(theirs[0], share, least)
            high = theirs[1] + margin(theirs[1], share, least)
            good = low <= mine[0] and mine[1] <= high
            verdict = "same" if good else "more flights" if reading in COARSE else "different"
            out.append((name, reading, verdict,
                        f"original {theirs[0]:.2f}..{theirs[1]:.2f}, "
                        f"ours {mine[0]:.2f}..{mine[1]:.2f}"))
        pairs = [(run[part]["top"], run[part]["other"]) for run in ours]
        if new:
            for reading in RATES:
                out.append((name, reading,
                            *median_within(stock, ours, part, reading, 0.10, 0.0)))
            out.append((name, "other", *median_within(stock, ours, part, "ratio", 0.0,
                                                      OTHER_MARGIN)))
        elif any(a is None or b is None for a, b in pairs):
            out.append((name, "other", "not told", f"owner, other: {pairs}"))
        else:
            good = all(abs(b - a) <= abs(a) * OTHER_MARGIN for a, b in pairs)
            out.append((name, "other", "same" if good else "different",
                        "owner/other " + ", ".join(f"{a:.2f}/{b:.2f}" for a, b in pairs)))
        # A part says something of its cause only if the original tells it apart.
        a, b = range_of(stock, part, "top"), range_of(stock, WHOLE_SHIP, "top")
        if part != WHOLE_SHIP and isinstance(a, tuple) and isinstance(b, tuple) \
                and a[0] <= b[1] and b[0] <= a[1]:
            out.append((name, "cause", "shows nothing",
                        f"original's top {a[0]:.2f}..{a[1]:.2f}, whole ship "
                        f"{b[0]:.2f}..{b[1]:.2f}"))
    return out


def field_kinds(messages):
    """({direction: set of kinds}, updates that did not decode) of one run's messages."""
    updates = [(way, at, body) for _, way, at, _, body in messages
               if body and body[0] == update_rates.UPDATE]
    own = {}
    for way, at, body in updates:
        if way == "C>S" and len(body) >= 5:
            own.setdefault(at, set()).add(wire_view.ship_of(body))
    kinds, bad = {d: set() for d in DIRECTIONS}, 0
    for way, at, body in updates:
        found = view_packets.parse(body) if len(body) >= 10 else None
        if found is None:
            bad += 1
            continue
        to = DIRECTIONS[0] if way == "C>S" else \
            DIRECTIONS[1] if wire_view.ship_of(body) in own.get(at, ()) else DIRECTIONS[2]
        kinds[to].update(name for bit, name in KINDS if found["flags"] & bit)
    return kinds, bad


def judge_kinds(stock, ours):
    """[(direction, "same" | "different" | "not told", what was found)]. A kind that
    the original sends in any run and ours in none, or the reverse, is a difference."""
    out = []
    for direction in DIRECTIONS:
        theirs = set().union(*(kinds[direction] for kinds, _ in stock))
        mine = set().union(*(kinds[direction] for kinds, _ in ours))
        verdict = "not told" if not theirs and not mine else \
            "same" if theirs == mine else "different"
        found = ", ".join(sorted(theirs)) or "nothing"
        if theirs != mine:
            found += (f"; only the original: {', '.join(sorted(theirs - mine)) or '-'};"
                      f" only ours: {', '.join(sorted(mine - theirs)) or '-'}")
        out.append((direction, verdict, found))
    bad = sum(n for _, n in stock), sum(n for _, n in ours)
    out.append(("decoding", "same" if bad == (0, 0) else "not told",
                f"updates that did not decode: original {bad[0]}, ours {bad[1]}"))
    return out


def why_invalid(folder, definitions):
    """Why a flight does not count, None if it does: every step of its scene was flown
    and answered as the scene says, and no game crashed."""
    try:
        with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
            run = json.load(f)
        with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
            flown = json.load(f)
    except (OSError, ValueError) as error:
        return f"not readable: {error}"
    name, version = (run.get("scene", "").split() + ["", ""])[:2]
    wanted = next((d["steps"] for d in definitions.get(name, [])
                   if str(d["version"]) == version), None)
    if wanted is None:
        return f"its scene is not known: {run.get('scene')!r}"
    if run.get("games crashed") != 0:
        return f"games crashed: {run.get('games crashed')}"
    if len(flown) != len(wanted):
        return f"{len(flown)} steps flown of {len(wanted)}"
    for number, (did, should) in enumerate(zip(flown, wanted)):
        if did.get("what") != should["do"] or did.get("answer") != should["answer"]:
            return (f"step {number} {should['do']!r}: answered {did.get('answer')!r}, "
                    f"not {should['answer']!r}")
    return None


def version_of(folder):
    with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
        return int(json.load(f)["scene"].split()[1])


def motion_run(folder):
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        steps = json.load(f)
    return motion_of(steps, rows_of(os.path.join(folder, "alpha.tsv"), "Alpha"),
                     rows_of(os.path.join(folder, "beta.tsv"), "Alpha"))


def kinds_run(folder):
    return field_kinds(wire_view.messages(os.path.join(folder, "wire.tsv")))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("what", choices=("motion", "kinds"))
    parser.add_argument("--stock", nargs="+", required=True)
    parser.add_argument("--ours", nargs="+", required=True)
    args = parser.parse_args(argv)
    read, judge = (motion_run, judge_motion) if args.what == "motion" \
        else (kinds_run, judge_kinds)
    with open(SCENES, encoding="utf-8") as f:
        definitions = json.load(f)
    valid = []
    for side, folders in (("original", args.stock), ("ours", args.ours)):
        valid.append([])
        for folder in folders:
            why = why_invalid(folder, definitions)
            if why:
                print(f"left out, {side}: {folder}: {why}")
            else:
                valid[-1].append(folder)
    print(f"valid flights: original {len(valid[0])}, ours {len(valid[1])}")
    if not all(valid):
        print("nothing to compare")
        return 2
    extra = {}
    if args.what == "motion":
        new = {version_of(f) >= NEW_RULE_FROM for side in valid for f in side}
        if len(new) > 1:
            print("flights of before and after the new rule cannot be judged together")
            return 2
        extra["new"] = new.pop()
        print("judged by the rule " + ("for new flights" if extra["new"] else "of 31 December"))
    results = judge([read(r) for r in valid[0]], [read(r) for r in valid[1]], **extra)
    for row in results:
        print("  ".join(f"{cell:24}" for cell in row[:-1]) + "  " + row[-1])
    verdicts = {row[-2] for row in results}
    if min(map(len, valid)) < 3:
        print("fewer than three valid flights of a server: no pass")
        verdicts.add("more flights")
    return 1 if "different" in verdicts else \
        2 if verdicts & {"more flights", "not told"} else 0


if __name__ == "__main__":
    sys.exit(main())
