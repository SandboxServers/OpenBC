"""One flight on one clock, from what every game in it wrote down (the recorder's data).

Two runs are laid over each other by their steps: each step of either begins at the same
moment of the picture, and within a step each runs on its own clock. Every game writes
about once a second, so two things within a second of each other are at the same time.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import world_check                                  # noqa: E402

PLACED = "beside Starbase"
NOTE = ("Lined up at the start of each step; within a step each run has its own clock. "
        "Games write about once a second.")


def steps_of(folder):
    with open(os.path.join(folder, "steps.json"), encoding="utf-8") as f:
        return json.load(f)


def clock(steps, reference):
    """A function from a run's time to the time of the picture: (step, seconds into it)
    laid on the reference's step lengths. Before the first step it goes backwards from 0."""
    starts, at = [], 0.0
    for ref in reference:
        starts.append(at)
        at += max(0.0, ref["ended"] - ref["began"])
    marks = [(s["began"], starts[min(i, len(starts) - 1)]) for i, s in enumerate(steps)]

    def to_picture(t):
        began, start = marks[0]
        for b, s in marks:
            if t >= b:
                began, start = b, s
        return start + (t - began)
    return to_picture, starts, at


def starbase(views, t):
    """Where the Starbase was at a time, None if no game wrote of it."""
    best = None
    for view in views.values():
        for (_, name), samples in view.ships.items():
            if name == "Starbase":
                for s in samples:
                    if best is None or abs(s.t - t) < abs(best.t - t):
                        best = s
    return best.at if best else None


def number(x):
    return None if x is None else round(x, 2)


def placed(steps):
    """The ships the scene puts beside the Starbase."""
    out = set()
    for step in steps:
        words = step["what"].split()
        who = "Alpha"
        if words[0] in ("beta", "gamma"):
            who, words = words[0].title(), words[1:]
        if " ".join(words[:2]) == PLACED:
            out.add(who)
    return sorted(out)


def disagreements(views, to_picture):
    """Where one game held something else than another for longer than delay explains:
    world_check's own episodes and allowances. None if there are no two records."""
    if len(views) < 2:
        return None
    episodes, looked, _ = world_check.check(views)
    return {"looked at": sorted(k for k, n in looked.items() if n),
            "list": [{"from": round(to_picture(e.start), 2), "for": round(e.end - e.start, 1),
                      "seer": e.seer, "against": e.against, "ship": e.name,
                      "what": e.quantity, "worst": round(e.worst, 1),
                      "to the end": bool(e.until_the_end)}
                     for e in sorted(episodes, key=lambda e: e.start)]}


def record(folder, reference=None):
    """{"steps", "length", "base", "placed", "ghosts", "seen": {observer: {ship: [row]}}}, a row
    being [t, x, y, z, fx, fy, fz, hull, [shields], dead], places those of the map. base is
    where the Starbase was, for a scene that puts ships (placed) beside it. reference
    gives the step lengths."""
    steps = steps_of(folder)
    reference = steps_of(reference) if reference else steps
    to_picture, starts, length = clock(steps, reference)
    views = world_check.views_of(folder)
    beside = placed(steps)
    base = starbase(views, steps[0]["ended"]) if beside else None
    low, high = steps[0]["began"] - 3, steps[-1]["ended"] + 1
    seen = {}
    for observer, view in views.items():
        ships = {}
        for (_, name), samples in view.ships.items():
            rows = ships.setdefault(name, [])
            for s in samples:
                if not low <= s.t <= high:
                    continue
                face = list(s.face[:3]) if s.face and len(s.face) >= 3 else [None] * 3
                rows.append([round(to_picture(s.t), 2), *map(number, s.at), *map(number, face),
                             number(s.hull), [number(x) for x in s.shields], int(s.dead)])
        for rows in ships.values():
            rows.sort(key=lambda r: r[0])
        seen[observer] = {k: v for k, v in ships.items() if v}
    return {"steps": [{"do": s["what"], "at": round(starts[min(i, len(starts) - 1)], 2)}
                      for i, s in enumerate(steps)],
            "length": round(length, 2), "base": base and [number(x) for x in base],
            "placed": beside, "ghosts": disagreements(views, to_picture),
            "seen": seen}
