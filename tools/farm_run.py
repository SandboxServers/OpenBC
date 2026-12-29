"""One undrawn flight through the farm's scheduler (tools/farm), for campaign.py and
ladder.py: hand it in, wait, and say which folder holds the last try.

The scheduler flies it again itself when it did not fly or broke its limit (exit 1 or 3),
up to 3 tries in all, each in a folder of its own."""
import argparse
import glob
import json
import os
import sys
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "farm"))
import farm                 # noqa: E402
import wire                 # noqa: E402

PATIENCE = 3600             # seconds a job may wait and fly before it is given up on
TAKEN = 60                  # seconds in which the scheduler has to have taken it in
MACHINE = "this-pc"         # limits and proofs of speed are one PC's: no other flies ours
lock = threading.Lock()


def fly(state, programs, out, tag, scene, server, speed, build, owner, priority=0):
    """(folder of the last try, tries, the runner's exit code or None). The folders are
    named TAG-scene-server-client, later tries with -againN after it."""
    with lock:              # the store is written one bundle at a time
        marks = farm.register(state, argparse.Namespace(bin=programs))
    records = farm.make_jobs(tag, [f":{scene}:{server}"], out, marks, build, speed,
                             pin=MACHINE, owner=owner, priority=priority,
                             new_pilot=bool(os.environ.get("OPENBC_NEW_PILOT")))
    farm.hand_in(state, records)
    ident, end = records[0]["job"]["id"], time.time() + PATIENCE
    record, taken = None, time.time() + TAKEN
    while time.time() < end:
        record = wire.read_json(os.path.join(state, "queue.json"), {}).get(ident)
        if not record and time.time() > taken:
            raise RuntimeError("the scheduler has not taken the job in; see its scheduler.log")
        if record and record["state"] in ("done", "failed"):
            if str(record.get("note")).startswith("refused:"):
                raise RuntimeError(f"the farm took no job: {record['note']}")
            break
        time.sleep(3)
    else:
        record = None
    name = os.path.join(out, records[0]["name"])
    found = [name] + sorted(glob.glob(glob.escape(name) + "-again*"))
    found = [f for f in found if os.path.isdir(f)]
    if not found:
        return name, 0, None
    rc = record["rc"] if record else None
    said = os.path.join(found[-1], "run.json")
    if os.path.exists(said):
        with open(said, encoding="utf-8") as f:
            if json.load(f).get("machine trusted") is False:
                rc = None       # an unproven machine's run counts neither way
    return found[-1], len(found), rc
