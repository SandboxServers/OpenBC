#!/usr/bin/env python3
"""The message audit over the campaign's sessions, as data.

    python tools/campaign_audit.py CAMPAIGN... --state FOLDER [--skip NAME]... [--all]

A CAMPAIGN is a folder of session folders (session.json and records.zip). Each session
with packet captures is read once and its counts kept in FOLDER; a later run reads only
what has been added. FOLDER/findings.json then says, over all sessions read, where the
messages of our server and the original's differ: {"sessions": .., "findings": [{"id",
"what", "message", "original", "ours", "new"}]}. A finding is "new" until a run has
reported it. The exit status is 1 when there is a new one.

What a session holds is what its captains sent and were sent: the watching client's
messages are not in it, and every client is a bot, so what clients send says nothing
about a stock client. Judge what the server sends.
"""
import argparse
import collections
import io
import hashlib
import json
import os
import pickle
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import message_audit as audit                               # noqa: E402
import read_trace                                           # noqa: E402

COUNTED = 2                     # raise when what is kept changes, to count anew
SENT, RECEIVED = "}", "{"       # openbc-bot's --capture, whole packets
SIDES = ("original", "ours")
ENOUGH = 20                     # fewer of a kind say nothing about its rate
RATE_APART = 2.0                # rates this far from each other are told


def packets(lines, player):
    """(seconds, direction, player, reliable, message) of one stay's capture."""
    streams = {}
    for line in lines:
        part = line.split()
        if len(part) != 4 or part[2] not in (SENT, RECEIVED):
            continue
        way = "C>S" if part[2] == SENT else "S>C"
        try:
            when = int(part[0]) / 1000.0
            for kind, number, piece, total, body in read_trace.parts(bytes.fromhex(part[3])):
                if kind != 0x32 or not body:
                    continue
                if number is None:
                    yield when, way, player, False, body
                    continue
                stream = streams.setdefault(way, audit.GapStream())
                for at, whole in stream.put(when, number, piece, total, body):
                    yield at, way, player, True, whole
        except (IndexError, ValueError):
            continue                                    # a line cut off at the end
    for way, stream in streams.items():
        for at, whole in stream.flush():
            yield at, way, player, True, whole


def session_messages(records):
    """The messages of all stays, and how long ships of theirs were in the game."""
    messages, ship_seconds = [], 0.0
    with zipfile.ZipFile(records) as z:
        for name in sorted(z.namelist()):
            if not name.endswith(".cap"):
                continue
            with io.TextIOWrapper(z.open(name), encoding="ascii", errors="replace") as f:
                stay = list(packets(f, name[:-4]))
            created = [m[0] for m in stay if m[1] == "C>S" and m[4][0] == 0x03]
            if created:
                ship_seconds += max(m[0] for m in stay) - min(created)
            # state updates go by the frame: one a second shows who is in
            shown = set()
            for m in stay:
                if m[4][0] == audit.STATE:
                    mark = (m[1], int(m[0]))
                    if m[1] != "C>S" or mark in shown:
                        continue
                    shown.add(mark)
                messages.append(m)
    messages.sort(key=lambda m: m[0])
    return messages, ship_seconds


def count(folder):
    """What one session adds, or None when it has nothing to read."""
    try:
        with open(os.path.join(folder, "session.json"), encoding="utf-8") as f:
            server = {"original": "original", "ours": "ours"}[json.load(f)["server"]]
        messages, ship_seconds = session_messages(os.path.join(folder, "records.zip"))
    except (OSError, ValueError, KeyError, zipfile.BadZipFile):
        return None
    if not messages or not ship_seconds:
        return None
    side = audit.Side()
    audit.audit(side, os.path.join(folder, "session"), messages)
    return {"version": COUNTED, "server": server, "ship seconds": ship_seconds,
            "side": side}


def add(total, side):
    total.files += side.files
    for name in ("passed", "own", "sent", "lengths", "odd", "where", "before"):
        for key, counter in getattr(side, name).items():
            getattr(total, name)[key].update(counter)
    for key, cells in side.bytes.items():
        have = total.bytes.setdefault(key, [set() for _ in cells])
        for mine, theirs in zip(have, cells):
            if len(mine) <= 8:
                mine.update(theirs)
    for name in ("runs", "delivered"):
        for key, runs in getattr(side, name).items():
            getattr(total, name)[key] |= runs
    total.joins.update(side.joins)
    total.order.update(side.order)


def how(counter):
    """Whether the server's deliveries of a kind were reliable."""
    return {word for text in counter for word in ("reliable", "unreliable", "mixed")
            if text.endswith(" " + word)}


def findings(sides, seconds):
    a, b = sides["original"], sides["ours"]
    out = []

    def tell(what, key, original, ours, detail=""):
        name = audit.name_of(key)
        out.append({"id": " ".join(x for x in (what, name, detail) if x), "what": what,
                    "message": name, "original": original, "ours": ours})

    if not a.files or not b.files:
        return out                      # nothing to hold anything against
    # by what the servers sent: a kind only clients sent says nothing about a server
    for key in sorted(set(a.delivered) | set(b.delivered)):
        if key[0] == audit.STATE:
            continue
        if key not in a.delivered or key not in b.delivered:
            tell("only on one side", key,
                 len(a.delivered.get(key, ())), len(b.delivered.get(key, ())))
            continue
        ha = how(a.own.get(key, {})) | how(a.passed.get(key, {}))
        hb = how(b.own.get(key, {})) | how(b.passed.get(key, {}))
        if ha and hb and ha != hb:
            tell("reliability", key, sorted(ha), sorted(hb))
        la = set(a.lengths.get(("own", key), ()))
        lb = set(b.lengths.get(("own", key), ()))
        if la and lb and not la & lb:
            tell("lengths", key, sorted(la)[:8], sorted(lb)[:8])
        for k, length in sorted(set(a.bytes) & set(b.bytes), key=repr):
            if k != key:
                continue
            for i, (x, y) in enumerate(zip(a.bytes[k, length], b.bytes[k, length])):
                if len(x) == 1 and len(y) == 1 and x != y:
                    tell("constant byte", key, sorted(x), sorted(y), f"{length}[{i}]")
        for reason in sorted(set(b.odd.get(key, {})) - set(a.odd.get(key, {}))):
            tell("ours alone", key, 0, b.odd[key][reason], reason)
        na, nb = sum(a.own.get(key, {}).values()), sum(b.own.get(key, {}).values())
        if max(na, nb) >= ENOUGH:
            ra, rb = na / seconds["original"], nb / seconds["ours"]
            if max(ra, rb) > RATE_APART * min(ra, rb):
                tell("rate of the server's own", key, round(ra, 5), round(rb, 5))
    return out


def clients_alone(sides):
    """Kinds only one side's clients sent: their doing, not the server's."""
    a, b = ({key for key in sides[s].sent if key[0] != audit.STATE} for s in SIDES)
    return {s: sorted(audit.name_of(key) for key in keys)
            for s, keys in zip(SIDES, (a - b, b - a))}


def sessions(campaigns, skip):
    for campaign in campaigns:
        for name in sorted(os.listdir(campaign)):
            folder = os.path.join(campaign, name)
            if name not in skip and os.path.isfile(os.path.join(folder, "records.zip")):
                yield name, folder


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("campaigns", nargs="+")
    ap.add_argument("--state", required=True)
    ap.add_argument("--skip", action="append", default=[], metavar="NAME",
                    help="a session folder to leave out")
    ap.add_argument("--all", action="store_true", help="print the old findings too")
    a = ap.parse_args(argv)
    os.makedirs(a.state, exist_ok=True)
    sides = {s: audit.Side() for s in SIDES}
    seconds = dict.fromkeys(SIDES, 0.0)
    read, without = collections.defaultdict(list), []
    for name, folder in sessions(a.campaigns, set(a.skip)):
        stat = os.stat(os.path.join(folder, "records.zip"))
        which = f"{os.path.realpath(folder)}|{stat.st_size}|{stat.st_mtime_ns}"
        kept = os.path.join(a.state, f"{name}-{hashlib.sha256(which.encode()).hexdigest()[:16]}.pickle")
        got = None
        if os.path.isfile(kept):
            with open(kept, "rb") as f:
                got = pickle.load(f)
        if not got or got["version"] != COUNTED:
            got = count(folder)
            if got:
                with open(kept + ".part", "wb") as f:
                    pickle.dump(got, f, pickle.HIGHEST_PROTOCOL)
                os.replace(kept + ".part", kept)
        if not got:
            without.append(name)
            continue
        add(sides[got["server"]], got["side"])
        seconds[got["server"]] += got["ship seconds"]
        read[got["server"]].append(name)

    known_path = os.path.join(a.state, "known.json")
    try:
        with open(known_path, encoding="utf-8") as f:
            known = set(json.load(f))
    except OSError:
        known = set()
    found = findings(sides, seconds)
    for finding in found:
        finding["new"] = finding["id"] not in known
    said = {"sessions": {s: read[s] for s in SIDES}, "without captures": without,
            "ship seconds": {s: round(seconds[s]) for s in SIDES}, "findings": found,
            "sent by one side's clients only": clients_alone(sides) if all(read[s] for s in SIDES) else {}}
    with open(os.path.join(a.state, "findings.json"), "w", encoding="utf-8") as f:
        json.dump(said, f, indent=1)
    with open(known_path, "w", encoding="utf-8") as f:
        json.dump(sorted(known | {x["id"] for x in found}), f)

    for side in SIDES:
        print(f"{side}: {len(read[side])} sessions, {seconds[side]:.0f} ship-seconds")
        if not read[side]:
            print("  nothing to compare with: no findings can be drawn")
    for finding in found:
        if finding["new"] or a.all:
            print(f"{'NEW ' if finding['new'] else ''}{finding['id']}: "
                  f"original {finding['original']}, ours {finding['ours']}")
    return 1 if any(x["new"] for x in found) else 0


if __name__ == "__main__":
    sys.exit(main())
