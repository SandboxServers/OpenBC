#!/usr/bin/env python3
"""How far the original's own runs of a scene are apart, the ground for tolerances.

    python tools/stock_scatter.py FOLDER [FOLDER ...]

Every run of the original under the folders (run.json says which) is held against the
others of the same scene, step by step and screen by screen. For each scene and kind of
number: how many places the number was seen in that was not left untouched, the middle
and the widest range between the runs there, and what the scene allows. A range wider
than that means some comparisons of this scene come out INCONCLUSIVE.
"""
import collections
import glob
import os
import statistics
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scenes                                               # noqa: E402
import stock_controls as sc                                 # noqa: E402


def runs_of_the_original(folders):
    """{(scene, kept back or not): [steps of a run]} of valid runs of the original."""
    out = collections.defaultdict(list)
    for folder in folders:
        for path in sorted(glob.glob(os.path.join(folder, "**", "run.json"), recursive=True)):
            run = os.path.dirname(path)
            try:
                steps, about = sc.load(run)
                if about.get("server") != "stock":
                    continue
                scene = scenes.find(about["scene"])
            except (ValueError, KeyError):
                continue
            if sc.invalid(steps, scene, about.get("other") == "bot"):
                continue
            steps = sc.sound(steps, scene)
            name = about["scene"].split()[0]
            kind = sc.KINDS.get(name)
            told = sc.announced(steps, kind) if kind else None
            out[about["scene"], told].append(steps)
    return out


def ranges(scene, runs):
    """{kind: [the range between the runs at each place the number says something]}."""
    out = collections.defaultdict(list)
    for i, rule in enumerate(scene["steps"]):
        for side in sc.SCREENS:
            steps = [r[i].get(side) for r in runs]
            if not all(steps):
                continue
            values = [sc.measured(r[i], side, rule["look"]) for r in runs]
            for key in values[0]:
                if not all(key in v for v in values):
                    continue
                seen = [v[key][1] for v in values]
                kind, _, untouched = values[0][key]
                if any(x != untouched for x in seen):
                    out[kind].append(max(seen) - min(seen))
            for name in ("Alpha", "Beta"):
                at = [s["ships"][name]["at"] for s in steps]
                if all(at):
                    out["place"].append(max(sc.apart(p, q) for p in at for q in at))
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    print("| Scene | Runs | Number | Places | Middle range | Widest | Allowed |")
    print("|---|---:|---|---:|---:|---:|---:|")
    for (name, told), runs in sorted(runs_of_the_original(sys.argv[1:]).items(),
                                     key=lambda x: str(x[0])):
        if len(runs) < 2:
            continue
        scene = scenes.find(name)
        label = " ".join(name.split()[:2])
        if told is not None:
            label += ", switch announced" if told else ", switch kept back"
        for kind, values in sorted(ranges(scene, runs).items()):
            allowed = sc.AT_REST if kind == "place" else scene.get("tolerance", {}).get(kind, 0)
            print(f"| {label} | {len(runs)} | {kind} | {len(values)} | "
                  f"{statistics.median(values):.1f} | {max(values):.1f} | {allowed:g} |")
    return 0


if __name__ == "__main__":
    sys.exit(main())
