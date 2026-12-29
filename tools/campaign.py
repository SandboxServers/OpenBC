#!/usr/bin/env python3
"""Fly the lab's scenes over and over, in spare undrawn slots, and write down how it went.

    python tools/campaign.py --bin PROGRAMS --out FOLDER --shared FOLDER LABS

LABS as 21,22,23. Each lab takes the next scene of SHARED/undrawn-scenes, flies it on the
original and then on our server, holds what every game saw against each other
(world_check.py) and the two runs against each other, and adds one line for the pair to
SHARED/campaign.tsv, also when nothing was unusual. A scene listed for it in
SHARED/speed-scenes, with a limit in docs/validation/speed-limits.json, is flown at that
speed; a run that breaks its limit is flown again, up to 3 tries, decided by the runner's
exit code before anybody sees a result.

It refuses to begin beside another campaign on any of its labs. A lab in which a game is
running is waited for. It stops when the disk of --out has less than 100 GB free,
SHARED/campaign.stop exists, or IN_A_ROW pairs one after another did not finish. It says how
it is doing in SHARED/campaign.state, for the board. It deletes nothing. It starts a flight only while SPARE undrawn slots are free, so as to leave the
others theirs.

For rates over many lines: player_s (game seconds players were in, all clients),
world_s (seconds of disagreement the world check found, all quantities added), joins,
failed (a game that never flew), ships (ship numbers the first player saw), dropped
(players who left the first player's list and were not ordered to).

One run of the original is too little for the grader to tell much: once a scene has two
earlier ones at the same speed and code, ours is held against all of them as well
("verdict_all", "originals").

    python tools/campaign.py --sum --shared FOLDER

adds the lines up, per code, speed and server; a run that broke its limit, or did not
finish, is counted as left out and adds nothing else. A pair named by a line "# refused" in
the table (a game was already running in its lab) is left out altogether."""
import argparse
import collections
import glob
import itertools
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time

import stock_lab

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
ENOUGH = 100e9      # bytes free on the disk, below which it stops
SPARE = 4           # undrawn slots that have to be free before one is taken
TRIES = 3
IN_A_ROW = 5        # pairs that did not finish, one after another, before it stops
REFUSED = "a game is running there already"     # stock_lab.hold
SERVERS = ("stock", "ours")
EACH = ("tries", "rc", "within", "player_s", "joins", "failed", "ships", "dropped",
        "crashes", "episodes", "world_s", "quantities", "folder")
HEAD = ["start", "pair", "scene", "speed", "seed", "code", "verdict", "unusual", "mb"] + [
    f"{server}_{what}" for server in SERVERS for what in EACH] + ["verdict_all", "originals"]
MOST = 8        # runs of the original that ours is held against


def lines(path):
    if not os.path.exists(path):
        return []
    with open(path, encoding="latin-1") as f:
        return [x.split("\t") for x in f.read().split("\n")]


def stats(folder):
    """What one run's logs say, for the rates."""
    logs = [p for p in glob.glob(os.path.join(folder, "*.log"))
            if re.fullmatch(r"(alpha|beta|gamma|delta)\d*\.log", os.path.basename(p))]
    player_s, failed, ships, seen, removed = 0.0, 0, set(), None, collections.Counter()
    for path in sorted(logs):
        first = last = None
        flew = False
        for p in lines(path):
            if len(p) < 4:
                continue
            if p[2] == "ship" and len(p) > 4:
                first = float(p[1]) if first is None else first
                last = float(p[1])
                if os.path.basename(path) == "alpha.log":
                    ships.add(p[4])
            elif p[2] == "state" and p[3].startswith("flying"):
                flew = True
            elif p[2] == "players" and os.path.basename(path) == "alpha.log":
                names = {x.split(":", 1)[-1] for x in p[3].strip().split(",") if x}
                if seen is not None:
                    removed.update(seen - names)
                seen = names
        player_s += last - first if first is not None else 0
        failed += not flew
    ordered = collections.Counter()     # by name: whom the scene sends away
    steps = os.path.join(folder, "steps.json")
    if os.path.exists(steps):
        with open(steps, encoding="utf-8") as f:
            for words in (s["what"].split(" ") for s in json.load(f)):
                if words[0] in ("leave", "drop", "close", "knock"):
                    ordered[words[1]] += 1
                elif words[0] == "crowd":   # its bots leave by themselves
                    name = words[6] if len(words) > 6 else "Gamma"
                    ordered.update(name + (str(i + 1) if i else "")
                                   for i in range(int(words[1])))
    return {"player_s": round(player_s), "joins": len(logs), "failed": failed,
            "ships": len(ships), "dropped": sum((removed - ordered).values())}


def world(folders, scratch):
    """{folder: (episodes, seconds, "quantity:seconds ...")}. A quantity that was never
    held against anything is named after "blind:"."""
    subprocess.run([sys.executable, "-B", os.path.join(TOOLS, "world_check.py"), *folders,
                    "--json", scratch], capture_output=True, check=False)
    with open(scratch, encoding="utf-8") as f:
        found = json.load(f)
    os.remove(scratch)
    out = {}
    for folder in folders:
        by = {}
        seen = next((v for k, v in found.items()
                     if os.path.abspath(k) == os.path.abspath(folder)), None)
        if seen is None:
            out[folder] = ("", "", "not checked")
            continue
        episodes = seen["episodes"]
        for e in episodes:
            by[e["quantity"]] = by.get(e["quantity"], 0) + e["seconds"]
        said = [f"{k}:{round(v, 1)}" for k, v in sorted(by.items())]
        if seen.get("blind"):
            said.append("blind:" + ",".join(seen["blind"]))
        out[folder] = (len(episodes), round(sum(by.values()), 1), " ".join(said))
    return out


def size(folder):
    return sum(os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(folder) for f in fs)


def verdict_of(text):
    return next((w for line in reversed(text.splitlines()) for w in
                 ("NO COMPARISON", "TO BE CONFIRMED", "DIFFERENT", "INCONCLUSIVE",
                  "MATCHED")
                 if line.startswith(w)), "no verdict")


def rows(table):
    """The pairs of campaign.tsv, each by the column names above it, the refused ones
    not among them."""
    head, out = HEAD, []
    said = lines(table)
    refused = {p[1] for p in said if p[0] == "# refused" and len(p) > 1}
    for p in said:
        if p[0] == "start":
            head = p
        elif len(p) > 1 and not p[0].startswith("#"):
            out.append(dict(zip(head, p)))
    return [r for r in out if r.get("pair") not in refused]


def counts(row, server):
    """Whether a run of a line of the table finished and counts."""
    return row.get(f"{server}_rc") == "0" and row.get(f"{server}_within") != "False"


def originals(table, scene, speed, code, folder):
    """Earlier runs of the original that may stand beside this pair's."""
    found = [os.path.join(folder, r["stock_folder"]) for r in table
             if (r["scene"], r["speed"], r["code"]) == (scene, str(speed), code)
             and counts(r, "stock")]
    return [f for f in found if os.path.isdir(f)][-(MOST - 1):]


def summary(table):
    """Lines of text: per code, speed and server, what came of all their pairs."""
    groups = {}
    for r in table:
        for server in SERVERS:
            g = groups.setdefault((r["code"], r["speed"], server), {
                k: 0 for k in ("runs", "left out", "player_s", "joins", "failed", "ships",
                               "crashes", "dropped", "world_s", "rated_s", "unchecked")})
            if not counts(r, server):
                g["left out"] += 1
                continue
            g["runs"] += 1
            for k in ("player_s", "joins", "failed", "ships", "crashes", "dropped"):
                g[k] += int(r.get(f"{server}_{k}") or 0)
            # What was seen to differ counts; a run not looked at all through says
            # nothing about the rate.
            seen = float(r.get(f"{server}_world_s") or 0)
            g["world_s"] += seen
            looked = "blind:" not in r.get(f"{server}_quantities", "")
            if r.get(f"{server}_world_s") and looked:
                g["rated_s"] += seen
            else:
                g["unchecked"] += int(r.get(f"{server}_player_s") or 0)
    out = ["code\tspeed\tserver\truns\tleft out\tplayer hours\tjoins\tfailed\tcrashes\t"
           "dropped\tworld s\tworld s per player hour"]
    for (code, speed, server), g in sorted(groups.items()):
        checked = (g["player_s"] - g["unchecked"]) / 3600
        out.append("\t".join([code, speed, server, str(g["runs"]), str(g["left out"]),
                              f"{g['player_s'] / 3600:.2f}", str(g["joins"]), str(g["failed"]),
                              str(g["crashes"]), str(g["dropped"]), f"{g['world_s']:.0f}",
                              f"{g['rated_s'] / checked:.0f}" if checked else "-"]))
    return out


def free(lab):
    """Whether no game is running in any of a lab's game folders."""
    for folder in glob.glob(os.path.join(lab, "*", "lab.lock")):
        try:
            stock_lab.hold(os.path.dirname(folder)).close()
        except RuntimeError:
            return False
    return True


def take(labs_root, labs):
    """A lock on each of the labs for as long as they stay open; refuses beside another."""
    held = []
    for lab in labs:
        folder = os.path.join(labs_root, f"stock-lab{lab}")
        try:
            held.append(stock_lab.hold(folder, "campaign.lock"))
        except RuntimeError:
            for f in held:
                f.close()
            raise RuntimeError(f"{folder}: another campaign has this lab")
    return held


def speed_of(scene, shared):
    with open(os.path.join(ROOT, "docs", "validation", "speed-limits.json"),
              encoding="utf-8") as f:
        limits = json.load(f)
    for p in lines(os.path.join(shared, "speed-scenes")):
        words = p[0].split()
        if len(words) == 2 and words[0] == scene and scene in limits:
            return min(int(words[1]), limits[scene]["speed"])
    return 1


class Campaign:
    def __init__(self, a):
        self.a = a
        self.lock = threading.Lock()
        sys.path.insert(0, a.shared)
        import fightslots
        self.slots = fightslots
        self.count = itertools.count()
        self.started = time.strftime("%m%d%H%M")
        self.table = os.path.join(a.shared, "campaign.tsv")
        heads = [p for p in lines(self.table) if p[0] == "start"]
        if heads and heads[-1] != HEAD:
            self.write("\t".join(HEAD))
        self.day, self.day_bytes = None, 0
        self.pairs, self.unfinished, self.halted, self.last = 0, 0, None, ""
        self.state()

    def state(self, stopped=None):
        with self.lock:
            with open(os.path.join(self.a.shared, "campaign.state"), "w",
                      encoding="utf-8") as f:
                json.dump({"pid": os.getpid(), "at": int(time.time()), "pairs": self.pairs,
                           "unfinished_in_row": self.unfinished, "last": self.last,
                           "stopped": stopped or self.halted}, f)

    def ended(self, name, finished):
        """Count a pair, and stop when too many in a row did not finish."""
        with self.lock:
            self.pairs, self.last = self.pairs + 1, name
            self.unfinished = 0 if finished else self.unfinished + 1
            now = self.unfinished >= IN_A_ROW and not self.halted
            if now:
                self.halted = f"{self.unfinished} pairs in a row did not finish, last {name}"
        if now:
            print(f"STOPPING: {self.halted}", flush=True)
            self.write(f"# {int(time.time())} STOPPING: {self.halted}")
        self.state()

    def stopping(self):
        if self.halted:
            return self.halted
        if os.path.exists(os.path.join(self.a.shared, "campaign.stop")):
            return "campaign.stop is there"
        if shutil.disk_usage(self.a.out).free < ENOUGH:
            return "less than 100 GB free"
        return None

    def room(self):
        taken = sum(int(n) >= 20 for n in os.listdir(self.slots.SD) if n.isdigit())
        return self.slots.limit(True) - taken >= SPARE

    def write(self, text):
        with self.lock, open(self.table, "a", encoding="utf-8") as f:
            if f.tell() == 0:
                f.write("\t".join(HEAD) + "\n")
            f.write(text + "\n")

    def used(self, more):
        day, past = time.strftime("%Y-%m-%d"), None
        with self.lock:
            if self.day and day != self.day:
                past = f"# {self.day}: {self.day_bytes / 1e6:.0f} MB of recordings"
                self.day_bytes = 0
            self.day = day
            self.day_bytes += more
        if past:                # write() takes the lock itself
            self.write(past)

    def fly(self, lab, scene, speed, server, name):
        if self.a.farm:
            return self.farmed(scene, speed, server, name)
        env = dict(os.environ, OPENBC_NO_DRAW="64")
        env.pop("OPENBC_GAME_EPOCH", None)
        env.pop("OPENBC_GAME_SPEED", None)
        if speed != 1:
            env["OPENBC_GAME_SPEED"] = str(speed)
        labs = os.path.join(self.a.labs_root, f"stock-lab{lab}")
        attempt, refused = 1, 0
        while True:
            while not free(labs):
                why = self.stopping()
                if why:         # not flown over the games that hold the lab
                    raise RuntimeError(f"not flown: {why}")
                time.sleep(10)
            out = os.path.join(self.a.out, f"{name}-{server}-client"
                               + (f"-again{attempt - 1}" if attempt > 1 else "")
                               + (f"-wait{refused}" if refused else ""))
            slot = self.slots.take(undrawn=True)
            try:
                r = subprocess.run(
                    [sys.executable, "-B", os.path.join(TOOLS, "stock_controls.py"), labs,
                     "--scene", scene, "--minimize", "--build", self.a.code,
                     "--launcher", os.path.join(self.a.bin, "openbc-play.exe"),
                     "--bin", self.a.bin, "--server", server, "--port", str(22600 + lab),
                     "--lane", str(lab), "--out", out],
                    cwd=ROOT, env=env, capture_output=True, text=True, errors="replace",
                    check=False)
            finally:
                self.slots.give(slot)
            os.makedirs(out, exist_ok=True)
            with open(os.path.join(out, "console.txt"), "w", encoding="utf-8") as f:
                f.write(r.stdout + r.stderr)
            if r.returncode and REFUSED in r.stdout + r.stderr and not self.stopping():
                refused += 1        # no flight: the lab was taken in between
                time.sleep(30)
                continue
            if r.returncode != 3 or attempt == TRIES:
                return out, attempt, r
            attempt += 1

    def farmed(self, scene, speed, server, name):
        """The same flight handed to the farm's scheduler; the lab is its worker's own."""
        import farm_run
        out, tries, rc = farm_run.fly(self.a.farm, self.a.bin, self.a.out, name, scene, server,
                                      speed, self.a.code, "campaign", -1)
        console = os.path.join(out, "console.txt")
        said = ""
        if os.path.exists(console):
            with open(console, encoding="utf-8", errors="replace") as f:
                said = f.read()
        os.makedirs(out, exist_ok=True)
        return out, tries, subprocess.CompletedProcess([], rc, said, "")

    def pair(self, lab, scene):
        speed = speed_of(scene, self.a.shared)
        number = next(self.count)
        name = f"c{self.started}-{number}-{scene}"
        start = int(time.time())
        row, folders, odd, bytes_ = {}, {}, [], 0
        for server in SERVERS:
            out, tries, r = self.fly(lab, scene, speed, server, name)
            folders[server] = out
            bytes_ += sum(size(p) for p in glob.glob(os.path.join(
                self.a.out, f"{name}-{server}-client*")))
            about = {}
            if os.path.exists(os.path.join(out, "run.json")):
                with open(os.path.join(out, "run.json"), encoding="utf-8") as f:
                    about = json.load(f)
            crashes = re.search(r"(\d+) crash reports", r.stdout)
            row.update({f"{server}_{k}": v for k, v in stats(out).items()})
            row.update({f"{server}_tries": tries, f"{server}_rc": r.returncode,
                        f"{server}_within": about.get("within limit", ""),
                        f"{server}_crashes": crashes.group(1) if crashes else "",
                        f"{server}_folder": os.path.basename(out)})
            if r.returncode or not about:
                odd.append(f"{server} did not finish" if r.returncode != 3 or not about
                           else f"{server} never within its limit")
            if crashes and int(crashes.group(1)):
                odd.append(f"{server} crash")
            for what in ("failed", "dropped"):
                if row[f"{server}_{what}"]:
                    odd.append(f"{server} {what}")
        seen = world(list(folders.values()), os.path.join(self.a.out, f"{name}.world.json"))
        for server, folder in folders.items():
            episodes, seconds, quantities = seen[folder]
            row.update({f"{server}_episodes": episodes, f"{server}_world_s": seconds,
                        f"{server}_quantities": quantities})
            if episodes or quantities == "not checked" or "blind:" in quantities:
                odd.append(f"{server} world")
        r = subprocess.run([sys.executable, "-B", os.path.join(TOOLS, "stock_controls.py"),
                            "--compare", folders["stock"], folders["ours"]],
                           cwd=ROOT, capture_output=True, text=True, errors="replace",
                           check=False)
        with open(os.path.join(folders["ours"], "compared.txt"), "w", encoding="utf-8") as f:
            f.write(r.stdout + r.stderr)
        verdict = verdict_of(r.stdout)
        if verdict not in ("MATCHED", "INCONCLUSIVE"):
            why = next((line for line in r.stdout.splitlines()
                        if line.startswith("NO COMPARISON")), verdict)
            odd.append(why.replace(self.a.out + os.sep, "").split(" (", 1)[0][:140])
        row.update(self.against_all(scene, speed, folders))
        if row["verdict_all"] == "DIFFERENT":
            odd.append("DIFFERENT from all the original's runs")
        self.used(bytes_)
        row.update({"start": start, "pair": name, "scene": scene, "speed": speed, "seed": "-",
                    "code": self.a.code, "verdict": verdict, "unusual": "; ".join(odd),
                    "mb": round(bytes_ / 1e6, 1)})
        self.write("\t".join(str(row.get(k, "")) for k in HEAD))
        print(f"{name} speed {speed}: {verdict} {'; '.join(odd)}", flush=True)
        self.ended(name, not any("did not finish" in x for x in odd))

    def against_all(self, scene, speed, folders):
        more = originals(rows(self.table), scene, speed, self.a.code, self.a.out)
        if len(more) < 2:       # with this pair's own, three are the least
            return {"verdict_all": "", "originals": len(more) + 1}
        r = subprocess.run([sys.executable, "-B", os.path.join(TOOLS, "stock_controls.py"),
                            "--compare", folders["stock"], folders["ours"],
                            "--scatter", *more],
                           cwd=ROOT, capture_output=True, text=True, errors="replace",
                           check=False)
        with open(os.path.join(folders["ours"], "compared-all.txt"), "w",
                  encoding="utf-8") as f:
            f.write(r.stdout + r.stderr)
        return {"verdict_all": verdict_of(r.stdout), "originals": len(more) + 1}

    def work(self, lab, scenes):
        while not self.stopping():
            if not (self.room() and (self.a.farm or free(
                    os.path.join(self.a.labs_root, f"stock-lab{lab}")))):
                time.sleep(10)
                continue
            with self.lock:
                scene = next(scenes)
            if scene is None:       # no scene listed: wait without the lock
                time.sleep(10)
                continue
            try:
                self.pair(lab, scene)
            except Exception as error:      # one pair lost is no reason to end the rest
                self.write(f"# {int(time.time())} {scene} lab {lab}: {error!r}")
                self.ended(f"{scene} lab {lab}", False)
                time.sleep(30)


def rotation(shared):
    """The listed scenes, one after another for ever, the list read again each round.
    None while nothing is listed."""
    while True:
        names = [p[0].strip() for p in lines(os.path.join(shared, "undrawn-scenes"))
                 if p[0].strip()]
        yield from names or [None]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("labs", nargs="?", help="as 21,22,23")
    ap.add_argument("--bin")
    ap.add_argument("--out")
    ap.add_argument("--labs", dest="labs_root", help="where the stock-labN folders are "
                    "(default: beside SHARED)")
    ap.add_argument("--shared", required=True)
    ap.add_argument("--farm", help="hand the flights to the farm's scheduler, in this folder;"
                    " LABS then only says how many at once")
    ap.add_argument("--sum", action="store_true", help="add up campaign.tsv and leave")
    a = ap.parse_args()
    if a.sum:
        print("\n".join(summary(rows(os.path.join(a.shared, "campaign.tsv")))))
        return 0
    if not (a.labs and a.bin and a.out):
        ap.error("LABS, --bin and --out are needed")
    a.bin, a.out, a.shared = map(os.path.abspath, (a.bin, a.out, a.shared))
    a.labs_root = os.path.abspath(a.labs_root or os.path.dirname(a.shared))
    os.makedirs(a.out, exist_ok=True)
    head = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT,
                          capture_output=True, text=True, check=False).stdout.strip()
    a.code = f"{os.path.basename(a.bin)} {head}"
    try:
        # With --farm the labs are the workers': LABS only says how many fly at once.
        held = [] if a.farm else take(a.labs_root, a.labs.split(","))   # until it ends
    except RuntimeError as refusal:
        print("not begun:", refusal)
        return 2
    campaign = Campaign(a)
    scenes = rotation(a.shared)
    threads = [threading.Thread(target=campaign.work, args=(int(lab), scenes))
               for lab in a.labs.split(",")]
    for t in threads:
        t.start()
        time.sleep(4)
    for t in threads:
        t.join()
    why = campaign.stopping()
    campaign.state(why)
    campaign.write(f"# {int(time.time())} stopped: {why}; "
                   f"{campaign.day_bytes / 1e6:.0f} MB of recordings on {campaign.day}")
    print("stopped:", why)
    for f in held:
        f.close()
    return 1 if campaign.halted else 0


if __name__ == "__main__":
    sys.exit(main())
