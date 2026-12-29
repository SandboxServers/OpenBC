"""Mission control's Forensics tab: where ours first left the original, run by run.

The heavy sums are sweep.py's and are only read here. They are looked for in the folder
OPENBC_FORENSICS names, else in OBC-wt-lab/build-win/shared/forensics beside this checkout.
"""
import json
import os
import re
import time

ID = "forensics"
LABEL = "Forensics"

TREES = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))))
_read = {}


def folder():
    return os.environ.get("OPENBC_FORENSICS") or os.path.join(
        TREES, "OBC-wt-lab", "build-win", "shared", "forensics")


def read(name):
    """A file of the sweep's, parsed again only when it changed: (its value, its age)."""
    path = os.path.join(folder(), name)
    try:
        at = os.path.getmtime(path)
        if _read.get(path, (None,))[0] != at:
            with open(path, encoding="utf-8") as f:
                _read[path] = at, json.load(f)
        return _read[path][1], at
    except (OSError, ValueError):
        return None, None


def short(path):
    """A run as it is named everywhere: the set's folder and the run's."""
    return path.replace("\\", "/").split("/build-win/")[-1]


QUANTITY = (("path", "A ship is not where the original had it"),
            ("shield", "A shield is at another strength"),
            ("fallen shields", "Other shields were hit"),
            ("hull", "A hull took other damage"),
            ("points", "Other points on the score list"),
            ("messages", "Other messages were shown"),
            ("power", "A power setting is shown differently"),
            ("players", "The list of players differs"),
            ("ships there", "Other ships are there"))


def sentence(cause):
    """A cause in words a person reads once."""
    kind, _, rest = cause.partition(": ")
    whose = ""
    for tail, said in ((" as the other sees it", ", as the other player sees it"),
                       (" on its own screen", ", on the player's own screen")):
        if rest.endswith(tail):
            rest, whose = rest[:-len(tail)], said
    if rest.startswith("event "):
        return f"'{rest[6:]}' did not happen on ours"
    text = next((said for start, said in QUANTITY if rest.startswith(start)),
                f"'{rest}' differs")
    return text + whose


def causes(query, signed):
    data, at = read("causes.json")
    if not data:
        return None
    out = []
    for name, cause in data["causes"].items():
        runs = sorted(cause["folders"].items(), key=lambda r: r[0])
        out.append({"cause": name, "text": sentence(name), "kind": name.partition(": ")[0],
                    "runs": len(runs), "still": cause["still"],
                    "scenes": cause["scenes"],
                    "newest": cause["newest"],
                    "list": [{"run": short(f), "step": x["step"], "do": x["do"]} for f, x in runs]})
    return {"made": data["made"], "age": time.time() - at, "causes": out,
            "counts": data.get("counts", {})}


def one(query, signed):
    """One run's first difference. What the recording itself says only after signing in."""
    data, at = read("results.json")
    asked = query.get("run", "")
    if not data or not re.fullmatch(r"[\w./ +-]{1,200}", asked):
        return None
    for path, entry in data.items():
        if short(path) == asked:
            found = dict(entry["found"])
            found.pop("notes", None)
            if not signed and found.get("first"):
                first = found["first"]
                found["first"] = {k: first[k] for k in ("step", "do", "kind", "cause")}
            return {"run": asked, "judged": at, "found": found}
    return None


def regraded(query, signed):
    """The verdicts that changed because the grader now places a ship beside the Starbase
    from the Starbase, so that nobody wonders why red turned green."""
    data, at = read("starbase-rejudged.json")
    if data is None:
        return None
    changed = [{"run": short(run), "originals": n, "before": old[0], "now": new[0]}
               for run, n, old, new in data if old[0] != new[0]]
    return {"at": at, "note": "graded anew, places beside the starbase", "changed": changed}


ROUTES = {"/api/forensics/causes": causes, "/api/forensics/run": one,
          "/api/forensics/regraded": regraded}
STATIC = {"/forensics.js": "static/forensics.js", "/forensics.css": "static/forensics.css"}
