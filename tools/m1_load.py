#!/usr/bin/env python3
"""Whole rounds on our server with every seat taken: original clients, the server's own
captains, and bots in the seats no original has. Is a game mode fit for a public server?

    python tools/m1_load.py --bin PROGRAMS --labs A,A:client2,B --out FOLDER
                            [--rounds 3] [--minutes 20] [--captains 8] [--seed 1]
                            [--mission Mission1|Mission2|Mission3|Mission5] [--maps 1,2,3]

In a team mode every other client takes the other side. --maps gives the server's
rotation: a map each round.

Eight seats are the players', eight the captains'. Half of the original clients start at
once, the rest join in the first round. Each leaves after a while, mostly by quitting and
now and then by having its game ended, and comes back under its own name. The torpedo
crash fix is off, as on the public servers, and each client logs how many references
None has left ("nones"): at none its game ends, a known fault of the original.

FOLDER gets the server's log and track, one log for each stay of each client, events.tsv
(who joined, left, was lost, and when a round ended), crash reports, and summary.json,
once a minute and at the end. Ends after --rounds rounds, when the server ends, when
FOLDER/stop is there, or 15 minutes after the rounds should have been over.
Windows only. --bin holds openbc-server, openbc-bot, openbc-play.exe, openbc-clock.dll,
data and manifests. Loopback only.
"""
import argparse
import json
import os
import random
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import long_run                                                             # noqa: E402

PEOPLE = 8                  # the players' seats
STAY = (480, 1500)          # seconds a client stays
AWAY = (20, 180)            # and is away
LATE = (120, 600)           # when the second half first joins
CUT = 0.2                   # of the leavings are a game ended, not a quit
QUIT = 30                   # seconds a client told to quit has
AFTER = 90                  # seconds flown after the last round's end


class Player(long_run.Watcher):
    """A stock client that says how many references None has."""

    side = 0                # in a team game, set before the client is made

    def _start(self, a, *args):
        super()._start(a, *args)
        self.game.order(nones="1", **({} if a.mission == "Mission1" else {"team": self.side}))


def nones(log):
    """(first, last, lowest) count of None a client logged, or None."""
    counts = []
    if os.path.exists(log):
        with open(log, encoding="latin-1") as f:
            for line in f:
                fields = line.rstrip("\r\n").split("\t")
                if len(fields) > 3 and fields[2] == "nones" and fields[3].isdigit():
                    counts.append((float(fields[1]), int(fields[3])))
    if not counts:
        return None
    seconds = counts[-1][0] - counts[0][0]
    return {"first": counts[0][1], "last": counts[-1][1],
            "lowest": min(c for _, c in counts), "over seconds": round(seconds),
            "a second": round((counts[0][1] - counts[-1][1]) / seconds, 1) if seconds else None}


def split_lab(spec):
    """(lab folder, client folder) of LAB or LAB:FOLDER; a drive's colon is not ours."""
    lab, colon, copy = spec.rpartition(":")
    if not colon or re.fullmatch("[A-Za-z]", lab) and copy.startswith(("/", "\\")):
        return spec, "client"
    return lab, copy or "client"


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--labs", default="", help="LAB or LAB:CLIENTFOLDER, commas between")
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=22640)
    ap.add_argument("--rounds", type=int, default=3)
    ap.add_argument("--minutes", type=int, default=20)
    ap.add_argument("--captains", type=int, default=8)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--apart", type=float, default=15.0, help="seconds between client starts")
    ap.add_argument("--mission", default="Mission1",
                    choices=("Mission1", "Mission2", "Mission3", "Mission5"))
    ap.add_argument("--maps", help="the server's map rotation")
    a = ap.parse_args()

    labs = []
    for spec in [s for s in a.labs.split(",") if s]:
        lab, copy = split_lab(spec)
        labs.append((os.path.abspath(lab), copy))
    if len(labs) > PEOPLE:
        ap.error(f"at most {PEOPLE} clients")
    a.bin, a.out = os.path.abspath(a.bin), os.path.abspath(a.out)
    os.makedirs(a.out)
    a.menus, a.original, a.slots = False, None, None
    a.watch = labs[0][0] if labs else None
    chance = random.Random(a.seed)

    def path(name):
        return os.path.join(a.out, name)

    data = os.path.join(a.bin, "data", "vanilla-1.1")
    start = time.time()
    events = open(path("events.tsv"), "w", encoding="utf-8")

    def note(who, what):
        events.write(f"{time.time() - start:.0f}\t{who}\t{what}\n")
        events.flush()
        print(f"{time.time() - start:6.0f} s  {who}: {what}", flush=True)

    def program(name, out, *options):
        with open(path(out), "w", encoding="utf-8") as f:
            return subprocess.Popen([os.path.join(a.bin, name + ".exe"), *options], stdout=f,
                                    cwd=a.out, stderr=subprocess.STDOUT,
                                    stdin=subprocess.DEVNULL)

    people = [f"Stock{i + 1}" for i in range(len(labs))]
    bots = [f"Crew{i + 1}" for i in range(PEOPLE - len(labs))]
    aboard = set()          # who has had a ship, under the names the server says
    clients = [None] * len(labs)
    stays, lost = [0] * len(labs), [0] * len(labs)
    leave_at, quitting = [0.0] * len(labs), [0.0] * len(labs)
    think = [0.0] * len(labs)
    logs = [[] for _ in labs]
    processes = []
    rounds, ended_at, said, why, server = 0, None, 0.0, "broke off", None
    server_log = long_run.Tail(path("server.log"))

    def keep_report(i):
        report = os.path.join(labs[i][0], labs[i][1], "stbc.RPT")
        if clients[i].game.crashes() > 0:          # of this stay, not of an earlier one
            shutil.copy(report, path(f"{people[i].lower()}-{stays[i]}.rpt"))
            return True
        return False

    def tell(ended):
        with open(path("summary.json.new"), "w", encoding="utf-8") as f:
            json.dump({"flown seconds": round(time.time() - start), "ended": ended,
                       "rounds ended": rounds, "mission": a.mission, "maps": a.maps,
                       "clients": len(labs), "captains": a.captains,
                       "bots": len(bots), "torpedo fix": False,
                       "stays": sum(stays), "clients lost": sum(lost),
                       "nones": {people[i]: [nones(log) for log in logs[i]]
                                 for i in range(len(labs))}}, f, indent=1)
        os.replace(path("summary.json.new"), path("summary.json"))

    def gone(i, what):
        """The client's stay is over: say how, and send it away for a while."""
        note(people[i], f"{what}; None {nones(logs[i][-1])}")
        clients[i].leave()
        clients[i], quitting[i] = None, 0.0
        leave_at[i] = time.time() + chance.uniform(*AWAY)      # here: when it comes back

    long_run.stock_lab.MINIMIZE = True
    os.environ["OPENBC_GAME_PORT"] = str(a.port)
    try:
        server = program("openbc-server", "server.out", "-p", str(a.port), "--no-master",
                         "--bind", "127.0.0.1", "--max", str(PEOPLE + 1),
                         "--captains", str(a.captains), "--time-limit", str(a.minutes),
                         "--no-torpedo-fix", "--data", data, "--manifest",
                         os.path.join(a.bin, "manifests", "vanilla-1.1.json"),
                         "--log-file", path("server.log"), "--track", path("server.tsv"),
                         "--tick-report",
                         *(["--maps", a.maps] if a.maps else []),
                         "-m", f"Multiplayer.Episode.{a.mission}.{a.mission}")
        time.sleep(3)
        for i, name in enumerate(bots):
            processes.append(program(
                "openbc-bot", name + ".out", "--join", f"127.0.0.1:{a.port}", "--data", data,
                "--answers", os.path.join(a.bin, "manifests", "vanilla-1.1-answers.txt"),
                "--name", name, "--from", f"127.0.0.{40 + i}",
                "--mind", str(a.seed * 1000 + i), "--rate", "1", "--deck", "--respawn", "5",
                "--pos", f"{chance.randint(-35, 35)},{chance.randint(-35, 35)},0",
                *([] if a.mission == "Mission1" else ["--team", str(i % 2)]),
                "--duration", str(a.rounds * a.minutes * 60 + 900)))
        for i in range(len(labs)):
            leave_at[i] = time.time() + (a.apart * i if i < (len(labs) + 1) // 2
                                         else chance.uniform(*LATE))
        end_by = start + a.rounds * a.minutes * 60 + 900
        while True:
            now = time.time()
            if server.poll() is not None:
                why = f"the server ended with {server.returncode}"
                break
            if os.path.exists(path("stop")):
                why = "stop is there"
                break
            if ended_at and now - ended_at >= AFTER:
                why = "the rounds are flown"
                break
            if now >= end_by:
                why = f"out of time after {rounds} rounds"
                break
            for line in server_log.lines():
                owner = re.search(r" spawned object \(owner=(.+), team=\d+\)", line)
                if owner:
                    aboard.add(owner[1])
                if "EndGame: reason=" in line:      # every end, a starbase's too
                    rounds += 1
                    note("server", f"round {rounds} ended: {line.strip()}")
                    if rounds == a.rounds:
                        ended_at = now
            for i, (lab, copy) in enumerate(labs):
                game = clients[i]
                if game is None:
                    if now >= leave_at[i]:
                        stays[i] += 1
                        Player.side = i % 2
                        clients[i] = Player(a, path, stays[i], lab, people[i],
                                            f"127.0.0.{20 + i}",
                                            f"{chance.randint(-35, 35)} "
                                            f"{chance.randint(-35, 35)} 0", copy)
                        logs[i].append(clients[i].log)
                        note(people[i], "joins" if stays[i] == 1 else "comes back")
                        leave_at[i] = now + chance.uniform(*STAY)
                        think[i] = now + 20
                    continue
                alive = game.look()
                if quitting[i]:
                    if game.game.process.poll() is not None or now - quitting[i] >= QUIT:
                        gone(i, "left")
                elif not alive:
                    lost[i] += 1
                    crashed = keep_report(i)
                    gone(i, "LOST, crash report" if crashed else
                            "LOST, process ended" if game.game.process.poll() is not None
                            else "LOST, dropped by the server")
                elif game.refused():
                    gone(i, "refused, server full")
                elif game.frozen():
                    lost[i] += 1
                    gone(i, "LOST, frozen")
                elif now >= leave_at[i]:
                    if chance.random() < CUT:
                        gone(i, "its game is ended")
                    else:
                        note(people[i], "quits")
                        game.quit()
                        quitting[i] = now
                elif now >= think[i]:
                    game.command(chance, sorted(aboard - {people[i]}))
                    think[i] = now + chance.uniform(*long_run.THINK)
            if now - said >= 60:
                tell("")
                said = now
            time.sleep(0.2)
    finally:
        long_run.close_all([c.leave for c in clients if c]
                           + [p.kill for p in processes]
                           + ([server.kill] if server else []), every=True)
        tell(why)
        note("run", why)
        events.close()
    return 0 if why == "the rounds are flown" else 1


if __name__ == "__main__":
    sys.exit(main())
