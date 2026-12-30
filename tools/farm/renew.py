#!/usr/bin/env python3
"""The round after a merge: build the merged commit, fly on the farm the scenes whose
results it made old, and hand the runs to the evidence tool to judge.

    python tools/farm/renew.py COMMIT [--plan] [--slots N]

Which scenes, how often and against what comes from "python tools/evidence renew". A scene
is flown with the pilot and helper its reference runs were flown with, taken from what the
farm has flown before; where it has no such helper, the original flies the scene too. No
more than --slots of the round's fights are in the queue at once, at the lowest priority,
so that everybody else's go first.

Kept in ROOT/build/C7 (the commit's tree and programs) and ROOT/C7 (the runs, the plan
and summary.json: how long it took).
"""
import argparse
import importlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(REPO, "tools")]

import wire                     # noqa: E402
from scheduler import REFERENCE_PILOT  # noqa: E402

PILOT = "tools/stock_pilot/Local.py"
HELPER = ("openbc-play.exe", "openbc-clock.dll")
PRIORITY = -10
ORIGINALS = 3


def marked(plan, named=()):
    """The scenes flown with drawn clock starts: those named and those the plan marks."""
    return set(named) | {job["scene"] for job in plan["jobs"] if job.get("starts")}


def wanted(plan, starts=()):
    """One entry for every run to fly: {scene, server, speed, drawn, pilot, helper, capture,
    system, starts}. system: what a machine's system has to begin with, ours and originals
    alike.  starts: the scene is one of those named, whose every game is to begin its clock
    at a place of its own (stock_lab.clock_start): flown with the built helper, which can.
    Originals of an older helper cannot stand beside those runs, so such a scene flies at
    least ORIGINALS of its own."""
    out = []
    starts = marked(plan, starts)
    for job in plan["jobs"]:
        if job.get("waits"):        # an unproven scene: see tools/evidence/renew.py
            continue
        with_ = job.get("fly with") or {}
        originals = job["originals"]
        if job["scene"] in starts:
            originals = max(originals, ORIGINALS)
        for server, count in (("ours", job["ours"]), ("stock", originals)):
            out += [{"scene": job["scene"], "server": server, "speed": int(job["speed"]),
                     "drawn": bool(job["drawn"]),
                     "pilot": with_.get("pilot") or REFERENCE_PILOT,
                     "helper": None if job["scene"] in starts else with_.get("helper"),
                     "starts": job["scene"] in starts, "system": job.get("system"),
                     # originals flown with the packet capture: ours has to be, too
                     "capture": str(with_.get("capture")) == "True"} for _ in range(count)]
    return out


def found(store, names, mark, digest):
    """The files of those names, in a bundle the farm has, whose digest is mark."""
    folder = os.path.dirname(store.bundle_path("0" * 64))
    seen = set()
    for file in os.listdir(folder):
        sha = file.split(".")[0]
        try:
            with open(store.bundle_path(sha), "rb") as f:
                files = wire.manifest(f.read(), sha)
            blobs = tuple(files[name][0] for name in names)
        except (OSError, ValueError, KeyError):
            continue
        if blobs not in seen:
            seen.add(blobs)
            paths = [store.blob(x) for x in blobs]
            if all(map(os.path.exists, paths)) and digest(*paths) == mark:
                return paths
    return None


def helper_line(job, starts, has):
    """What a dry run says of the helper a scene of the plan would fly; has(mark): the farm
    has the helper of that mark."""
    mark = (job.get("fly with") or {}).get("helper")
    if job["scene"] in starts:
        return "the built one, each game's clock starting at a place of its own"
    if not mark:
        return "the built one"
    if has(mark):
        return f"{mark}, which the farm has"
    return f"{mark} NOT ON THE FARM: the built one, unless it is that one, and originals added"


def sets_of(runs, helper_of, built, pilot_of=lambda mark: True):
    """{(pilot, helper's mark or None for the built one, packet capture): runs}, three of the
    original added for a scene whose helper or pilot is not to be had."""
    sets, added = {}, set()
    for run in runs:
        mark, pilot = run["helper"], run["pilot"]
        lost = pilot != REFERENCE_PILOT and not pilot_of(pilot)
        if lost or mark and mark != built and not helper_of(mark):
            mark, pilot = None, REFERENCE_PILOT if lost else pilot
            key = run["scene"], run["speed"], run["drawn"], run.get("capture", False)
            if key not in added:
                added.add(key)      # older originals cannot stand beside these: fly three in all
                planned = sum(x["server"] == "stock" and x["scene"] == run["scene"] for x in runs)
                sets.setdefault((pilot, None, run.get("capture", False)), []).extend(
                    [{**run, "server": "stock"}] * max(0, 3 - planned))
        sets.setdefault((pilot, None if mark == built else mark, run.get("capture", False)),
                        []).append(run)
    return sets


def tapped(farm, scenes_, c7, out, marks, lists, say=print, priority=PRIORITY):
    """One run of ours of each scene with its traffic recorded, at speed 1; a scene the
    workers cannot fly is named and left out."""
    records = []
    for scene in scenes_:
        try:
            records += farm.make_jobs(f"t-{c7}-{scene}-", [f"1:{scene}:ours"], out, marks,
                                      f"main {c7}", 1, tap=True, lists=lists, owner="renew",
                                      priority=priority)
        except ValueError as error:
            say(f"not tapped: {scene}: {error}")
    return records


def fly(records, slots, hand_in, queue, sleep=time.sleep, say=print):
    """Hand the records in so that no more than slots are unfinished; {id: how it ended}."""
    waiting, flying, ended = list(records), set(), {}
    while waiting or flying:
        while waiting and len(flying) < slots:
            record = waiting.pop(0)
            hand_in([record])
            flying.add(record["job"]["id"])
        sleep(5)
        now = queue()
        for ident in sorted(flying):
            record = now.get(ident)
            if record and (record["state"] in ("done", "failed") or record.get("held")):
                flying.discard(ident)
                ended[ident] = record
                say(f"{record['name']}: {record['state']} on {record['worker']}, "
                    f"rc={record['rc']} {record['note']}", flush=True)
    return ended


CONFIRM = 2         # more runs of ours for one the grader will not judge alone


def to_confirm(out, records):
    """For every run under out that the grader marked TO BE CONFIRMED: CONFIRM more records
    of the same job. Once for each job: what still asks after that is for a person."""
    named = {record["name"]: record for record in records}
    more = {}
    for folder in sorted(os.listdir(out)):
        try:
            with open(os.path.join(out, folder, "compared-renewal.txt"), encoding="utf-8",
                      errors="replace") as f:
                asked = any(line.startswith("TO BE CONFIRMED") for line in f)
        except OSError:
            continue
        name = re.sub(r"(-again\d+|-r\d+|-slow\d+)+$", "", folder)
        record = named.get(name)
        if asked and record and name not in more:
            why = {"drawn why": "confirms a run the grader will not judge alone"} \
                if record["job"].get("draw") else {}
            more[name] = [{**record, **why, "name": f"{name}-confirm{n}",
                           "job": {**record["job"], "id": f"{record['job']['id']}-c{n}"}}
                          for n in range(1, CONFIRM + 1)]
    return [x for some in more.values() for x in some]


def git(*words, **more):
    return subprocess.run(["git", "-C", REPO, *words], check=True, capture_output=True, **more)


def export(commit, tree):
    if not os.path.isdir(tree):
        os.makedirs(tree + ".new", exist_ok=True)
        tar = tree + ".tar"
        git("archive", "-o", tar, commit)
        shutil.unpack_archive(tar, tree + ".new", "tar")
        os.remove(tar)
        os.replace(tree + ".new", tree)


def build(c7, tree, programs, shared):
    """The Windows programs of the tree, built in WSL while a build lane is held."""
    if os.path.isdir(programs):
        return

    def posix(path):
        path = os.path.abspath(path).replace("\\", "/")
        return f"/mnt/{path[0].lower()}{path[2:]}"

    work = f"/tmp/obc-renew-{c7}"
    source, new = shlex.quote(posix(tree) + "/"), posix(programs) + ".new"
    make = (f"mkdir -p {work} && rsync -a {source} {work}/ && cd {work} && "
            f"make -j12 PLATFORM=Windows BUILD=build-win all > win.txt 2>&1 && "
            f"mkdir -p {shlex.quote(new + '/data')} && "
            f"cp build-win/*.exe build-win/*.dll {shlex.quote(new + '/')} && "
            f"cp -r data/vanilla-1.1 {shlex.quote(new + '/data/')} && "
            f"cp -r manifests {shlex.quote(new + '/')} && "
            f"echo {c7} > {shlex.quote(new + '/commit.txt')} && "
            f": > {shlex.quote(new + '/data/telemetry.on')} "    # the server writes its rows
            f"|| {{ tail -30 win.txt; exit 1; }}")
    turn = posix(os.path.join(shared, "turn.sh"))[4:]       # as Git Bash names it
    bash = shutil.which("bash", path=r"C:\Program Files\Git\bin") or "bash"
    script = (f". {shlex.quote(turn)}; turn ops-renew; "
              f"MSYS_NO_PATHCONV=1 wsl.exe -e bash -c {shlex.quote(make)}")
    subprocess.run([bash, "-c", script], check=True)
    os.replace(programs + ".new", programs)


def round_of(a, commit):
    c7, began = commit[:7], time.time()
    kept, out = os.path.join(a.root, "build", c7), os.path.join(a.root, c7)
    tree, programs = os.path.join(kept, "src"), os.path.join(kept, "bin")
    os.makedirs(out, exist_ok=True)
    plan_file = os.path.join(out, "plan.json")
    subprocess.run([sys.executable, "-B", "tools/evidence", "renew", "--target", commit,
                    "--json", plan_file, "--shared", a.shared,
                    *(["--records", a.records] if a.records else []),
                    *(x for scene in a.add for x in ("--add", scene))],
                   cwd=a.evidence, check=True)
    with open(plan_file, encoding="utf-8") as f:
        plan = json.load(f)
    starts = set(filter(None, a.starts.split(",")))
    unknown = starts - {job["scene"] for job in plan["jobs"]}
    if unknown:
        raise SystemExit(f"--starts: the plan has no {', '.join(sorted(unknown))}")
    starts = marked(plan, starts)
    runs = wanted(plan, starts)
    if a.plan:
        sys.path.insert(0, os.path.dirname(HERE))
        digest = importlib.import_module("stock_controls").digest
        store = wire.Store(os.path.join(a.state, "store"))
        for job in plan["jobs"]:
            print(job["scene"], "helper:", helper_line(
                job, starts, lambda mark: found(store, HELPER, mark, digest)))
            print(job["scene"], job["ours"], "ours", job["originals"], "original, speed",
                  job["speed"], "drawn" if job["drawn"] else "", job.get("fly with"))
        print(len(runs), "runs, before originals for helpers the farm does not have")
        return 0

    export(commit, tree)
    build(c7, tree, programs, a.shared)
    if a.tools:     # the runner and scenes of another commit than the programs'
        ref = git("rev-parse", "--verify", a.tools + "^{commit}", text=True).stdout.strip()
        tree = os.path.join(a.root, "build", ref[:7], "src")
        export(ref, tree)
        farm = importlib.import_module("farm")      # this worktree's farm
        farm.ROOT = tree
        sys.path.insert(0, os.path.join(tree, "tools"))
        for name in ("scenes", "stock_controls"):
            sys.modules.pop(name, None)
        stock_controls = importlib.import_module("stock_controls")
    else:
        sys.path[:0] = [os.path.join(tree, "tools", "farm"), os.path.join(tree, "tools")]
        for name in ("wire", "farm"):       # the commit's own, whose tools fly it
            sys.modules.pop(name, None)
        farm, stock_controls = (importlib.import_module(x) for x in ("farm", "stock_controls"))
    store = wire.Store(os.path.join(a.state, "store"))

    def helper_of(mark):
        return found(store, HELPER, mark, stock_controls.digest)

    def pilot_of(mark):
        return found(store, (PILOT,), mark, stock_controls.digest)

    built = stock_controls.digest(*(os.path.join(programs, x) for x in HELPER))
    records, skipped, pilot_file = [], 0, os.path.join(tree, *PILOT.split("/"))
    with open(pilot_file, "rb") as f:
        own_pilot = f.read()
    reference = stock_controls.digest(pilot_file)
    sets = sets_of(runs, helper_of, built, pilot_of)
    for n, ((pilot, helper, capture), some) in enumerate(sorted(sets.items(), key=str)):
        text = own_pilot
        if pilot and pilot != reference:
            one = pilot_of(pilot)
            if not one:
                print(f"no pilot {pilot} on the farm: not flown:",
                      sorted({x["scene"] for x in some}))
                skipped += len(some)
                continue
            with open(one[0], "rb") as f:
                text = f.read()
        with open(pilot_file, "wb") as f:
            f.write(text)
        for drawn_starts in sorted({x["starts"] for x in some}):
            part = [x for x in some if x["starts"] == drawn_starts]
            tag = f"{n}s" if drawn_starts else str(n)
            folder = os.path.join(kept, f"bin-{tag}")
            shutil.rmtree(folder, ignore_errors=True)
            shutil.copytree(programs, folder)
            for source, name in zip(helper_of(helper) if helper else [], HELPER):
                shutil.copyfile(source, os.path.join(folder, name))
            if capture:     # stock_lab's switch: a file among the programs
                os.makedirs(os.path.join(folder, "data"), exist_ok=True)
                open(os.path.join(folder, "data", "capture.on"), "w").close()
            if drawn_starts:    # another of its switches
                os.makedirs(os.path.join(folder, "data"), exist_ok=True)
                open(os.path.join(folder, "data", "start.draw"), "w").close()
            marks = farm.register(a.state, argparse.Namespace(bin=folder))
            for speed, drawn in sorted({(x["speed"], x["drawn"]) for x in part}):
                alike = [x for x in part if (x["speed"], x["drawn"]) == (speed, drawn)]
                words = [f"{i}:{x['scene']}:{x['server']}" for i, x in enumerate(alike, 1)]
                made = farm.make_jobs(f"r-{c7}-{tag}-x{speed}{'d' if drawn else ''}-", words, out,
                                      marks, f"main {c7}", speed, draw=drawn, owner="renew",
                                      priority=a.priority)
                for record, run in zip(made, alike, strict=True):
                    record["new_pilot"] = True      # held against runs flown with this pilot
                    record["evidence"] = True       # the scheduler keeps drawn ones quiet
                    if run.get("system"):
                        record["system"] = run["system"]
                records += made
    if a.tapped:        # not under out: these are no evidence for the judge
        one = found(store, (PILOT,), REFERENCE_PILOT, stock_controls.digest)
        with open(one[0], "rb") as f:
            text = f.read()
        with open(pilot_file, "wb") as f:
            f.write(text)
        marks = farm.register(a.state, argparse.Namespace(bin=programs))
        records += tapped(farm, a.tapped.split(","), c7, os.path.join(a.root, "tapped", c7),
                          marks, farm.scene_lists(a.shared), priority=a.priority)
    with open(pilot_file, "wb") as f:
        f.write(own_pilot)

    ended = fly(records, a.slots, lambda x: farm.hand_in(a.state, x),
                lambda: wire.read_json(os.path.join(a.state, "queue.json"), {}))
    def judge():
        return subprocess.run([sys.executable, "-B", "tools/evidence", "judge", out,
                               "--json", plan_file, "--shared", a.shared],
                              cwd=a.evidence, check=False).returncode

    judged = judge()
    more = to_confirm(out, records)
    if more:
        print(len(more), "more runs to confirm what one run cannot say")
        ended.update(fly(more, a.slots, lambda x: farm.hand_in(a.state, x),
                         lambda: wire.read_json(os.path.join(a.state, "queue.json"), {})))
        records += more
        judged = judge()
    summary = {"commit": commit, "slots": a.slots, "runs": len(records), "not flown": skipped,
               "flew": sum(x["state"] == "done" for x in ended.values()),
               "minutes": round((time.time() - began) / 60, 1), "judge rc": judged}
    wire.write_json(os.path.join(out, "summary.json"), summary)
    print(json.dumps(summary))
    return 0 if judged == 0 and not skipped and summary["flew"] == len(records) else 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("commit")
    ap.add_argument("--plan", action="store_true", help="only say what would fly")
    ap.add_argument("--slots", type=int, default=8)
    ap.add_argument("--priority", type=int, default=PRIORITY, help="of the round's jobs")
    ap.add_argument("--tools", help="a commit whose tools/ and scenes fly it, not COMMIT's")
    ap.add_argument("--starts", default="", metavar="SCENE,...",
                    help="scenes whose every game begins its clock at a place of its own")
    ap.add_argument("--add", action="append", default=[], metavar="SCENE:OURS[:ORIGINALS]",
                    help="a scene to fly besides those the evidence tool names")
    ap.add_argument("--records", help="the commit whose records the evidence tool reads")
    ap.add_argument("--tapped", help="scenes, by commas, to fly once more with their traffic "
                    "recorded, into ROOT/tapped/C7")
    ap.add_argument("--state", default="B:/openbc/farm/scheduler")
    ap.add_argument("--root", default="B:/openbc/renew")
    ap.add_argument("--evidence", default=os.path.join(os.path.dirname(REPO), "OBC-wt-evidence"),
                    help="the worktree that has tools/evidence")
    ap.add_argument("--shared", default=os.path.join(
        os.path.dirname(REPO), "OBC-wt-lab", "build-win", "shared"))
    a = ap.parse_args(argv)
    if a.slots < 1:
        ap.error("--slots")
    commit = git("rev-parse", "--verify", a.commit + "^{commit}", text=True).stdout.strip()
    return round_of(a, commit)


if __name__ == "__main__":
    sys.exit(main())
