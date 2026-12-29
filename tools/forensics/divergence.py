"""Where a run on our server first left the range of the original's runs.

The verdict is the grader's and nobody else's: stock_controls.compare() is called with
every run of the original it accepts beside ours, and what it prints is read. This module
only picks the first step it marks DIFFERS and says what kind of thing that is.
"""
import contextlib
import functools
import io
import pickle
import re

import runs                                         # sets the path to the grader
import stock_controls as grader
import world_check

# Each original is held against many runs of ours. What the judge takes from one is small,
# so that is kept, and not the parsed records, which would not fit in memory.
_views_of, _longest, _unseen = world_check.views_of, world_check.longest, world_check.unseen
_parsed = functools.lru_cache(maxsize=4)(_views_of)


@functools.lru_cache(maxsize=None)
def _longest_of(folder):
    return _longest(_parsed(folder))


@functools.lru_cache(maxsize=None)
def _unseen_of(folder, there, bot, kinds):
    return _unseen(folder, _parsed(folder), list(there), bot, pickle.loads(kinds))


# against_originals hands what views_of gave to these two and to nothing else. The grader's
# reader of systems needs the records themselves, and gets them below.
def _folder(folder):
    return folder


world_check.views_of = _folder
_attach = getattr(grader, "with_systems", None)


def _with_systems(steps, folder):
    """grader.with_systems on the real records, once for steps that load() keeps."""
    if any("systems" in ship for step in steps for side in grader.SCREENS
           if step.get(side) for ship in step[side]["ships"].values()):
        return steps
    world_check.views_of = _parsed
    try:
        return _attach(steps, folder)
    finally:
        world_check.views_of = _folder


if _attach:
    grader.with_systems = _with_systems
world_check.longest = _longest_of
world_check.unseen = lambda folder, views, there, bot=False, kinds=None: \
    _unseen_of(folder, tuple(there), bot, pickle.dumps(kinds))
grader.load = functools.lru_cache(maxsize=200)(grader.load)

STEP = re.compile(r"(DIFFERS|unclear|same)\s+(.*)")
VERDICTS = ("MATCHED", "DIFFERENT", "TO BE CONFIRMED", "INCONCLUSIVE", "NO COMPARISON")
PATH = re.compile(r"(\w+) sees (\w+)'s path (\d+) from the original's: (.*)")
EVENT = re.compile(r"(\w+): '(.*)' did not happen on ours")
# the grader names the sides; its older files do not
VALUE = re.compile(r"(\w+) sees (.+?): (?:original )?(.*?) \| (?:ours )?(.*)")

START, ACTION, DECISION, NUMBER, ORDER, PASSED, SAW, UNKNOWN = (
    "start", "a client's action", "a server decision", "a number", "order of events",
    "what was passed on", "what a client saw", "not enough evidence")

PLACING = ("beside", "place", "do hold")
# what the grader puts before a reading to say how it stands
PREFIXES = ("never on the original, whose runs differ: ", "seen once on the original: ",
            "not even on the original: ", "the original's own runs differ: ")


def read(text):
    """What compare() printed: (verdict, the refusal if any, steps, other lines)."""
    steps, notes, verdict, refused = [], [], None, None
    for line in text.splitlines():
        head = STEP.match(line)
        if line.startswith("          "):
            if steps:
                word = line.strip()
                if word.startswith("(apart"):       # a wanted difference, set aside
                    continue
                unclear = word.startswith("(unclear) ")
                steps[-1]["unclear" if unclear else "wrong"].append(word.removeprefix("(unclear) "))
        elif head:
            steps.append({"do": head.group(2), "wrong": [], "unclear": []})
        elif line.startswith(VERDICTS):
            verdict = next(v for v in VERDICTS if line.startswith(v))
            if verdict == "NO COMPARISON":
                refused = line.partition(": ")[2]
        else:
            if line.startswith("insufficient evidence: "):
                refused = line
            notes.append(line)
    return verdict or "NO COMPARISON", refused, steps, notes


def what(line):
    """One line of the grader taken apart: the screen, whose ship, the quantity, and the
    original's and our value where the line has them."""
    for prefix in PREFIXES:
        line = line.removeprefix(prefix)
    found = PATH.fullmatch(line)
    if found:
        screen, ship, off, at = found.groups()
        return {"screen": screen, "ship": ship, "quantity": "path", "off": int(off), "ours": at}
    found = EVENT.fullmatch(line)
    if found:
        screen, event = found.groups()
        ship, _, rest = event.partition(" ")
        return {"screen": screen, "ship": ship, "quantity": "event " + rest, "event": event}
    found = VALUE.fullmatch(line)
    if found:
        screen, key, original, ours = found.groups()
        ship, sep, quantity = key.partition("'s ")
        return {"screen": screen, "ship": ship if sep else None,
                "quantity": quantity if sep else key, "original": original, "ours": ours}
    return {"screen": None, "ship": None, "quantity": line}


def kind_of(item, do, everything):
    """What kind of difference one line of the first differing step is. everything is all
    of them: a thing wrong on a player's own screen too is not a fault of passing it on."""
    own = item["ship"] is not None and item["screen"] == (item["ship"] or "").lower()
    own_too = any(o["screen"] == (item["ship"] or "").lower() and o["ship"] == item["ship"]
                  and o["quantity"] == item["quantity"] for o in everything if o is not item)
    quantity = item["quantity"]
    if quantity == "path":
        if do.startswith(PLACING):
            return START
        return NUMBER if own or own_too else PASSED
    if "event" in item:
        verb = quantity.split()[1] if len(quantity.split()) > 1 else ""
        if verb in ("hears", "misses"):
            return PASSED
        if verb == "moves" or "=" in verb:
            return ACTION
        return DECISION
    if re.match(r"(hull|shield \d|system \d+)$", quantity) or quantity.startswith(("points", "team points")):
        return NUMBER
    if quantity == "fallen shields":
        return NUMBER
    if quantity in ("kills", "deaths", "teams", "team kills", "ships there", "round", "players"):
        return DECISION
    if quantity == "messages":
        return PASSED
    if quantity == "place, same on both screens":
        return PASSED
    if item["ship"]:                                # a setting of a ship
        return ACTION if own else SAW if own_too else PASSED
    return SAW


# A step with several kinds of difference is named after the one nearest its cause.
FIRST = (START, ACTION, DECISION, ORDER, NUMBER, PASSED, SAW, UNKNOWN)


def signature(item, kind):
    """What two differences have in common when they look like one cause."""
    whose = "" if item["ship"] is None else \
        " on its own screen" if item["screen"] == item["ship"].lower() else " as the other sees it"
    quantity = re.sub(r"\d+", "N", item["quantity"])
    return f"{kind}: {quantity}{whose if kind in (ACTION, PASSED, SAW, NUMBER) else ''}"


def compared(quantity, look):
    """Whether a step that looks at these things holds a quantity against the original."""
    if quantity == "path":
        return True
    if quantity in ("hull", "fallen shields") or quantity.startswith(("shield ", "system ")):
        return "hurt" in look
    if quantity in ("kills", "deaths", "teams", "team kills") or "points" in quantity:
        return "scores" in look
    if quantity in ("messages", "players", "round"):
        return quantity in look
    if quantity == "ships there":
        return "lost" in look
    if quantity.startswith("place,"):
        return "place" in look
    return "gear" in look


def inside(item):
    """Whether our number lies between the original's lowest and highest. The grader still
    counts it: it is near no single run of the original."""
    try:
        theirs = [float(x) for x in item["original"].split(" or ")]
        return min(theirs) < float(item["ours"]) < max(theirs)
    except (KeyError, ValueError):
        return False


def analyse(steps, looks=None):
    """The first step marked DIFFERS, classified. looks: what each step looks at."""
    for number, step in enumerate(steps):
        if not step["wrong"]:
            continue
        items = [what(line) for line in step["wrong"]]
        after = steps[number + 1] if number + 1 < len(steps) else None
        later = {(o["screen"], o["ship"], o["quantity"]) for o in map(
            what, after["wrong"] + after["unclear"] if after else [])}
        for item in items:
            item["kind"] = kind_of(item, step["do"], items)
            if inside(item):
                item["inside the original's spread"] = True
            # A value that is right again one step on came late or early. Only a step
            # that looks at it can say so.
            if after is not None and "event" not in item and item["kind"] != START \
                    and looks and compared(item["quantity"], looks[number + 1]) \
                    and (item["screen"], item["ship"], item["quantity"]) not in later:
                item["gone at the next step"] = True
        if all(i.get("gone at the next step") for i in items):
            for item in items:
                item["kind"] = ORDER
        lead = min(items, key=lambda i: ("inside the original's spread" in i,
                                         FIRST.index(i["kind"])))
        cause = signature(lead, lead["kind"])
        if "inside the original's spread" in lead:
            cause += " (within the original's spread)"
        return {"step": number, "do": step["do"], "kind": lead["kind"],
                "cause": cause, "items": items,
                "differing steps": sum(bool(s["wrong"]) for s in steps),
                "unclear before": [{"step": i, "do": s["do"], "lines": s["unclear"][:4]}
                                   for i, s in enumerate(steps[:number]) if s["unclear"]]}
    return None


def compare(ours, originals):
    """The grader's answer about one run of ours against these runs of the original."""
    out = io.StringIO()
    if not originals:
        return {"verdict": "NO COMPARISON", "refused": "no run of the original is alike enough",
                "originals": 0, "first": None, "notes": []}
    with contextlib.redirect_stdout(out):
        grader.compare(originals[0], ours, originals[1:])
    try:
        scene = grader.scenes.find(grader.load(ours)[1].get("scene", ""))
        looks = [rule["look"].split() for rule in scene["steps"]]
    except (ValueError, OSError):
        looks = None
    verdict, refused, steps, notes = read(out.getvalue())
    return {"verdict": verdict, "refused": refused, "originals": len(originals),
            "first": analyse(steps, looks), "steps": steps, "notes": notes}
