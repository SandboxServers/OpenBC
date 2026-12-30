#!/usr/bin/env python3
"""One session of the campaign that runs on every host: captains fighting for hours with a
stock client looking on, on our server or the original's.

    python tools/campaign_session.py --host NAME --session N --bin PROGRAMS --labs A,B
                                     --port P --out FOLDER [--hours H]
                                     [--server ours|original] [--floor GB] [--plan]

A session is three hours (--hours for a shorter one, to fill a gap). The server follows
from host and session number: of nine sessions a host flies six on ours and three on the
original, and hosts start the cycle at different places. In half of those on ours, some of
the captains are the server's own (--captains). In half of those on ours, drawn apart, shots
are sent by name (--named-shots-after 2000): others' single torpedoes and the later bolts of a
salvo from the start, and once a client has had 2000 shots that count (its own included),
only those aimed at it or fired close by keep their sound. session.json says which of these
a session had, and what each client that looked on was sent of torpedoes and beams ("shots
shown"). --plan prints that as one line of JSON and flies nothing.

PROGRAMS holds the programs with data/ and manifests/; lab A the stock client that
watches (A/client) and, for the original, its server (A/dedi). If B holds a client, that
one is the second: it joins, quits and comes back all session long. While it flies, FOLDER/state.json says every half minute how it stands. FOLDER is made
and ends with session.json (what was flown,
with what, and why it ended), crash reports and records.zip. The captains' whole traffic
is kept only when there was a finding.

Exit status: 0 it flew the planned time; 1 it broke off; 2 it could not start; 3 it was
stopped, by FOLDER/stop or for want of disk. Windows, and under Proton.
"""
import argparse
import glob
import hashlib
import json
import os
import sys
import time
import traceback
import zipfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import long_run                                           # noqa: E402

HOURS = 3
NAMED_AFTER = 2000      # shots, in the sessions that have them sent by name
SERVER_CAPTAINS = 4     # of the ships: the server's own, in the sessions that have them
SERVERS = ("ours", "ours", "original")
ROUND = 10          # minutes, on ours; the original takes nobody new after a restart
# Of eight sessions of a host: five free for all, two team games, one with the starbase.
KINDS = ("Mission1", "Mission1", "Mission2", "Mission1", "Mission1", "Mission3", "Mission1",
         "Mission5")


def coin(what, host, session):
    """Half of the sessions, drawn from host and number, each question by itself: CRCs of
    names that differ only in what they begin with fall alike or unlike every time."""
    return hashlib.sha256(f"{what} {host}:{session}".encode()).digest()[0] % 2 == 0


def plan(host, session):
    """(hours, server) of a host's session, counted from 0."""
    first = zlib.crc32(f"lane {host}".encode()) % 3
    return (HOURS, SERVERS[(session // 3 + first) % 3])


def kind(host, session):
    """(mission, seed) of a host's session.  Of a host's nine sessions, three in the same
    place of their three (two on ours, one on the original) fly the same mission from the same
    seed, so that they pair up.  Over 72 sessions each length gets every mission."""
    block, length = session // 9, session % 3
    first = zlib.crc32(f"kind {host}".encode()) % len(KINDS)
    return (KINDS[(3 * block + length + first) % len(KINDS)],
            zlib.crc32(f"{host}:{block}:{length}".encode()) % 100000)


def build_of(folder):
    """What names the programs: their folder, and each one's hash."""
    said = {"name": os.path.basename(os.path.normpath(folder))}
    for name in ("openbc-server.exe", "openbc-bot.exe", "openbc-play.exe",
                 "openbc-clock.dll"):
        with open(os.path.join(folder, name), "rb") as f:
            said[name] = hashlib.sha256(f.read()).hexdigest()[:16]
    for name, path in (("data", "data/vanilla-1.1"), ("manifests", "manifests")):
        whole = hashlib.sha256()
        for file in sorted(glob.glob(os.path.join(folder, path, "**"), recursive=True)):
            if os.path.isfile(file):
                with open(file, "rb") as f:
                    whole.update(f.read().replace(b"\r\n", b"\n"))
        said[name] = whole.hexdigest()[:16]
    return said


def counted(out):
    """The hours' rows added up (the worst, where it is a length of time)."""
    total = {}
    with open(os.path.join(out, "hours.tsv"), encoding="utf-8") as f:
        names = f.readline().rstrip("\n").split("\t")
        for line in f:
            for name, value in zip(names[6:], line.rstrip("\n").split("\t")[6:]):
                if name != "kinds":
                    n = int(value or 0)
                    total[name] = max(total.get(name, 0), n) if name.startswith("longest") \
                        else total.get(name, 0) + n
    return total


def lost(out):
    """The games that were lost, from lost.tsv: who, its log, the server's last word it
    got ("-": none) and when the loss was noticed, both in the machine's epoch seconds."""
    table = os.path.join(out, "lost.tsv")
    if not os.path.exists(table):
        return []
    with open(table, encoding="utf-8") as f:
        return [dict(zip(("who", "log", "last word", "noticed"), line.rstrip("\n").split("\t")))
                for line in f]


def refused(out):
    """The watchers that found the server full, from refused.tsv: who, its log, the
    refusal in a row and when. They never got in, so they are no lost games."""
    table = os.path.join(out, "refused.tsv")
    if not os.path.exists(table):
        return []
    with open(table, encoding="utf-8") as f:
        return [dict(zip(("who", "log", "in a row", "noticed"), line.rstrip("\n").split("\t")))
                for line in f]


def seen(out):
    """What the client that stays saw the second one do, in samples of about a second:
    proof that it happened, not only that it was ordered."""
    got = {"second cloaked": 0, "second tractoring": 0, "second power changes": 0}
    power = None
    for name in glob.glob(os.path.join(out, "watcher*.log")):
        with open(name, encoding="latin-1") as f:
            for line in f:
                field = line.rstrip("\n").split("\t")
                if len(field) < 5 or field[2] != "gear" or field[3] != "Second":
                    continue
                gear = dict(word.split("=", 1) for word in field[4].split() if "=" in word)
                got["second cloaked"] += "1" in gear.get("cloak", "")
                got["second tractoring"] += gear.get("tractor", "/0").endswith("/1")
                got["second power changes"] += power is not None and \
                    gear.get("power", power) != power
                power = gear.get("power", power)
    return got


def shots(out):
    """The torpedoes and beams each client that looked on was sent (the game's messages 25
    and 26, and 2: a torpedo or bolt sent as an object, with a name or, to one who joins in
    a battle, without; the pilot's log does not tell which), so that a lost game can be held
    against its count."""
    got = {}
    for pattern in ("watcher*.log", "second*.log"):
        for name in sorted(glob.glob(os.path.join(out, pattern))):
            count = {"torpedoes": 0, "torpedoes as objects": 0, "beams": 0}
            kinds = {"25": "torpedoes", "2": "torpedoes as objects", "26": "beams"}
            with open(name, encoding="latin-1") as f:
                for line in f:
                    field = line.rstrip("\n").split("\t")
                    if len(field) > 3 and field[2] == "message" and field[3] in kinds:
                        count[kinds[field[3]]] += 1
            got[os.path.basename(name)] = count
    return got


def pack(out, traffic):
    """Everything but the session's facts and crash reports into records.zip."""
    keep = ("session.json", "state.json", "records.zip", "stop")
    files = [f for f in sorted(os.listdir(out))
             if f not in keep and not f.lower().endswith(".rpt")
             and os.path.isfile(os.path.join(out, f))]
    with zipfile.ZipFile(os.path.join(out, "records.zip"), "w", zipfile.ZIP_DEFLATED,
                         allowZip64=True) as z:
        for name in files:
            if traffic or not name.endswith(".cap"):
                z.write(os.path.join(out, name), name)
    with zipfile.ZipFile(os.path.join(out, "records.zip")) as z:
        if z.testzip() is not None:
            raise RuntimeError("records.zip does not read back; the files stay")
    for name in files:
        os.remove(os.path.join(out, name))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", required=True)
    ap.add_argument("--session", type=int, required=True)
    ap.add_argument("--hours", type=float)
    ap.add_argument("--server", choices=("ours", "original"))
    ap.add_argument("--bin")
    ap.add_argument("--labs")
    ap.add_argument("--port", type=int)
    ap.add_argument("--out")
    ap.add_argument("--floor", type=float, default=10.0, metavar="GB")
    ap.add_argument("--bare", action="store_true",
                    help="see long_run.py; such a session is not one for the comparison")
    ap.add_argument("--first-seat-fires", action="store_true",
                    help="no quiet captain in the first seat, whatever the number says")
    ap.add_argument("--mission", choices=sorted(set(KINDS)), help="instead of the plan's")
    ap.add_argument("--plan", action="store_true")
    a = ap.parse_args(argv)
    hours, server = plan(a.host, a.session)
    telling = bool(a.bin) and os.path.exists(os.path.join(a.bin, "data", "telemetry.on"))
    hours, server = a.hours or hours, a.server or server
    mission, seed = kind(a.host, a.session)
    mission = a.mission or mission
    facts = {"host": a.host, "session": a.session, "server": server,
             "hours": hours, "planned seconds": round(hours * 3600), "seed": seed,
             "mission": mission}
    if mission == "Mission5":   # sessions of different rules are not compared
        facts["starts"] = "clear of the station"
    if telling:
        facts["telemetry"] = True
    # A quiet captain holds the first seat (long_run.py), on both servers so that they
    # compare. One of our sessions in three leaves it to whoever takes it, to try our
    # server with a first seat that fires; those are not for the comparison.
    quiet = server != "ours" or (a.session // 3 + a.session) % 3 != 0
    quiet = quiet and not a.first_seat_fires
    facts["seating"] = "quiet first" if quiet else "first seat fires"
    # Half the sessions' captains stay on a target until it is down, to compare kills,
    # deaths and freezes; drawn from host and number, so that no kind of session has it.
    finish = coin("finish", a.host, a.session)
    facts["captains finish"] = finish
    # What the captains sent and got is large, so one session in three keeps it even
    # with nothing found: each host then has some for both servers.
    keep_traffic = a.session % 3 == 0
    facts["traffic kept"] = keep_traffic
    # Back within seconds is what the original's server does not survive: one of our
    # sessions in four tries it, the rest wait as the original's must (long_run.RETURN).
    quick = server == "ours" and a.session % 4 == 1
    facts["returns"] = "quick" if quick else "after 20 s or more"
    # A real server also fills at once, after a round: another one in four of ours tries it.
    rush = server == "ours" and a.session % 4 == 3
    facts["first joins"] = "at once" if rush else "apart"
    own = SERVER_CAPTAINS if server == "ours" and coin("captains", a.host, a.session) else 0
    facts["server captains"] = own
    if own:     # the server starts them without --finish: "captains finish" is the others'
        facts["server captains finish"] = False
        # They join as the server starts and take the lowest seats, before any
        facts["seating"] = "server captains first" + (", one captain quiet" if quiet else "")
    named = server == "ours" and coin("named", a.host, a.session)
    facts["named shots after"] = NAMED_AFTER if named else None
    if a.plan:
        print(json.dumps(facts))
        return 0
    try:
        if not (a.bin and a.labs and a.port and a.out):
            raise ValueError("--bin, --labs, --port and --out are all needed")
        labs = [os.path.abspath(lab) for lab in a.labs.split(",")]
        a.out, a.bin = os.path.abspath(a.out), os.path.abspath(a.bin)
        for need in [os.path.join(labs[0], "client", "stbc.exe")] + \
                ([os.path.join(labs[0], "dedi", "stbc.exe")] if server == "original" else []):
            if not os.path.isfile(need):
                raise ValueError(f"{need} is not there")
        build = build_of(a.bin)
        if os.path.exists(a.out):
            raise ValueError(f"{a.out} is there already")
    except (OSError, ValueError) as error:
        print("cannot start:", error)
        return 2
    os.environ.pop("OPENBC_GAME_SPEED", None)
    os.environ.pop("OPENBC_GAME_EPOCH", None)
    options = ["--bin", a.bin, "--out", a.out, "--hours", str(hours), "--seed", str(seed),
               "--port", str(a.port), "--watch", labs[0], "--floor", str(a.floor),
               "--round", str(0 if server == "original" else ROUND), "--mission", mission]
    if server == "original":
        options += ["--original", labs[0]]
    second = labs[1:] and os.path.isfile(os.path.join(labs[1], "client", "stbc.exe"))
    if second:
        options += ["--second", labs[1]]
    if finish:
        options += ["--finish"]
    if quiet:
        options += ["--quiet"]
    if quick:
        options += ["--quick-returns"]
    if rush:
        options += ["--apart", "0"]
    if own:
        options += ["--server-captains", str(own)]
    if named:
        options += ["--named-shots-after", str(NAMED_AFTER)]
    if a.bare:
        if server != "original":
            print("cannot start: --bare is of the original's server")
            return 2
        options += ["--bare"]
        facts["bare"] = True
    facts.update({"build": build, "undrawn": True, "speed": 1,
                  "clients": 2 if second else 1, "captains": 8 - (2 if second else 1) - quiet - own,
                  "round minutes": int(options[options.index("--round") + 1]),
                  "began": int(time.time())})

    def plain(text):
        """Without this computer's folders in it."""
        for path, name in [(a.out, "FOLDER"), (a.bin, "PROGRAMS")] + \
                list(zip(labs, ("LAB-A", "LAB-B"))):
            for form in (path, path.replace("\\", "/"), path.replace("\\", "\\\\")):
                text = text.replace(form, name)
        return text

    def say():
        with open(os.path.join(a.out, "session.json"), "w", encoding="utf-8") as f:
            json.dump(facts, f, indent=1)

    began, why, status = time.time(), None, 1
    try:
        why = long_run.run(long_run.parser().parse_args(options))
        status = 0 if why in ("the hours are up", long_run.OVER) else \
            3 if why == "stop is there" or why.startswith("less than") else 1
    except KeyboardInterrupt:
        why, status = "interrupted", 3
    except Exception as error:                  # it is told of, whatever it was
        traceback.print_exc()
        why = plain(f"{type(error).__name__}: {error}")
    if not os.path.isfile(os.path.join(a.out, "hours.tsv")):
        print("cannot start:", why)
        return 2
    total = counted(a.out)
    if second:
        total.update(seen(a.out))
    if not total.get("flights"):
        status = 1 if status == 0 else status
        why = why if status != 1 else f"{why}; no captain ever flew"
    crashes = []
    reports = [("client", labs[0]), ("dedi", labs[0])]
    if second:
        reports.append(("second", labs[1]))
    for role, lab in reports:                   # the game's own reports, of this session
        report = os.path.join(lab, "client" if role == "second" else role, "stbc.RPT")
        if os.path.exists(report) and os.path.getmtime(report) >= began:
            crashes.append(role)
            with open(report, "rb") as f, \
                    open(os.path.join(a.out, f"{role}-stbc.rpt"), "wb") as out:
                out.write(f.read())
    findings = ([why] if status == 1 else []) + \
        [f"{total[k]} x {k}" for k in ("watcher lost", "second lost", "dropped unasked",
                                       "errors")
         if total.get(k)] + [f"the {role}'s game left a crash report" for role in crashes]
    path = os.path.join(a.out, "state.json")
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            now = json.load(f)
    else:
        now = {"joins": 0, "last": []}
    now.update({"flown": round(time.time() - began), "deaths": total.get("deaths", 0),
                "findings": len(findings), "ended": why})
    with open(path, "w", encoding="utf-8") as f:
        json.dump(now, f)
    facts.update({"flown seconds": round(time.time() - began), "ended": why,
                  "exit": status, "counts": total, "findings": findings,
                  "shots shown": shots(a.out), "lost": lost(a.out),
                  "refused": refused(a.out)})
    facts["traffic kept"] = keep_traffic or bool(findings)
    say()
    try:
        pack(a.out, facts["traffic kept"])
    except (OSError, RuntimeError, zipfile.BadZipFile) as error:
        facts["not packed"] = plain(str(error))
        say()
    print(json.dumps({k: facts[k] for k in ("exit", "ended", "flown seconds", "findings")}))
    return status


if __name__ == "__main__":
    sys.exit(main())
