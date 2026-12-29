#!/usr/bin/env python3
"""First divergence of every run of ours against all the original's runs it may be held
against.

    python tools/forensics/sweep.py ROOT OUT [--jobs N] [--only TEXT]

ROOT holds the fights-* folders, OUT gets index.json, results.json and report.md. What
was judged before is kept and judged again only when the run, the originals or the judge
changed. With --only it writes report-only.md and leaves the sums of the whole alone.
It runs below normal priority: the same PC flies the fights.
"""
import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import divergence                                   # noqa: E402
import runs                                         # noqa: E402


def quietly():
    if os.name == "nt":
        import ctypes
        kernel = ctypes.windll.kernel32
        kernel.GetCurrentProcess.restype = ctypes.c_void_p
        kernel.SetPriorityClass.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
        kernel.SetPriorityClass(kernel.GetCurrentProcess(), 0x4000)     # below normal
    else:
        os.nice(10)


def judge_mark():
    mark = hashlib.sha256()
    for module in (divergence, runs, divergence.grader, divergence.world_check):
        with open(module.__file__, "rb") as f:
            mark.update(f.read())
    for path in runs.RULES:
        with open(path, "rb") as f:
            mark.update(f.read())
    return mark.hexdigest()[:12]


def one(job):
    ours, originals, key = job
    try:
        found = divergence.compare(ours, originals)
    except Exception as error:                      # one broken record must not stop the rest
        found = {"verdict": "NO COMPARISON", "refused": f"could not be judged: {error!r}",
                 "originals": len(originals), "first": None, "notes": []}
    found.pop("steps", None)
    return ours, key, found


def builds(index):
    """Our builds, oldest first, by when each was first flown."""
    first = {}
    for run in index.values():
        about = run["about"]
        if about.get("server") == "ours" and about.get("openbc_build") and run["began"]:
            name = about["openbc_build"]
            first[name] = min(first.get(name, run["began"]), run["began"])
    return sorted(first, key=first.get)


def grouped(results, index):
    """Differences by cause, and for each whether the newest builds of its scenes still
    show it."""
    order = {name: i for i, name in enumerate(builds(index))}
    of_scene = collections.defaultdict(list)        # scene -> judged runs of ours
    for folder, found in results.items():
        run = index.get(folder)
        if run and found["found"]["verdict"] != "NO COMPARISON":
            of_scene[run["about"]["scene"].split()[0]].append(folder)
    causes = {}
    for folder, found in results.items():
        found = found["found"]
        first = found.get("first")
        if first:
            add(causes, first["cause"], folder, index, first)
    for cause in causes.values():
        newest = {}
        for scene in cause["scenes"]:
            flown = of_scene[scene]
            if not flown:
                continue
            build = max((index[f]["about"].get("openbc_build") or "" for f in flown),
                        key=lambda b: order.get(b, -1))
            here = [f for f in flown if index[f]["about"].get("openbc_build") == build]
            shown = [results[f]["found"]["originals"] for f in here if f in cause["folders"]]
            newest[scene] = {"build": build, "flown": len(here),
                             "originals": min(shown, default=0),
                             "showing": sum(f in cause["folders"] for f in here)}
        cause["newest"] = newest
        cause["still"] = any(n["showing"] for n in newest.values())
    return dict(sorted(causes.items(), key=lambda c: (
        not c[1]["still"], "spread" in c[0], -len(c[1]["folders"]))))


def add(causes, name, folder, index, first):
    cause = causes.setdefault(name, {"folders": {}, "scenes": collections.Counter(),
                                     "builds": collections.Counter()})
    about = index[folder]["about"]
    cause["folders"][folder] = {"step": first["step"], "do": first["do"]}
    cause["scenes"][about["scene"].split()[0]] += 1
    cause["builds"][about.get("openbc_build") or "?"] += 1


def report(results, causes, index):
    count = collections.Counter(r["found"]["verdict"] for r in results.values())
    refused = collections.Counter((r["found"].get("refused") or "").split(" in ")[0].split(" (")[0]
                                  for r in results.values()
                                  if r["found"]["verdict"] == "NO COMPARISON")
    lines = [f"# First divergence, {time.strftime('%Y-%m-%d %H:%M')}", "",
             f"{len(results)} runs of ours, each against every run of the original the grader "
             f"takes with it. Verdicts are stock_controls.py's: "
             + ", ".join(f"{k} {v}" for k, v in count.most_common()), "",
             "## Causes, those a newest build still shows first", ""]
    for name, cause in causes.items():
        lines.append(f"### {name}")
        lines.append(f"{len(cause['folders'])} runs; scenes: "
                     + ", ".join(f"{s} {n}" for s, n in cause["scenes"].most_common(8)))
        lines.append("newest build of each scene: " + "; ".join(
            f"{s} {n['showing']} of {n['flown']} ({n['build']})"
            for s, n in list(cause["newest"].items())[:6]))
        folder, at = max(cause["folders"].items(), key=lambda f: index[f[0]]["began"] or 0)
        lines.append(f"latest: {runs.short(folder)}, step {at['step'] + 1} "
                     f"'{at['do']}'")
        found = results[folder]["found"]
        first = found.get("first")
        lines += [f"    {describe(i)}" for i in (first or {}).get("items", [])[:3]]
        lines.append("")
    lines += ["## Not judged", ""]
    lines += [f"{n} runs: {why}" for why, n in refused.most_common(15)]
    return "\n".join(lines) + "\n"


def describe(item):
    out = " ".join(str(x) for x in (item["screen"], "sees", item["ship"], item["quantity"]) if x)
    if "off" in item:
        return f"{out}: {item['off']} from the original's"
    if "original" in item:
        return f"{out}: original {item['original'][:100]} | ours {item['ours'][:100]}"
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("root")
    ap.add_argument("out")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--only", default="", help="folders with this in their name")
    ap.add_argument("--also", action="append", default=[], metavar="DIR",
                    help="another folder of recordings, as B:/openbc/renew; may be repeated")
    a = ap.parse_args()
    quietly()
    os.makedirs(a.out, exist_ok=True)
    index = runs.index(a.root, os.path.join(a.out, "index.json"), a.also)
    path = os.path.join(a.out, "results.json")
    kept = runs.read_json(path) or {}
    mark, results, jobs = judge_mark(), {}, []
    for folder, run in index.items():
        if run["why_not"] or run["about"]["server"] != "ours" or a.only not in folder:
            continue
        originals = runs.originals_for(run, index)
        key = hashlib.sha256(json.dumps(
            [mark, run["stamp"], [(o, index[o]["stamp"]) for o in originals]]).encode()).hexdigest()
        if folder in kept and kept[folder]["key"] == key:
            results[folder] = kept[folder]
        else:
            jobs.append((folder, originals, key))
    print(f"{len(index)} runs, {len(results)} judged before, {len(jobs)} to judge", flush=True)
    jobs.sort(key=lambda j: (index[j[0]]["about"]["scene"], j[0]))     # originals stay cached

    def save():
        with open(path + ".new", "w", encoding="utf-8") as f:
            json.dump({**kept, **results}, f)
        os.replace(path + ".new", path)

    started = last = time.time()
    with concurrent.futures.ProcessPoolExecutor(a.jobs, initializer=quietly) as pool:
        for n, (folder, key, found) in enumerate(pool.map(one, jobs, chunksize=4), 1):
            results[folder] = {"key": key, "found": found}
            if time.time() - last > 30:
                last = time.time()
                save()
                print(f"{n} of {len(jobs)}, {last - started:.0f} s", flush=True)
    save()
    causes = grouped(results, index)
    if not a.only:
        with open(os.path.join(a.out, "causes.json"), "w", encoding="utf-8") as f:
            json.dump({"made": time.time(), "causes": causes, "counts": collections.Counter(
                r["found"]["verdict"] for r in results.values())}, f)
    written = os.path.join(a.out, "report-only.md" if a.only else "report.md")
    with open(written, "w", encoding="utf-8") as f:
        f.write(report(results, causes, index))
    print(f"done in {time.time() - started:.0f} s: {written}")


if __name__ == "__main__":
    main()
