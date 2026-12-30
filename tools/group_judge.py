#!/usr/bin/env python3
"""Does a machine, or a faster clock, play a scene as the reference does? All its runs of
one scene on one server are held against all reference runs of that scene, as two groups.
One run against the reference is stock_controls.py --compare; this is not for that, and
not for a server against a server.

    python tools/group_judge.py REFERENCE_RUN... --against RUN...

The test, fixed beforehand. Every value the grader reads (stock_controls.py: what a screen
shows, what it measures, what happened, where a ship is, whether the run is valid) is one
column over the runs of both groups.

  a number        two-sample Kolmogorov-Smirnov with the scene's tolerance taken off:
                  the largest share by which one group lies below some x while the other
                  does not lie below x + tolerance. A shift within the tolerance is 0.
  anything else   how often each outcome comes: total variation distance of the two.

And one value of each run: how many of its values the reference never showed (outside
its range and the tolerance, or an outcome it did not have); a reference run is held
against the other reference runs. More of them in the judged group counts against it.

Its p-value is the share of all ways to split the runs into two groups of these sizes
that give a difference at least as large (all ways counted, or 20000 drawn with a fixed
seed). A scene has hundreds of values, most of them bound up with each other, so the
smallest p-value over all of them is judged against how small the smallest comes out in
the same splits (Westfall and Young). DIFFERENT when that is ALPHA or less.

LEAST runs judged, and LEAST_REFERENCE reference runs from SITTINGS sittings, or TOO
FEW. A sitting is what was flown within an hour of its first flight: one afternoon's
runs hang together and do not show how far the original's runs lie apart. A reference
run in which a game halted longer than the scene's limit for speed allows is left out,
at any speed. MATCHED never says the two are the same: it says from how many odd runs on
a difference would have shown.

DIFFERENT counts only against originals flown on the machines the judged runs were flown
on: the original itself comes out otherwise on some (a shield refill of 82 on one, 70 on
others). So it is judged again beside those originals alone, and where a machine has
none, or all together too few, it reads NEEDS AN ORIGINAL FROM THE SAME MACHINE. A
MATCHED across machines stands, and so does a server of ours that stopped.

A single run is held against the original's runs by stock_controls.py. Where those differ
among themselves, a value at least two of them showed is within their spread, one that a
single run showed is undecided, one that none showed is a flag. How often each comes is
asked here, and only here.
"""
import bisect
import itertools
import json
import math
import os
import random
import sys

import scenes
import stock_controls as grader

ALPHA = 0.01        # for one scene on one server
LEAST = 12          # runs judged
LEAST_REFERENCE = 30
SITTINGS, APART = 3, 3600
EXACT = 20000       # splits counted one by one up to here, drawn beyond

MATCHED, DIFFERENT, TOO_FEW, NO_COMPARISON = "MATCHED", "DIFFERENT", "TOO FEW", "NO COMPARISON"
ELSEWHERE = "NEEDS AN ORIGINAL FROM THE SAME MACHINE"


NO_BASE = "the Starbase's place is not recorded"


def without_base(groups):
    """The folders whose record lacks the Starbase a ship was put beside. The mark is
    taken out of their values: it is no outcome, but with it nothing may be MATCHED.
    groups is [[(folder, values)]]."""
    return [folder for group in groups for folder, values in group
            if values.pop(NO_BASE, None)]


def values_of(steps, about, scene, folder=None):
    """{name of a value: (kind, value)} of one run: "" for an outcome, else what kind of
    number. A run that is not valid has only that."""
    why = grader.invalid(steps, scene, about.get("other") == "bot")
    if why:
        return {"the run is valid": ("", "no")}
    out = {"the run is valid": ("", "yes")}
    if folder:
        steps, _ = grader.past_ghosts(steps, scene, about, folder)
    steps = grader.sound(steps, scene)
    if folder:
        steps = grader.from_starbase(steps, scene, folder)
    if any(ship.get("no Starbase") for step in steps for side in grader.SCREENS
           for ship in (step.get(side) or {}).get("ships", {}).values()):
        out[NO_BASE] = ("", "yes")
    there = list(grader.present(scene))
    for i, rule in enumerate(scene["steps"]):
        sides = [x for x in grader.SCREENS if steps[i].get(x)]
        lacking = grader.missing(scene["steps"], there, [steps], i)
        for side in sides:
            at = f"step {i + 1} '{rule['do']}', {side}"
            before = steps[i - 1].get(side) if i else None
            over = grader.round_over([steps], i, side)     # no ship is listed then
            for event in rule["events"]:
                if not (over and grader.needed(event, side)) and not any(
                        (side, n, f) in lacking for n, f, _ in grader.needed(event, side)):
                    out[f"{at}: '{event}' happened"] = (
                        "", str(grader.happened(event, before, steps[i][side], side)))
            step = grader.without(steps, i, side, rule)
            seen = grader.seen(step, side, rule["look"], steps[i - 1] if i else None)
            for key, value in grader.known_of(seen, side, lacking).items():
                out[f"{at} sees {key}"] = ("", str(value))
            numbers = grader.known_of(grader.measured(step, side, rule["look"]), side, lacking)
            for key, (kind, value, _) in numbers.items():
                out[f"{at} sees {key}"] = (kind, value)
            for name in sorted(there[i]):
                ship = steps[i][side]["ships"][name]
                if (side, name, "at") in lacking or not ship["at"] or ship.get("on its way"):
                    continue
                last = before["ships"][name]["at"] if before else None
                kind = ("moving" if last and grader.apart(last, ship["at"]) > 0.5
                        else "resting")
                for axis, x in zip("xyz", ship["at"]):
                    out[f"{at} has {name} at {axis}"] = (kind, x)
    return out


def room(kind, tolerance):
    """How far apart two numbers of a kind may be and still be the same."""
    return {"moving": grader.UNDER_WAY, "resting": grader.AT_REST}.get(kind,
                                                                      tolerance.get(kind, 0))


def bits(mask):
    return bin(mask).count("1")


def splits(total, judged):
    """The judged group of every way to split, as bit masks; the real one first."""
    real = ((1 << judged) - 1) << (total - judged)
    if math.comb(total, judged) <= EXACT:
        rest = [sum(1 << i for i in c) for c in itertools.combinations(range(total), judged)]
        rest.remove(real)
    else:
        draw = random.Random(1)
        rest = [sum(1 << i for i in draw.sample(range(total), judged))
                for _ in range(EXACT)]
    return [real, *rest]


def statistic(column, numeric, tolerance):
    """A function of the judged group's mask giving how far apart the two groups are.
    column has one value per run, None where the run has none."""
    have = sum(1 << i for i, x in enumerate(column) if x is not None)
    if numeric:
        marks = []
        for x in sorted({v for v in column if v is not None}):
            below = sum(1 << i for i, v in enumerate(column) if v is not None and v <= x)
            wide = sum(1 << i for i, v in enumerate(column)
                       if v is not None and v <= x + tolerance + 1e-9)
            marks.append((below, wide))

        def apart(judged):
            other = have & ~judged
            n, m = bits(have & judged), bits(other)
            if not n or not m:
                return 0.0
            most = 0.0
            for below, wide in marks:
                most = max(most, bits(below & judged) / n - bits(wide & other) / m,
                           bits(below & other) / m - bits(wide & judged) / n)
            return round(most, 9)
    else:
        outcomes = [sum(1 << i for i, v in enumerate(column) if v == x)
                    for x in sorted({v for v in column if v is not None})]

        def apart(judged):
            other = have & ~judged
            n, m = bits(have & judged), bits(other)
            if not n or not m:
                return 0.0
            return round(sum(abs(bits(o & judged) / n - bits(o & other) / m)
                             for o in outcomes) / 2, 9)
    return apart


def unseen(column, numeric, tolerance, judged):
    """Which runs have a value here that the reference never showed: a judged run against
    all reference runs, a reference run against the other reference runs."""
    reference = [x for i, x in enumerate(column) if x is not None and not judged >> i & 1]
    if len(reference) < 2:
        return []
    out = []
    if numeric:
        ordered = sorted(reference)
        for i, x in enumerate(column):
            if x is None:
                continue
            low, high = ordered[0], ordered[-1]
            if not judged >> i & 1:     # without itself
                low, high = (ordered[1] if x == low else low,
                             ordered[-2] if x == high else high)
            if not low - tolerance - 1e-9 <= x <= high + tolerance + 1e-9:
                out.append(i)
    else:
        counts = {}
        for x in reference:
            counts[x] = counts.get(x, 0) + 1
        for i, x in enumerate(column):
            if x is not None and counts.get(x, 0) <= (0 if judged >> i & 1 else 1):
                out.append(i)
    return out


def compare_groups(reference, judged, tolerance):
    """(family p-value, [(own p-value, name, the two groups' values)]) of two lists of
    values_of. The list is sorted, smallest p first."""
    runs = [*reference, *judged]
    all_splits = splits(len(runs), len(judged))
    total = len(all_splits)
    least = [1.0] * total
    columns, done, found = {}, {}, []
    strange = [[0] * len(runs) for _ in all_splits]     # values never shown, per run
    for name in dict.fromkeys(k for r in runs for k in r):
        kind = next(r[name][0] for r in runs if name in r)
        column = tuple(r[name][1] if name in r else None for r in runs)
        columns[name] = (kind, column)
        # A value that some runs do not have at all is itself an outcome.
        if None in column:
            columns[name + " (is there)"] = ("", tuple(str(x is not None) for x in column))
    for name, (kind, column) in columns.items():
        if len({x for x in column if x is not None}) < 2:
            continue
        key = (kind, column)
        if key not in done:
            apart = statistic(column, bool(kind), room(kind, tolerance))
            values = [apart(mask) for mask in all_splits]
            ordered = sorted(values)
            ps = [(total - bisect.bisect_left(ordered, v)) / total for v in values]
            least = list(map(min, least, ps))
            never = [unseen(column, bool(kind), room(kind, tolerance), mask)
                     for mask in all_splits]
            done[key] = ps[0], never
        for counts, never in zip(strange, done[key][1]):
            for i in never:
                counts[i] += 1
        found.append((done[key][0], name, column))
    # One more value of the same family: how many of its values a run has that the
    # reference never showed. Many small oddities, none of them often, show only here.
    more = []
    for mask, counts in zip(all_splits, strange):
        inside = sum(c for i, c in enumerate(counts) if mask >> i & 1)
        more.append(inside / len(judged) - (sum(counts) - inside) / len(reference))
    ordered = sorted(more)
    ps = [(total - bisect.bisect_left(ordered, v - 1e-9)) / total for v in more]
    least = list(map(min, least, ps))
    found.append((ps[0], "values the reference never showed, of each run",
                  tuple(strange[0])))
    family = sum(x <= least[0] + 1e-12 for x in least) / total
    return family, sorted(found, key=lambda f: f[0])


def sittings(abouts):
    """In how many sittings these runs were flown, by their run.json's "began"."""
    count, start = 0, None
    for began in sorted(a["began"] for a in abouts if a.get("began") is not None):
        if start is None or began - start >= APART:
            count, start = count + 1, began
    return count


def halted(about):
    """Why a reference run is left out for a halt, None if it stays."""
    scene = str(about.get("scene", "")).split(" ")[0]
    with open(grader.LIMITS, encoding="utf-8") as f:
        limit = json.load(f).get(scene)
    halts = [h for h in (about.get("halt ms") or {}).values() if h is not None]
    if limit and halts and max(halts) > limit["halt_ms"]:
        return f"a game halted {max(halts)} ms, and '{scene}' allows {limit['halt_ms']}"
    return None


def shows(judged, reference):
    """The least number of judged runs with something the reference never did that is
    enough for DIFFERENT."""
    return next((k for k in range(1, judged + 1)
                 if math.comb(judged, k) / math.comb(judged + reference, k) <= ALPHA), None)


recording, twice = grader.recording, grader.twice


def flown_on(about):
    """The machine a run was flown on. Runs from before the farm name none: they were
    flown on this PC."""
    return about.get("machine") or "this-pc"


def judge(reference, runs):
    """(verdict, lines) of run folders held against reference folders, one scene on one
    server each."""
    verdict, lines, seen = among(reference, runs)
    if verdict != DIFFERENT or seen is None:
        return verdict, lines
    theirs, ours = seen
    machines = {flown_on(a) for _, a in ours}
    here = [f for f, a in theirs if flown_on(a) in machines]
    lacking = machines - {flown_on(a) for _, a in theirs}
    if not lacking and len(here) == len(theirs):
        return verdict, lines
    where = ", ".join(sorted(lacking or machines))
    if not lacking:
        again, said, _ = among(here, runs)
        if again not in (TOO_FEW, NO_COMPARISON):
            return again, [f"beside the originals of {where} alone:", *said]
        lines = lines + said
    return ELSEWHERE, lines + [f"{ELSEWHERE}: {where}"]


def among(reference, runs):
    """judge() against whatever originals are given: (verdict, lines, the two groups'
    (folder, run.json), or None where no original is needed to say so)."""
    lines = []
    same = twice([*reference, *runs])
    if same:    # counted twice it would weigh twice
        return NO_COMPARISON, [f"NO COMPARISON: one recording is given twice: {same[0]} | "
                               f"{same[1]}"], None
    groups, abouts = [], ([], [])       # of every run, the ones left out too
    for number, folders in enumerate((reference, runs)):
        group = []
        for folder in folders:
            try:
                steps, about = grader.load(folder)
                abouts[number].append((folder, about))
                why = (grader.outside_limit(about) if about else "no run.json") \
                    or (None if steps else "no record") \
                    or (halted(about) if number == 0 else None)
                if number == 0 and not why:
                    # An invalid run holds nothing to compare with. Two groups that fail
                    # alike would else be told MATCHED.
                    why = grader.invalid(steps, scenes.find(about["scene"]),
                                         about.get("other") == "bot")
            except ValueError as error:
                steps, about, why = None, None, f"a record cannot be read: {error}"
            if why:
                lines.append(f"left out: {folder}: {why}")
            else:
                group.append((folder, steps, about))
        groups.append(group)
    # What stopped is counted in runs left out for being unfinished too, but a run that is
    # spoiled, too slow or outside its limit counts neither way (stock_controls.py).
    abouts = tuple([(f, a) for f, a in x
                    if a and not grader.behind(a) and not grader.outside_limit(a)] for x in abouts)
    # ...and only runs that compare at all can say that ours differs
    flown_alike = [a for x in abouts for _, a in x]
    for key in grader.ALIKE_RUNS:
        if key in ("speed", "server"):      # what is judged may be the speed
            continue
        values = {grader.said(a, key) for a in flown_alike}
        if len(values) > 1:
            return NO_COMPARISON, lines + [f"NO COMPARISON: not the same {key}: "
                                           + " | ".join(sorted(values))], None
    if any(len({a.get("server") for _, a in x}) > 1 for x in abouts):
        return NO_COMPARISON, lines + ["NO COMPARISON: a group has runs on both servers"], None
    stopped = [f for f, a in abouts[1]
               if a.get("server") == "ours" and a.get("server stopped")]
    if stopped:     # no chance in that, whatever the others did
        return grader.DIFFERENT, lines + [f"DIFFERENT: our server stopped: {stopped[0]}"], None
    theirs, ours = (sum(bool(a.get("games crashed")) for _, a in x) for x in abouts)
    if theirs or ours:
        lines.append(f"a game crashed in {ours} of {len(abouts[1])} runs of ours and in "
                     f"{theirs} of {len(abouts[0])} of the original")
        # Games crash on the original too: twice, and at over twice its rate, is ours.
        if ours >= 2 and ours * len(abouts[0]) > 2 * theirs * len(abouts[1]):
            return grader.DIFFERENT, lines + ["DIFFERENT: a game crashed"], abouts
    if not all(groups):
        return NO_COMPARISON, lines + ["NO COMPARISON: a group has no run to judge"], None
    every = groups[0] + groups[1]
    scene = scenes.find(every[0][2]["scene"])
    reference, judged = ([values_of(s, a, scene, f) for f, s, a in g] for g in groups)
    blind = without_base([[(f, v) for (f, _, _), v in zip(g, values)]
                          for g, values in zip(groups, (reference, judged))])
    counts = f"{len(judged)} runs against {len(reference)}"
    flown = sittings([a for _, _, a in groups[0]])
    if len(judged) < LEAST or len(reference) < LEAST_REFERENCE or flown < SITTINGS:
        return TOO_FEW, lines + [f"TOO FEW: {counts} from {flown} sittings, the least are "
                                 f"{LEAST} against {LEAST_REFERENCE} from {SITTINGS}"], None
    valid = [sum(v["the run is valid"][1] == "yes" for v in g) for g in (reference, judged)]
    counts += f" ({valid[0]} and {valid[1]} valid)"
    family, found = compare_groups(reference, judged, scene.get("tolerance", {}))
    verdict = DIFFERENT if family <= ALPHA else MATCHED
    if verdict == MATCHED and (valid[1] < LEAST or valid[0] < LEAST_REFERENCE):
        # Runs that fail hold nothing that could be alike.
        return NO_COMPARISON, lines + [f"NO COMPARISON: too few valid runs: {counts}"], None
    if verdict == MATCHED and blind:
        return NO_COMPARISON, lines + [f"NO COMPARISON: {NO_BASE} in {len(blind)} runs, "
                                       f"as {blind[0]}: {counts}"], None
    for p, name, column in found[:8]:
        if p > 0.05:
            break
        lines.append(f"  {name}: p {p:.4f}: {shown(column[:len(reference)])} | "
                     f"{shown(column[len(reference):])}")
    said = (f"no difference found that {len(judged)} runs would show from "
            f"{shows(len(judged), len(reference))} of {len(judged)} on; "
            if verdict == MATCHED else "")
    if verdict == MATCHED and ours and groups[1][0][2].get("server") == "ours":
        verdict, said = grader.TO_CONFIRM, "a game crashed; "
    lines.append(f"{verdict}: {said}{counts} from {flown} sittings, {len(found)} values "
                 f"that are not the same in every run, family p {family:.4f}")
    return verdict, lines, abouts


def shown(values):
    counts = {}
    for x in values:
        counts[x] = counts.get(x, 0) + 1
    return ", ".join(f"{x} ({n})" if n > 1 else f"{x}" for x, n in
                     sorted(counts.items(), key=lambda c: str(c[0])))[:120]


def main():
    args = sys.argv[1:]
    if "--against" not in args:
        sys.exit(__doc__)
    cut = args.index("--against")
    verdict, lines = judge(args[:cut], args[cut + 1:])
    print(*lines, sep="\n")
    return 0 if verdict == MATCHED else 1


if __name__ == "__main__":
    sys.exit(main())
