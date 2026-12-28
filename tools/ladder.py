#!/usr/bin/env python3
"""Take scenes up the ladder: fly the runs each step still lacks, on both servers, and grade.

    python tools/ladder.py --shared SHARED --out FOLDER --have FOLDERS --bin PROGRAMS \\
        --labs 14,15,16 SCENE...

Steps as in scene_steps.py: 1 drawn, 2 undrawn at speed 1, 3 undrawn and faster. Runs under
--have and --out that are valid count and are not flown again. Runs are only compared with
runs made alike, so a scene that has such runs already is flown with the programs they were
flown with, when a folder of --bins still holds them; otherwise with --bin.

Step 3 is flown when steps 1 and 2 are complete. A scene without a halt limit in
docs/validation/speed-limits.json gets one from its speed-1 undrawn runs first, by the rule
there: 1.5 x the longest halt, up to the next 250, no less than 750 and no more than 2500; a run that halted over 5 s
is a stall, not counted and flown again. A speed run that
breaks its limit is flown again, up to 3 tries. Drawn fights take drawn slots, the others
undrawn ones, so it can run beside the other sessions' fights. It deletes nothing.
"""
import argparse
import glob
import json
import math
import os
import subprocess
import sys
import threading
import time

import scene_steps
import scenes
import stock_controls
import stock_lab

TOOLS = os.path.dirname(os.path.abspath(__file__))
SPEED = 4
CAP = 2500          # ms: the longest halt limit that runs at speed have been shown to bear


def programs(folders):
    """{the helper mark run.json would say: the newest folder of programs that gives it}"""
    out = {}
    launchers = sorted((p for f in folders for p in glob.glob(os.path.join(f, "openbc-play.exe"))),
                       key=os.path.getmtime)
    for launcher in launchers:
        clock = os.path.join(os.path.dirname(launcher), "openbc-clock.dll")
        mark = str(stock_controls.digest(launcher, clock))
        out[mark] = os.path.dirname(launcher)
    return out      # of folders that give the same mark, the newest stands


class Ladder:
    def __init__(self, a):
        self.a = a
        self.lock = threading.Condition()
        sys.path.insert(0, a.shared)
        import fightslots
        self.slots = fightslots
        self.bins = programs(a.bins)
        self.own = str(stock_controls.digest(os.path.join(a.bin, "openbc-play.exe"),
                                             os.path.join(a.bin, "openbc-clock.dll")))
        self.bins[self.own] = a.bin     # where it will do, it is the one
        self.pilot = str(stock_controls.digest(stock_lab.PILOT))
        self.jobs, self.flying, self.plan = [], 0, {}
        self.earlier = scene_steps.find_runs(a.have)    # once: these gain nothing we need

    def best(self, name, found):
        """(runs, programs) of the set of this scene that can be flown on and got furthest."""
        usable = [(runs, self.bins[helper])
                  for (scene, (pilot, helper, *_)), runs in found.items()
                  if scene == name and pilot == self.pilot and helper in self.bins]
        if not usable:
            return {}, self.a.bin
        runs, folder = max(usable, key=lambda x: scene_steps.height(x[0]))
        return (runs, folder) if scene_steps.height(runs)[1] else ({}, self.a.bin)

    def scan(self, name):
        found = scene_steps.find_runs([self.a.out])
        for key, rungs in self.earlier.items():
            for rung, runs in rungs.items():
                found[key][rung] = found[key][rung] + runs
        return self.best(name, found)

    def lacking(self, runs, step, server):
        return self.a.runs - len(scene_steps.valid(runs, step, server))

    def add(self, name, step, runs, folder):
        jobs = [(name, step, server, folder, k) for server in scene_steps.SERVERS
                for k in range(max(0, self.lacking(runs, step, server)))]
        self.jobs += jobs
        return len(jobs)

    def start(self, name):
        runs, folder = self.scan(name)
        self.plan[name] = {"left": 0, "fast": False, "bin": folder}
        for step in (1, 2):
            self.plan[name]["left"] += self.add(name, step, runs, folder)
        print(f"{name}: {self.plan[name]['left']} runs of steps 1 and 2 to fly, "
              f"with {folder}", flush=True)
        if not self.plan[name]["left"]:
            self.next_step(name)

    def limit(self, name, runs):
        """True when the scene has a limit for runs at speed, after giving it one if it can."""
        with open(stock_controls.LIMITS, encoding="utf-8") as f:
            limits = json.load(f)
        if name in limits:
            return True
        halts = []
        for server in scene_steps.SERVERS:
            for folder in scene_steps.valid(runs, 2, server):
                about = stock_controls.load(folder)[1]
                halts += [h for h in (about.get("halt ms") or {}).values() if h is not None]
        if not halts:
            return False
        limits[name] = {"speed": SPEED,
                        "halt_ms": min(CAP, max(750, 250 * math.ceil(1.5 * max(halts) / 250)))}
        with open(stock_controls.LIMITS, "w", encoding="utf-8", newline="\n") as f:
            json.dump(limits, f, indent=1)
            f.write("\n")
        print(f"{name}: limit {limits[name]} from a worst halt of {max(halts)} ms", flush=True)
        return True

    def next_step(self, name):
        """Steps 1 and 2 of a scene are flown: step 3, or the grades. Holds self.lock."""
        plan = self.plan[name]
        runs, folder = self.scan(name)
        complete = all(self.lacking(runs, k, s) <= 0
                       for k in (1, 2) for s in scene_steps.SERVERS)
        if not plan["fast"] and complete and name not in scene_steps.SLOW and self.limit(name, runs):
            plan["fast"] = True
            plan["left"] += self.add(name, 3, runs, folder)
            if plan["left"]:
                return
        self.report(name, runs)

    def report(self, name, runs):
        graded = scene_steps.judge(dict(runs))
        counts = [" / ".join(str(len(scene_steps.valid(runs, k, s))) for s in scene_steps.SERVERS)
                  for k in (1, 2, 3)]
        line = (f"{name}\tstep {scene_steps.height(runs)[0] if runs else 0}\t"
                f"runs {' | '.join(counts)}\tstep 2 {scene_steps.said(graded, 2)}\t"
                f"step 3 {scene_steps.said(graded, 3)}\t{self.plan[name]['bin']}")
        print(line.replace("\t", "  "), flush=True)
        with open(os.path.join(self.a.out, "ladder.tsv"), "a", encoding="utf-8") as f:
            f.write(f"{int(time.time())}\t{line}\n")

    def fly(self, lab, job):
        name, step, server, folder, k = job
        env = dict(os.environ)
        for key in ("OPENBC_NO_DRAW", "OPENBC_GAME_SPEED", "OPENBC_GAME_EPOCH"):
            env.pop(key, None)
        if step > 1:
            env["OPENBC_NO_DRAW"] = "64"
        if step == 3:
            with open(stock_controls.LIMITS, encoding="utf-8") as f:
                env["OPENBC_GAME_SPEED"] = str(json.load(f)[name]["speed"])
        labs = os.path.join(self.a.labs_root, f"stock-lab{lab}")
        stamp = time.strftime("%m%d%H%M%S")
        if self.a.farm and step > 1:        # drawn runs stay here until the farm takes them
            import farm_run
            speed = int(env.get("OPENBC_GAME_SPEED") or 1)
            began = time.time()
            out, tries, rc = farm_run.fly(self.a.farm, folder, self.a.out,
                                          f"{name}-s{step}-{stamp}-{k}", name, server, speed,
                                          os.path.basename(folder), "accel")
            print(f"  {os.path.basename(out)}: rc={rc} {time.time() - began:.0f} s, "
                  f"try {tries}", flush=True)
            return
        for attempt in range(1, 4):
            out = os.path.join(self.a.out, f"{name}-s{step}-{server}-{stamp}-{k}"
                               + (f"-again{attempt - 1}" if attempt > 1 else ""))
            slot = self.slots.take(undrawn=step > 1)
            began = time.time()
            try:
                r = subprocess.run(
                    [sys.executable, "-B", os.path.join(TOOLS, "stock_controls.py"), labs,
                     "--scene", name, "--minimize", "--build", os.path.basename(folder),
                     "--launcher", os.path.join(folder, "openbc-play.exe"), "--bin", folder,
                     "--server", server, "--port", str(22600 + lab), "--lane", str(lab),
                     "--out", out],
                    env=env, capture_output=True, text=True, errors="replace", check=False)
            finally:
                self.slots.give(slot)
            os.makedirs(out, exist_ok=True)
            with open(os.path.join(out, "console.txt"), "w", encoding="utf-8") as f:
                f.write(r.stdout + r.stderr)
            print(f"  {os.path.basename(out)}: rc={r.returncode} "
                  f"{time.time() - began:.0f} s", flush=True)
            if r.returncode != 3:
                return

    def work(self, lab):
        while True:
            with self.lock:
                while not self.jobs and self.flying:
                    self.lock.wait()
                if not self.jobs:
                    self.lock.notify_all()
                    return
                # Scene by scene, so results come as they go and drawn and undrawn fights
                # are up side by side. Within a scene, the drawn runs first.
                job = min(self.jobs, key=lambda j: (self.a.scenes.index(j[0]), j[1] != 1))
                self.jobs.remove(job)
                self.flying += 1
            try:
                if not os.path.exists(os.path.join(self.a.shared, "ladder.stop")):
                    self.fly(lab, job)
            except Exception as error:      # one flight lost is no reason to end the rest
                print(f"{job}: {error!r}", flush=True)
            finally:
                with self.lock:
                    self.flying -= 1
                    plan = self.plan[job[0]]
                    plan["left"] -= 1
                    if not plan["left"]:
                        self.next_step(job[0])
                    self.lock.notify_all()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("scenes", nargs="+", choices=sorted(scenes.SCENES), metavar="SCENE")
    ap.add_argument("--shared", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--have", nargs="*", default=[], help="folders with runs flown earlier")
    ap.add_argument("--bin", required=True)
    ap.add_argument("--bins", nargs="*", default=[], help="folders of programs of earlier runs")
    ap.add_argument("--labs", required=True)
    ap.add_argument("--labs-root", default="B:/openbc")
    ap.add_argument("--farm", help="hand steps 2 and 3 to the farm's scheduler, in this folder")
    ap.add_argument("--runs", type=int, default=3, help="runs a step and server")
    a = ap.parse_args()
    a.shared, a.out, a.bin = map(os.path.abspath, (a.shared, a.out, a.bin))
    a.have = [os.path.abspath(p) for f in a.have for p in glob.glob(f)]
    a.bins = [p for f in [*a.bins, a.bin] for p in glob.glob(f)]
    os.makedirs(a.out, exist_ok=True)
    ladder = Ladder(a)
    with ladder.lock:
        for name in a.scenes:
            ladder.start(name)
    threads = [threading.Thread(target=ladder.work, args=(int(n),)) for n in a.labs.split(",")]
    for t in threads:
        t.start()
        time.sleep(2)
    for t in threads:
        t.join()
    print("done")
    return 0


if __name__ == "__main__":
    sys.exit(main())
