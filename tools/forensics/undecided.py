#!/usr/bin/env python3
"""Why the grader could not decide a run: every INCONCLUSIVE run of a sweep, judged again
for the lines behind that word, grouped by cause and by scene, cheapest to repair first.

    python tools/forensics/undecided.py OUT [--jobs N]

OUT is the sweep's folder. It writes undecided.json and undecided.md there.
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import divergence                                   # noqa: E402
import runs                                         # noqa: E402
import sweep                                        # noqa: E402

# The causes, cheapest to repair first: key -> what it takes.
CAUSES = {
    "few": "more runs of the original (the reference round gives them)",
    "seen once": "another run of the original: it can show whether what only one run did "
                 "comes again",
    "old record": "nothing: an old recording lacks something; new runs have it",
    "world": "look at the runs: only the whole-run check of what was seen says no",
    "nothing happens": "repair the step: what the scene expects does not happen on the "
                       "original either",
    "not in every run": "repair the step or the pilot: a thing is not measured in every run",
    "original varies": "a wait before the reading, or leave the reading out: the "
                       "original's own runs disagree (more runs do not help)",
    "path": "a looser step or leave the path out: the original's ships go different ways",
    "other": "unsorted",
}
VARIES = re.compile(r"the original's own runs (?:differ|are too far apart): (\w+) sees (.+?): ")
ONCE = re.compile(r"seen once on the original: (\w+) sees (.+?): ")
LACKS = re.compile(r"insufficient evidence: (\w+) has no (.+?) in (.+)")


def cause_of(line, ours):
    """(cause, what it is about) of one unclear line."""
    found = VARIES.match(line)
    if found:
        return "original varies", re.sub(r"\b\d+\b", "N", found.group(2))
    found = ONCE.match(line)
    if found:
        return "seen once", re.sub(r"\b\d+\b", "N", found.group(2))
    found = LACKS.match(line)
    if found:
        return "old record", found.group(2)
    if line.endswith("did not happen on the original"):
        return "nothing happens", line.split("'")[1] if "'" in line else line
    if line.startswith("not even on the original"):
        return "nothing happens", "same place on both screens"
    if line.endswith("in every run"):
        return "not in every run", re.sub(r"\d+", "N", line.split(" see ")[-1][:-13])
    if " path " in line or "'s path" in line:
        return "path", "path"
    return "other", line[:80]


def reasons(ours, found):
    """{(cause, about, step or ""): 1} of one run's answer."""
    out = {}
    # Too few in all, or too few whose client did what ours did (announced a thing or not).
    if found["originals"] < divergence.grader.ORIGINALS \
            or any(n.startswith("a match takes") for n in found["notes"]):
        out["few", "", ""] = 1
    for step in found.get("steps") or ():
        for line in step["unclear"]:
            cause, about = cause_of(line, ours)
            out[cause, about, step["do"]] = 1
    if not out:
        for note in found["notes"]:
            if note.startswith("world:") and not note.endswith(" yes"):
                text = note.split(None, 1)[1]
                out["world", re.sub(r"\d+|,? in .*", "", text).strip()[:80], ""] = 1
    return out or {("other", "no line says why", ""): 1}


def one(job):
    ours, originals = job
    try:
        found = divergence.compare(ours, originals)
    except Exception as error:
        return ours, {("other", f"could not be judged: {error!r}", ""): 1}
    if found["verdict"] != "INCONCLUSIVE":
        return ours, None
    return ours, reasons(ours, found)


def report(by_scene, total):
    order = list(CAUSES)
    lines = [f"# Why {total} runs are undecided\n",
             "A run often has several causes; a scene is decided when its dearest is "
             "repaired. Scenes are listed cheapest first.\n", "## Causes\n",
             "| cause | runs | scenes | what it takes |", "|---|---|---|---|"]
    for cause in order:
        here = [s for s in by_scene.values() if cause in s["causes"]]
        if here:
            lines.append(f"| {cause} | {sum(s['causes'][cause] for s in here)} | "
                         f"{len(here)} | {CAUSES[cause]} |")
    lines += ["\n## Scenes\n", "| scene | runs | causes (runs) | the dearest: what (runs), at step |",
              "|---|---|---|---|"]
    for scene, s in sorted(by_scene.items(), key=lambda x: (
            max(order.index(c) for c in x[1]["causes"]), -x[1]["runs"], x[0])):
        dearest = max(s["causes"], key=order.index)
        what = "; ".join(f"{about or cause} ({n}){f' at `{step}`' if step else ''}"
                         for (cause, about, step), n in s["what"].most_common()
                         if cause == dearest)[:300]
        causes = ", ".join(f"{c} {n}" for c, n in s["causes"].most_common())
        lines.append(f"| {scene} | {s['runs']} | {causes} | {what} |")
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--jobs", type=int, default=4)
    a = ap.parse_args()
    sweep.quietly()
    index = runs.read_json(os.path.join(a.out, "index.json"))["runs"]
    results = runs.read_json(os.path.join(a.out, "results.json"))
    jobs = [(folder, runs.originals_for(index[folder], index))
            for folder, r in results.items()
            if r["found"]["verdict"] == "INCONCLUSIVE" and folder in index]
    jobs.sort(key=lambda j: (index[j[0]]["about"]["scene"], j[0]))
    by_scene = collections.defaultdict(
        lambda: {"runs": 0, "causes": collections.Counter(), "what": collections.Counter()})
    with concurrent.futures.ProcessPoolExecutor(a.jobs, initializer=sweep.quietly) as pool:
        for folder, found in pool.map(one, jobs, chunksize=4):
            if found is None:
                continue
            scene = by_scene[index[folder]["about"]["scene"].split()[0]]
            scene["runs"] += 1
            scene["causes"].update({cause for cause, _, _ in found})
            scene["what"].update(found)
    total = sum(s["runs"] for s in by_scene.values())
    with open(os.path.join(a.out, "undecided.json"), "w", encoding="utf-8") as f:
        json.dump({scene: {"runs": s["runs"], "causes": s["causes"],
                           "what": [[*k, n] for k, n in s["what"].most_common()]}
                   for scene, s in by_scene.items()}, f)
    with open(os.path.join(a.out, "undecided.md"), "w", encoding="utf-8") as f:
        f.write(report(by_scene, total))
    print(f"{total} undecided runs in {len(by_scene)} scenes: {a.out}/undecided.md")


if __name__ == "__main__":
    main()
