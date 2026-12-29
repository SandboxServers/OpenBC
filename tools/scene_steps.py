#!/usr/bin/env python3
"""Which step of the ladder is each scene on? Writes docs/validation/scene-steps.md.

    python tools/scene_steps.py SHARED FOLDER [FOLDER...] [--jobs 8]

A scene climbs on both servers: 1 drawn, 2 undrawn at speed 1, 3 undrawn and faster, each
held against the steps before, 3 to 10 runs a step. SHARED holds undrawn-scenes and
speed-scenes; the FOLDERs are searched for run.json.

Only runs of the scene's newest version count, and only those that were made alike: the
same pilot, helper, scripts and game. Of those sets of runs, the one that got furthest is
shown; newer pilots beat older ones that got as far. A run is valid when it has every
step, kept up, had no halt over 5 s, and was within its scene's limit. A valid run of step 2 or 3 is graded
against the drawn runs of the same set on the same server, as compare_drawn.py does, and
a speed run against the speed-1 undrawn ones where there are three.
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import sys

import compare_drawn
import scenes
import stock_controls

OUT = os.path.join(stock_controls.ROOT, "docs", "validation", "scene-steps.md")
ALIKE = ("pilot", "helper", "client_scripts", "client_build", "reference_build")
SERVERS = ("stock", "ours")
LEAST, MOST = 3, 10
STALL = 5000    # game ms: a longer halt while flying is a fault of the PC, not a run to count
# Why a scene stays where it is, whatever is flown.
NEVER = {"manual": "a person plays it at the screen",
         "cloakorder": "it orders the host to damage a part, which only the original takes"}
# Scenes whose outcome goes one of several ways by itself: run against run says nothing.
BYTOOL = {"repairs": "judge with repair_rates.py, not run against run: passes all classes"}
# Why a scene stays at speed 1.
SLOW = {"restartwreck": "the restart halts every game about 2.7 game s at 4x",
        "match": "halts break its limit under load even at 2x",
        "recharge": "stays at 1x: a shield is read while somebody joins, which takes real time"}


def step_of(about):
    if about.get("speed") and str(about["speed"]) != "1":
        return 3
    return 2 if about.get("no_draw") else 1


def stalled(about):
    return any(h is not None and h > STALL for h in (about.get("halt ms") or {}).values())


def find_runs(folders):
    """{(scene, the ALIKE facts): {(step, server): [(start, folder, valid)]}}"""
    current = {n: scenes.name_of(n, v[-1]) for n, v in scenes.SCENES.items()}
    out = collections.defaultdict(lambda: collections.defaultdict(list))
    for root in folders:
        for folder, _, files in os.walk(root):
            if "run.json" not in files:
                continue
            try:
                steps, about = stock_controls.load(folder)
            except ValueError:
                continue
            name = str(about.get("scene", "")).split(" ")[0]
            if current.get(name) != about.get("scene") or about.get("server") not in SERVERS:
                continue
            if (about.get("link") or about.get("tap") or about.get("manual")
                    or about.get("other", "client") != "client"):
                continue        # a variant of the scene, not a rung of it
            valid = bool(steps) and about.get("kept up") is not False \
                and not stalled(about) \
                and about.get("machine trusted") is not False \
                and not stock_controls.outside_limit(about) \
                and not stock_controls.invalid(steps, scenes.SCENES[name][-1])
            key = (name, tuple(str(about.get(k)) for k in ALIKE))
            out[key][step_of(about), about["server"]].append(
                (os.path.getmtime(os.path.join(folder, "run.json")), folder, valid))
    return out


def valid(runs, step, server):
    return [f for _, f, ok in sorted(runs.get((step, server), [])) if ok]


def height(runs):
    """How far a set of runs got: the last step with enough valid runs on both servers,
    all steps before it too; then how many of the needed runs there are."""
    top = 0
    for step in (1, 2, 3):
        if top == step - 1 and all(len(valid(runs, step, s)) >= LEAST for s in SERVERS):
            top = step
    have = sum(min(len(valid(runs, k, s)), LEAST) for k in (1, 2, 3) for s in SERVERS)
    return top, have, max((t for r in runs.values() for t, _, ok in r if ok), default=0)


def judge(job):
    """The grades of one scene's set: {(step, server): Counter of verdicts}"""
    runs = job
    out = {}
    for server in SERVERS:
        drawn = valid(runs, 1, server)[-MOST:]
        plain = valid(runs, 2, server)[-MOST:]
        for step, reference in ((2, drawn), (3, plain if len(plain) >= LEAST else drawn)):
            got = collections.Counter()
            if len(reference) >= LEAST:
                for run in valid(runs, step, server)[-MOST:]:
                    try:
                        verdict, report = compare_drawn.grade(reference, run)
                        # Runs of one kind only are compared (shields), which can leave
                        # too few to say anything differs.
                        held = re.search(r"(\d+) runs of the original \(", report)
                        if verdict == stock_controls.DIFFERENT and held \
                                and int(held.group(1)) < LEAST:
                            verdict = "too few"
                        got[verdict] += 1
                    except Exception as error:      # said, not counted as anything
                        got[f"not graded ({type(error).__name__})"] += 1
            out[step, server] = got
    return out


def said(grades, step):
    short = {"MATCHED": "M", "INCONCLUSIVE": "I", "DIFFERENT": "D", "NO COMPARISON": "N",
             "TO BE CONFIRMED": "C",
             "too few": "F"}
    parts = []
    for server in SERVERS:
        got = grades.get((step, server)) or {}
        parts.append(" ".join(f"{short.get(k, k)}{v}" for k, v in sorted(got.items())) or "-")
    return " / ".join(parts) if parts != ["-", "-"] else "-"


def names_in(path, first_word=False):
    if not os.path.exists(path):
        return {}
    out = {}
    with open(path, encoding="latin-1") as f:
        for line in f:
            words = line.split("#")[0].split()
            if words:
                out[words[0]] = words[1] if len(words) > 1 else ""
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("shared")
    ap.add_argument("folders", nargs="+")
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--out", default=OUT)
    a = ap.parse_args()
    undrawn = names_in(os.path.join(a.shared, "undrawn-scenes"))
    fast = names_in(os.path.join(a.shared, "speed-scenes"))
    with open(stock_controls.LIMITS, encoding="utf-8") as f:
        limits = json.load(f)

    sets = find_runs(a.folders)
    best = {}
    for (name, facts), runs in sets.items():
        if name not in best or height(runs) > height(best[name][1]):
            best[name] = (facts, runs)
    order = list(scenes.SCENES)
    jobs = [dict(best[n][1]) if n in best else {} for n in order]
    with concurrent.futures.ProcessPoolExecutor(a.jobs) as pool:
        grades = list(pool.map(judge, jobs))

    rows, tally = [], collections.Counter()
    for name, runs, graded in zip(order, jobs, grades):
        top = height(runs)[0] if runs else 0
        tally[top] += 1
        counts = [" / ".join(str(len(valid(runs, k, s))) for s in SERVERS) for k in (1, 2, 3)]
        listed = []
        if name in undrawn:
            listed.append("undrawn")
        if name in fast:
            listed.append(f"x{fast[name]}")
        if name in NEVER:
            need = f"never: {NEVER[name]}"
        elif top == 3 and name in BYTOOL:
            need = BYTOOL[name]
        elif top == 3:
            need = "at the top"
        elif top == 2 and name in SLOW:
            need = SLOW[name] if name == "recharge" else f"no higher than 2: {SLOW[name]}"
        else:
            step = top + 1
            short = [max(0, LEAST - len(valid(runs, step, s))) for s in SERVERS]
            need = f"step {step}: fly {short[0]} stock, {short[1]} ours"
            if step == 3 and name not in limits:
                need += "; needs speed-1 halts for a limit"
        rows.append(f"| {name} | {top} | {counts[0]} | {counts[1]} | {said(graded, 2)} "
                    f"| {counts[2]} | {said(graded, 3)} | {', '.join(listed) or '-'} | {need} |")

    text = f"""# Which step each scene is on

Written by `tools/scene_steps.py`; do not edit. Steps: 1 drawn, 2 undrawn at speed 1, 3 undrawn
and faster. Runs are valid runs on the original / on ours, of the scene's newest version, all made
with the same pilot, helper, scripts and game. A step counts with {LEAST} valid runs on both servers
and the steps before it. **Step** is what the counts reach; it says nothing about the grades, and
the lists are only added to by hand.

Grades are of the newest {MOST} runs of a step against earlier steps of the same server (M matched,
I inconclusive, D different, N no comparison, F different from fewer than {LEAST} runs of its kind,
which says nothing), original / ours.

Scenes by the step their counts reach: {', '.join(f'{k}: {tally[k]}' for k in (0, 1, 2, 3))}, of {len(order)}.

A scene can be listed and show a low step: it was proven with an older pilot or helper, or with
fewer runs a step than are asked for now.

Not in this table: runs with `--link`, `--lose` or `--tap` (never faster than real time), runs with a
bot, and the runners that are not scenes (`stock_world.py`, `stock_leave.py`, `stock_seats.py` and
the like).

| Scene | Step | Drawn | Undrawn | Grades, step 2 | Fast | Grades, step 3 | Listed | What it takes |
|---|---|---|---|---|---|---|---|---|
""" + "\n".join(rows) + "\n"
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("steps reached:", dict(sorted(tally.items())), "->", a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
