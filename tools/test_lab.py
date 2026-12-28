#!/usr/bin/env python3
"""Run every Python test, and check the records of docs/validation: make test-lab

A test is any .py file in tests. It has to end with "N/N passed" and without an error, so
one that starts nothing when it is run fails as well.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def tests(folder):
    return sorted(os.path.join(path, name) for path, _, names in os.walk(folder)
                  for name in names if name.endswith(".py"))


def failed(command, wants_count=True):
    """Why a script failed, None if it did not."""
    done = subprocess.run([sys.executable, "-B", *command], stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                          errors="replace", check=False)
    if done.returncode:
        return done.stdout + f"exit code {done.returncode}"
    if not wants_count:
        return None
    count = re.search(r"^(\d+)/(\d+) passed$", done.stdout, re.M)
    if not count:
        return done.stdout + "it did not say 'N/N passed': were its tests run?"
    return None if count[1] == count[2] != "0" else done.stdout + "not all passed"


def main(folder=os.path.join(ROOT, "tests"), records=True):
    jobs = [(os.path.relpath(path, folder), [path], True) for path in tests(folder)]
    if not jobs:
        print("no Python tests found")
        return 1
    if records:
        jobs.append(("the records in docs/validation",
                     [os.path.join(ROOT, "tools", "validation.py"), "check"], False))
    wrong = 0
    with ThreadPoolExecutor(4) as together:     # each is a program of its own, in its own folder
        reasons = list(together.map(lambda job: failed(*job[1:]), jobs))
    for (name, _, _), why in zip(jobs, reasons):
        wrong += bool(why)
        print(f"  {name:40} {'FAIL' if why else 'PASS'}")
        if why:
            print(why)
    print(f"=== {len(jobs) - wrong} passed, {wrong} failed ===")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
