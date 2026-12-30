#!/usr/bin/env python3
"""Runs the built C tests side by side. Most of their time is waiting for the game's own
clock (a ship burns for 15 s), so many fit on few processors.

    python3 tools/run_tests.py [--build build] [--jobs N] [--also "COMMAND"]...

Every test has ports and files of its own. The longest run in parts (OPENBC_TEST_PART);
such a test passes only if every part does and the parts together ran each case once.
Nothing is tried twice: a test that fails now and then is to be seen.
What only computes runs at a lower priority: the others hold servers to the clock, and
must not wait for a processor."""
import argparse
import concurrent.futures
import glob
import os
import re
import shlex
import subprocess
import sys
import time

PARTS = {"test_world_convergence": 7, "test_server_door": 3, "test_bot": 2, "test_world": 2}
# About how long each takes, so that the long ones start first.
SECONDS = {"test_world_convergence": 40, "test_bot": 45, "test_server_door": 40,
           "test_world": 25, "test_join_flow": 32, "test_self_destruct": 30,
           "test_viewer_rates": 25, "test_networked_battle": 30}
LIMIT = 300
CLOCK = re.compile(r"test_harness\.h|bc_socket_open|CreateProcess|fork\(")
RAN = re.compile(r"^part \d+/\d+: ran (\d+) of (\d+)", re.M)


def run(command, part=None, behind=False):
    """Its exit, what it said and its seconds. behind: it lets the others go first."""
    more = {}
    if behind and os.name == "nt":
        more["creationflags"] = subprocess.BELOW_NORMAL_PRIORITY_CLASS
    elif behind:
        command = ["nice", "-n", "15", *command]
    env = dict(os.environ)
    env.pop("OPENBC_TEST_PART", None)
    if part:
        env["OPENBC_TEST_PART"] = part
    began = time.monotonic()
    try:
        done = subprocess.run(command, env=env, stdin=subprocess.DEVNULL,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=LIMIT, **more)
        code, said = done.returncode, done.stdout
    except subprocess.TimeoutExpired as e:
        code, said = "none, stopped after %d s" % LIMIT, e.stdout or b""
    except OSError as e:
        code, said = "none", str(e).encode()
    return code, said.decode("utf-8", "replace"), time.monotonic() - began


# Tests run side by side, so no two may use one port. A test says which are its own in a
# first line "/* ports: 29870-29880 29640 */"; a test split in parts has them again 300
# higher for each part; one that takes whatever is free says "any free". Below 32768, where no system hands a client a port of its own.
CLAIM = re.compile(r"\A/\* ports: ([0-9 -]+|any free) \*/")
BINDS = re.compile(r"test_server_start\(|bc_socket_open|smoke_spawn\(|bc_captains_start\(")
NAMED = re.compile(r"^#define\s+(\w*PORT\w*)\s+(?:\(\(u16\))?(?:test_part_port\()?(\d+)", re.M)
PART_STEP = 300                 # test_part_port() in tests/test_util.h


def port_faults(sources, parts=PARTS):
    """What is wrong with the ports of these tests: {name: source text}."""
    faults, owner = [], {}
    for name in sorted(sources):
        text = sources[name]
        claim = CLAIM.match(text)
        if not claim:
            if BINDS.search(text):
                faults.append(f"{name} opens ports and has no first line /* ports: ... */")
            continue
        own = set()
        for piece in claim[1].replace("any free", "").split():
            first, _, last = piece.partition("-")
            own.update(range(int(first), int(last or first) + 1))
        used = {}
        for what, number in NAMED.findall(text):
            used[what] = int(number)
        for what, number in list(used.items()):
            for offset in re.findall(rf"\b{what}\s*([+-])\s*(\d+)", text):
                used[f"{what} {offset[0]} {offset[1]}"] = number + int("".join(offset))
        for number in re.findall(r"test_server_start\(&\w+,\s*(\d+)", text):
            used[number] = int(number)
        faults += [f"{name}: {what} is port {port}, which its first line does not claim"
                   for what, port in used.items() if port not in own]
        for part in range(parts.get(name, 1)):
            for port in sorted(own):
                moved = port + PART_STEP * part
                other = owner.setdefault(moved, name)
                if moved >= 32768:
                    faults.append(f"{name}: port {moved} is one a system may give a client")
                if other != name:
                    faults.append(f"{name} and {other} both claim port {moved}")
    return faults


def port_sources(folder="tests"):
    sources = {}
    for path in glob.glob(os.path.join(folder, "test_*.c")):
        with open(path, encoding="utf-8", errors="replace") as f:
            sources[os.path.splitext(os.path.basename(path))[0]] = f.read()
    return sources


def judge(results):
    """What is wrong with a test, from (exit, output, seconds) of each part; else None."""
    bad = [str(code) for code, _, _ in results if code != 0]
    if bad:
        return "exit " + ", ".join(bad)
    if len(results) > 1:
        ran = [RAN.search(said) for _, said, _ in results]
        if not all(ran) or len({m.group(2) for m in ran}) != 1 \
                or sum(int(m.group(1)) for m in ran) != int(ran[0].group(2)):
            return "the parts did not run each case once"
    return None


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", default="build")
    ap.add_argument("--jobs", type=int, default=2 * (os.cpu_count() or 2))
    ap.add_argument("--also", action="append", default=[], help="one more command to run")
    a = ap.parse_args(argv)
    ending = ".exe" if os.name == "nt" else ""
    tests, behind = {}, set()
    for source in glob.glob("tests/test_*.c"):
        name = os.path.splitext(os.path.basename(source))[0]
        tests[name] = [os.path.abspath(os.path.join(a.build, "tests", name + ending))]
        with open(source, encoding="utf-8", errors="replace") as f:
            if not CLOCK.search(f.read()):
                behind.add(name)
    if not tests:
        sys.exit("no tests here: run this from the top of the project")
    faults = port_faults(port_sources())
    if faults:
        sys.exit("\n".join(faults))
    for command in a.also:
        words = shlex.split(command)
        tests[os.path.basename(words[-1])] = words
        behind.add(os.path.basename(words[-1]))
    began = time.monotonic()
    work, results = [], {name: [] for name in tests}
    for name in sorted(tests, key=lambda n: -SECONDS.get(n, 60 if n.endswith(".py") else 5)):
        n = PARTS.get(name, 1)
        work += [(name, "%d/%d" % (k, n) if n > 1 else None) for k in range(1, n + 1)]
    failed = []
    with concurrent.futures.ThreadPoolExecutor(max(1, a.jobs)) as pool:
        running = {pool.submit(run, tests[name], part, name in behind): name for name, part in work}
        for f in concurrent.futures.as_completed(running):
            name = running[f]
            results[name].append(f.result())
            if len(results[name]) < PARTS.get(name, 1):
                continue
            wrong = judge(results[name])
            print("  %-40s %s  %.0f s" % (name, "FAIL (%s), and said:" % wrong if wrong else "PASS",
                                          max(r[2] for r in results[name])), flush=True)
            if wrong:
                failed.append(name)
                for code, said, _ in results[name]:
                    if code != 0 or len(results[name]) == 1 or "did not" in wrong:
                        print(said, flush=True)
    print("=== %d passed, %d failed in %.0f s ===" % (len(tests) - len(failed), len(failed),
                                                      time.monotonic() - began))
    for name in failed:
        print("  failed:", name)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(errors="replace")
    sys.exit(main())
