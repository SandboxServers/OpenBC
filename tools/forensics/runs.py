"""Every recorded run there is, and which of the original's runs one of ours may be held
against: those the grader (stock_controls.py) would accept together with it."""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import scenes                                       # noqa: E402
import stock_controls as grader                     # noqa: E402


def read_json(path):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def find(root, also=()):
    """Every folder that holds a run.json, however deep the sets are: below the recording
    sets of root, and anywhere below the folders in also."""
    sets = [os.path.join(root, top) for top in sorted(os.listdir(root))
            if top.startswith(("fights-", "flight-", "farm"))]
    for top in [*sets, *also]:
        for folder, below, files in os.walk(top):
            if "run.json" in files:
                below.clear()
                yield folder.replace("\\", "/")
            else:
                below.sort()


def usable(folder, about, steps):
    """Why the grader could not take this run into any comparison, None if it can. The
    checks of stock_controls.compare on one run, made with its own functions."""
    if not about or not steps:
        return "did not finish, or wrote no record"
    if about.get("server") not in ("stock", "ours"):
        return "does not say which server it was"
    try:
        scene = scenes.find(about.get("scene", ""))
    except ValueError:
        return "its version of the scene is not in scenes.json"
    if about.get("records", 1) >= 3 and any(not grader.known(about.get(k))
                                            for k in grader.NEEDED):
        return "does not say all of " + ", ".join(grader.NEEDED)
    if about.get("kept up") is False or (about.get("speed") and about.get("kept up") is not True):
        return "could not keep up with its speed, or nothing shows that it did"
    why = grader.outside_limit(about)
    if why:
        return why
    try:
        why = grader.invalid(steps, scene, about.get("other") == "bot")
        if why:
            return why
        maps = {s[x]["map"] for s in steps for x in grader.SCREENS if s.get(x)}
    except (KeyError, TypeError) as error:
        return f"its record cannot be read: {error!r}"
    if maps != {grader.map_name(scene["setup"]["map"])}:
        return "not the scene's map"
    return None


def describe(folder):
    about = read_json(os.path.join(folder, "run.json")) or {}
    steps = read_json(os.path.join(folder, "steps.json")) or []
    began = about.get("began")
    if began is None and steps and isinstance(steps[0], dict):
        began = steps[0].get("began")
    return {"folder": folder, "about": about, "began": began,
            "why_not": usable(folder, about, steps)}


def stamp(folder):
    """Every file of a run the grader reads, and when each was last written."""
    try:
        with os.scandir(folder) as files:
            return sorted([f.name, f.stat().st_mtime_ns] for f in files
                          if f.name in ("run.json", "steps.json")
                          or f.name.endswith((".log", ".tsv")))
    except OSError:
        return []


# What the grader reads besides a run: a change to any of these is another judge.
RULES = (*scenes.files(), grader.KNOWN_DIFFERENCES, grader.LIMITS)


def short(path):
    """A run as it is named everywhere: from the recordings' folder on, without where
    that is on this PC."""
    path = path.replace("\\", "/")
    for mark in ("/build-win/", "/openbc/"):
        if mark in path:
            return path.split(mark)[-1]
    return path


def index(root, cache=None, also=()):
    """describe() of every run, read again only when its records changed."""
    kept = read_json(cache) if cache else None
    kept, out = kept or {}, {}
    judge = [os.path.getmtime(path) for path in (grader.__file__, *RULES)]
    if kept.get("judge") != judge:
        kept = {}
    old = kept.get("runs", {})
    for folder in find(root, also):
        mark = stamp(folder)
        was = old.get(folder)
        out[folder] = was if was and was["stamp"] == mark else {**describe(folder), "stamp": mark}
    if cache:
        with open(cache + ".new", "w", encoding="utf-8") as f:
            json.dump({"judge": judge, "runs": out}, f)
        os.replace(cache + ".new", cache)
    return out


def alike(run):
    return tuple(grader.said(run["about"], k) for k in grader.ALIKE_RUNS)


def originals_for(run, runs):
    """The original's runs the grader would take with this run of ours, oldest first."""
    key = alike(run)
    return sorted((r["folder"] for r in runs.values()
                   if r["why_not"] is None and r["about"]["server"] == "stock"
                   and alike(r) == key),
                  key=lambda f: (runs[f]["began"] or 0, f))
