#!/usr/bin/env python3
"""Run every Python test, and check the records of docs/validation: make test-lab

A test is any .py file in tests. It has to end with "N/N passed" and without an error, so
one that starts nothing when it is run fails as well.
"""
import os
import re
import subprocess
import sys
import threading
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def tests(folder):
    return sorted(os.path.join(path, name) for path, _, names in os.walk(folder)
                  for name in names if name.endswith(".py"))


def failed(command, wants_count=True, notes=None):
    """Why a script failed, None if it did not. Its "note: ... behind ..." lines are
    added to notes."""
    done = subprocess.run([sys.executable, "-B", *command], stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                          errors="replace", check=False)
    if notes is not None:
        notes += [x for x in done.stdout.splitlines() if x.startswith("note: ") and " behind " in x]
    if done.returncode:
        return done.stdout + f"exit code {done.returncode}"
    if not wants_count:
        return None
    count = re.search(r"^(\d+)/(\d+) passed$", done.stdout, re.M)
    if not count:
        return done.stdout + "it did not say 'N/N passed': were its tests run?"
    return None if count[1] == count[2] != "0" else done.stdout + "not all passed"


PROGRAMS = 6        # at once: drawn flights run beside this and must stay smooth
# The long ones are started first; the number is how many processes each one uses.
LONG = {"test_stock_controls.py": 4, "test_farm.py": 2, "test_mission_control.py": 1,
        "test_evidence.py": 1}


def side_by_side(jobs, notes=None):
    """Why each job failed, in their order. The longest start first, and then whatever
    fits beside those that run."""
    order = list(LONG)
    waiting = sorted(range(len(jobs)),
                     key=lambda i: order.index(jobs[i][0]) if jobs[i][0] in order else len(order))
    reasons, free = [None] * len(jobs), PROGRAMS
    changed = threading.Condition()

    def one(at, needs):
        nonlocal free
        try:
            # only the records check has no count, and only its notes are shown
            reasons[at] = failed(*jobs[at][1:], None if jobs[at][2] else notes)
        except Exception as error:          # it must not pass for a test that was good
            reasons[at] = f"it could not be run: {error!r}"
        finally:
            with changed:
                free += needs
                changed.notify()

    with ThreadPoolExecutor(PROGRAMS) as together:  # each is a program of its own
        while waiting:
            with changed:
                fits = next((i for i in waiting if LONG.get(jobs[i][0], 1) <= free), None)
                if fits is None:
                    changed.wait()
                    continue
                needs = LONG.get(jobs[fits][0], 1)
                waiting.remove(fits)
                free -= needs
            together.submit(one, fits, needs)
    return reasons


def main(folder=os.path.join(ROOT, "tests"), records=True, pages_may_lag=False):
    jobs = [(os.path.relpath(path, folder), [path], True) for path in tests(folder)]
    if not jobs:
        print("no Python tests found")
        return 1
    if records:
        jobs.append(("the records in docs/validation",
                     [os.path.join(ROOT, "tools", "validation.py"), "check",
                      *(["--pages-may-lag"] if pages_may_lag else [])], False))
    wrong = 0
    notes = []
    reasons = side_by_side(jobs, notes)
    for (name, _, _), why in zip(jobs, reasons):
        wrong += bool(why)
        print(f"  {name:40} {'FAIL' if why else 'PASS'}")
        if why:
            print(why)
    for note in notes:     # a check that passed may still have something to say
        print(note)
    print(f"=== {len(jobs) - wrong} passed, {wrong} failed ===")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(pages_may_lag="--pages-may-lag" in sys.argv[1:]))
