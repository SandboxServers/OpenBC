#!/usr/bin/env python3
"""Let a scheduler loose on a copy of the real state before it goes live.

    python tools/farm/dryrun.py --state S [--against TREE]

Every joined machine asks the copy for as much work as it will give; then all that was
handed in over the last day is queued again and every rule is asked about every job and
machine, and the status is written. A rule that fails on any job fails the run (exit 1).
With --against (the tools/farm the live scheduler runs from) both are asked the same, and
machines that would get other work are listed (exit 2): say why before deploying.
The live state is only read."""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ALL = {"free": 40, "free drawn": 20, "free bots": 20}


def copy(state, into):
    """The files a scheduler decides by. Keys are copied empty: their names count, and a
    copy has no use for what is in them."""
    for name in os.listdir(state):
        full = os.path.join(state, name)
        if os.path.isfile(full) and name not in ("scheduler.log", "ALARM.txt"):
            shutil.copy(full, into)
    for name in ("trust", "inbox"):
        if os.path.isdir(os.path.join(state, name)):
            shutil.copytree(os.path.join(state, name), os.path.join(into, name))
    os.makedirs(os.path.join(into, "keys"))
    keys = os.path.join(state, "keys")
    for name in os.listdir(keys) if os.path.isdir(keys) else []:
        open(os.path.join(into, "keys", name), "w").close()


def look(snapshot, store, scheduler, at=None):
    """{"picks": {machine: [job names]}, "errors": {what: error}} of this scheduler."""
    picks, errors = {}, {}

    def farm(folder):
        it = scheduler.Farm(folder, log=lambda _: None)
        # The trust files do not change under a dry run, and it asks about them
        # hundreds of thousands of times.
        read, known = it.trusted, {}
        it.trusted = lambda worker: known[worker] if worker in known \
            else known.setdefault(worker, read(worker))
        it.store = scheduler.wire.Store(store)
        return it

    def tried(what, do, *a):
        try:
            return do(*a)
        except Exception as error:      # whatever a rule trips on is what we look for
            errors.setdefault(what, repr(error))

    with tempfile.TemporaryDirectory() as tmp:
        first = os.path.join(tmp, "base")
        os.makedirs(first)
        copy(snapshot, first)
        base = farm(first)
        for name, machine in sorted(base.machines.items()):
            folder = os.path.join(tmp, "m-" + name)
            os.makedirs(folder)
            copy(snapshot, folder)
            one = farm(folder)
            running = [i for i, r in one.queue.items()
                       if r["state"] == "leased" and r["worker"] == name]
            said = {**ALL, "running": running, "third": machine.get("third"),
                    "mods": machine.get("mods"), "checks": machine.get("checks"),
                    "info": machine.get("info") or {}, "fields": machine.get("fields")}
            answer = tried(f"a poll of {name}", one.poll, name, said)
            picks[name] = sorted(one.queue[j["id"]]["name"] if j["id"] in one.queue else j["id"]
                                 for j in (answer or {}).get("jobs", []))
            errors.update(getattr(one, "skipped", {}))
        # Every form of job a day has seen, not only what happens to wait now.
        tried("taking in", base.take_in)
        # one moment for both sides: a job aging out between them would look like a difference
        since = (at or time.time()) - 86400
        forms = {}
        for ident, record in list(base.queue.items()):
            if scheduler.lane.is_campaign(record) or (
                    record["state"] != "leased" and record.get("submitted", 0) <= since):
                continue
            if record["state"] != "leased":
                record.update(state="queued", worker=None)
            record.pop("grouped", None)
            form = json.dumps([record["state"], record.get("worker")] + [
                record.get(k) for k in (
                    "pin", "held", "third", "system", "priority", "owner", "evidence")] + [
                {k: v for k, v in record["job"].items() if k not in ("id", "seed")}],
                sort_keys=True)
            forms.setdefault(form, ident)
        base.queue = {i: base.queue[i] for i in sorted(forms.values())}
        now = time.time()
        for machine in base.machines.values():
            machine["heard"] = int(now)
        for name in base.machines:
            for ident, record in base.queue.items():
                if record["state"] == "queued":
                    what = f"{ident} on {name}"
                    tried(what, base.never, name, record)
                    tried(what, base.room, name, record["job"], record.get("third"))
        # What each machine would take, one after another, were all of it waiting.
        waiting = dict(base.queue)
        for name in sorted(base.machines):
            base.queue = {i: dict(r, state="queued", worker=None) for i, r in waiting.items()}
            taken = picks.setdefault(name + ", all waiting", [])
            seats = (base.machines[name].get("info") or {}).get("slots") or 30
            while len(taken) < seats:       # as many as it has places for, no more
                record = tried(f"a pick for {name}", base.next_for, name,
                               (False, True, "bots"), base.machines[name].get("fields"))
                if not record:
                    break
                record.update(state="leased", worker=name, heard=now)
                taken.append(record["name"])
        base.queue = waiting
        tried("the status", base.status)
        errors.update(getattr(base, "skipped", {}))
    return {"picks": picks, "errors": errors}


def ask(snapshot, store, code, at):
    r = subprocess.run([sys.executable, "-B", os.path.abspath(__file__), "--state", snapshot,
                        "--store", store, "--code", code, "--at", str(at)],
                       capture_output=True, text=True,
                       timeout=600)
    if r.returncode:
        raise RuntimeError(f"{code}: {r.stderr[-1500:]}")
    return json.loads(r.stdout.splitlines()[-1])


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--state", required=True)
    p.add_argument("--against", help="the tools/farm the live scheduler runs from")
    p.add_argument("--code", help=argparse.SUPPRESS)        # one side of a comparison
    p.add_argument("--store", help=argparse.SUPPRESS)
    p.add_argument("--at", type=float, help=argparse.SUPPRESS)
    a = p.parse_args(argv)
    store = a.store or os.path.join(a.state, "store")
    if a.code:
        sys.path.insert(0, a.code)
        import scheduler
        print(json.dumps(look(a.state, store, scheduler, a.at)))
        return 0
    with tempfile.TemporaryDirectory() as snapshot:
        copy(a.state, snapshot)
        at = time.time()
        new = ask(snapshot, store, HERE, at)
        old = ask(snapshot, store, a.against, at) if a.against else None
    for what, error in sorted(new["errors"].items())[:20]:
        print(f"FAILS: {what}: {error}")
    other = [n for n in new["picks"] if old and new["picks"][n] != old["picks"].get(n)]
    for name in other:
        now, was = new["picks"][name], old["picks"].get(name, [])
        print(f"OTHER WORK for {name}: gains {[x for x in now if x not in was][:8]}, "
              f"loses {[x for x in was if x not in now][:8]}")
    print(f"{len(new['errors'])} failures, {sum(map(len, new['picks'].values()))} jobs handed "
          f"to {len(new['picks'])} machines" + (f", {len(other)} with other work" if old else ""))
    return 1 if new["errors"] else 2 if other else 0


if __name__ == "__main__":
    sys.exit(main())
