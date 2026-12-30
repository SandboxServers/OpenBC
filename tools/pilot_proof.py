#!/usr/bin/env python3
"""Does a new pilot leave the original as it was? Runs of the original with one pilot
against runs of it with another, one scene.

    python tools/set_judge.py OLD... --against NEW... --pilot-proof

Judged by shares, not run by run: the original itself does some things only now and then,
and a rule that counts single runs fails proofs by luck, the more often the more runs
there are (29% of the shield, 5% of the hull values differ with nothing changed). This is
for pilots only. Ours against the original stays as set_judge.py and stock_controls.py
judge it.

The rule, fixed before any flight it judges:

1. At once DIFFERENT, on the new side, whatever the shares say: a game crashed, the
   server stopped, a script error no old run has, a pilot that failed or fell silent, and
   what cannot be chance (stock_controls.SURE: players, messages, ships, kills, deaths,
   rounds) missing or other than in every old run. A gap in a record of anything else
   is counted by the shares. Any other new run that cannot be judged refuses the proof:
   what was spoiled from outside is marked so in its run.json, what was flown again is
   given in its place, and why is said with the proof.
2. Else every reading, the ships' systems among them, is compared as group_judge.py
   compares groups: how often each value came, all readings at once (Westfall and Young).
   Each machine's runs against its own, ALPHA shared among the machines. DIFFERENT where
   one machine's family p is its share of ALPHA or less.
3. Else MATCHED, and with it named: every value the old side never showed, and how big a
   change in a share these numbers of runs would have found four times in five.

Numbers within the scene's tolerance are one value to the shares, as to group_judge.py.

Fewer than LEAST good runs a side on any machine is UNDECIDED: with 3 against 3 nothing can be found.
"""
import json
import math
import os

import group_judge
import scenes
import stock_controls as grader

ALPHA = 0.05        # over all readings of a scene together
LEAST = 12          # good runs a side
POWER = 0.8
EXACT = ("hull", "shield", "system", "points")
FROM = (0.0, 0.1, 0.5)      # the old side's shares a smallest findable change is told for

MATCHED, DIFFERENT, UNDECIDED = grader.MATCHED, grader.DIFFERENT, "UNDECIDED"
NO_COMPARISON = grader.NO_COMPARISON


def errors_of(steps, about):
    """Every script error a run tells of."""
    return set(about.get("host_errors") or []) | {
        e for step in steps for side in grader.SCREENS
        for e in (step.get(side) or {}).get("errors") or []}


def fisher(k1, n1, k2, n2):
    k, n = k1 + k2, n1 + n2
    def ways(x):
        return math.comb(n1, x) * math.comb(n2, k - x)
    seen = ways(k1)
    return sum(ways(x) for x in range(max(0, k - n2), min(k, n1) + 1)
               if ways(x) <= seen) / math.comb(n, k)


def found_from(share, n, m, critical):
    """The smallest share the new side must come to for n old and m new runs to show,
    POWER of the time, that it was share before; None if no share would do."""
    def chance(k, runs, p):
        return math.comb(runs, k) * p ** k * (1 - p) ** (runs - k)
    for step in range(int(share * 100) + 1, 101):
        other = step / 100
        power = sum(chance(a, n, share) * chance(b, m, other)
                    for a in range(n + 1) for b in range(m + 1)
                    if fisher(a, n, b, m) <= critical)
        if power >= POWER:
            return other
    return None


def critical_of(smallest, alpha=ALPHA):
    """The own p a value may have at most for the family to be alpha or less: the split
    that is one too many sets it. Where hardly anything varies, alpha itself."""
    ordered = sorted(smallest)
    return min(alpha, ordered[int(alpha * len(ordered))] - 1e-12)


def never_shown(old, new, tolerance):
    """[line] of every value of the new runs that no old run showed."""
    lines = []
    for name in dict.fromkeys(k for run in new for k in run):
        before = [run[name][1] for run in old if name in run]
        after = [run[name] for run in new if name in run]
        # What a ship has left is named to the digit: the shares count it alike within
        # the scene's tolerance, and a new value should still be seen by a reader.
        room = 0 if after[0][0] in EXACT else group_judge.room(after[0][0], tolerance)
        def known(kind, x):
            if not kind:
                return x in before
            return any(abs(x - y) <= room + 1e-9 for y in before)
        strange = [x for kind, x in after if not known(kind, x)]
        if strange:
            lines.append(f"{name}: {group_judge.shown(strange)} in {len(strange)} of "
                         f"{len(new)} new; old: {group_judge.shown(before) or 'nothing'}")
    return lines


def certain(old, new):
    """[line] of what cannot be chance: missing, or a value no old run has."""
    lines = []
    for name in dict.fromkeys(k for run in old for k in run):
        if not all(name in run for run in old):
            continue
        usual = {run[name][1] for run in old}
        # Points are measured, though their reading's name is that of a sure one.
        if any(run[name][0] == "points" for run in old):
            continue
        event = name.endswith(" happened")
        # Only what is sure may not be missing: another reading a run lacks is a gap in
        # its record, which the shares count, and an event it lacks was not asked.
        gone = sum(name not in run for run in new)
        if gone and not event and grader.SURE.search(name):
            lines.append(f"{name}: in every old run, missing from {gone} new")
            continue
        # The old runs may differ among themselves: a value none of them has is new all
        # the same. An event counts only where every old run had it.
        if event and usual != {"True"}:
            continue
        other = sum(name in run and run[name][1] not in usual for run in new)
        said = name[:-len(" happened")] + " did not happen on ours" if event else name
        if other and grader.SURE.search(said):
            had = (f"{next(iter(usual))} in every old run, not in {other} new" if len(usual) == 1
                   else f"a value no old run has in {other} new")
            lines.append(f"{name}: {had}")
    return lines


def judge(old, new):
    """(word, lines) of the old pilot's run folders and the new one's, every run of each,
    the failed ones too. A new run that failed is never just left out: it differs, or the
    proof is refused until the folders hold only what can be judged."""
    lines, sides, broke, refused, marks = [], [], [], [], set()
    errors = [set(), set()]
    for number, folders in enumerate((old, new)):
        side = []
        for folder in folders:
            steps, about, problem = None, None, None
            try:
                steps, about = grader.load(folder)
            except (OSError, ValueError) as error:
                problem = f"a record cannot be read: {error}"
                try:        # what stopped is told there all the same
                    with open(os.path.join(folder, "run.json"), encoding="utf-8") as f:
                        about = json.load(f)
                except (OSError, ValueError):
                    pass
            about = about or {}
            outside = about and (grader.spoiled(about) or grader.untrusted(about, folder))
            if outside:     # nothing of the pilot's doing
                lines.append(f"left out: {folder}: {outside}")
                continue
            errors[number] |= errors_of(steps or [], about)
            if number and (about.get("games crashed") or about.get("server stopped")):
                broke.append(f"a game crashed or the server stopped: {folder}")
                continue
            why = problem or (None if about else "no run.json") or (None if steps else "no record")
            if not why:
                try:
                    scene = scenes.find(about["scene"])
                except (KeyError, AttributeError, ValueError) as error:
                    why = f"its scene is not known: {error}"
            if not why:
                marks.add(about["scene"])
                bad = grader.invalid(steps, scene, about.get("other") == "bot") or ""
                if number and ("pilot failed" in bad or "wrote nothing" in bad):
                    broke.append(f"{bad}: {folder}")
                    continue
                why = grader.unfit(steps, about, scene, folder)
            if not why:
                side.append((folder, steps, about))
                continue
            if number:
                refused.append(f"a new run cannot be judged: {why}: {folder}")
            else:
                lines.append(f"left out: {folder}: {why}")
        sides.append(side)
    broke += [f"a script error no old run has: {e}" for e in sorted(errors[1] - errors[0])]
    if len(marks) > 1:
        return NO_COMPARISON, lines + [f"not one scene: {sorted(map(str, marks))}"]
    if broke:
        return DIFFERENT, lines + broke + refused
    if refused:
        return NO_COMPARISON, lines + refused
    if not all(sides):
        return NO_COMPARISON, lines + ["a side has no good run"]
    import set_judge        # which hands its --pilot-proof here
    why = set_judge.unlike(*[[f for f, _, _ in side] for side in sides], True)
    if why:
        return NO_COMPARISON, lines + [why]
    machines = [{grader.flown_on(a) for _, _, a in side} for side in sides]
    if machines[0] != machines[1]:
        return NO_COMPARISON, lines + [f"not the same machines: {machines[0]} and {machines[1]}"]
    scene = scenes.find(sides[0][0][2]["scene"])
    groups = [[(f, a, values(f, s, a, scene)) for f, s, a in side] for side in sides]
    blind = group_judge.without_base([[(f, v) for f, _, v in group] for group in groups])
    # Each machine by itself: it comes out otherwise on some, and pooled, their mix reads
    # as a difference, or one machine's hides another's.
    words = []
    for machine in sorted(machines[0]):
        before, after = ([v for _, a, v in group if grader.flown_on(a) == machine]
                         for group in groups)
        word, more = decide(before, after, scene.get("tolerance", {}),
                            ALPHA / len(machines[0]))
        words.append(word)
        lines += [f"on {machine}:", *more] if len(machines[0]) > 1 else more
    word = next((x for x in (DIFFERENT, UNDECIDED) if x in words), MATCHED)
    if word == MATCHED and blind:
        return NO_COMPARISON, lines + [f"{group_judge.NO_BASE} in {len(blind)} runs, "
                                       f"as {blind[0]}"]
    return word, lines


def values(folder, steps, about, scene):
    """group_judge.values_of() of a run with its ships' systems, which steps.json leaves
    out. The restart ghost is read past first: it drops what it had of the old ship."""
    steps, _ = grader.past_ghosts(steps, scene, about, folder)
    return group_judge.values_of(grader.with_systems(steps, folder), about, scene, folder)


def decide(before, after, tolerance, alpha=ALPHA):
    """(word, lines) of the good runs' values, the old pilot's and the new one's, of one
    machine. alpha: this machine's part of ALPHA."""
    # Systems' health is the hull's kind of number, as stock_controls.grade() takes it.
    tolerance = {"system": tolerance.get("hull", 0), **tolerance}
    lines = certain(before, after)
    counts = f"{len(after)} new runs against {len(before)}"
    if lines:
        return DIFFERENT, lines + [counts]
    if min(len(before), len(after)) < LEAST:
        return UNDECIDED, [f"{counts}: the least are {LEAST} a side"]
    smallest = []
    family, found = group_judge.compare_groups(before, after, tolerance, smallest)
    strange = never_shown(before, after, tolerance)
    lines += [f"never on the old side: {x}" for x in strange]
    if family <= alpha:
        for p, name, column in found[:8]:
            lines.append(f"  {name}: p {p:.4f}: {group_judge.shown(column[:len(before)])} | "
                         f"{group_judge.shown(column[len(before):])}")
        return DIFFERENT, lines + [f"{counts}, family p {family:.4f}"]
    critical = critical_of(smallest, alpha)
    can = []
    for share in FROM:
        other = found_from(share, len(before), len(after), critical)
        can.append(f"from {share:.0%} to {f'{other:.0%}' if other else 'no share at all'}")
    lines.append("what these numbers find four times in five, a value's share going "
                 + ", ".join(can) + "; a smaller change passes unseen")
    return MATCHED, lines + [f"{counts}, family p {family:.4f}, {len(strange)} readings with "
                             "a value the old side never showed"]
