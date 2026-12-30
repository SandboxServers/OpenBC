#!/usr/bin/env python3
"""Ours against the original, one scene, as two sets of runs.

    python tools/set_judge.py ORIGINAL_RUN... --against OUR_RUN...
                             [--first RUN_OF_THE_FIRST_SET...] [--pilot-proof]

--pilot-proof asks another thing: does a new pilot leave the original as it was? Both
sides are then runs of the original, the first with one pilot and the second with
another; in all else they have to be alike as ever, and pilot_proof.py judges them.

One run is held against the original's runs by stock_controls.py: what at least two of
them showed is within their spread. That alone lets through a thing the original does in
some of its runs and ours in none, since each run of ours looks like some original. So
over the whole set it is also asked how often: of every event, and of every number whose
originals fall into two clear groups (Fisher's exact test, both counts written out).
Under ALPHA the set is DIFFERENT, to be confirmed by a second set: with many scenes and
many readings a few fall under it by chance. A second
set is new runs of ours: with --first naming the first set's runs, both sides, one whose ours holds any of
its ours is NO COMPARISON (with --pilot-proof, ours are the new pilot's runs). The originals may be the same ones; how many are is said, since
an odd one among them weighs in both sets. Else, where the original itself does both
and either side has fewer than LEAST runs, the set is UNDECIDED and not MATCHED.

Whether a client at alert 0 tells the others that its shields went down goes by the
machine it runs on and where the games' clocks start (docs/validation/original-defects). So a scene with an alert order is
UNDECIDED unless both sets hold the same kinds of machine.
"""
import collections
import contextlib
import io
import math
import os
import sys

import group_judge
import scenes
import stock_controls as grader

ALPHA = 0.05
LEAST = 12      # runs a side before "as often" is taken for an answer
NUMBERS = ("hull", "shield", "system", "points")

MATCHED, DIFFERENT, UNDECIDED = grader.MATCHED, grader.DIFFERENT, "UNDECIDED"
NO_COMPARISON = grader.NO_COMPARISON


def fisher(k1, n1, k2, n2):
    """Two-sided p of k1 in n1 against k2 in n2: how likely a split at least as unlikely
    as this one, with these totals, by chance."""
    k, n = k1 + k2, n1 + n2
    def ways(x):
        return math.comb(n1, x) * math.comb(n2, k - x)
    seen = ways(k1)
    return sum(ways(x) for x in range(max(0, k - n2), min(k, n1) + 1)
               if ways(x) <= seen) / math.comb(n, k)


def shares(theirs, ours, tolerance):
    """[(what, k1, n1, k2, n2)] of all that the original does only some of the time.
    theirs and ours are [{name: (kind, value)}], one per run (group_judge.values_of)."""
    out = []
    for name in sorted({name for run in theirs for name in run}):
        a = [run[name] for run in theirs if name in run]
        b = [run[name] for run in ours if name in run]
        if not a or not b:
            continue
        if name.endswith("' happened"):
            k1 = sum(value == "True" for _, value in a)
            if 0 < k1 < len(a):
                out.append((name, k1, len(a), sum(v == "True" for _, v in b), len(b)))
        elif a[0][0] in NUMBERS:
            room = tolerance.get(a[0][0], tolerance.get("hull", 0)
                                 if a[0][0] == "system" else 0)
            groups = grader.grouped([value for _, value in a], room)
            if len(groups) != 2 or min(map(len, groups)) < 2:
                continue
            low = groups[0]
            k2 = sum(low[0] - room <= value <= low[-1] + room for _, value in b)
            out.append((f"{name} is {low[0]} to {low[-1]}", len(low), len(a), k2, len(b)))
    return out


def often(theirs, ours, tolerance):
    """(lines that differ, lines that are undecided) by how often things happen."""
    differs, open_ = [], []
    for name, k1, n1, k2, n2 in shares(theirs, ours, tolerance):
        p = fisher(k1, n1, k2, n2)
        line = f"{name}: original {k1} of {n1}, ours {k2} of {n2}, p {p:.3f}"
        if p < ALPHA:
            differs.append(line)
        elif min(n1, n2) < LEAST:
            open_.append(line)
    return differs, open_


def word_of(verdicts, differs, open_):
    """The set's word, from the runs' verdicts and how often things happened."""
    n = collections.Counter(verdicts)
    if n[NO_COMPARISON] == len(verdicts):
        return NO_COMPARISON
    if n[DIFFERENT] >= 2 or differs:
        return DIFFERENT
    if n[DIFFERENT] or n[grader.TO_CONFIRM] > len(verdicts) / 4 or open_:
        return UNDECIDED
    return MATCHED if n[MATCHED] >= len(verdicts) / 2 else UNDECIDED


def judge(originals, ours, one_run=12, first=(), pilot_proof=False):
    """among(), and a DIFFERENT over more than one machine judged machine by machine
    (stock_controls.on_same_machine)."""
    result = among(originals, ours, one_run, first, pilot_proof)
    if result[0] != DIFFERENT:
        return result
    about = [(f, grader.load(f)[1]) for f in ours]
    if any(a.get("server") == "ours" and a.get("server stopped") for _, a in about):
        return result       # no original is needed to say that this differs

    def again(theirs, mine):
        if min(len(theirs), len(mine)) < LEAST:
            return None
        judged = among(theirs, mine, one_run, first, pilot_proof)
        return None if judged[0] == NO_COMPARISON else judged

    results = grader.on_same_machine([(f, grader.load(f)[1]) for f in originals], about, again)
    if results is None:
        return result
    word, rests, lacking = grader.by_machine(results, lambda r: r[0])
    said = [(f"on {m}: {'too few' if r is None else r[0]}",
             sum(grader.flown_on(a) == m for _, a in about)) for m, r in results]
    said += [(f"on {m}: {line}", n) for m, r in rests for line, n in r[2]]
    differs = [f"on {m}: {line}" for m, r in rests for line in r[3]]
    open_ = [f"on {m}: {line}" for m, r in rests for line in r[4]]
    if word == grader.ELSEWHERE:
        open_.append(f"{word}: {', '.join(lacking)}")
    return word, result[1], said, differs, open_


def among(originals, ours, one_run=12, first=(), pilot_proof=False):
    """(word, runs' verdicts, readings of the runs that did not match, lines differing by
    share, lines undecided by share) of good runs' folders. One run is held against
    at most one_run originals; how often is counted over all of them."""
    why = unlike(originals, ours, pilot_proof) or repeated(first, ours)
    if why:
        return (NO_COMPARISON, [NO_COMPARISON] * len(ours), [(why, len(ours))], [], [])
    verdicts, seen = [], collections.Counter()
    ref = originals[:one_run]
    for i, run in enumerate(ours):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            verdict = grader.compare(ref[0], run, ref[1:], None, pilot_proof,
                                     [x for j, x in enumerate(ours) if j != i],
                                     apart=("pilot",) if pilot_proof else ())
        verdicts.append(verdict)
        if verdict != MATCHED:
            step, lines = "", []
            for line in out.getvalue().splitlines():
                if line.startswith(("DIFFERS", "TO BE", "NO COMPARISON")):
                    step = line.strip()[:90]
                elif line.startswith("          ") and "(unclear)" not in line \
                        and verdict in (DIFFERENT, grader.TO_CONFIRM):
                    lines.append(step + " | " + line.strip()[:150])
            if verdict == NO_COMPARISON:
                lines = [x.strip()[:200] for x in out.getvalue().splitlines()
                         if "NO COMPARISON" in x][:1]
            seen.update(set(lines[:6]))
    loaded = [[grader.load(f) for f in side] for side in (originals, ours)]
    scene = scenes.find(loaded[0][0][1]["scene"])
    # A returner's kept score is permitted, and is read past here as between two runs.
    for steps, about in loaded[1]:
        if about.get("server") == "ours":
            grader.past_returns(steps, [x for x, _ in loaded[0]],
                                scene["setup"].get("limits"))
    values = [[group_judge.values_of(steps, about, scene, folder)
               for (steps, about), folder in zip(side, folders)]
              for side, folders in zip(loaded, (originals, ours))]
    differs, open_ = often(*values, scene.get("tolerance", {}))
    kinds = grader.world_check.kinds_of(scene)
    bot = loaded[0][0][1].get("other") == "bot"
    # Each run by who it had itself: one may have turned somebody away.
    lack = [[why[0] for f, (steps, _) in zip(folders, side)
             for why in [grader.world_check.gaps(
                 f, list(grader.present(scene, True, steps)), bot, kinds)] if why]
            for side, folders in zip(loaded, (originals, ours))]
    # A record ours lacks more often than the original does is a finding of its own.
    if len(lack[1]) * len(originals) > len(lack[0]) * len(ours):
        open_ = open_ + [f"records with a gap: original {len(lack[0])} of {len(originals)}, "
                         f"ours {len(lack[1])} of {len(ours)}: {lack[1][0]}"]
    word = word_of(verdicts, differs, open_)
    said = seen.most_common(4)
    if lack[0]:
        used = len(ref)
        short = [why for why in lack[0] if any(why.endswith(f) for f in ref)]
        if short and used - len(short) >= grader.world_check.LEFT \
                and len(short) * grader.world_check.OUT_OF <= used:
            said.append((f"left out of the world check: {len(short)} of {used} originals, "
                         f"for a gap in their records: {short[0]}", len(short)))
    mixed = mixed_machines(scene, *[[about for _, about in side] for side in loaded])
    if mixed:
        word, open_ = UNDECIDED, [mixed] + open_
    return (word, verdicts, said, differs, open_)


def unlike(originals, ours, pilot_proof=False):
    """Why the two sets may not be counted together, None if they may. compare() looks at
    the runs it is given; how often is counted over every one."""
    same = grader.twice(originals + ours)
    if same:
        return f"a run is given twice: {same[0]} | {same[1]}"
    about = [grader.load(folder)[1] for folder in originals + ours]
    for key in grader.ALIKE_RUNS:
        if pilot_proof and key == "pilot":
            continue
        values = {grader.said(x, key) for x in about}
        if len(values) > 1:
            return f"not the same {key}: " + " | ".join(sorted(values))
    if pilot_proof:
        drawn = {x.get("no_draw") is None for x in about}
        if len(drawn) > 1:      # two things would be tried at once
            return "a pilot proof takes its runs all drawn or all undrawn"
        if any(x.get("server") != "stock" for x in about):
            return "a pilot proof takes runs of the original on both sides"
        sides = [{str(x.get("pilot")) for x in about[:len(originals)]},
                 {str(x.get("pilot")) for x in about[len(originals):]}]
        if any(len(x) != 1 or "None" in x for x in sides) or sides[0] == sides[1]:
            return ("a pilot proof takes one pilot a side, and two of them: "
                    + " against ".join(" and ".join(sorted(x)) for x in sides))
    return None


def identities(folder):
    """What one recording is, wherever it lies: its folder and its content."""
    return {os.path.normcase(os.path.realpath(folder)), grader.recording(folder)} - {None}


def repeated(first, ours):
    """Why ours are no second set beside the first set of ours, None if they are one. A set
    that only grew repeats nothing: it has to hold up on recordings the first did not.
    Each run of ours is held against each of the first: a run twice within one set says
    nothing of whether another is in both."""
    before = {}
    for folder in first:
        before.update(dict.fromkeys(identities(folder), folder))
    for folder in ours:
        for key in identities(folder):
            if key in before:
                return f"not a second set, it holds a run of the first: {before[key]} | {folder}"
    return None


def shared(first, originals):
    """What the verdict says of the originals the two sets share."""
    theirs = [f for f in first if grader.load(f)[1].get("server") == "stock"]
    if not theirs:
        return "how many originals the first set shares is not known: none of its own named"
    before = set().union(*map(identities, theirs))
    return (f"{sum(bool(identities(f) & before) for f in originals)} of the {len(originals)} "
            f"originals were in the first set too, which had {len(theirs)}")


def mixed_machines(scene, theirs, ours):
    """Why the two sets cannot be told apart by this scene, None if they can. theirs and
    ours are the runs' run.json."""
    if not any("alert" in rule["do"].split() for rule in scene["steps"]):
        return None
    systems = [{str((about.get("machine info") or {}).get("system")) for about in side}
               for side in (theirs, ours)]
    kinds = [{grader.silent_at_alert_0(about) for about in side} for side in (theirs, ours)]
    if len(kinds[0]) == len(kinds[1]) == 1 and kinds[0] == kinds[1]:
        return None
    return ("an alert order, and not one kind of machine on both sides: original "
            f"{sorted(systems[0])}, ours {sorted(systems[1])}")


def good(folders):
    """The runs that count: neither spoiled, nor flown by a machine not judged for it,
    nor outside their limit, nor invalid."""
    out = []
    for folder in folders:
        steps, about = grader.load(folder)
        if about and steps and not about.get("spoiled") and not grader.untrusted(about, folder) \
                and not grader.outside_limit(about) \
                and not grader.invalid(steps, scenes.find(about["scene"]), False):
            out.append(folder)
        else:
            print(f"left out: {os.path.basename(folder)}")
    return out


def main():
    args = sys.argv[1:]
    pilot_proof = "--pilot-proof" in args
    args = [x for x in args if x != "--pilot-proof"]
    if "--against" not in args:
        sys.exit(__doc__)
    cut = args.index("--against")
    rest, first = args[cut + 1:], []
    if "--first" in rest:       # ours are to confirm what these, ours as well, showed
        rest, first = rest[:rest.index("--first")], rest[rest.index("--first") + 1:]
        if not first:
            sys.exit(__doc__)
    if pilot_proof:     # every run goes in, a failed one of the new side tells too
        why = repeated(first, rest)     # a second set of the new pilot's, as of ours
        if why:
            print(f"{grader.NO_COMPARISON}: {why}")
            return
        word, lines = __import__("pilot_proof").judge(args[:cut], rest)
        print(*lines, sep="\n")
        before = set().union(*map(identities, first))
        print(f"{word}: pilot proof by shares"
              + (f"; {sum(bool(identities(f) & before) for f in args[:cut])} of the {cut} old "
                 "runs were in the first set too" if first else ""))
        return
    originals, ours = good(args[:cut]), good(rest)
    if not originals or not ours:
        sys.exit("no good runs on one side")
    word, verdicts, seen, differs, open_ = judge(originals, ours, first=first,
                                                  pilot_proof=pilot_proof)
    for line, n in seen:
        print(f"{n}x {line}")
    for line in differs:
        print(f"differs by how often: {line}")
    for line in open_:
        print(f"undecided by how often: {line}")
    print(f"{word}: {len(originals)} originals, {len(ours)} ours, "
          + ", ".join(f"{n} {k}" for k, n in collections.Counter(verdicts).items())
          + (f"; {shared(first, originals)}" if first else ""))


if __name__ == "__main__":
    main()
