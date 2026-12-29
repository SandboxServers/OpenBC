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
    """A run as it is named everywhere: from the recordings' folder on, without where
    that is on this PC (as runs.short, which would bring the grader along)."""
    path = path.replace("\\", "/")
    for mark in ("/build-win/", "/openbc/"):
        if mark in path:
            return path.split(mark)[-1]
    return path


QUANTITY = (("system", "A system is damaged differently"),
            ("path", "A ship is not where the original had it"),
            ("shield", "A shield is at another strength"),
            ("fallen shields", "Other shields were hit"),
            ("hull", "A hull took other damage"),
            ("points", "Other points on the score list"),
            ("messages", "Other messages were shown"),
            ("power", "A power setting is shown differently"),
            ("players", "The list of players differs"),
            ("ships there", "Other ships are there"),
            ("deaths", "Another number of deaths"),
            ("kills", "Another number of kills"),
            ("teams", "Players are on other teams"),
            ("target", "Another ship is targeted"),
            ("phasers", "The phasers are set differently"),
            ("cloak", "A cloak is in another state"),
            ("round", "The round stands differently"))

# What repeats and has been looked into by the stream that owns it: (cause, scene) -> what
# they found. The grader's verdict stands; this only says it is no lead.
TIMING = ("counts as inconclusive: the scene reads the shield while beams still drain it; "
          "on both servers it follows the same course (combat, 2026-12-28)")
EXPLAINED = {
    ("a server decision: deaths", "late"):
        "wanted: a player who comes back keeps the old score (JOIN-22)",
    ("a number: shield N as the other sees it", "contribdies"): TIMING,
    ("a number: shield N on its own screen", "contribleaves"): TIMING,
    ("a number: shield N on its own screen", "contribreturns"): TIMING,
    ("a number: shield N on its own screen", "contribdies"): TIMING,
    ("order of events: shield N", "nolock"):
        "torpedo flight time from 400 units; the original's runs vary too (combat, 2026-12-28)",
    ("a number: points of N", "rammed"):
        "the points of the six newest runs of ours lie inside the original's own three "
        "clusters; the flagged ones are older builds (combat, 2026-12-28)",
    ("a client's action: target on its own screen", "decloaks"):
        "chance: read 1 s into a decloak, the target is held in 4 of 11 runs of the "
        "original and 5 of 12 of ours (forensics, 2026-12-28)",
}

def sentence(cause):
    """A cause in words a person reads once."""
    kind, _, rest = cause.partition(": ")
    spread = " (within the original's spread)"
    if rest.endswith(spread):
        return sentence(cause.removesuffix(spread)) + ", inside the original's own spread"
    whose = ""
    for tail, said in ((" as the other sees it", ", as the other player sees it"),
                       (" on its own screen", ", on the player's own screen")):
        if rest.endswith(tail):
            rest, whose = rest[:-len(tail)], said
    if rest.startswith("event "):
        return f"'{rest[6:]}' did not happen on ours"
    text = next((said for start, said in QUANTITY if rest.startswith(start)),
                f"'{rest}' differs")
    if kind == "order of events":
        whose += ", right again a step later"
    return text + whose


# Who has a difference and how it stands, as the streams have said: (cause, scene) ->
# (the stream's name in shared/status, one plain sentence). Nobody's word is guessed.
NEW_SCENE = "Chance in when the scene reads; combat is to make it wait, then both fly again."
OWNERS = {
    ("a number: points of N", "rammed"): ("combat", "Settled: inside the original's spread."),
    ("a client's action: target on its own screen", "decloaks"):
        ("forensics", "Chance: both outcomes happen on both servers."),
    ("a server decision: deaths", "late"): ("life", "Wanted, nothing to fix."),
    ("a number: shield N as the other sees it", "contribdies"): ("combat", NEW_SCENE),
    ("a number: shield N on its own screen", "contribleaves"): ("combat", NEW_SCENE),
    ("a number: shield N on its own screen", "contribreturns"): ("combat", NEW_SCENE),
    ("a number: shield N on its own screen", "contribdies"): ("combat", NEW_SCENE),
    ("a number: shield N as the other sees it", "blindbeam"):
        ("accelerated", "Seen only at 4x speed; whether it is the speed is being checked."),
    ("order of events: shield N", "nolock"):
        ("combat", "Chance in how long a torpedo flies."),
    ("a number: path on its own screen", "starbasefull"):
        ("forensics", "Too few runs of the original; new ones are to be flown."),
    ("a number: fallen shields on its own screen", "repairqueue"):
        ("eng", "Both outcomes happen on both servers: chance."),
}


def owner(cause, scenes_of, repeating):
    """(stream, state) of a cause: of what repeats if anything does, else of any scene."""
    for scene in [*repeating, *scenes_of]:
        if (cause, scene) in OWNERS:
            return OWNERS[cause, scene]
    return "", ""


def repeats(cause, newest):
    """The scenes on whose newest build a difference shows again and again: twice or more,
    and in most of the runs, of three or more. Once is more likely chance, and so is
    anything held against fewer than three runs of the original."""
    if "spread" in cause:
        return []
    return sorted(s for s, n in newest.items()
                  if n["showing"] >= 2 and n["flown"] >= 3 and 2 * n["showing"] > n["flown"]
                  and n.get("originals", 0) >= 3 and (cause, s) not in EXPLAINED)


def causes(query, signed):
    data, at = read("causes.json")
    if not data or not data.get("counts"):          # none, or a sweep of a part only
        return None
    out = []
    for name, cause in data["causes"].items():
        runs = sorted(cause["folders"].items(), key=lambda r: r[0])
        repeating = repeats(name, cause["newest"])
        stream, state = owner(name, cause["scenes"], repeating)
        out.append({"cause": name, "text": sentence(name), "kind": name.partition(": ")[0],
                    "runs": len(runs), "still": cause["still"],
                    "scenes": cause["scenes"],
                    "newest": cause["newest"], "repeats": repeating,
                    "stream": stream, "state": state,
                    "explained": next((why for (c, s), why in EXPLAINED.items()
                                    if c == name and s in cause["scenes"]), None),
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
            if not signed:                  # the reason quotes what the recording says
                found.pop("refused", None)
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


def find(name):
    """The folder of a run by its short name, from the sweep's index."""
    index, _ = read("index.json")
    if index:
        for path, entry in index["runs"].items():
            if short(path) == name:
                return path, entry, index["runs"]
    return None, None, None


def flight_record(query, signed):
    """A run of ours and one of the original on one clock. Recordings: signed in only."""
    if not signed:
        return {"error": "sign in to read the recordings"}
    path, entry, index = find(query.get("run", ""))
    if not path:
        return None
    import flight
    import runs                 # the grader's rules, for which originals are alike
    others = runs.originals_for(entry, index) if entry["why_not"] is None else []
    wanted = query.get("with", "")
    other = next((o for o in others if short(o) == wanted), others[-1] if others else None)
    try:
        out = {"run": short(path), "note": flight.NOTE, "originals": [short(o) for o in others],
               "ours": flight.record(path, other), "original": None}
        if other:
            out["with"], out["original"] = short(other), flight.record(other)
    except (OSError, ValueError, KeyError, IndexError) as error:
        return {"error": f"this run's records cannot be read: {type(error).__name__}"}
    return out


def why(query, signed):
    """The server's own decisions in a flight told with telemetry, or which flights there
    are. From the telemetry store: signed in only."""
    if not signed:
        return {"error": "sign in to read the flights"}
    import explain
    if not explain.STORE:
        return {"error": "no telemetry store is set up"}
    run = query.get("run", "")
    try:
        return explain.explain(run) if run else {"runs": explain.runs()}
    except (OSError, ValueError, KeyError) as error:    # the store is away, or says no
        return {"error": f"the telemetry store did not answer ({type(error).__name__})"}


ROUTES = {"/api/forensics/why": why,
          "/api/forensics/flight": flight_record,
          "/api/forensics/causes": causes, "/api/forensics/run": one,
          "/api/forensics/regraded": regraded}
STATIC = {"/forensics.js": "static/forensics.js", "/forensics-flight.js": "static/flight.js",
          "/forensics.css": "static/forensics.css"}
