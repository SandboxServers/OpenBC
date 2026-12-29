#!/usr/bin/env python3
"""May a bot sit in a captain's seat? The same scene on the same server, flown with a real
second client and with a bot in its place, as two groups under group_judge.py's test.

    python tools/bot_proof.py CLIENT_RUN... --against BOT_RUN...

Only Alpha's screen is read, since a bot has none, and all of it, whatever the scene says
to compare. Run the two kinds in turns, so that the hour and the load are the same for
both. What a pass means is what a pass of group_judge means: no difference found that so
many runs would show, and only for what Alpha saw in these scenes.
"""
import sys

import group_judge as group
import scenes
import stock_controls as grader

LOOK = "gear hurt lost place scores players messages"
LEAST = 12


def values(folder):
    steps, about = grader.load(folder)
    scene = scenes.find(about["scene"])
    wide = dict(scene, steps=[dict(rule, look=LOOK) for rule in scene["steps"]])
    bot = about.get("other") == "bot"
    if not bot:     # so that both are asked the same of the run, without Beta's screen
        steps = [{**step, "beta": None} for step in steps]
    out = group.values_of(steps, dict(about, other="bot"), wide)
    return out, about, scene


def judge(client, bot):
    same = group.twice([*client, *bot])
    if same:
        return group.NO_COMPARISON, [f"NO COMPARISON: one recording is given twice: "
                                     f"{same[0]} | {same[1]}"]
    groups = [[values(f) for f in folders] for folders in (client, bot)]
    every = groups[0] + groups[1]
    for key in ("scene", "server", "pilot", "helper", "client_scripts", "client_build",
                "reference_build", "openbc_build", "speed"):
        kinds = {str(about.get(key)) for _, about, _ in every}
        if len(kinds) > 1:
            return group.NO_COMPARISON, [f"NO COMPARISON: not the same {key}: "
                                         + " | ".join(sorted(kinds))]
    if any(a.get("other") != "client" for _, a, _ in groups[0]) or \
            any(a.get("other") != "bot" for _, a, _ in groups[1]):
        return group.NO_COMPARISON, ["NO COMPARISON: clients first, then --against bots"]
    reference, judged = ([v for v, _, _ in g] for g in groups)
    counts = f"{len(judged)} runs with a bot against {len(reference)} with a client"
    if min(len(judged), len(reference)) < LEAST:
        return group.TOO_FEW, [f"TOO FEW: {counts}, {LEAST} are the least of each"]
    family, found = group.compare_groups(reference, judged, every[0][2].get("tolerance", {}))
    verdict = group.DIFFERENT if family <= group.ALPHA else group.MATCHED
    lines = [f"  {name}: p {p:.4f}: {group.shown(column[:len(reference)])} | "
             f"{group.shown(column[len(reference):])}"
             for p, name, column in found[:12] if p <= 0.05]
    lines.append(f"{verdict}: {counts}, seen from "
                 f"{group.shows(len(judged), len(reference))} odd runs of {len(judged)} on, "
                 f"family p {family:.4f}")
    return verdict, lines


def main():
    args = sys.argv[1:]
    if "--against" not in args:
        sys.exit(__doc__)
    cut = args.index("--against")
    verdict, lines = judge(args[:cut], args[cut + 1:])
    print(*lines, sep="\n")
    return 0 if verdict == group.MATCHED else 1


if __name__ == "__main__":
    sys.exit(main())
