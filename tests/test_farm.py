#!/usr/bin/env python3
"""Tests of tools/farm: who is let in, what a job may say, and a whole round over loopback
with a stand-in for the fight runner."""
import argparse
import glob
import json
import os
import pathlib
import random
import shutil
import socket
import subprocess
import tarfile
import struct
import stat
import sys
import tempfile
from unittest import mock
import threading
import time
import types
import traceback
from concurrent.futures import ProcessPoolExecutor
import urllib.error
import zipfile
import urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path[:0] = [os.path.join(ROOT, "tools", "farm"), os.path.join(ROOT, "tools")]
import bot_fight                # noqa: E402
import dryrun
import farm         # noqa: E402
import renew                    # noqa: E402
import report       # noqa: E402
import scheduler    # noqa: E402
import stall_stack  # noqa: E402
import stock_lab    # noqa: E402
import stock_world  # noqa: E402
import telemetry    # noqa: E402
import lane                     # noqa: E402
import quiet                    # noqa: E402
import wire         # noqa: E402
import worker       # noqa: E402

# The tests read the files right after what they did: no waiting to write them.
scheduler.QUEUE_WAIT = scheduler.STATUS_WAIT = 0

KEY = bytes(range(32))
def mark(scene, version=1):
    text = json.dumps({"version": version}, sort_keys=True).encode()
    return f"{scene} {version} {wire.sha(text)[:8]}"


JOB = {"id": "j1-0", "runner": "scene", "scene": "controls", "mark": mark("controls"),
       "server": "stock", "other": "client", "speed": 1, "seed": 0, "minutes": 5,
       "switches": [], "draw": False, "tap": False, "link": {}, "session": 0, "mod": "", "build": "abc (test)", "programs": "a" * 64, "tools": "b" * 64,
       "game": "c" * 64}


def raises(call, *args):
    try:
        call(*args)
    except (ValueError, worker.Refused):
        return True
    return False


def test_addresses():
    for good in ("127.0.0.1", "10.0.0.7", "172.16.4.1", "172.31.255.1", "192.168.1.2"):
        assert wire.private(good), good
    for bad in ("8.8.8.8", "172.32.0.1", "169.254.1.1", "0.0.0.0", "100.64.0.1",
                "example.com", "::1", ""):
        assert not wire.private(bad), bad
    assert raises(wire.parse_address, "1.2.3.4:22190")


def test_guard():
    guard = wire.Guard(started=1000)

    def ask(headers, path="/v1/poll", method="POST", key=KEY, now=2000):
        return guard.check(key, headers, method, path, now=now)

    def fresh(t=2000):
        return wire.request_headers(KEY, "kitchen", "POST", "/v1/poll", b"x", now=t)

    good = fresh()
    assert ask(good) == "ok"
    assert ask(good) is None, "the same request twice"
    assert good["X-Farm-Body"] == wire.sha(b"x")
    assert ask(dict(fresh(), **{"X-Farm-Body": wire.sha(b"y")})) is None, "the body is signed"
    assert ask(fresh(), path="/v1/done/j1") is None
    assert ask(fresh(), method="GET") is None
    assert ask(fresh(), key=bytes(32)) is None
    assert ask(fresh(t=2000 - wire.SKEW - 1)) == "clock"
    assert ask(fresh(t=999), now=1000) == "clock", "from before the scheduler started"
    assert ask(fresh(t=2000 + wire.AHEAD + 1)) == "clock"
    # Stamped ahead, let in, and played again to a scheduler started the same second.
    early = fresh(t=2000 + wire.AHEAD)
    assert ask(early) == "ok"
    for started in (2000, 2001):
        guard = wire.Guard(started=started)
        assert ask(early, now=started + 1) == "clock", "let in a second time"
    assert ask(fresh(t=2002 + wire.AHEAD), now=2002 + wire.AHEAD) == "ok"
    assert ask({}) is None
    other = dict(fresh(), **{"X-Farm-Worker": "attic"})
    assert ask(other) is None, "the name is signed too"


def test_names():
    for good in ("a", "dedi/data/Models/Ships/Akira.nif", "client/sfx/Red Alert.wav"):
        assert wire.safe_name(good), good
    for bad in ("", "/a", "a/", "a//b", "..", "a/../b", "a\\b", "c:x", "a/b:stream", "CON",
                "a/nul.txt", "a.", "a ", "a\0b"):
        assert not wire.safe_name(bad), bad


def test_job():
    assert wire.check_job(dict(JOB))
    for key, value in (("scene", "x --port 1"), ("scene", "../x"), ("server", "theirs"),
                       ("speed", 8), ("speed", "2"), ("speed", True), ("game", "../x"),
                       ("build", "a\" & calc"), ("id", "../../x"), ("seed", -1),
                       ("runner", "calc"), ("switches", ["PATH"]), ("switches", "clear-wreck"),
                       ("switches", [["x"]]), ("minutes", 0), ("minutes", 10 ** 6),
                       ("mark", mark("ram")), ("mark", "controls"), ("draw", 1),
                       ("link", {"lose": 101}), ("link", {"delay": 4}), ("link", {"x": 1}),
                       ("link", {"delay": [1, "2"]}), ("runner", "world")):
        assert raises(wire.check_job, {**JOB, key: value}), (key, value)
    assert raises(wire.check_job, {**JOB, "command": "calc"})
    assert wire.check_job({**JOB, "runner": "world", "scene": "sun", "mark": "",
                           "draw": True})
    for more in ({"draw": True}, {"link": {"lose": 1}}, {"tap": True}):
        assert raises(wire.check_job, {**JOB, "speed": 2, **more}), more
    link, tap = wire.parse_link("40 90 --lose 3 --cut 5 2 --tap")
    assert link == {"delay": [40, 90], "lose": 3.0, "cut": [5.0, 2.0]} and tap
    assert wire.parse_link("") == ({}, False)
    assert raises(wire.parse_link, "1 2 --port 3")
    assert raises(wire.check_job, {k: v for k, v in JOB.items() if k != "seed"})


def test_bundles():
    with tempfile.TemporaryDirectory() as tmp:
        store = wire.Store(os.path.join(tmp, "store"))
        mark = store.add({"dedi/data/a.bin": b"one", "dedi/options.cfg": b"two",
                          "client/data/a.bin": b"one"})
        with open(store.bundle_path(mark), "rb") as f:
            data = f.read()
        files = wire.manifest(data, mark)
        assert len(files) == 3
        assert raises(wire.manifest, data + b" ", mark), "another bundle than asked for"
        evil = wire.canonical({"files": {"../out": ["a" * 64, 1]}})
        assert raises(wire.manifest, evil, wire.sha(evil))
        folder = os.path.join(tmp, "lab")
        wire.place(store, files, folder, lambda rel: "/data/" in rel)
        wire.place(store, files, folder, lambda rel: "/data/" in rel)    # once more
        one = os.path.join(folder, "dedi", "data", "a.bin")
        assert os.path.samefile(one, store.blob(files["dedi/data/a.bin"][0]))
        options = os.path.join(folder, "dedi", "options.cfg")
        assert not os.path.samefile(options, store.blob(files["dedi/options.cfg"][0]))


def test_register():
    """A build goes out with the file list, and a stale one does not go out."""
    with tempfile.TemporaryDirectory() as tmp:
        state, programs = os.path.join(tmp, "state"), os.path.join(tmp, "bin")
        os.makedirs(programs)
        wire.write_json(os.path.join(state, "game.id"), "g")
        for name in ("openbc-server.exe", "openbc-play.exe", "openbc-clock.dll",
                     "openbc-bot.exe"):
            with open(os.path.join(programs, name), "wb") as f:
                f.write(b"program")
        marks = farm.register(state, argparse.Namespace(bin=programs))
        store = wire.Store(os.path.join(state, "store"))
        with open(store.bundle_path(marks["programs"]), "rb") as f:
            files = wire.manifest(f.read(), marks["programs"])
        assert "manifests/vanilla-1.1.json" in files, sorted(files)

        root = os.path.join(tmp, "tree")
        os.makedirs(os.path.join(root, "src"))

        def git(*words, when=None):
            env = dict(os.environ, GIT_COMMITTER_DATE=f"@{when} +0000") if when else None
            return subprocess.run(["git", "-C", root, "-c", "user.name=a", "-c",
                                   "user.email=a@b", *words], check=True, env=env,
                                  capture_output=True, text=True).stdout.strip()

        def commit(rel, text, when):
            with open(os.path.join(root, rel), "w") as f:
                f.write(text)
            git("add", "-A")
            git("commit", "-qm", text, when=when)
            return git("rev-parse", "--short=8", "HEAD")

        def filed(commit_name, says=b""):
            with open(os.path.join(programs, "commit.txt"), "w") as f:
                f.write(commit_name)
            with open(os.path.join(programs, "openbc-server.exe"), "wb") as f:
                f.write(b"program " + says)

        git("init", "-q")
        now = int(time.time())
        first = commit("src/a.c", "one", now - 3000)
        tools = commit("note", "no source", now + 3000)
        later = commit("src/a.c", "two", now + 3000)
        filed(first)                            # built now, sources older
        assert "does not say" in farm.stale_server(programs, root)
        filed(tools)                            # a later commit that leaves them alone
        assert "does not say" in farm.stale_server(programs, root)
        filed(later)                            # built before these sources
        assert raises(farm.stale_server, programs, root)
        says = f"{first} 2026-01-01".encode()
        filed(tools, says)                      # says so itself, and the sources agree
        assert farm.stale_server(programs, root) is None
        filed(later, says)
        assert raises(farm.stale_server, programs, root)
        filed(tools, f"{first} 2026-01-01+".encode())      # from changed files
        assert "CHANGED FILES" in farm.stale_server(programs, root)
        filed(tools, b"abcdef12 2026-01-01")    # git does not have it: no verdict
        assert "cannot hold" in farm.stale_server(programs, root)

        filed(tools, says)                      # the Linux server flies, if marked
        native = os.path.join(programs, "openbc-server")
        os.makedirs(os.path.join(programs, "data"))
        open(os.path.join(programs, "data", "server.native"), "w").close()
        with open(native, "wb") as f:
            f.write(f"{first} 2026-01-01".encode())
        assert farm.stale_server(programs, root) is None
        filed(later, f"{later} 2026-01-01".encode())
        with open(native, "wb") as f:
            f.write(says)
        try:
            farm.stale_server(programs, root)
            raise AssertionError("a stale Linux server")
        except ValueError as refused:
            assert "openbc-server was built" in str(refused), refused
        with open(native, "wb") as f:
            f.write(b"program")
        os.utime(native, (now + 9000, now + 9000))
        assert "weak sign" in farm.stale_server(programs, root)

        os.remove(os.path.join(programs, "data", "server.native"))
        filed(later, says)                      # no commit.txt: the job's build instead
        os.remove(os.path.join(programs, "commit.txt"))
        assert raises(lambda p, r: farm.stale_server(p, r, later), programs, root)
        for build in (first, tools, "", "trial with " + later, "abcdef12"):
            assert "no commit.txt" in farm.stale_server(programs, root, build), build


def test_batches():
    sizes = {c * 64: wire.BATCH // 2 for c in "abc"}
    assert [len(b) for b in wire.batches(sizes)] == [2, 1]
    assert list(wire.unpack(wire.pack([b"one", b"", b"three"]))) == [b"one", b"", b"three"]
    assert raises(lambda: list(wire.unpack(wire.pack([b"one"])[:-1])))


def test_clean_copy():
    with tempfile.TemporaryDirectory() as tmp:
        secret = b"Captain Name-S\0\r\nGame Path=C:\\Users\\me\r\n"
        for game in farm.GAMES:
            top = os.path.join(tmp, game)
            for rel, data in (("stbc.exe", b"exe"), ("data/a", b"a"), ("pilot.cfg", b"p"),
                              ("stbc.RPT", b"r"), ("lab.lock", b""), ("run.log", b"l"),
                              ("Screen Shots/1.bmp", b"b"), ("saves/me.sav", b"s"),
                              ("masterserver.original.txt", b"real.example"),
                              ("masterserver.txt", b"real.example"),
                              ("scripts/Local.py", b"x"), ("options.cfg",
                               b"[General Options]\r\n" + secret + b"Difficulty|1\r\n"
                               b"[Pilot Log]\r\nL0=who\r\n[Sound]\r\nMusic|0\r\n")):
                path = os.path.join(top, rel)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "wb") as f:
                    f.write(data)
        files = farm.game_files(tmp)
        assert sorted(f for f in files if f.startswith("dedi/")) == [
            "dedi/data/a", "dedi/masterserver.txt", "dedi/options.cfg", "dedi/stbc.exe"]
        options = files["dedi/options.cfg"]
        for word in (b"Captain", b"Users", b"L0=who", b"[Pilot"):
            assert word not in options, word
        assert b"Difficulty|1" in options and b"Music|0" in options
        assert files["client/masterserver.txt"] == b"127.0.0.1\n"


def test_kit():
    with tempfile.TemporaryDirectory() as tmp:
        state = os.path.join(tmp, "state")
        os.makedirs(os.path.join(state, "boot"))
        with open(os.path.join(state, "boot", "python.zip"), "wb") as f:
            f.write(b"not really")
        path = farm.make_kit(state, "kitchen", "192.168.1.10", 22190, 1, tmp)
        kit = farm.read_kit(path)
        assert kit["name"] == "kitchen" and wire.HASH.fullmatch(kit["once"])
        assert raises(farm.make_kit, state, "a b", "192.168.1.10", 22190, 1, tmp)
        assert raises(farm.make_kit, state, "x", "8.8.8.8", 22190, 1, tmp)
        size = os.path.getsize(path)
        farm.use_up(path, kit["once"])
        with open(path, "rb") as f:
            assert kit["once"].encode() not in f.read()
        assert os.path.getsize(path) == size, "the running file must not move"


# A stand-in for tools/stock_controls.py: writes what it was asked for.
RUNNER = '''import json, os, sys, time
a = sys.argv[1:]
get = lambda k: a[a.index(k) + 1]
out = get("--out")
os.makedirs(out)
with open(os.path.join(out, "run.json"), "w") as f:
    json.dump({"argv": a, "no_draw": os.environ.get("OPENBC_NO_DRAW"),
               "speed": os.environ.get("OPENBC_GAME_SPEED")}, f)
print("flown")
scene = get("--scene") if "--scene" in a else ""
if scene == "deaths":
    time.sleep(60)
sys.exit({"ram": 3, "arcs": 1}.get(scene, 0))
'''


class Round:
    """A scheduler on loopback and a paired worker."""

    def __enter__(self):
        self.tmp = tempfile.mkdtemp()
        self.state = os.path.join(self.tmp, "state")
        self.farm = scheduler.Farm(self.state, log=lambda _: None)
        self.farm.guard = wire.Guard(time.time() - 60)     # as one that has run a while
        self.server = scheduler.Server(self.farm, "127.0.0.1", 0)
        self.port = self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        store = self.farm.store
        self.marks = {
            "programs": store.add({"openbc-play.exe": b"not a program"}),
            "tools": store.add({
                "tools/stock_controls.py": RUNNER.encode(),
                "docs/validation/scenes.json": wire.canonical(
                    {s: [{"version": 1}] for s in ("controls", "deaths", "ram", "arcs")})}),
            "game": store.add({f"{g}/{n}": b"x" for g in farm.GAMES
                               for n in ("stbc.exe", "data/a", "masterserver.txt")})}
        with open(os.path.join(self.state, "boot", "python.zip"), "wb") as f:
            f.write(b"not really")
        return self

    def __exit__(self, *_):
        self.server.shutdown()
        self.server.server_close()
        shutil.rmtree(self.tmp, ignore_errors=True)

    def join(self, name="kitchen", newcomer=False):
        kit = farm.make_kit(self.state, name, "127.0.0.1", self.port, 1, self.tmp)
        folder = os.path.join(self.tmp, name)
        os.makedirs(folder)
        look, worker.preflight = worker.preflight, lambda *a: ([], [])
        try:
            assert farm.join(folder, kit, {"idle_minutes": 0, "min_free_mem_mb": 0,
                                           "min_free_disk_gb": 0, "slots": 2}) == 0
        finally:
            worker.preflight = look
        self.farm.machines[name]["newcomer"] = newcomer
        return folder, kit

    def submit(self, *jobs, pin=None, tag="t"):
        out = os.path.join(self.tmp, "out")
        records = []
        for i, job in enumerate(jobs):
            scene = job.get("scene", JOB["scene"])
            full = {**JOB, **self.marks, "id": f"{tag}-{i}", "mark": mark(scene), **job}
            records.append({"job": full, "name": f"{tag}{i}", "out": out, "pin": pin,
                            "owner": tag, "priority": 0, "group": None})
        farm.hand_in(self.state, records)
        return out

    def queue(self):
        return wire.read_queue(self.state)

    def until(self, w, test, seconds=240):    # as long as a full processor may need
        end = time.time() + seconds
        while time.time() < end:
            w.once()
            if test(self.queue()):
                return True
            time.sleep(0.2)
        return False


def test_pairing():
    with Round() as r:
        boot = f"http://127.0.0.1:{r.port}/boot/python.zip"
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

        def get(url):
            try:
                with opener.open(url, timeout=10) as answer:
                    return answer.status
            except (urllib.error.HTTPError, worker.Unsigned) as error:
                return error.code

        assert get(boot) == 403, "no pairing is open"
        kit = farm.make_kit(r.state, "attic", "127.0.0.1", r.port, 1, r.tmp)
        assert get(boot) == 200
        assert get(f"http://127.0.0.1:{r.port}/boot/farm.py") == 403
        k = farm.read_kit(kit)
        nonce = "1" * 64
        ask = {"kit": k["kit"], "name": "attic", "nonce": nonce,
               "proof": wire.pair_hello(bytes(32), "attic", k["kit"], nonce)}
        assert r.farm.pair(ask) is None, "without the secret"
        ask["proof"] = wire.pair_hello(bytes.fromhex(k["once"]), "attic", k["kit"], nonce)
        assert r.farm.pair({**ask, "name": "cellar"}) is None
        assert r.farm.pair(ask)
        assert r.farm.pair(ask) is None, "it works once"
        assert get(boot) == 403
        farm.make_kit(r.state, "late", "127.0.0.1", r.port, -1, r.tmp)
        assert get(boot) == 403, "it has run out"
        folder, used = r.join()
        with open(used, "rb") as f:
            assert b"used----" in f.read()
        with open(os.path.join(folder, "worker.key"), encoding="ascii") as f:
            assert bytes.fromhex(f.read()) == r.farm.key("kitchen")


def test_a_file_being_replaced_is_read_again():
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "queue.json")
        wire.write_json(path, {"a": 1})
        refused = []

        def busy(*args, **kwargs):
            if len(refused) < 2:
                refused.append(args)
                raise PermissionError(13, "Permission denied", path)
            return open(*args, **kwargs)

        wire.open = busy
        try:
            assert wire.read_json(path) == {"a": 1}
        finally:
            del wire.open
        assert len(refused) == 2
        assert wire.read_json(os.path.join(folder, "none.json"), 7) == 7


def test_a_result_handed_over_while_counting():
    with tempfile.TemporaryDirectory() as folder:
        w = worker.Worker.__new__(worker.Worker)
        w.folder = folder
        for name, size in (("t-0", 3000000), ("t-1", 1000000)):
            os.makedirs(os.path.join(folder, "results", name))
            with open(os.path.join(folder, "results", name, "try1.zip"), "wb") as f:
                f.write(bytes(size))
        there = os.path.join(folder, "results", "t-1", "try1.zip")
        gone = os.path.join(folder, "results", "t-2", "try1.zip")
        real = worker.glob.glob
        worker.glob.glob = lambda *args, **kwargs: [*real(*args, **kwargs), gone]
        try:
            assert os.path.exists(there) and w.waiting_mb() == 4
        finally:
            worker.glob.glob = real


def test_a_flight_that_failed_after_long_is_not_flown_again():
    was = worker.AGAIN_WITHIN
    try:
        worker.AGAIN_WITHIN = 0         # every try counts as a long one
        with Round() as r:
            folder, _ = r.join()
            w = worker.Worker(folder)
            out = r.submit({"scene": "arcs"})
            assert r.until(w, lambda q: len(q) == 1 and q["t-0"]["state"] == "failed")
            assert r.queue()["t-0"]["rc"] == 1, r.queue()["t-0"]
            assert sorted(os.listdir(out)) == ["t0"]
    finally:
        worker.AGAIN_WITHIN = was


def test_round():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        out = r.submit({"speed": 2}, {"scene": "ram", "server": "ours"},
                       {"scene": "arcs", "mark": mark("arcs", 2)}, {"scene": "arcs"})
        assert r.until(w, lambda q: len(q) == 4 and
                       all(x["state"] in ("done", "failed") for x in q.values()))
        q = r.queue()
        assert q["t-0"]["state"] == "done", q["t-0"]
        about = wire.read_json(os.path.join(out, "t0", "run.json"))
        assert about["no_draw"] == "64" and about["speed"] == "2"
        assert about["machine"] == "kitchen" and about["machine trusted"] is False
        argv = about["argv"]
        assert argv[argv.index("--port") + 1] == "22640"
        assert os.path.exists(os.path.join(out, "t0", "console.txt"))
        # Exit 3: at speed and counts neither way; flown three times, each kept.
        assert q["t-1"]["state"] == "failed" and q["t-1"]["rc"] == 3
        # Exit 1: it did not fly; the same.
        assert q["t-3"]["state"] == "failed" and q["t-3"]["rc"] == 1
        assert sorted(os.listdir(out)) == ["t0", "t1", "t1-again1", "t1-again2",
                                           "t3", "t3-again1", "t3-again2"]
        assert q["t-2"]["state"] == "failed" and "not arcs 2" in q["t-2"]["note"]
        lab = os.path.join(folder, "labs", "stock-lab40")
        with open(os.path.join(lab, "dedi", "masterserver.txt"), "rb") as f:
            assert f.read().strip() == b"127.0.0.1"
        # The scheduler has it before the worker has cleared it away.
        assert r.until(w, lambda q: not os.listdir(os.path.join(folder, "results"))), \
            "handed over, not kept"
        # Never over a recording that is there.
        r.submit({}, tag="u")
        wire.write_json(os.path.join(r.state, "inbox", "u-0.json"),
                        [{"job": {**JOB, **r.marks, "id": "u-0"}, "name": "t0", "out": out,
                          "pin": None}])
        assert r.until(w, lambda q: q.get("u-0", {}).get("state") == "done")
        assert os.path.isdir(os.path.join(out, "t0-r2"))


def test_hold_needs_tools():
    """A machine that holds the original's server is given drawn runs of it only with tools
    that can do the holding."""
    with tempfile.TemporaryDirectory() as tmp:
        store = wire.Store(os.path.join(tmp, "store"))
        can = store.add({"tools/stock_lab.py": b"OPENBC_HOST_PICTURES"})
        cannot = store.add({"tools/stock_lab.py": b"# older"})
        said = types.SimpleNamespace(machines={"held": {"holds server": True}, "plain": {}},
                                     store=store, holding_tools={})
        cannot_hold = scheduler.Farm.cannot_hold
        job = {"draw": True, "server": "stock", "tools": cannot}
        assert cannot_hold(said, "held", job)
        assert not cannot_hold(said, "held", {**job, "tools": can})
        assert not cannot_hold(said, "held", {**job, "server": "ours"})
        assert not cannot_hold(said, "held", {**job, "draw": False})
        assert not cannot_hold(said, "plain", job)


def test_host_held():
    """A machine told to hold the original's server does so in its drawn flights only, and
    a drawn flight whose original server ran too fast all the same does not count."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        job = {"runner": "scene", "draw": True, "speed": 1, "switches": []}
        assert "OPENBC_HOST_PICTURES" not in w.environment(job)
        w.config["server_pictures"] = 60
        assert w.environment(job)["OPENBC_HOST_PICTURES"] == "60"
        assert "OPENBC_HOST_PICTURES" not in w.environment({**job, "draw": False})
        assert w.environment(job)["OPENBC_TELEMETRY_MAX_MB"] == "0", "no file is cut off"
    flown = {"runner": "scene", "speed": 1, "draw": True}
    games = {"alpha": 60.0, "beta": 60.0}
    assert scheduler.too_slow(flown, {"pictures": {**games, "server": 517.0}}) is None
    assert scheduler.too_slow(flown, {"pictures": {**games, "server": 518.0}}) \
        .startswith(wire.TOO_FAST)
    assert scheduler.too_slow({**flown, "draw": False},
                              {"pictures": {"server": 3500.0}}) is None


def test_disk_room():
    """A flight whose recording the machine has no room for waits, and the queue says why."""
    with Round() as r:
        r.join()
        def poll(free):
            r.farm.poll("kitchen", {"free": 1, "running": [],
                                    "info": {"disk free gb": free, "system": "Windows-10"}})
            return r.queue()["t-0"]
        out = r.submit({})
        record = poll(11.0)                     # 2 GB expected, 10 to stay free
        assert record["state"] == "queued", record
        assert record["note"].startswith("waits for disk: kitchen has 11.0 GB free"), record
        assert any("waits for disk" in x["why"] for x in r.farm.status()["stuck"])
        job = record["job"]
        assert r.farm.disk_short("kitchen", job)
        assert r.farm.disk_short("attic", job) is None, "nothing is known of it"
        # a kind that has flown is taken at what its recordings took
        folder = os.path.join(out, "old")
        os.makedirs(folder)
        with open(os.path.join(folder, "run.json"), "wb") as f:
            f.write(b"x" * 1000)
        r.farm.queue["old"] = {"job": job, "name": "old", "out": out, "state": "done",
                               "owner": "t", "ended": 1, "worker": "attic"}
        r.farm.sizes.clear()
        assert r.farm.recording_size(job) == 1000
        record = poll(11.0)
        assert record["state"] == "leased" and not record["note"], record
        # what flies counts against the next one, and a campaign session too
        r.farm.sizes.clear()
        os.remove(os.path.join(folder, "run.json"))
        assert "4.0 GB of recordings" in r.farm.disk_short("kitchen", job)
        r.farm.campaign_config = lambda: {"out": out, "floor_gb": 0}
        assert not r.farm.campaign_may("kitchen", time.time())
        assert r.farm.disk_waits["kitchen"].startswith("waits for disk: ")
        r.farm.machines["kitchen"]["info"]["disk free gb"] = 100.0
        assert r.farm.campaign_may("kitchen", time.time()) and not r.farm.disk_waits
        # flights are recorded on the lab root's drive where there is one: that counts
        r.farm.machines["kitchen"]["info"] = {"disk free gb": 20.0, "lab free gb": 100.0}
        assert r.farm.disk_short("kitchen", job) is None
        # the zip comes to the worker's own drive: that one needs room for it too
        r.farm.machines["kitchen"]["info"] = {"disk free gb": 11.0, "lab free gb": 100.0}
        assert "11.0 GB free where results go" in r.farm.disk_short("kitchen", job)
        r.farm.machines["kitchen"]["info"] = {"disk free gb": 100.0, "lab free gb": 1.0}
        assert "1.0 GB free" in r.farm.disk_short("kitchen", job)


def test_held_telemetry_is_counted():
    """What a worker holds back stays on the drive it flew on, is said, and counts in what
    a flight of its kind takes there, not in what travels."""
    was = worker.HELD
    worker.HELD = 100
    try:
        with Round() as r:
            folder, _ = r.join()
            w = worker.Worker(folder)
            root = os.path.join(r.tmp, "seats")
            w.config["lab_roots"] = [root]
            assert w.held_gb() == {}
            out = os.path.join(root, "out", "t-0", "try1")
            os.makedirs(out)
            with open(os.path.join(out, "telemetry-server-0.jsonl.zst"), "wb") as f:
                f.write(b"x" * 101)
            assert w.hold(out) == {"telemetry-server-0.jsonl.zst": 101}
            kept = os.path.join(root, "held", "t-0", "try1-telemetry-server-0.jsonl.zst")
            assert os.path.getsize(kept) == 101 and not os.path.exists(w.path("held"))
            os.truncate(kept, 2 * 10 ** 8)          # sparse: a size to be said
            assert w.held_gb() == {"held gb": 0.2}, w.held_gb()
            job = {"runner": "scene", "scene": "long", "server": "ours", "draw": False}
            done = os.path.join(r.tmp, "out", "old")
            os.makedirs(done)
            wire.write_json(os.path.join(done, "run.json"),
                            {"server telemetry held": {"telemetry-server-0.jsonl.zst": 5 * 10 ** 9}})
            r.farm.queue["old"] = {"job": job, "name": "old", "out": os.path.dirname(done),
                                   "state": "done", "owner": "t", "ended": 1, "worker": "attic"}
            sent = os.path.getsize(os.path.join(done, "run.json"))
            assert r.farm.recording_size(job) == 5 * 10 ** 9 + sent
            assert r.farm.recording_size(job, sent=True) == sent
            r.farm.machines["kitchen"]["info"] = {"disk free gb": 11.0, "lab free gb": 14.0}
            assert "5.0 GB of recordings" in r.farm.disk_short("kitchen", job)
            r.farm.machines["kitchen"]["info"]["lab free gb"] = 16.0
            assert r.farm.disk_short("kitchen", job) is None, "the zip alone goes home"
    finally:
        worker.HELD = was


def test_lab_free():
    """A worker with lab roots says what is free there, a root not made yet included."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        assert w.lab_free() == {}
        w.config["lab_roots"] = [os.path.join(r.tmp, "seats", "not-yet")]
        assert w.lab_free()["lab free gb"] > 0, w.lab_free()
        w.once()
        assert r.farm.machines["kitchen"]["info"]["lab free gb"] > 0


def test_pinned_and_lost():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        r.submit({}, pin="attic")
        w.once()
        assert r.queue()["t-0"]["state"] == "queued", "not this machine's"
        r.submit({"scene": "deaths"}, tag="s")
        w.once()
        assert r.queue()["s-0"]["state"] == "leased"
        for i in range(scheduler.LOST + 1):
            r.farm.expire(now=time.time() + scheduler.LEASE + 1)
            state = r.farm.queue["s-0"]["state"]
            assert state == ("queued" if i < scheduler.LOST else "failed"), (i, state)
            if state == "queued":
                r.farm.poll("kitchen", {"free": 1, "running": []})
        assert r.farm.result("attic", "s-0", 1, "") is None, "never its job"
        w.once()        # told that the job is no longer its own
        record = w.running.get("s-0")
        if record:
            flight = record["thread"]
            flight.join(120)
            assert not flight.is_alive(), "the runner was not ended"


def test_refused():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        assert w.once() is None
        w.scheduler.key = bytes(32)
        try:
            w.once()
            raise AssertionError("a wrong key was let in")
        except (urllib.error.HTTPError, worker.Unsigned) as error:
            assert error.code == 403
        os.remove(os.path.join(r.state, "keys", "kitchen.key"))
        w = worker.Worker(folder)
        try:
            w.once()
            raise AssertionError("a forgotten machine was let in")
        except (urllib.error.HTTPError, worker.Unsigned) as error:
            assert error.code == 403


def test_answer_signed():
    """A worker runs what it is sent: an answer that is not the scheduler's is refused."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        real = wire.response_sign
        wire.response_sign = lambda key, *a: real(bytes(32), *a) \
            if threading.current_thread() is not threading.main_thread() else real(key, *a)
        try:
            assert raises(w.once), "a forged answer was taken"
        finally:
            wire.response_sign = real


def test_clock():
    """A machine whose clock is wrong is told the time, signed, and allows for it."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        w.scheduler.offset = -3600          # its clock is an hour behind
        assert w.once() is None
        assert abs(w.scheduler.offset) < 5
        assert abs(wire.read_json(os.path.join(folder, "worker.json"))["clock_offset"]) < 5
        w.scheduler.offset = 3600           # and one an hour ahead
        assert w.once() is None
        assert abs(w.scheduler.offset) < 5


def test_nothing_read_before_the_door():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)

        def answered(path):
            try:
                w.scheduler.ask("POST", path, b"x" * 100)
            except (urllib.error.HTTPError, worker.Unsigned) as error:
                return error.code
            return 200

        assert answered("/v1/result/nobody-1/1") == 404
        assert answered("/v1/other") == 403
        r.submit({})
        r.farm.poll("kitchen", {"free": 1, "running": []})
        for _ in range(scheduler.UPLOADS):
            assert r.farm.uploads.acquire(blocking=False)
        assert answered("/v1/result/t-0/1") == 503, "more at once than allowed"


def test_scheduler_lost():
    """A recording flown while the scheduler is away is kept and handed over later."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        out = r.submit({})
        w.once()
        flight = w.running["t-0"]["thread"]
        flight.join(180)                        # a loaded machine is slow to fly it
        assert not flight.is_alive()            # flown; then the scheduler is gone
        r.server.shutdown()
        r.server.server_close()
        w.deliver()
        assert w.pending() == ["t-0"] and not os.path.exists(out)
        # It comes back, having lost the lease, with its queue from disk.
        r.farm = scheduler.Farm(r.state, log=lambda _: None)
        r.farm.guard = wire.Guard(time.time() - 60)
        r.farm.queue["t-0"].update(state="queued", worker=None)
        r.server = scheduler.Server(r.farm, "127.0.0.1", r.port)
        threading.Thread(target=r.server.serve_forever, daemon=True).start()
        again = worker.Worker(folder)       # the worker was started again too
        again.deliver()
        assert again.pending() == [] and os.path.isdir(os.path.join(out, "t0"))
        assert r.farm.queue["t-0"]["state"] == "done"


def test_gone_while_fetching():
    """Nothing flown and nobody to ask: the job is not reported as failed."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)

        def gone(mark):
            raise ConnectionResetError("gone")

        w.fetch = gone
        w.fly({**JOB, **r.marks}, 40, threading.Event())
        assert w.pending() == []


def test_drawn_and_link():
    with Round() as r:
        folder, _ = r.join()
        out = r.submit({"draw": True, "link": {"delay": [40, 90], "lose": 3}, "tap": True})
        w = worker.Worker(folder)
        w.once()
        assert r.queue()["t-0"]["state"] == "queued", "it cannot draw"
        w.config["drawn"] = 1
        assert r.until(w, lambda q: q["t-0"]["state"] == "done")
        about = wire.read_json(os.path.join(out, "t0", "run.json"))
        assert about["no_draw"] is None and "--tap" in about["argv"]
        argv = about["argv"]
        assert argv[argv.index("--link") + 1:argv.index("--link") + 3] == ["40", "90"]
        assert argv[argv.index("--lose") + 1] == "3" and argv[argv.index("--lane") + 1] == "0"


def test_pool():
    with tempfile.TemporaryDirectory() as tmp:
        records = farm.make_jobs("p", ["1:controls:ours", "1:sun:stock", "2:late:stock"], tmp,
                                 {"programs": "a" * 64, "tools": "b" * 64, "game": "c" * 64},
                                 "x", lists=({"controls"}, {"controls": 4}), paired=True)
        assert [r["name"] for r in records] == [
            "p1-controls-ours-client", "p1-sun-stock", "p2-late-stock-client"]
        assert [r["job"]["draw"] for r in records] == [False, True, True]
        assert raises(lambda: farm.make_jobs(
            "p", ["1:sun:stock"], tmp, {}, "x", 2, lists=(set(), {})))


def test_old_and_new_jobs():
    """Sessions and machines merge at different times: what a job leaves out has a
    meaning, and a refused one is said to whoever handed it in."""
    assert sorted(wire.FIELDS) == sorted(wire.check_job(dict(JOB)))
    with tempfile.TemporaryDirectory() as tmp:
        f = scheduler.Farm(tmp, log=lambda _: None)
        old = {k: v for k, v in JOB.items() if k not in wire.OPTIONAL}
        f.add({"job": old, "name": "a", "out": "o", "pin": None})
        assert f.queue["j1-0"]["state"] == "queued"
        f.add({"job": {**JOB, "id": "bad", "command": "calc"}, "name": "b", "out": "o",
               "pin": None})
        assert f.queue["bad"]["state"] == "failed" and "refused" in f.queue["bad"]["note"]
        f.status()
        # A worker that does not know the newer fields gets a plain job without them,
        # and none that needs them.
        first = scheduler.FIRST_FIELDS
        assert "draw" not in first
        f.add({"job": {**JOB, "id": "drawn", "draw": True}, "name": "c", "out": "o",
               "pin": None})
        got = f.poll("a", {"free": 5, "free drawn": 5, "running": []})["jobs"]
        assert [j["id"] for j in got] == ["j1-0"] and sorted(got[0]) == sorted(first)
        assert f.queue["drawn"]["state"] == "queued"


def test_tools_have_what_runners_read():
    files = farm.tools_files(ROOT)
    for name in ("tools/stock_world.py", "manifests/vanilla-1.1.json"):
        assert name in files, name


def test_shared_files():
    """One copy on disk, unwritable, and read again: what was changed is fetched anew."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        w.scheduler.ask("POST", "/v1/poll", wire.canonical({"free": 0, "running": []}))
        game = r.marks["game"]
        one, two = w.lab(40, game), w.lab(41, game)
        files = [os.path.relpath(os.path.join(p, n), one)
                 for p, _, names in os.walk(one) for n in names]
        linked = [f for f in files if os.stat(os.path.join(one, f)).st_nlink > 1]
        assert linked and all(os.path.samefile(os.path.join(one, f), os.path.join(two, f))
                              for f in linked)
        target = os.path.join(one, linked[0])
        assert not os.stat(target).st_mode & 0o222
        assert w.check() == 0
        os.chmod(target, 0o644)
        with open(target, "ab") as out:
            out.write(b"changed")
        assert w.check() == 1 and w.bad == 1 and not os.path.exists(one)
        again = w.lab(40, game)
        assert os.path.getsize(os.path.join(again, linked[0])) > 0 and w.check() == 0
        wire.remove_tree(again)
        assert not os.path.exists(again)
        # Programs and tools made from a file that was bad in the cache are made anew.
        mark = r.farm.store.add({"a.py": b"as it is", "b.py": b"left alone"})
        made = w.unpack("tools", mark)
        blob = w.store.blob(wire.sha(b"as it is"))
        os.chmod(blob, 0o644)
        for path in (blob, os.path.join(made, "a.py")):
            wire.write_bytes(path, b"as it no")
        before = os.stat(os.path.join(made, "b.py")).st_mtime_ns
        assert w.check() == 1 and w.unpack("tools", mark) == made
        with open(os.path.join(made, "a.py"), "rb") as f:
            assert f.read() == b"as it is"
        assert os.stat(os.path.join(made, "b.py")).st_mtime_ns == before
        w.tidy(keep=0)
        assert worker.links_work(folder)


def test_tunnel():
    line = farm.tunnel_command("a-server", 22190)
    assert line[-2:] == ["127.0.0.1:22190:127.0.0.1:22190", "a-server"]
    for host in ("-oProxyCommand=calc", "a b", "", "a;b"):
        assert raises(farm.tunnel_command, host, 1), host
    with tempfile.TemporaryDirectory() as tmp:
        began = []

        def command(host, port):
            began.append(host)
            return [sys.executable, "-c", "import time; time.sleep(60)"]

        t = threading.Thread(target=farm.tunnel, args=(tmp, ["one"], 1, command))
        t.start()
        time.sleep(2)
        open(os.path.join(tmp, "tunnel.stop"), "w").close()
        t.join(20)
        assert not t.is_alive() and began == ["one"]


def raises_os(call, *args):
    try:
        call(*args)
    except OSError:
        return True
    return False


def test_newcomer():
    with Round() as r:
        folder, _ = r.join(newcomer=True)
        r.submit({})

        def given():
            return [j["id"] for j in r.farm.poll("kitchen", {"free": 2, "running": [],
                                                             "fields": wire.FIELDS})["jobs"]]

        assert given() == [], "not qualified, not addressed to it"
        r.submit({}, pin="kitchen", tag="mine")
        assert given() == ["mine-0"]
        wire.write_json(wire.trust_path(r.state, "kitchen", "1"), {
            "good": True, "paired": r.farm.machines["kitchen"]["paired"]})
        assert given() == ["t-0"]


def test_newcomer_late_result_and_older_machine():
    with tempfile.TemporaryDirectory() as tmp:
        wire.write_json(os.path.join(tmp, "machines.json"), {"old": {"paired": 1}})
        f = scheduler.Farm(tmp, log=lambda _: None)
        assert f.machines["old"]["newcomer"]
        f.add({"job": dict(JOB), "name": "a", "out": "o", "pin": None})
        f.queue["j1-0"]["had"] = ["old"]        # given to it before this was asked
        assert f.may_send("old", "j1-0") is None


def test_restart_keeps_leases():
    with tempfile.TemporaryDirectory() as tmp:
        wire.write_json(os.path.join(tmp, "queue.json"), {"j1-0": {
            "job": dict(JOB), "name": "a", "state": "leased", "worker": "w", "heard": 0,
            "lost": 0, "had": ["w"], "note": "", "pin": None}})
        f = scheduler.Farm(tmp, log=lambda _: None)
        f.expire()
        assert f.queue["j1-0"]["state"] == "leased"


def test_settled_jobs_go_to_the_archive():
    def record(state, ended=None, **more):
        return {"job": dict(JOB), "name": "a", "state": state, "worker": None, "heard": 0,
                "lost": 0, "had": [], "note": "", "pin": None,
                **({"ended": ended} if ended else {}), **more}

    with tempfile.TemporaryDirectory() as tmp:
        now = time.time()
        old = now - 2 * scheduler.SETTLE
        jobs = {"old-0": record("done", old), "old-1": record("failed", old, note="cancelled"),
                "new-0": record("done", now), "wait-0": record("queued")}
        wire.write_json(os.path.join(tmp, "queue.json"), jobs)
        f = scheduler.Farm(tmp, log=lambda _: None)
        f.save_queue(at_once=True)
        live = wire.read_json(os.path.join(tmp, "queue.json"))
        assert sorted(live) == ["new-0", "wait-0"]
        archive = os.path.join(tmp, wire.ARCHIVE)
        size = os.path.getsize(archive)
        assert [i for i, _, _ in wire.read_archive(tmp)] == ["old-0", "old-1"]
        assert sorted(wire.read_queue(tmp)) == sorted(jobs)
        f.save_queue(at_once=True)
        assert os.path.getsize(archive) == size, "said once"
        # One of the archive that is queued again is in queue.json, whose word counts.
        f.queue["old-1"].update(state="queued", note="")
        f.save_queue(at_once=True)
        assert wire.read_queue(tmp)["old-1"]["state"] == "queued"
        f.queue["old-1"].update(state="done", ended=int(old))
        f.save_queue(at_once=True)
        assert wire.read_queue(tmp)["old-1"]["state"] == "done"
        # A stop in the middle of a line loses nothing, and the next line stands alone.
        with open(archive, "ab") as out:
            out.write(b"old-9\t{\"job\"")
        g = scheduler.Farm(tmp, log=lambda _: None)
        assert sorted(g.queue) == sorted(jobs) and g.queue["old-1"]["state"] == "done"
        g.queue["new-0"]["ended"] = int(old)
        g.save_queue(at_once=True)
        assert "new-0" in [i for i, _, _ in wire.read_archive(tmp)]
        assert sorted(wire.read_queue(tmp)) == sorted(jobs)


def test_changes_to_the_queue_wait():
    with tempfile.TemporaryDirectory() as tmp:
        f = scheduler.Farm(tmp, log=lambda _: None)
        path = os.path.join(tmp, "queue.json")
        scheduler.QUEUE_WAIT = 1000
        try:
            f.saved = time.time()
            f.queue["a-0"] = {"job": dict(JOB), "state": "queued"}
            f.save_queue()
            f.flush_queue()
            assert not os.path.exists(path)
            f.saved = time.time() - 2000
            f.flush_queue()
            assert list(wire.read_json(path)) == ["a-0"]
            f.queue["a-1"] = {"job": dict(JOB), "state": "queued"}
            f.save_queue(at_once=True)
            assert len(wire.read_json(path)) == 2
        finally:
            scheduler.QUEUE_WAIT = 0


def test_a_worker_back_after_a_gap_keeps_its_flights():
    """After a gap longer than the lease, with the scheduler started again or not."""
    def poll(f):
        return f.poll("w", {"running": ["j1-0"], "free": 0})["cancel"]

    for restart in (False, True):
        with tempfile.TemporaryDirectory() as tmp:
            wire.write_json(os.path.join(tmp, "queue.json"), {"j1-0": {
                "job": dict(JOB), "name": "a", "state": "leased", "worker": "w", "heard": 0,
                "lost": 0, "had": ["w"], "note": "", "pin": None}})
            f = scheduler.Farm(tmp, log=lambda _: None)
            if restart:
                f.save_queue(at_once=True)
                f = scheduler.Farm(tmp, log=lambda _: None)
            f.expire(time.time() + scheduler.LEASE + 1)
            assert f.queue["j1-0"]["state"] == "queued" and f.queue["j1-0"]["lost"] == 1
            assert poll(f) == []
            r = f.queue["j1-0"]
            assert (r["state"], r["worker"], r["lost"], r["note"]) == ("leased", "w", 0, "")
            # Not when another has it since, or it was called off.
            r.update(worker="x", had=["w", "x"], heard=time.time())
            assert poll(f) == ["j1-0"]
            r.update(state="queued", worker=None, note="cancelled")
            assert poll(f) == ["j1-0"]


def test_a_windowless_worker_gives_its_runner_a_console():
    with tempfile.TemporaryDirectory() as tmp:
        windowless = os.path.join(tmp, "pythonw.exe")
        assert worker.with_console([windowless, "x"]) == [windowless, "x"], "no python.exe"
        open(os.path.join(tmp, "python.exe"), "w").close()
        assert worker.with_console([windowless, "x"]) == [os.path.join(tmp, "python.exe"), "x"]
        assert worker.with_console([os.path.join(tmp, "python3"), "x"])[0].endswith("python3")


def test_cut_line():
    """Half a download, then the line breaks and the cache is tidied: only the rest is
    fetched the next time."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        game = wire.Store(os.path.join(r.state, "store")).add(
            {f"dedi/data/{i}": b"file %d" % i for i in range(5)})
        asked, real = [], w.scheduler.ask
        cut = [True]

        def ask(method, path, body=b"", **more):
            if path == "/v1/blobs":
                want = json.loads(body)["want"]
                if cut[0] and asked:
                    raise ConnectionResetError("cut")
                asked.append(want)
            return real(method, path, body, **more)

        w.scheduler.ask = ask
        keep, wire.BATCH_FILES = wire.BATCH_FILES, 1
        once, worker.AT_ONCE = worker.AT_ONCE, 1
        try:
            assert raises_os(w.fetch, game)
            came = len(asked)
            assert came == 1
            w.tidy()
            cut[0] = False
            files = w.fetch(game)
        finally:
            wire.BATCH_FILES, worker.AT_ONCE = keep, once
        wanted = [one for batch in asked for one in batch]
        assert len(wanted) == len(set(wanted)) == len({one for one, _ in files.values()})
        assert not glob.glob(w.path("cache", "bundles", "*.partial"))


def test_review_231():
    """What the review of the pull request found."""
    with tempfile.TemporaryDirectory() as tmp:
        wire.write_json(os.path.join(tmp, "machines.json"),
                        {"old": {"paired": 5, "qualified": {"1": {"when": 1}}}})
        f = scheduler.Farm(tmp, log=lambda _: None)
        assert "1" in f.trusted("old"), "trust from before it had files of its own"
        # What qualify writes is not lost by the scheduler's own writing.
        wire.write_json(wire.trust_path(tmp, "old", "4"), {"good": True, "paired": 5})
        f.save_machines()
        said = wire.read_json(os.path.join(tmp, "machines.json"))["old"]["qualified"]
        assert sorted(said) == ["1", "4"]
        wire.write_json(wire.trust_path(tmp, "old", "4"), {"good": False, "paired": 5})
        assert sorted(f.trusted("old")) == ["1"]
        f.machines["old"]["paired"] = 6         # another machine under the same name
        assert f.trusted("old") == {}

        # A pair waits for its machine only while that is heard from.
        f = scheduler.Farm(tmp, log=lambda _: None)
        for ident in ("p-0", "p-1"):
            f.queue[ident] = {"job": {**JOB, "id": ident}, "name": ident, "state": "queued",
                              "worker": None, "heard": 0, "lost": 0, "had": [], "note": "",
                              "owner": "o", "priority": 0, "group": "g", "pin": None}
        now = f.started
        assert [j["id"] for j in f.poll("a", {"free": 1, "running": []}, now)["jobs"]] == ["p-0"]
        assert f.poll("b", {"free": 1, "running": []}, now + 1)["jobs"] == []
        later = now + scheduler.LEASE + 5
        got = [j["id"] for j in f.poll("b", {"free": 2, "running": []}, later)["jobs"]]
        assert got == ["p-0", "p-1"], got

        # Writers of one file do not share a staging file.
        path = os.path.join(tmp, "one.json")
        failed = []

        def write():
            try:
                for _ in range(40):
                    wire.write_json(path, {"x": 1})
            except OSError as error:
                failed.append(error)

        writers = [threading.Thread(target=write) for _ in range(6)]
        for t in writers:
            t.start()
        for t in writers:
            t.join()
        assert not failed and wire.read_json(path) == {"x": 1}, failed

        with_third = {"steps": [{"do": "join Gamma"}]}
        assert wire.needs_third(with_third)
        assert not wire.needs_third({"steps": [{"do": "leave Beta"}, {"do": "join Gamma"}]})
        words = ["1:ffa3:ours"]
        assert farm.make_jobs("t", words, tmp, {"programs": "a" * 64,
                              "tools": "b" * 64, "game": "c" * 64}, "x")[0]["third"] is True


def test_two_uploads_two_folders():
    with Round() as r:
        out = r.submit({})
        r.join()
        r.farm.poll("kitchen", {"free": 1, "running": []})
        packed = os.path.join(r.tmp, "run.zip")
        with zipfile.ZipFile(packed, "w") as z:
            z.writestr("run.json", "{}")
        real = os.mkdir

        def mkdir(path, *a):        # somebody else takes the name just before us
            if os.path.basename(path) == "t0":
                os.mkdir = real
                real(path)
            real(path, *a)

        os.mkdir = mkdir
        try:
            said = r.farm.result("kitchen", "t-0", 1, packed)
        finally:
            os.mkdir = real
        assert said == {"folder": "t0-r2"} and os.path.exists(
            os.path.join(out, "t0-r2", "run.json")), said


def test_a_large_recording_comes_in_parts():
    was = worker.PART
    worker.PART = 1000
    try:
        with Round() as r:
            out = r.submit({})
            folder, _ = r.join()
            w = worker.Worker(folder)
            w.scheduler.ask("POST", "/v1/poll", wire.canonical({"free": 1, "running": []}))
            packed = pathlib.Path(r.tmp, "run.zip")
            with zipfile.ZipFile(packed, "w") as z:
                z.writestr("run.json", "{}")
                z.writestr("big.bin", random.Random(1).randbytes(4500))
            # half of it is there already, as after a connection that broke
            half = pathlib.Path(r.tmp, "half")
            half.write_bytes(packed.read_bytes()[:1000])
            total = packed.stat().st_size
            w.scheduler.ask("POST", f"/v1/part/t-0/1/0-{total}", half)
            w.send("t-0", 1, packed)
            with open(os.path.join(out, "t0", "big.bin"), "rb") as f:
                with zipfile.ZipFile(packed) as z:
                    assert f.read() == z.read("big.bin")
            assert not [n for n in os.listdir(r.farm.path("tmp")) if n.startswith("part-")]
    finally:
        worker.PART = was


def test_large_server_telemetry_stays_on_the_machine():
    was = worker.HELD
    worker.HELD = 100
    try:
        with Round() as r:
            folder, _ = r.join()
            w = worker.Worker(folder)
            out = os.path.join(folder, "results", "t-0", "try1")
            os.makedirs(out)
            for name, size in (("telemetry-server-0.jsonl.zst", 101), ("server.log", 500)):
                with open(os.path.join(out, name), "wb") as f:
                    f.write(b"x" * size)
            assert w.hold(out) == {"telemetry-server-0.jsonl.zst": 101}
            assert sorted(os.listdir(out)) == ["TELEMETRY-HELD.txt", "server.log"]
            kept = os.path.join(folder, "held", "t-0", "try1-telemetry-server-0.jsonl.zst")
            assert os.path.getsize(kept) == 101
    finally:
        worker.HELD = was


def test_a_large_upload_hears_that_it_is_not_wanted():
    with Round() as r:
        r.submit({})
        folder, _ = r.join()
        w = worker.Worker(folder)
        w.scheduler.ask("POST", "/v1/poll", wire.canonical({"free": 1, "running": []}))
        packed = pathlib.Path(r.tmp, "run.zip")
        packed.write_bytes(random.Random(2).randbytes(20 << 20))
        r.farm.queue["t-0"]["note"] = "cancelled"
        try:
            w.scheduler.ask("POST", "/v1/result/t-0/1", packed)
            raise AssertionError("taken")
        except urllib.error.HTTPError as error:
            assert error.code == 404, error.code


def test_a_kept_recording_does_not_stop_the_machine():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        for name in ("t-0", "t-1"):
            os.makedirs(os.path.join(folder, "results", name))
            with open(os.path.join(folder, "results", name, "try1.zip"), "wb") as f:
                f.write(b"x" * 2_000_000)
        assert w.waiting_mb() == 4
        open(os.path.join(folder, "results", "t-0", "refused.json"), "w").close()
        assert w.waiting_mb() == 2


def test_a_large_recording_nobody_wants_holds_up_no_other():
    with Round() as r:
        out = r.submit({}, {"scene": "arcs"})
        folder, _ = r.join()
        w = worker.Worker(folder)
        w.scheduler.ask("POST", "/v1/poll", wire.canonical({"free": 2, "running": []}))
        for ident, size in (("t-0", 20 << 20), ("t-1", 100)):
            os.makedirs(w.path("results", ident))
            with zipfile.ZipFile(w.path("results", ident, "try1.zip"), "w") as z:
                z.writestr("run.json", "{}")
                z.writestr("big.bin", random.Random(size).randbytes(size))
            wire.write_json(w.path("results", ident, "pending.json"),
                            {"rc": 0, "note": "", "tries": [1]})
        assert w.pending() == ["t-1", "t-0"]
        r.farm.queue["t-0"]["note"] = "cancelled"
        w.deliver()
        assert os.path.exists(w.path("results", "t-0", "refused.json"))
        assert os.path.exists(w.path("results", "t-0", "try1.zip")) and not w.pending()
        assert os.path.exists(os.path.join(out, "t1", "run.json"))


def test_the_board_is_told_where_a_job_stands():
    with Round() as r:
        r.submit({})
        folder, _ = r.join()
        w = worker.Worker(folder)

        def poll(stage):
            w.scheduler.ask("POST", "/v1/poll", wire.canonical(
                {"free": 1, "running": ["t-0"], "stages": {"t-0": stage}}))
            return r.farm.status()["jobs"][0].get("stage")

        w.scheduler.ask("POST", "/v1/poll", wire.canonical({"free": 1, "running": []}))
        assert "stage" not in r.farm.status()["jobs"][0]
        said = {"stage": "sending", "since": 5, "sent": 1, "bytes": 2, "why": "x" * 200}
        assert poll({**said, "more": 1}) == {**said, "why": "x" * 80}
        assert poll({"stage": "lunch"}) is None
        w.stage("t-0", "flying")
        w.stage("t-0", "packing")
        assert w.stages["t-0"]["stage"] == "packing" and w.stages["t-0"]["since"]


def test_parts_survive_what_can_go_wrong():
    was = worker.PART
    worker.PART = 1000
    try:
        with Round() as r:
            out = r.submit({})
            folder, _ = r.join()
            w = worker.Worker(folder)
            w.scheduler.ask("POST", "/v1/poll", wire.canonical({"free": 1, "running": []}))
            packed = pathlib.Path(r.tmp, "run.zip")
            with zipfile.ZipFile(packed, "w", zipfile.ZIP_DEFLATED) as z:
                z.writestr("run.json", "{}")
                z.writestr("zeros.bin", bytes(5_000_000))       # small packed, large not
                z.writestr("noise.bin", random.Random(3).randbytes(2500))
            total, record = packed.stat().st_size, r.farm.queue["t-0"]
            room = r.farm.drive_room
            r.farm.drive_room = lambda extra=(): {"free gb": 25.004, "drive": "x",
                                                   "state": "warn"}
            try:        # no room to unpack: kept on both sides, asked again later
                w.send("t-0", 1, packed)
                raise AssertionError("taken")
            except OSError as error:
                assert "cannot take it now" in str(error), error
            said = json.loads(w.scheduler.ask("POST", "/v1/whole/t-0/1", wire.canonical(
                {"sha": wire.sha_file(packed)})))
            assert said["again"], "an older worker must not take it for done"
            r.farm.drive_room = room
            assert any(n.startswith("part-") for n in os.listdir(r.farm.path("tmp")))
            w.send("t-0", 1, packed)        # and then goes, with nothing sent again
            assert os.path.exists(os.path.join(out, "t0", "zeros.bin"))
            # the answer got lost: the same is said again, and nothing is unpacked twice
            said = json.loads(w.scheduler.ask("POST", "/v1/whole/t-0/1", wire.canonical(
                {"sha": wire.sha_file(packed)})))
            assert said == {"folder": "t0"} and os.listdir(out) == ["t0"], (said, record)
            # called off between the last part and the whole: the parts go
            w.scheduler.ask("POST", f"/v1/part/t-0/2/0-{total}",
                            worker.Slice(packed, 0, 1000))
            record["note"] = "cancelled"
            try:
                w.scheduler.ask("POST", "/v1/whole/t-0/2", wire.canonical({"sha": "0"}))
                raise AssertionError("taken")
            except urllib.error.HTTPError as error:
                assert error.code == 404
            assert not [n for n in os.listdir(r.farm.path("tmp")) if n.startswith("part-")]
    finally:
        worker.PART = was


def test_a_second_packing_knows_the_held_telemetry():
    was = worker.HELD
    worker.HELD = 100
    try:
        with tempfile.TemporaryDirectory() as tmp:
            w = worker.Worker.__new__(worker.Worker)
            w.folder = tmp
            out = os.path.join(tmp, "results", "j", "try1")
            os.makedirs(out)
            with open(os.path.join(out, "telemetry-server-0.jsonl.zst"), "wb") as f:
                f.write(b"x" * 101)
            first = w.hold(out)
            assert first == w.hold(out) == {"telemetry-server-0.jsonl.zst": 101}
    finally:
        worker.HELD = was


def test_what_could_not_be_set_aside_is_not_cleared():
    with Round() as r:
        r.submit({})
        folder, _ = r.join()
        w = worker.Worker(folder)

        def pack(out, began, *_, **__):
            raise OSError("disk full")

        w.pack, w.set_aside = pack, lambda *_: False
        w.once()
        flight = w.running["t-0"]["thread"]
        flight.join(120)
        assert not flight.is_alive(), "the flight is not over yet"
        w.deliver()
        assert os.path.isdir(w.path("results", "t-0", "try1"))
        assert os.path.exists(w.path("results", "t-0", "refused.json"))


def test_a_recording_not_taken_is_said_once():
    with Round() as r:
        r.submit({})
        r.farm.take_in()
        said = []
        r.farm.log = said.append
        r.farm.turn_down("t-0", "too large")
        r.farm.turn_down("t-0", "too large")
        assert len(said) == 1 and said[0].startswith("ALARM"), said
        assert any("too large" in s["why"] for s in r.farm.status()["stuck"])


def test_unsigned_errors_say_nothing():
    """An error anybody could have sent does not make a worker drop a recording."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        r.submit({})
        w.once()
        flight = w.running["t-0"]["thread"]
        flight.join(120)
        assert not flight.is_alive(), "the flight is not over yet"
        real = scheduler.Handler.reply

        def forged(self, status, body=b"", sign=None):
            if self.path.startswith("/v1/result/"):
                return real(self, 404)
            return real(self, status, body, sign)

        scheduler.Handler.reply = forged
        try:
            w.deliver()
        finally:
            scheduler.Handler.reply = real
        assert w.pending() == ["t-0"]
        w.deliver()
        assert w.pending() == [] and r.queue()["t-0"]["state"] == "done"


def test_pack_failed_is_not_done():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)

        def pack(out, began, *_, **__):
            raise OSError("disk full")

        w.pack = pack
        r.submit({})
        w.once()
        flight = w.running["t-0"]["thread"]
        flight.join(120)
        assert not flight.is_alive(), "the flight is not over yet"
        said = wire.read_json(w.path("results", "t-0", "pending.json"))
        assert said["rc"] is None and not said["tries"] and "disk full" in said["note"], said
        # what was flown is kept, where handing over does not clear it away
        w.deliver()
        kept = os.listdir(w.path("held"))
        assert any(n.startswith("t-0-try1-") for n in kept), kept


def test_the_note_is_written_when_there_is_room_again():
    was = wire.write_json
    fails = [2]

    def full(path, value):
        if path.endswith("pending.json") and fails[0]:
            fails[0] -= 1
            raise OSError("disk full")
        was(path, value)

    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        r.submit({})
        worker.wire.write_json = full
        try:
            w.once()
            flight = w.running["t-0"]["thread"]
            flight.join(120)
            assert not flight.is_alive(), "the flight is not over yet"
        finally:
            worker.wire.write_json = was
        said = wire.read_json(w.path("results", "t-0", "pending.json"))
        assert not fails[0] and said["tries"] == [1], (fails, said)


def test_this_pc_is_no_newcomer():
    with tempfile.TemporaryDirectory() as tmp:
        state = os.path.join(tmp, "s")
        wire.write_json(os.path.join(state, "machines.json"), {"this-pc": {"paired": 1}})
        farm.local(state, os.path.join(tmp, "w"), "127.0.0.1", 22190)
        f = scheduler.Farm(state, log=lambda _: None)
        assert f.may_take("this-pc", {"job": {**JOB, "draw": True}, "pin": None})


def test_linux_script():
    """tools/farm/linux.sh against a docker and a curl that stand in for the real ones."""
    if not sys.platform.startswith("linux") or os.getuid() == 0:
        # As root, say in "unshare -r", it refuses: that is tested, the rest is not.
        if sys.platform.startswith("linux"):
            done = subprocess.run(["bash", os.path.join(ROOT, "tools", "farm", "linux.sh"),
                                   "start"], capture_output=True, text=True)
            assert done.returncode and "not as root" in done.stderr, done.stderr
        return
    linux_round()


def linux_round():
    script = os.path.join(ROOT, "tools", "farm", "linux.sh")
    with tempfile.TemporaryDirectory() as tmp:
        state, fakes = os.path.join(tmp, "state"), os.path.join(tmp, "bin")
        farm_dir, log = os.path.join(tmp, "openbc-farm"), os.path.join(tmp, "docker.log")
        os.makedirs(os.path.join(state, "boot"))
        os.makedirs(fakes)
        with zipfile.ZipFile(os.path.join(state, "boot", "python.zip"), "w") as z:
            z.writestr("python.exe", "x")
        kit = farm.make_kit(state, "box", "127.0.0.1", 22190, 1, tmp, server=True)
        archive = os.path.join(tmp, "proton.tar.gz")
        with tarfile.open(archive, "w:gz") as t:
            member = tarfile.TarInfo("P-x86_64/proton")
            t.addfile(member)
        fake = {"docker": """#!/bin/sh
printf '%s\\n' "$*" >> "$LOG"
case "$*" in
  "image inspect"*) echo image@sha256:abc ;;
  "inspect --type container"*) [ -n "$MOUNTS" ] || exit 1; printf '%s\\n' "$MOUNTS" ;;
  *"cmd.exe /c ver"*) mkdir -p "$D/data/pfx/pfx"; printf 'WINE\\n' > "$D/data/pfx/pfx/user.reg" ;;
  *" join --dir"*) : > "$D/data/w/worker.key" ;;
esac
""", "curl": """#!/bin/sh
while [ $# -gt 1 ]; do [ "$1" = -o ] && out=$2; shift; done
case "$1" in
  */boot/*) cp "$BOOT/${1##*/}" "$out" ;;
  *) cp "$ARCHIVE" "$out" ;;
esac
"""}
        for name, text in fake.items():
            path = os.path.join(fakes, name)
            with open(path, "w", newline="\n") as f:
                f.write(text)
            os.chmod(path, 0o755)
        env = {**os.environ, "PATH": fakes + os.pathsep + os.environ["PATH"], "LOG": log,
               "D": farm_dir, "BOOT": os.path.join(state, "boot"), "ARCHIVE": archive,
               "OPENBC_FARM_DIR": farm_dir, "OPENBC_PROTON": "P",
               "OPENBC_PROTON_SHA": wire.sha_file(archive), "OPENBC_STOP_WAIT": "1"}

        def run(*args, good=True, **more):
            done = subprocess.run(["bash", script, *args], env={**env, **more},
                                  capture_output=True, text=True, timeout=60)
            assert (done.returncode == 0) == good, (args, done.stdout, done.stderr)
            return done

        run("start", good=False)
        os.makedirs(farm_dir)
        with open(os.path.join(farm_dir, "mine"), "w") as f:
            f.write("somebody's")
        assert "not the farm's" in run("install", kit, good=False).stderr
        assert os.listdir(farm_dir) == ["mine"]
        os.remove(os.path.join(farm_dir, "mine"))
        run("install", kit)
        with open(os.path.join(farm_dir, "data", "pfx", "pfx", "user.reg")) as f:
            reg = f.read()
        assert '[Software\\\\Wine\\\\Drivers]\n"Graphics"="null"' in reg, reg
        with open(log) as f:
            calls = f.read().splitlines()
        started = [c for c in calls if c.startswith("run -d")]
        assert len(started) == 1 and "--cap-drop ALL" in started[0] and "unless-stopped" \
            in started[0] and started[0].endswith("work --dir Z:\\farm\\w"), calls
        run("install", kit)                     # again: nothing is joined twice
        with open(log) as f:
            assert sum(" join --dir" in c for c in f) == 1
        with open(log) as f:
            rms = f.read().count("\nrm ")
        for what in (("start",), ("install", kit), ("remove",), ("stop",)):
            assert "does not use" in run(*what, good=False,
                                         MOUNTS="/home/other:/data;").stderr, what
        with open(log) as f:
            assert f.read().count("\nrm ") == rms
        os.remove(log)
        run("stop", MOUNTS=farm_dir + "/data:/farm;/x:/proton;")
        with open(log) as f:        # before the stop file can end the worker
            assert [c for c in f if not c.startswith(("info", "inspect"))][0].startswith(
                "update --restart no")
        run("remove")
        assert not os.path.exists(farm_dir)
        os.makedirs(os.path.join(farm_dir, "precious"))
        run("remove", good=False)               # not a folder of ours
        assert os.path.exists(os.path.join(farm_dir, "precious"))
        shutil.rmtree(farm_dir)
        with open(os.path.join(state, "boot", "farm.zip"), "ab") as f:
            f.write(b"not what was promised")
        assert "farm.zip" in run("install", kit, good=False).stderr


def test_server_kit_only_joins():
    """The .cmd of a server kit starts no worker: the one that installs is not the one
    that flies."""
    if os.name != "nt":
        return
    with tempfile.TemporaryDirectory() as tmp:
        os.makedirs(os.path.join(tmp, "boot"))
        with open(os.path.join(tmp, "boot", "python.zip"), "wb") as f:
            f.write(b"x")
        kit = farm.make_kit(tmp, "box", "127.0.0.1", 22190, 1, tmp, server=True)
        os.makedirs(os.path.join(tmp, "openbc-farm"))
        open(os.path.join(tmp, "openbc-farm", "worker.key"), "w").close()
        done = subprocess.run(["cmd", "/c", kit], stdin=subprocess.DEVNULL,
                              capture_output=True, timeout=30)
        assert done.returncode == 0 and not done.stdout.strip(), done


def test_drawn_needs_a_desktop():
    with Round() as r:
        folder, _ = r.join()
        r.submit({"draw": True})
        w = worker.Worker(folder)
        w.config["drawn"] = 1
        real = worker.can_draw_now
        worker.can_draw_now = lambda: False
        try:
            w.once()
            assert r.queue()["t-0"]["state"] == "queued"
        finally:
            worker.can_draw_now = real
        if worker.can_draw_now():
            assert r.until(w, lambda q: q["t-0"]["state"] == "done")
        power, worker.on_battery = worker.on_battery, lambda: True
        try:
            assert w.paused() == "on battery"      # with no idle pause at all
        finally:
            worker.on_battery = power


def test_review_231_again():
    with tempfile.TemporaryDirectory() as tmp:
        f = scheduler.Farm(tmp, log=lambda _: None)
        # A pairing that ran out, removed by another thread between the look and the deed.
        old = os.path.join(tmp, "pending", "k.json")
        wire.write_json(old, {"name": "a", "once": "0", "expires": 0})
        real = os.remove

        def gone(path):
            real(path)
            real(path)

        os.remove = gone
        try:
            assert f.pending() == {}
        finally:
            os.remove = real

        # A lease that ran out while the worker still has the job: not given to it again.
        f.queue["j1-0"] = {"job": dict(JOB), "name": "a", "state": "queued", "worker": None,
                           "heard": 0, "lost": 1, "had": ["w"], "note": "", "pin": None}
        said = {"free": 1, "running": ["j1-0"], "fields": wire.FIELDS}
        answer = f.poll("w", said)
        assert answer == {"jobs": [], "cancel": ["j1-0"]}, answer
        assert [j["id"] for j in f.poll("w", {**said, "running": []})["jobs"]] == ["j1-0"]

        # Many register the same bundle at once.
        store, failed, marks = wire.Store(os.path.join(tmp, "s")), [], []
        files = {f"f{i}": b"x%d" % i for i in range(20)}

        def add():
            try:
                marks.append(store.add(files))
            except OSError as error:
                failed.append(error)

        for _ in range(10):
            shutil.rmtree(store.root, ignore_errors=True)
            writers = [threading.Thread(target=add) for _ in range(8)]
            for t in writers:
                t.start()
            for t in writers:
                t.join()
        assert not failed and len(set(marks)) == 1, failed


def test_unfit_offers_nothing():
    with Round() as r:
        folder, _ = r.join()
        r.submit({})
        w = worker.Worker(folder)
        links, tree = worker.links_work, worker.Tree

        class NoJobObject:      # the real one would take this test into itself
            def add(self):
                pass

        def once():
            open(w.path("stop"), "w").close()
            return worker.Worker.once(w)

        worker.links_work, worker.Tree, w.once = lambda folder: False, NoJobObject, once
        try:
            w.work()
        finally:
            worker.links_work, worker.Tree = links, tree
        assert "hard links" in w.paused()
        assert r.queue()["t-0"]["state"] == "queued" and not w.running


def test_forgotten_is_not_listed():
    with tempfile.TemporaryDirectory() as tmp:
        wire.write_json(os.path.join(tmp, "machines.json"),
                        {"gone": {"paired": 1}, "here": {"paired": 1}})
        f = scheduler.Farm(tmp, log=lambda _: None)
        open(f.path("keys", "here.key"), "w").close()
        f.tick()
        assert list(wire.read_json(f.path("machines.json"))) == ["here"]


def test_review_231_c():
    with tempfile.TemporaryDirectory() as tmp:
        f = scheduler.Farm(tmp, log=lambda _: None)
        inbox = os.path.join(tmp, "inbox")
        bad = ['[{"job": null}]', '[{"job": {"id": "a"}}]', '[null]', '5', '{',
               json.dumps([{"job": JOB, "name": "n", "out": "o", "priority": "9"}])]
        for i, text in enumerate(bad):
            with open(os.path.join(inbox, f"b{i}.json"), "w") as out:
                out.write(text)
        f.tick()
        assert not f.queue and sorted(os.listdir(inbox)) == \
            [f"b{i}.json.bad" for i in range(len(bad))], os.listdir(inbox)

        # A late failure does not end the lease another machine has; a late success does.
        f.add({"job": dict(JOB), "name": "a", "out": tmp, "pin": None})
        record = f.queue["j1-0"]
        record.update(state="leased", worker="b", had=["a", "b"], heard=7)
        assert f.done("a", "j1-0", {"rc": 1}) == {} and record["state"] == "leased"
        assert f.done("a", "j1-0", {"rc": 0}) == {} and record["state"] == "done"

        # One machine however its name is spelled.
        with open(f.path("keys", "kitchen.key"), "w") as out:
            out.write("00" * 32)
        assert f.key("kitchen") and not f.key("KITCHEN")
        assert raises(farm.make_kit, tmp, "Kitchen", "127.0.0.1", 22190, 1, tmp)


def test_damaged_list_and_shared_room():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        game = r.marks["game"]
        files = w.fetch(game)
        with open(w.store.bundle_path(game), "wb") as f:
            f.write(b'{"files": {"half')
        w.tidy(keep=0)
        with open(w.store.bundle_path(game), "wb") as f:
            f.write(b"{")
        assert w.fetch(game) == files

        said = []
        w.scheduler.ask = lambda method, path, body=b"", **more: said.append(
            json.loads(body)) or b'{"jobs": [], "cancel": []}'
        w.config.update(slots=worker.MOST, drawn=2)
        real, worker.can_draw_now = worker.can_draw_now, lambda: True
        try:
            w.once()
        finally:
            worker.can_draw_now = real
        assert said[-1]["free"] + said[-1]["free drawn"] == worker.MOST, said[-1]


def test_drawn_games_are_counted():
    """beside.json's "games" holds the games drawn at once, not the flights."""
    with Round() as r:
        r.join()
        job = {**JOB, "draw": True, "server": "stock", "other": "client"}
        r.farm.queue["a"] = {"state": "leased", "worker": "kitchen", "job": job}
        wire.write_json(os.path.join(r.state, "beside.json"), {"kitchen": {"games": 5}})
        assert r.farm.drawn_games({"job": job, "third": True}) == 4
        assert r.farm.room("kitchen", {**job, "server": "ours"})[0]          # 3 + 2
        assert not r.farm.room("kitchen", job)[0]                             # 3 + 3
        assert r.farm.room("kitchen", {**job, "draw": False})[0]
        world = {**job, "runner": "world", "draw": False, "other": "bot"}
        assert r.farm.drawn_games({"job": world}) == 3                        # stock server
        assert r.farm.drawn_games({"job": {**world, "server": "ours"}}) == 2
        assert not r.farm.room("kitchen", world)[0]                           # 3 + 3


def test_sped_fights_stay_within_the_judged_number():
    """A sped-up job waits rather than fly beside more than the machine was judged with."""
    with Round() as r:
        r.join()
        job = {**JOB, "draw": False, "speed": 4}
        wire.write_json(wire.trust_path(r.state, "kitchen", "4"),
                        {"good": True, "game": job["game"], "at once": 2})
        r.farm.trusted = lambda worker: {"4": {"game": job["game"], "at once": 2}}
        r.farm.queue["a"] = {"state": "leased", "worker": "kitchen", "job": job}
        assert r.farm.room("kitchen", job) == (True, True)
        r.farm.queue["b"] = {"state": "leased", "worker": "kitchen", "job": job}
        assert not r.farm.room("kitchen", job)[0]
        assert not r.farm.room("kitchen", {**job, "speed": 1})[0]   # it would crowd them
        assert r.farm.room("kitchen", job, pinned=True)[0]
        del r.farm.queue["b"]
        r.farm.queue["c"] = {"state": "leased", "worker": "kitchen",
                             "job": {**JOB, "runner": "campaign", "draw": False, "speed": 1}}
        r.farm.queue.pop("a")
        r.farm.queue["a"] = {"state": "leased", "worker": "kitchen", "job": job}
        assert r.farm.room("kitchen", job)[0], "a campaign session takes none of the judged"
        # nor does the number judged for its speed hold the others back
        r.farm.trusted = lambda worker: {"4": {"game": job["game"], "at once": 4},
                                         "1": {"game": job["game"], "at once": 2}}
        assert r.farm.room("kitchen", job)[0]


def test_modded_jobs_stay_apart():
    """A modded job goes only to a machine that holds the mod, into folders of its own,
    and its runner is told; the others say why it waits."""
    with Round() as r:
        folder, _ = r.join()
        r.farm.machines["kitchen"].update(heard=time.time(), info={})
        r.submit({}, {"scene": "arcs"})
        r.farm.take_in()
        for each in r.farm.queue.values():
            each["job"]["mod"] = "bcr-1.2.3"
        record = next(iter(r.farm.queue.values()))
        assert "does not hold the mod bcr-1.2.3" in r.farm.stuck(record)
        assert r.farm.next_for("kitchen") is None
        r.farm.machines["kitchen"]["mods"] = ["bcr-1.2.3"]
        assert not r.farm.stuck(record)
        assert r.farm.next_for("kitchen")["job"]["mod"] == "bcr-1.2.3"
        assert wire.check_job(dict(record["job"]))
        assert wire.for_worker(record["job"], [x for x in wire.FIELDS if x != "mod"]) is None
        w = worker.Worker(folder)
        assert w.environment(record["job"])["OPENBC_MOD"] == "bcr-1.2.3"
        assert w.lab_folder(40, "bcr-1.2.3") != w.lab_folder(40)


def test_telemetry_whoever_submits():
    """The worker switches telemetry on for a flight's programs: in a folder of their own,
    so that the same programs still fly untold where that is asked for."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        scene = {"runner": "scene", "mod": ""}

        def told(files, **job):
            mark = w.store.add(files)
            job = dict(scene, programs=mark, **job)
            plain = os.path.join(folder, "programs", mark[:16])
            wire.place(w.store, wire.manifest(open(w.store.bundle_path(mark), "rb").read(),
                                              mark), plain)
            w.fetch = lambda m: wire.manifest(open(w.store.bundle_path(m), "rb").read(), m)
            got = w.telling(job, plain)
            assert not os.path.exists(os.path.join(plain, "data", "telemetry.on")) \
                or "data/telemetry.on" in files
            return got != plain, os.path.exists(os.path.join(got, "data", "telemetry.on"))

        can = {"openbc-server.exe": b"... --telemetry-tag ..."}
        assert told(can) == (True, True)
        assert told(can) == (True, True), "once more"
        assert told(can, mod="bcr-1.2.3") == (False, False)
        assert told(can, runner="check") == (False, False)
        assert told({**can, "data/telemetry.off": b""}) == (False, False)
        assert told({**can, "data/telemetry.on": b""}) == (False, True)
        assert told({"openbc-server.exe": b"older"}) == (False, False)


def test_one_port_check_beside_an_ordinary_fight():
    """A join or host check is weighed against what flies, fights without a mark too."""
    with Round() as r:
        r.join()
        check = {**JOB, "runner": "check", "mark": "join 2"}
        r.farm.queue["a"] = {"state": "leased", "worker": "kitchen", "job": {**JOB, "mark": ""}}
        assert r.farm.room("kitchen", check)[0]
        r.farm.queue["b"] = {"state": "leased", "worker": "kitchen", "job": check}
        assert not r.farm.room("kitchen", check)[0]


def test_a_job_a_rule_fails_on_is_passed_over():
    """It waits and is said once, with an alarm; the others are handed out."""
    said = []
    with Round() as r:
        r.join()
        r.farm.machines["kitchen"].update(heard=time.time(), info={})
        r.farm.log = said.append
        r.submit({}, {"scene": "arcs"})
        r.farm.take_in()
        bad = next(iter(r.farm.queue))
        holds = r.farm.holds
        r.farm.holds = lambda w, job: [][0] if job["id"] == bad else holds(w, job)
        for _ in range(2):
            assert r.farm.next_for("kitchen")["job"]["id"] != bad
        assert len([x for x in said if "passed over" in x]) == 1
        r.farm.watch()
        assert os.path.exists(r.farm.path("ALARM.txt")) and "passed over" in r.farm.alarm
        r.farm.never = lambda *_: [][0]
        assert r.farm.status()["jobs"]


def test_dry_run():
    """The dry run hands out the copy's work, leaves the state alone and names failures."""
    with Round() as r:
        r.join()
        r.farm.machines["kitchen"].update(heard=time.time(), info={})
        r.submit({}, {"scene": "arcs"})
        r.farm.take_in()
        r.farm.save_queue()
        r.farm.save_machines()
        before = wire.read_json(r.farm.path("queue.json"))
        store = os.path.join(r.state, "store")
        found = dryrun.look(r.state, store, scheduler)
        assert not found["errors"] and len(found["picks"]["kitchen"]) == 2, found
        assert wire.read_json(r.farm.path("queue.json")) == before
        # asked as of a day later, nothing handed in today counts any more
        assert not dryrun.look(r.state, store, scheduler, time.time() + 90000)["errors"]
        room = scheduler.Farm.room
        scheduler.Farm.room = lambda *_: [][0]
        try:
            assert dryrun.look(r.state, store, scheduler)["errors"]
        finally:
            scheduler.Farm.room = room


def test_roster_names_may_have_capitals():
    """Players' names are what the check is about, capitals and all; nothing else gets in."""
    assert wire.CHECK.fullmatch("roster names Rook Rook rook")
    assert not wire.CHECK.fullmatch("roster names Ro;ok b c")
    assert not wire.CHECK.fullmatch("Roster")
    assert wire.CHECK.fullmatch("join 1 again after 60")
    assert not wire.CHECK.fullmatch("join 1 after 60")
    assert wire.check_words("join 1 again after 60")[1][-3:] == ["--again", "--again-wait", "60"]
    assert wire.check_words("join 1 again")[1][-1] == "--again"
    # the whole job, as the scheduler and a worker take it
    job = {**JOB, "runner": "check", "scene": "check", "speed": 1, "draw": False, "tap": False,
           "link": {}, "switches": [], "mark": "roster names Rook Rook rook"}
    assert wire.check_job(dict(job))
    assert raises(wire.check_job, {**job, "runner": "scene", "scene": "arcs",
                                   "mark": "Arcs 1 00000000"})
    with Round() as r:
        r.join()
        r.submit({}, {"scene": "arcs"})
        r.farm.take_in()
        record = next(iter(r.farm.queue.values()))
        r.farm.add({**record, "job": {**record["job"], **job, "id": "rooks",
                                      **{k: record["job"][k] for k in ("programs", "tools", "game")}}})
        assert r.farm.queue["rooks"]["state"] == "queued", r.farm.queue["rooks"]["note"]


def test_drawn_evidence_flies_quiet():
    """Marked as evidence, or a renewal's: at most QUIET_BESIDE beside it, both ways."""
    with Round() as r:
        r.join()
        job = {**JOB, "draw": True}
        other = {"state": "leased", "worker": "kitchen", "job": {**JOB, "draw": False}}
        r.farm.queue.update({"a": dict(other), "b": dict(other)})
        assert r.farm.room("kitchen", job, evidence=True) == (True, True)
        r.farm.queue["c"] = dict(other)
        assert not r.farm.room("kitchen", job, evidence=True)[0]
        assert r.farm.room("kitchen", job)[0]
        assert r.farm.room("kitchen", {**job, "draw": False}, evidence=True)[0]
        del r.farm.queue["c"]
        r.farm.queue["b"] = {**other, "job": job, "owner": "renew"}
        assert r.farm.room("kitchen", other["job"])[0]
        r.farm.queue["c"] = dict(other)
        assert not r.farm.room("kitchen", other["job"])[0]


def test_join_again_is_a_check():
    """"join N again": the player comes back in another seat."""
    assert wire.CHECK.fullmatch("join 1 again") and not wire.CHECK.fullmatch("join 1 twice")
    assert wire.check_words("join 1 again") == ("stock_join.py",
                                               ["--mission", "1", "--minimize", "--again"])
    assert wire.check_words("join 2")[1] == ["--mission", "2", "--minimize"]


def test_join_port_restart_and_password_are_checks():
    """The words a join takes besides: only these forms, and only for a worker that knows
    them."""
    check = lambda word: wire.check_words(word)[1]
    assert check("join 1 port 22140")[-2:] == ["--server-port", "22140"]
    assert check("join 2 restart")[-1] == "--restart"
    assert check("join 3 password")[-2:] == ["--password", "right"]
    assert check("join 5 password wrong")[-2:] == ["--password", "wrong"]
    assert check("join 1 port 22199 restart password wrong again after 60") == [
        "--mission", "1", "--minimize", "--server-port", "22199", "--restart",
        "--password", "wrong", "--again", "--again-wait", "60"]
    for word in ("join 1 port 22101", "join 1 port 22121", "join 1 port 22131",
                 "join 1 port 22139", "join 1 port 22200", "join 1 password openbc",
                 "join 1 restart port 22140", "join 1 password right", "join 1 port"):
        assert not wire.CHECK.fullmatch(word), word
    old = {**JOB, "runner": "check", "mark": "join 2 again"}
    assert wire.for_worker(old, wire.FIELDS) is not None
    for mark in ("join 1 port 22140", "join 1 restart", "join 1 password"):
        job = {**JOB, "runner": "check", "mark": mark}
        assert wire.for_worker(job, wire.FIELDS) is None, mark
        assert wire.for_worker(job, wire.FIELDS + [wire.KNOWS_JOIN_MORE]) is not None, mark


def test_door_and_files_are_checks():
    """What the two tools are told, and that nothing else gets through to them."""
    assert wire.check_words("door") == ("stock_door.py", [])
    assert wire.check_words("door quiet 44") == ("stock_door.py", ["--quiet", "44"])
    assert wire.check_words("files app") == ("stock_files.py", ["--change", "app"])
    assert wire.check_words("files multiplayer Cancel") == (
        "stock_files.py", ["--change", "multiplayer", "--answer", "Cancel"])
    for word in ("door quiet 121", "door quiet -1", "files", "files app OK",
                 "files ../app", "files multiplayer maybe"):
        assert not wire.CHECK.fullmatch(word), word


def test_starved_drawn_evidence_goes_first():
    """After STARVED seconds nothing else starts where it waits, whatever the priorities."""
    with Round() as r:
        r.join()
        r.farm.machines["kitchen"].update(heard=time.time(), info={})
        r.submit({}, {"scene": "arcs"})
        r.farm.take_in()
        other, waits = list(r.farm.queue.values())
        waits["job"]["draw"] = True
        waits.update(owner="renew", priority=-10)
        for n in "abc":
            r.farm.queue[n] = {"state": "leased", "worker": "kitchen", "job": {**JOB, "draw": False}}
        r.farm.may_take = lambda *_: True
        assert r.farm.next_for("kitchen") is other
        waits["submitted"] -= scheduler.STARVED + 1
        assert r.farm.next_for("kitchen") is None       # it drains
        del r.farm.queue["c"]
        assert r.farm.next_for("kitchen") is waits


def test_evidence_holds_a_machine_at_its_games_limit():
    """Or a smaller flight refills it every time and the evidence never starts."""
    with tempfile.TemporaryDirectory() as tmp:
        sched = scheduler.Farm(campaign_state(tmp), lambda _: None)
        wire.write_json(sched.path("beside.json"), {"barn": {"games": 2}})
        drawn = {**JOB, "draw": True, "server": "ours"}     # two games
        sched.queue["a"] = {"state": "leased", "worker": "barn", "job": drawn}
        assert sched.room("barn", drawn) == (False, False)
        assert sched.room("barn", drawn, evidence=True) == (False, True)
        # two games at most and a job of three, nothing flying: it holds nothing
        wire.write_json(sched.path("beside.json"), {"barn": {"games": 2}})
        del sched.queue["a"]
        assert sched.drawn_games({"job": drawn, "third": True}) == 3
        assert sched.room("barn", drawn, third=True, evidence=True) == (False, False)


def test_campaign_waits_beside_drawn_evidence():
    """A session is one more beside a flight: none while two already fly beside evidence."""
    with tempfile.TemporaryDirectory() as tmp:
        sched = scheduler.Farm(campaign_state(tmp), lambda _: None)
        said = {"fields": wire.FIELDS, "free": 0, "free campaign": 1, "running": []}
        other = {"state": "leased", "worker": "barn", "heard": 1000, "job": {**JOB, "draw": False}}
        sched.queue["a"] = {**other, "job": {**JOB, "draw": True}, "owner": "renew"}
        sched.queue.update({"b": dict(other), "c": dict(other)})
        ask = lambda: sched.campaign_poll("barn", said, [], 1000)[0]
        assert ask() == []
        del sched.queue["c"]
        assert [x["runner"] for x in ask()] == ["campaign"]


def test_modded_hand_in():
    """--mod and --game: the jobs carry the label and that lab's game, not the stock one."""
    with Round() as r, tempfile.TemporaryDirectory() as lab:
        for game in farm.GAMES:
            os.makedirs(os.path.join(lab, game))
            for name, text in (("stbc.exe", b"MZ modded"), ("options.cfg", b"a=1\n")):
                with open(os.path.join(lab, game, name), "wb") as f:
                    f.write(text)
        records = [{"job": {**JOB}}]
        farm.mark_modded(r.state, records, "bcr-1.2.3", lab)
        assert records[0]["job"]["mod"] == "bcr-1.2.3" and records[0]["job"]["game"] != JOB["game"]
        assert raises(farm.mark_modded, r.state, records, "bcr-1.2.3", None)
        assert raises(farm.mark_modded, r.state, records, "No Capitals", lab)


def test_tidy_keeps_a_mods_game():
    """The files of a mod's lab stay named through a tidy, so they are not fetched anew."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        notes = {}
        for mod, mark in (("", "a" * 64), ("bcr-1.2.3", "b" * 64), ("", "c" * 64)):
            notes[mark] = w.path("cache", "bundles", mark[:16] + ".json")
            wire.write_json(notes[mark], {"files": {}})
            if mark[0] != "c":
                wire.write_json(os.path.join(w.lab_folder(40, mod), "game.id"), mark)
        w.tidy()
        assert [os.path.exists(x) for x in notes.values()] == [True, True, False], notes


def test_seat_drive_floor():
    """A worker takes nothing while a drive of its lab_roots is below its floor."""
    with Round() as r:
        folder, _ = r.join()
        r.submit({}, {"scene": "arcs"})
        w = worker.Worker(folder)
        root = os.path.join(folder, "other-drive")
        w.config.update(lab_roots=[root], min_free_lab_gb=10 ** 9)
        assert "seat drive" in w.paused(), w.paused()      # not made yet: its drive counts
        w.once()
        assert not w.running
        w.config.update(min_free_lab_gb=None, min_free_disk_gb=0)
        assert w.full_seat_drive() is None
        w.config.update(lab_roots=[], min_free_lab_gb=10 ** 9)
        assert w.full_seat_drive() is None
        w.config.update(lab_roots=[root], min_free_lab_gb=0, min_free_disk_gb=10 ** 9)
        assert w.full_seat_drive() is None      # a floor of 0 is not "unsaid"


def test_lab_roots():
    """Seats are shared among the drives, each with its own copy of the game's files to
    link to; a third client's lab is with its seat; starts keep their gap."""
    with Round() as r, tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
        folder, _ = r.join()
        w = worker.Worker(folder)
        w.config.update(lab_roots=[a, b], start_gap=0.3)
        one, two = w.lab(40, r.marks["game"]), w.lab(41, r.marks["game"])
        assert one.startswith(a) and two.startswith(b) and w.home(140) == a
        assert os.listdir(os.path.join(a, "cache", "blobs"))
        assert w.lab(40, r.marks["game"]) == one, "restored from the drive's own files"
        assert w.check() == 0
        stop, began = threading.Event(), time.monotonic()
        for _ in range(3):
            w.space_starts(stop)
        assert time.monotonic() - began >= 0.55
        w.config["lab_roots"] = ["drive"]       # a runner works from another folder
        assert w.home(40) == w.path("drive") and os.path.isabs(w.homes()[1])
        w.config["lab_roots"] = []
        assert w.lab_folder(40) == w.path("labs", "stock-lab40")


def test_caps():
    """A machine asks for more than caps.json allows it and gets what that says."""
    with Round() as r:
        folder, _ = r.join()
        r.submit({"speed": 2}, {"scene": "arcs"}, {"scene": "ram"}, {"scene": "deaths"})
        w = worker.Worker(folder)
        w.config.update(slots=8)
        wire.write_json(os.path.join(r.state, "caps.json"), {"kitchen": {"undrawn": 1}})
        w.once()
        assert len(w.running) == 1, list(w.running)
        for record in w.running.values():
            record["stop"].set()
            flight = record["thread"]
            flight.join(120)
            assert not flight.is_alive(), "the flight is not over yet"


def test_old_helper():
    """A helper from before the service-account fix goes to no Windows machine that joined."""
    with Round() as r:
        for n, text in enumerate((b"MZ old", b"MZ _wcsnicmp")):
            mark = r.farm.store.add({"openbc-clock.dll": text})
            r.farm.machines["attic"] = {"info": {"system": "Windows-2019Server"}}
            assert r.farm.cannot_start("attic", {"programs": mark}) is (n == 0)
            r.farm.machines["attic"] = {"info": {"system": "Linux-6"}}
            assert not r.farm.cannot_start("attic", {"programs": mark})


def test_weighted_seats_and_caps():
    """A fight at speed takes three seats when it starts, not only when it is given; a
    campaign session takes none of caps.json's; bot fights need no helper."""
    seats = worker.Seats(3)
    assert seats.acquire(0, 3) and not seats.acquire(0)
    seats.release(3)
    assert seats.acquire(0) and not seats.acquire(0, 3) and seats.acquire(0)
    small = worker.Seats(2)
    assert small.acquire(0, 3), "alone, or it would never fly"
    with Round() as r:
        folder, _ = r.join()
        r.submit({"speed": 1}, {"scene": "arcs"})
        r.farm.queue["c"] = {"state": "leased", "worker": "kitchen", "heard": time.time(),
                             "worker": "kitchen", "started": 1, "name": "c",
                             "job": {"runner": "campaign", "draw": False, "minutes": 60}}
        wire.write_json(os.path.join(r.state, "caps.json"), {"kitchen": {"undrawn": 1}})
        w = worker.Worker(folder)
        w.config.update(slots=8)
        said = []
        ask = w.scheduler.ask
        w.scheduler.ask = lambda *a, **more: said.append(ask(*a, **more)) or said[-1]
        w.once()
        assert len(w.running) == 1, said
        for record in w.running.values():
            record["stop"].set()
            flight = record["thread"]
            flight.join(120)
            assert not flight.is_alive(), "the flight is not over yet"
        mark = r.farm.store.add({"openbc-clock.dll": b"MZ old"})
        r.farm.machines["attic"] = {"info": {"system": "Windows-2019Server"}}
        assert r.farm.cannot_start("attic", {"programs": mark})
        assert not r.farm.cannot_start("attic", {"programs": mark, "runner": "bots"})


def test_small_machine_flies_fast():
    """One seat, or a cap of one, still takes a fight at speed when nothing else flies."""
    for caps in ({}, {"kitchen": {"undrawn": 1}}):
        with Round() as r:
            folder, _ = r.join()
            r.submit({"speed": 2}, {"speed": 2, "scene": "arcs"})
            wire.write_json(os.path.join(r.state, "caps.json"), caps)
            said = {"fields": wire.FIELDS, "free": 2 if not caps else 8, "running": []}
            first = r.farm.poll("kitchen", said)["jobs"]
            assert len(first) == 1, (caps, first)
            said["running"] = [first[0]["id"]]
            r.submit({"draw": True, "scene": "ram"}, tag="d")
            said["free drawn"] = 2
            assert not r.farm.poll("kitchen", said)["jobs"], "nothing beside it, drawn either"


def test_no_seat_by_caps_or_pause_is_told():
    """A job only kept from flying by a cap of 0, or by a machine that says it is paused,
    says so."""
    with Round() as r:
        r.join()
        r.farm.machines["kitchen"].update(heard=time.time(), info={})
        r.submit({}, {"scene": "arcs"})
        r.farm.take_in()
        record = next(iter(r.farm.queue.values()))
        assert not r.farm.stuck(record)
        r.farm.machines["kitchen"]["info"] = {"paused": "cannot fly: no game"}
        assert "paused" in r.farm.stuck(record)
        r.farm.machines["kitchen"]["info"] = {}
        r.farm.order_pause("kitchen", True, "quiet", only=record["owner"])
        assert "paused" in r.farm.stuck(record), "it lets only jobs through that name it"
        assert not r.farm.stuck({**record, "pin": "kitchen"})
        r.farm.order_pause("kitchen", False)
        wire.write_json(os.path.join(r.state, "caps.json"), {"kitchen": {"undrawn": 0}})
        assert "caps.json" in r.farm.stuck(record)


def test_pause_for_one_owner():
    """A machine paused "for" an owner takes that owner's jobs that name it, one at a
    time, and nothing else."""
    with Round() as r:
        r.join()
        r.farm.order_pause("kitchen", True, "crowd", "h")
        r.submit({}, {"scene": "arcs"}, tag="a")
        r.farm.take_in()
        first, second = r.farm.queue.values()
        assert r.farm.held_back("kitchen", first, r.farm.paused())           # names nobody
        first["pin"] = second["pin"] = "kitchen"
        first["owner"], second["owner"] = "x", "h"
        assert r.farm.held_back("kitchen", first, r.farm.paused())           # another's
        assert not r.farm.held_back("kitchen", second, r.farm.paused())
        first.update(state="leased", worker="kitchen")
        assert r.farm.held_back("kitchen", second, r.farm.paused())          # one at a time
        r.farm.order_pause("kitchen", True, "all")
        first.update(state="done")
        assert r.farm.held_back("kitchen", second, r.farm.paused())


def test_the_record_says_whether_the_server_told():
    with tempfile.TemporaryDirectory() as tmp:
        who = worker.Worker.__new__(worker.Worker)
        who.folder = tmp
        marked = os.path.join(tmp, "programs")
        os.makedirs(os.path.join(marked, "data"))
        open(os.path.join(marked, "data", "telemetry.on"), "w").close()
        said = []
        for n, (programs, file) in enumerate((("", ""), (marked, ""), (marked, "x"))):
            out = os.path.join(tmp, f"try{n}")
            os.makedirs(out)
            open(out + ".console", "w").close()
            if file:
                open(os.path.join(out, "telemetry-server.jsonl.zst"), "w").close()
            who.pack(out, 0, programs=programs)
            said.append(wire.read_json(os.path.join(out, "run.json"), {}).get("server telemetry"))
        # also where the runner wrote no run.json
        assert said == ["no", "asked", "file"], said


def test_the_pauses_are_read_once_however_many_jobs():
    with Round() as r:
        r.join()
        r.farm.order_pause("kitchen", True, "crowd", "h")
        for tag in "abcdefgh":
            r.submit({}, {"scene": "arcs"}, tag=tag)
        r.farm.take_in()
        for record in r.farm.queue.values():
            record.update(pin="kitchen", owner="x")
        reads, was = [], r.farm.paused
        r.farm.paused = lambda: reads.append(1) or was()
        assert r.farm.next_for("kitchen") is None and len(reads) == 1, reads
        reads.clear()
        r.farm.status()
        assert len(reads) == 1, reads


def test_a_full_drive_is_told_and_takes_nothing():
    was = scheduler.shutil.disk_usage
    free = [100e9]
    try:
        scheduler.shutil.disk_usage = lambda _: argparse.Namespace(free=free[0])
        with Round() as r:
            r.join()
            r.submit({}, {"scene": "arcs"})
            r.farm.take_in()
            record = next(iter(r.farm.queue.values()))
            assert r.farm.drive_room()["state"] == "" and r.farm.fits(record, 4e9)
            assert r.farm.status()["room"]["state"] == ""
            free[0] = 39e9
            assert r.farm.drive_room()["state"] == "warn" and r.farm.fits(record, 4e9)
            assert not r.farm.fits(record, 13e9), "it would not leave 25 GB"
            free[0] = 24e9
            assert r.farm.status()["room"]["state"] == "stop" and not r.farm.fits(record, 0)
    finally:
        scheduler.shutil.disk_usage = was


def test_a_machine_hands_its_telemetry_to_the_store():
    with tempfile.TemporaryDirectory() as tmp:
        who = worker.Worker.__new__(worker.Worker)
        who.folder, who.config, who.log = tmp, {"telemetry_store": "settings"}, lambda said: None
        out = os.path.join(tmp, "job7", "try1")
        os.makedirs(out)
        open(out + ".console", "w").close()
        with open(os.path.join(out, "telemetry-server-0.jsonl.zst"), "w") as f:
            f.write("x")
        asked = []

        class Store:
            config = staticmethod(lambda path: path)
            lines_in = staticmethod(lambda who, files: 5)

            @staticmethod
            def hand_in(store, files, run, lines, **settings):
                asked.append((store, [os.path.basename(f) for f in files], run, lines))
                return 5

        programs = os.path.join(tmp, "programs")
        os.makedirs(os.path.join(programs, "data"))
        with mock.patch.dict(sys.modules, {"store": Store}):
            assert who.hand_in(out, programs) is None and not asked, "only where asked for"
            who.pack(out, 0)
            assert not asked and "OPENBC_TELEMETRY_NO_STORE" in who.environment(
                {"draw": True, "runner": "scene", "speed": 1, "switches": []}, programs)
            open(os.path.join(programs, "data", "telemetry.store"), "w").close()
            assert "OPENBC_TELEMETRY_NO_STORE" not in who.environment(
                {"draw": True, "runner": "scene", "speed": 1, "switches": []}, programs)
            who.pack(out, 0, programs=programs)
            said = wire.read_json(os.path.join(out, "run.json"), {})
            assert said["telemetry rows"] == {"lines": 5, "stored": 5}, said
            assert asked == [("settings", ["telemetry-server-0.jsonl.zst"], "job7/try1", 5)], asked
            wire.write_json(os.path.join(out, "run.json"), {"mod": "some-mod-1"})
            assert who.hand_in(out, programs) is None and len(asked) == 1, \
                "a modded game's rows stay"
            who.config = {}
            assert who.hand_in(out, programs) is None
        # a store that is away leaves the flight as it was
        wire.write_json(os.path.join(out, "run.json"), {})
        away = mock.Mock(side_effect=OSError("the store is away"))
        Store.config = staticmethod(away)
        who.config = {"telemetry_store": "settings"}
        with mock.patch.dict(sys.modules, {"store": Store}):
            assert who.hand_in(out, programs) is None
        away.assert_called_once_with("settings")

        with open(os.path.join(programs, "data", "telemetry.on"), "w") as f:
            f.write(os.path.join(tmp, "store.json"))
        wire.write_json(os.path.join(tmp, "store.json"),
                        {"url": "http://store", "user": "u", "password": "p"})
        assert bot_fight.telemetry_sink(programs, "rows")[0][1] == "http://store"
        with mock.patch.dict(os.environ, {"OPENBC_TELEMETRY_NO_STORE": "1"}):
            assert bot_fight.telemetry_sink(programs, "rows")[0][1] == "file:rows"


def test_no_undrawn_seat_is_told():
    """A machine that says it has no seats takes no undrawn job; one that says nothing of
    its seats counts as before, and drawn jobs have seats of their own."""
    with Round() as r:
        r.join()
        r.farm.machines["kitchen"].update(heard=time.time(), info={"slots": 0})
        r.submit({}, {"scene": "arcs"})
        r.farm.take_in()
        record = next(iter(r.farm.queue.values()))
        assert "no seat" in r.farm.stuck(record)
        drawn = {**record, "job": {**record["job"], "draw": True}}
        assert "no seat" not in r.farm.never("kitchen", drawn)
        bots = {**record, "job": {**record["job"], "runner": "bots"}}
        assert "no seat" not in (r.farm.never("kitchen", bots) or "")
        r.farm.machines["kitchen"]["info"] = {}
        assert not r.farm.stuck(record)


def test_stuck_jobs_are_told():
    """A job no machine will take says why: in the status, and to whoever hands it in. A
    wish for a system is one such reason, and full seats are none."""
    with Round() as r:
        r.join()
        r.farm.machines["kitchen"].update(heard=time.time(), info={"system": "Windows-11-10"})
        r.submit({}, {"scene": "arcs"}, tag="a")
        r.submit({"scene": "ram"}, tag="b")
        r.farm.take_in()
        assert not r.farm.status()["stuck"]
        records = list(r.farm.queue.values())
        farm.wish_system(records[2:], "Windows-10")
        assert not r.farm.next_for("kitchen", fields=wire.FIELDS) is records[2]
        old = r.farm.store.add({"openbc-clock.dll": b"MZ old"})
        for record in records[:2]:
            record["job"]["programs"] = old
        status = r.farm.status()
        said = {(s["owner"], s["jobs"]): s["why"] for s in status["stuck"]}
        assert "1079ac0" in said["a", 2] and "wants Windows-10" in said["b", 1], said
        wire.write_json(os.path.join(r.state, "status.json"), status)
        found = farm.never_flown(r.state, {x["job"]["id"] for x in records}, patience=0)
        assert sorted(found.values()) == [1, 2], found
        r.farm.machines["kitchen"]["info"] = {"system": "Windows-10-10"}
        assert [s["owner"] for s in r.farm.status()["stuck"]] == ["a"]
        r.farm.machines["kitchen"]["heard"] = 0
        r.farm.started = 0
        assert "not heard from" in r.farm.stuck(records[2])


def test_renewal_names_the_system():
    """A scene whose plan names a system has that on each of its runs."""
    job = {"scene": "ram", "speed": 1, "drawn": False, "ours": 1, "originals": 1}
    assert [x["system"] for x in renew.wanted({"jobs": [{**job, "system": "Windows-10-"}]})] \
        == ["Windows-10-"] * 2
    assert renew.wanted({"jobs": [job]})[0]["system"] is None


def test_renewal_draws_starts():
    """A scene named for drawn clock starts flies the built helper, the others theirs."""
    job = {"speed": 1, "drawn": False, "ours": 1, "originals": 1,
           "fly with": {"helper": "had"}}
    runs = renew.wanted({"jobs": [{**job, "scene": "mates"}, {**job, "scene": "ram"}]},
                        {"mates"})
    assert [(x["scene"], x["starts"], x["helper"]) for x in runs] == \
        [("mates", True, None)] * 4 + [("ram", False, "had")] * 2
    assert [x["server"] for x in runs[:4]] == ["ours"] + ["stock"] * 3
    more = renew.wanted({"jobs": [{**job, "scene": "mates", "originals": 12}]}, {"mates"})
    assert sum(x["server"] == "stock" for x in more) == 12


def test_renewal_reads_the_plans_marks():
    """A scene the plan marks "starts" is flown so, and a dry run says so, as a named one."""
    plan = {"jobs": [{"scene": "mates", "starts": True}, {"scene": "ram"}, {"scene": "arcs"}]}
    assert renew.marked(plan) == {"mates"}
    assert renew.marked(plan, {"ram"}) == {"mates", "ram"}
    job = {"scene": "mates", "fly with": {"helper": "had"}}
    assert renew.helper_line(job, renew.marked(plan), None).startswith("the built one")


def test_dry_run_names_each_helper():
    """A dry run says which helper a scene flies, and where the farm lacks it."""
    job = {"scene": "ram", "fly with": {"helper": "had"}}
    assert renew.helper_line(job, set(), lambda mark: True) == "had, which the farm has"
    assert "NOT ON THE FARM" in renew.helper_line(job, set(), lambda mark: False)
    assert renew.helper_line(job, {"ram"}, lambda mark: True).startswith("the built one")
    assert renew.helper_line({"scene": "mates", "fly with": {}}, set(), None) == "the built one"


def test_desktop_script_order():
    """What runs as administrator runs from a folder nobody else can write to."""
    with open(os.path.join(ROOT, "tools", "farm", "desktop.ps1"), encoding="utf-8") as f:
        text = f.read()
    closed = text.index("/inheritance:r /grant '*S-1-5-32-544")
    runs = text.index("cmd /c $copy")
    opened = text.index('/grant "*${sid}')
    assert closed < runs < opened and text.count("${sid}") == 1
    remove = text[text.index("if ($Remove) {"):text.index("if (-not $Kit")]
    asked = max(remove.index("'.openbc-farm'"), remove.index(".WorkingDirectory -ne $dir"))
    for change in ("New-Item", "Stop-ScheduledTask", "Unregister-", "rmdir /s"):
        assert asked < remove.index(change), change


def test_names_and_forgetting():
    """No name Windows keeps for itself, and this PC's mark goes with its name."""
    with tempfile.TemporaryDirectory() as tmp:
        os.makedirs(os.path.join(tmp, "boot"))
        with open(os.path.join(tmp, "boot", "python.zip"), "wb") as f:
            f.write(b"x")
        for name in ("NUL", "con", "COM1", "lpt9"):
            assert raises(farm.make_kit, tmp, name, "127.0.0.1", 22190, 1, tmp), name
        keys = os.path.join(tmp, "keys")
        os.makedirs(keys, exist_ok=True)
        mark = os.path.join(keys, "box.local")
        for name in ("box.key", "box.local"):
            open(os.path.join(keys, name), "w").close()
        farm.main(["forget", "box", "--state", tmp])
        assert not os.listdir(keys)
        sched = scheduler.Farm(tmp, lambda _: None)
        open(mark, "w").close()
        kit = farm.read_kit(farm.make_kit(tmp, "box", "127.0.0.1", 22190, 1, tmp))
        nonce = "0" * 64
        once = bytes.fromhex(kit["once"])
        assert sched.pair({"kit": kit["kit"], "name": "box", "nonce": nonce,
                           "proof": wire.pair_hello(once, "box", kit["kit"], nonce)})
        assert not os.path.exists(mark)


def test_qualify_asks_first():
    """What the grader would refuse is found before anything is flown, and runs that
    cannot be judged are not flown again nor held against the machine."""
    import group_judge
    with tempfile.TemporaryDirectory() as tmp:
        programs = os.path.join(tmp, "bin")
        os.makedirs(programs)
        for name in ("openbc-play.exe", "openbc-clock.dll"):
            with open(os.path.join(programs, name), "wb") as f:
                f.write(name.encode())
        files = {f"{game}/stbc.exe": b"exe" for game in ("dedi", "client", "client2")}
        files["client/scripts/a.pyc"] = files["client2/scripts/a.pyc"] = b"script"
        game = wire.Store(os.path.join(tmp, "store")).add(files)
        expected = farm.would_be(tmp, game, programs, farm.QUALIFY)
        assert expected["client_scripts"] and len(expected["client_build"].split()) == 1
        ref = os.path.join(tmp, "ref")
        for scene, name in expected["scene"].items():
            for n in range(group_judge.LEAST_REFERENCE):
                wire.write_json(os.path.join(ref, f"r{n}-{scene}-stock-client", "run.json"),
                                {**expected, "scene": name,
                                 "began": n % group_judge.SITTINGS * group_judge.APART})
        assert farm.unlike(expected, ref) == []
        differ = farm.unlike({**expected, "helper": "other"}, ref)
        assert differ and all("not the same helper" in x for x in differ), differ
        assert f"{group_judge.LEAST_REFERENCE} from {group_judge.SITTINGS} are needed" \
            in farm.unlike(expected, tmp)[0]
        for path in glob.glob(os.path.join(ref, "*", "run.json")):      # one sitting only
            wire.write_json(path, {**wire.read_json(path), "began": 0})
        assert "from 1 sittings" in farm.unlike(expected, ref)[0]


def test_telemetry():
    """A worker's log and load come to the scheduler, resumed after a break, and the
    report made from them names no computer, address or path."""
    with tempfile.TemporaryDirectory() as tmp:
        work, state = os.path.join(tmp, "worker"), os.path.join(tmp, "state")
        os.makedirs(work)
        sched = scheduler.Farm(state, lambda _: None)

        class Line:
            up = True

            def ask(self, method, path, body):
                assert (method, path) == ("POST", "/v1/telemetry")
                if not self.up:
                    raise ConnectionError("away")
                return wire.canonical(sched.telemetry("barn", json.loads(body), now=1000))

        line = Line()
        tel = telemetry.Telemetry(work, line, lambda: "undrawn-x4:2", None)
        with open(os.path.join(work, "worker.log"), "wb") as f:
            f.write(b"one\ntwo\nhal")
        tel.sampler.read("")
        tel.samples.append((time.monotonic() - 30, tel.sampler.read("undrawn-x4:2")))
        line.up = False
        try:
            tel.send()
        except ConnectionError:
            pass
        assert len(tel.samples) == 1
        line.up = True
        tel.send()
        with open(os.path.join(work, "worker.log"), "ab") as f:
            f.write(b"f\n")
        tel.send()
        os.remove(os.path.join(work, "telemetry.json"))    # forgot how far it got
        tel.send()
        got = os.path.join(state, "machines", "barn")
        with open(os.path.join(got, "worker.log"), "rb") as f:
            assert f.read() == b"one\ntwo\nhalf\n"
        rows = report.load_of(state, "barn", 0)
        assert len(rows) == 1 and 965 <= int(rows[0]["time"]) <= 971
        assert rows[0]["fights"] == "undrawn-x4:2" and float(rows[0]["mem_free_mb"]) > 0
        with open(os.path.join(work, "worker.log"), "wb") as f:     # a new log
            f.write(b"anew\n")
        tel.send()
        with open(os.path.join(got, "worker.log"), "rb") as f:
            assert f.read().endswith(b"half\nanew\n")

        out = os.path.join(tmp, "fight")
        wire.write_json(os.path.join(out, "run.json"), {
            "machine": "barn", "halt ms": {"alpha": 90, "beta": 4000}, "fights beside": 7,
            "began": 900, "rc": 1, "ended": 960})
        wire.write_json(os.path.join(state, "machines.json"), {
            "barn": {"heard": 990, "info": {"computer": "SECRETBOX", "system": "Windows-11"}}})
        wire.write_json(os.path.join(state, "queue.json"), {"a-0": {
            "state": "failed", "worker": "barn", "ended": 960, "rc": 1, "folders": [out],
            "note": "OSError: C:\\Users\\someone\\x on SECRETBOX at 192.168.1.7:5",
            "job": {"scene": "ram", "server": "stock", "speed": 4, "draw": False}}})
        data = report.gather(state, 3600, now=1000)
        said = report.text(data)
        for secret in ("SECRETBOX", "someone", "192.168"):
            assert secret not in said, said
        assert report.halt_table(data) == [("barn", 8, 1, 4000, 4000, 4000, 1)]
        assert "<td>barn" in report.page(state)


def test_worker_counts_beside():
    who = worker.Worker.__new__(worker.Worker)
    who.aloft, who.counting = {}, threading.Lock()
    who.running = {"a": {"draw": False, "speed": 4}, "b": {"draw": True, "speed": 1}}
    who.takes_off("a", True)
    who.takes_off("b", True)
    assert who.flying_now() == "drawn-x1:1 undrawn-x4:1"
    assert who.takes_off("a", False) == 1
    assert who.takes_off("b", False) == 1


def test_halted_reference():
    with tempfile.TemporaryDirectory() as tmp:
        for n, halt in enumerate((100, 22000, 120, 130), 1):
            wire.write_json(os.path.join(tmp, f"r{n}-ram-stock-client", "run.json"),
                            {"halt ms": {"alpha": halt, "server": None}})
        counted, left = farm.references(tmp, "ram")
        assert len(counted) == 3 and left[0].endswith("r2-ram-stock-client")


def test_long_check_is_told():
    """A worker that is long over its files says so and takes nothing meanwhile."""
    who = worker.Worker.__new__(worker.Worker)
    who.running, who.checking, who.checked, who.unfit = {}, None, 0, []
    who.config = {"check_hours": 6}
    let = threading.Event()
    calls = []
    who.check = lambda: (calls.append(1), let.wait(10), setattr(who, "checked", time.time()))
    who.check_when_due(wait=0.05)
    assert who.paused() == "checking its files"
    who.check_when_due(wait=0.05)
    let.set()
    who.checking.join(10)
    who.check_when_due()
    assert calls == [1]


def test_stall_stack():
    """The sampler names what a process waits in (Windows, 32-bit: as the workers are)."""
    assert stall_stack.after_call(b"\0\xe8\0\0\0\0") and not stall_stack.after_call(bytes(6))
    if os.name != "nt" or sys.maxsize > 2 ** 32:
        return
    child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(30)"])
    try:
        time.sleep(1.5)
        found = stall_stack.sample(1, [child.pid], stall_stack.Windows(), every=0.2)
        assert any("Wait" in name for stack in found[child.pid] for name in stack), found
    finally:
        child.kill()
        child.wait()


def campaign_state(tmp):
    """A scheduler's folder with a build pinned and one host on."""
    state, programs = os.path.join(tmp, "state"), os.path.join(tmp, "bin")
    os.makedirs(programs)
    for name in ("openbc-server.exe", "openbc-play.exe", "openbc-clock.dll", "openbc-bot.exe"):
        with open(os.path.join(programs, name), "wb") as f:
            f.write(b"x")
    os.makedirs(os.path.join(programs, "manifests"))
    with open(os.path.join(programs, "manifests", "vanilla-1.1.json"), "wb") as f:
        f.write(b"tried with")
    os.makedirs(state)
    wire.write_json(os.path.join(state, "game.id"), "a" * 64)
    farm.main(["campaign", "build", "--state", state, "--bin", programs, "--build", "b1",
               "--out", os.path.join(tmp, "records")])
    farm.main(["campaign", "start", "barn", "--state", state])
    config = wire.read_json(os.path.join(state, "campaign.json"))
    wire.write_json(os.path.join(state, "campaign.json"), {**config, "floor_gb": 0})
    return state


def test_the_list_of_known_scripts_goes_along():
    """Without it a mod's flight would run none of the mod's scripts."""
    known = "manifests/known-scripts.txt"
    assert known in farm.tools_files(farm.ROOT)
    with tempfile.TemporaryDirectory() as tmp:
        os.makedirs(os.path.join(tmp, "manifests"))
        for name in ("openbc-server.exe", "openbc-play.exe", "openbc-clock.dll",
                     "openbc-bot.exe"):
            with open(os.path.join(tmp, name), "wb") as f:
                f.write(b"x")
        assert known not in farm.programs_files(tmp)        # a build from before it
        with open(os.path.join(tmp, known), "wb") as f:
            f.write(b"x")
        assert known in farm.programs_files(tmp)


def test_campaign_scheduler():
    """One session a host, numbered from the host's own count; silence does not move it."""
    with tempfile.TemporaryDirectory() as tmp:
        state = campaign_state(tmp)
        sched = scheduler.Farm(state, lambda _: None)
        build = sched.campaign_config()["build"]
        names = sched.store.bundle_path(build["programs"])
        with open(names, "rb") as f:
            files = wire.manifest(f.read(), build["programs"])
        assert any(x.startswith("data/") for x in files) and \
            "manifests/vanilla-1.1.json" in files and "openbc-bot.exe" in files
        assert files["manifests/vanilla-1.1.json"][0] == wire.sha(b"tried with")

        def ask(worker="barn", now=1000, running=(), free=1, **more):
            return sched.poll(worker, {"fields": wire.FIELDS, "free": 0, "free campaign": free,
                                       "running": list(running), **more}, now=now)

        assert ask("porch")["jobs"] == [] and ask(free=0)["jobs"] == []
        job, = ask()["jobs"]
        assert job["id"] == "c-barn-0" and job["session"] == 0 and job["runner"] == "campaign"
        wire.check_job(job)
        live = {"c-barn-0": {"flown": 60, "hours": 2, "server": "ours", "last": ["x"] * 9,
                             "computer": "no"}}
        answer = ask(running=["c-barn-0"], campaign=live, now=1030)
        assert not answer["jobs"] and not answer["cancel"]
        record = sched.queue["c-barn-0"]
        assert record["live"] == {"flown": 60, "hours": 2, "server": "ours", "last": ["x"] * 5}
        sched.expire(1030 + 3 * 3600)
        assert record["state"] == "leased", "a long silence does not give it up"
        farm.main(["campaign", "stop", "barn", "--now", "--state", state])
        assert ask(running=["c-barn-0"], now=1040)["end"] == ["c-barn-0"]
        farm.main(["campaign", "start", "barn", "--state", state])
        ask(now=1100)                   # it no longer has it: restarted
        assert record["state"] == "failed" and record["note"].startswith("broken off")
        assert ask(now=1500)["jobs"] == [], "it broke off at once: it waits"
        job, = ask(now=1100 + 901)["jobs"]
        assert job["session"] == 1
        sched.expire(1100 + 901 + 60 * job["minutes"] + 3601)
        assert sched.queue["c-barn-1"]["state"] == "failed"
        assert len(report.sessions_of(sched.queue, 1700000000, 1800000000, str)) == 2

        config = sched.campaign_config()        # another build for one host's next session
        config["hosts"]["barn"]["once"] = {**config["build"], "name": "apart"}
        wire.write_json(os.path.join(state, "campaign.json"), config)
        job, = ask(now=20000)["jobs"]
        assert job["build"] == "apart" and "once" not in sched.campaign_config()["hosts"]["barn"]
        sched.queue[job["id"]].update(state="done", ended=20100, rc=0)
        assert ask(now=21000)["jobs"][0]["build"] == config["build"]["name"]


FAKE_SESSION = """import json, os, sys, time
args = dict(zip(sys.argv[1::2], sys.argv[2::2]))
if "--plan" in sys.argv:
    print(json.dumps({"hours": 1, "server": "ours", "seed": 1}))
    sys.exit(0)
assert args["--port"] == "22690" and len(args["--labs"].split(",")) == 2
out = args["--out"]
os.makedirs(out)
json.dump({"flown": 5, "findings": 0}, open(os.path.join(out, "state.json"), "w"))
for _ in range(int(os.environ.get("SECONDS_TO_FLY", "3"))):
    if os.path.exists(os.path.join(out, "stop")):
        json.dump({"why": "stop asked"}, open(os.path.join(out, "session.json"), "w"))
        sys.exit(3)
    time.sleep(1)
json.dump({"why": "the hours are up"}, open(os.path.join(out, "session.json"), "w"))
"""


def test_campaign_worker():
    """A session is run, told of while it runs, ended when asked and handed over; one a
    restart cut off goes home as broken off."""
    with tempfile.TemporaryDirectory() as tmp:
        tools = os.path.join(tmp, "tools-bundle", "tools")
        os.makedirs(tools)
        with open(os.path.join(tools, "campaign_session.py"), "w") as f:
            f.write(FAKE_SESSION)
        who = worker.Worker.__new__(worker.Worker)
        who.folder, who.running, who.live = tmp, {}, {}
        who.ports, who.counting = {}, threading.Lock()
        who.python, who.config = sys.executable, {"name": "barn", "priority": "below",
                                                  "campaign": None, "slots": 2}
        who.unpack = lambda kind, mark: os.path.dirname(tools) if kind == "tools" else tmp
        who.lab = lambda number, game: os.path.join(tmp, f"lab{number}")
        said = []
        who.log = said.append
        job = {**wire.filled({}), "id": "c-barn-0", "session": 0, "programs": "a" * 64,
               "tools": "b" * 64, "game": "c" * 64, "speed": 1}
        results = os.path.join(tmp, "results", "c-barn-0")

        def pending():
            return wire.read_json(os.path.join(results, "pending.json"))

        assert who.campaign_free(None) == 1 and who.campaign_free("on battery") == 0
        who.fly_campaign(job, threading.Event(), threading.Event())
        assert pending()["rc"] == 0 and pending()["tries"] == [1], (pending(), said)
        assert os.path.exists(os.path.join(results, "try1.zip"))
        assert who.campaign_free(None) == 0, "not before the last one is handed over"
        shutil.rmtree(results)

        # Its state is being replaced just as it is read: the session goes on.
        real = wire.read_json

        def busy(path, default=None):
            if path.endswith("state.json"):
                raise PermissionError(13, "Permission denied", path)
            return real(path, default)

        wire.read_json = busy
        try:
            who.fly_campaign(job, threading.Event(), threading.Event())
        finally:
            wire.read_json = real
        assert pending()["rc"] == 0, (pending(), said)
        shutil.rmtree(results)

        end = threading.Event()
        end.set()
        os.environ["SECONDS_TO_FLY"] = "60"
        try:
            who.fly_campaign(job, threading.Event(), end)
        finally:
            del os.environ["SECONDS_TO_FLY"]
        assert pending()["rc"] == 3 and pending()["note"].startswith("broken off"), pending()

        os.remove(os.path.join(results, "pending.json"))    # as if killed before it was
        who.campaign_recover()
        assert pending()["rc"] == 1 and "restarted" in pending()["note"]


def test_seat_used_again():
    """A seat a fight used is as new: what it added, changed or removed is put right, and
    what it left alone is not copied again."""
    with tempfile.TemporaryDirectory() as tmp:
        store = wire.Store(os.path.join(tmp, "store"))
        bundle = {"client/data/a.nif": b"model", "client/scripts/b.py": b"script",
                  "client/scripts/c.py": b"other", "client/masterserver.txt": b"x"}
        mark = store.add(bundle)
        who = worker.Worker.__new__(worker.Worker)
        who.folder, who.store, who.fetched = tmp, store, {}
        who.log = lambda _: None
        who.fetch = lambda m: wire.manifest(open(store.bundle_path(m), "rb").read(), m)
        folder = who.lab(40, mark)

        def at(rel):
            return os.path.join(folder, *rel.split("/"))

        def everything():
            out = {}
            for rel, entry in wire.listing(folder):
                if "/" in rel:
                    out[rel] = None if entry.is_dir() else open(at(rel), "rb").read()
            return out

        fresh = everything()
        untouched = os.stat(at("client/scripts/c.py")).st_mtime_ns
        time.sleep(0.05)
        with open(at("client/scripts/b.py"), "wb") as f:
            f.write(b"written over")
        os.remove(at("client/masterserver.txt"))
        os.makedirs(at("client/logs/deep"))
        for rel in ("client/logs/deep/x.log", "client/pilot.cfg", "client/scripts/b.pyc"):
            with open(at(rel), "wb") as f:
                f.write(b"left behind")
        assert who.lab(40, mark) == folder and everything() == fresh
        assert os.stat(at("client/scripts/c.py")).st_mtime_ns == untouched, "copied again"
        assert os.path.samefile(at("client/data/a.nif"), store.blob(wire.sha(b"model")))
        os.remove(os.path.join(folder, "made.json"))        # not known: made anew
        with open(at("client/pilot.cfg"), "wb") as f:
            f.write(b"left behind")
        who.lab(40, mark)
        assert everything() == fresh


def test_stall_stack_takes_only_a_name():
    """What is not an open's arguments, or not a file's name, is left out."""
    def asked(text, length=24, room=None, short=0):
        data = text.encode("utf-16-le", "surrogatepass")
        memory = {100: struct.pack("<3I", length, 0, 200),
                  200: struct.pack("<2I", len(data) | (room or len(data)) << 16, 300),
                  300: data[:len(data) - short]}

        class System:
            def read(self, process, address, size):
                return memory.get(address, b"")[:size]

        return stall_stack.file_of(System(), None, [1, 2, 3, 4, 100])

    assert asked("\\??\\C:\\game\\pilot.cfg") == "\\??\\C:\\game\\pilot.cfg"
    assert asked("sub\\a b.cfg") == "sub\\a b.cfg"
    for bad in (asked("a.cfg", length=7), asked("a.cfg", room=4), asked("a.cfg", short=2),
                asked("a\x01b"), asked("\udc00x"), asked("\uffff\u0378"), asked("<|>"),
                asked("")):
        assert bad is None, bad


def test_stall_stack_names_the_file():
    if os.name != "nt" or sys.maxsize > 2 ** 32:
        return
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "opened-again-and-again.cfg")
        open(path, "w").close()
        child = subprocess.Popen([sys.executable, "-c",
                                  "import sys\nwhile True: open(sys.argv[1], 'a').close()",
                                  path])
        try:
            time.sleep(1.5)
            opens, system = {}, stall_stack.Windows()
            end = time.monotonic() + 30
            while not opens and time.monotonic() < end:
                stall_stack.sample(1, [child.pid], system, 0.001, opens)
            assert any(x.endswith("again-and-again.cfg") for x in opens.get(child.pid, {})), opens
        finally:
            child.kill()
            child.wait()


def test_trust_and_yield():
    """Trust holds for the game copy and the number at once it was shown with; a changed
    scene is setup; pairs are counted."""
    with tempfile.TemporaryDirectory() as tmp:
        sched = scheduler.Farm(tmp, lambda _: None)
        sched.machines["box"] = {"paired": 5, "newcomer": True}
        wire.write_json(wire.trust_path(tmp, "box", "1"),
                        {"good": True, "paired": 5, "game": JOB["game"], "at once": 2})
        assert sched.may_take("box", {"job": JOB, "pin": None})
        assert not sched.may_take("box", {"job": {**JOB, "game": "d" * 64}, "pin": None})

        def record(name, server, state="done", note="", folders=("a",), **more):
            return {"job": {**JOB, "server": server}, "name": name, "out": "o", "owner": "w",
                    "state": state, "note": note, "folders": list(folders), "ended": 900,
                    **more}

        queue = {"1": record("t1-ram-ours-client", "ours"),
                 "2": record("t1-ram-stock-client", "stock", folders=("a", "b")),
                 "3": record("t2-ram-ours-client", "ours"),
                 "4": record("t2-ram-stock-client", "stock", "failed",
                             "Refused: the tools have x 2, not x 1", ())}
        assert report.pairs(queue, 0, 3600) == {
            "setup": 1, "pairs": 1, "an hour": 1.0, "done": 3, "first": 2, "again": 1}


PORT_FREE = worker.port_free
# This PC's own worker may be flying on the seats' ports while the tests run.
worker.port_free = lambda port: True


def test_leftovers():
    """A process left in a seat is ended; a seat whose port is taken is not used."""
    with tempfile.TemporaryDirectory() as tmp:
        who = worker.Worker.__new__(worker.Worker)
        who.folder, who.held, who.ports = tmp, set(), {}
        who.counting = threading.Lock()
        said = []
        who.log = said.append
        worker.port_free, others = PORT_FREE, worker.port_free
        seat = os.path.join(tmp, "labs", "stock-lab977")
        os.makedirs(seat)
        if os.name == "nt":         # a program of the seat's own, that would stay
            program = os.path.join(seat, "waits.exe")
            shutil.copyfile(os.path.join(os.environ["SystemRoot"], "System32", "PING.EXE"),
                            program)
            argv = [program, "-n", "60", "127.0.0.1"]
        else:
            program = os.path.join(seat, "waits")
            shutil.copy("/bin/sleep", program)
            argv = [program, "60"]
        child = subprocess.Popen(argv, stdout=subprocess.DEVNULL)
        try:
            time.sleep(0.5)
            who.clear(977)
            assert child.wait(10) is not None and any("left running" in x for x in said), said
        finally:
            child.kill()
            child.wait()
        # Ports: the seat's own, a spare when somebody has it, and no spare given twice. Who
        # holds what is made up: another test run beside this one has real ports too.
        busy = {22740}
        worker.port_free = lambda port: port not in busy
        first, second = who.take_port(140), who.take_port(141)
        assert first == worker.SPARE_PORTS[0] and second == 22741, (first, second)
        assert who.take_port(140) == first
        assert sum("port 22740 is held" in x for x in said) == 1, said
        worker.port_free = lambda port: False
        assert who.take_port(142) is None
        # And the real check sees a port somebody has.
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.bind(("127.0.0.1", 0))
            assert not PORT_FREE(s.getsockname()[1])
        worker.port_free = others


def test_orders():
    """A paused machine is given nothing new, priorities and repeats come through the inbox,
    and the status says why a machine has nothing."""
    with tempfile.TemporaryDirectory() as tmp:
        sched = scheduler.Farm(tmp, lambda _: None)
        for i, owner in (("a", "x"), ("b", "y")):
            sched.add({"job": {**JOB, "id": i}, "name": f"n-{i}", "out": tmp, "owner": owner})

        def poll(free=1):
            return [j["id"] for j in sched.poll("box", {"fields": wire.FIELDS,
                                                        "free": free})["jobs"]]

        farm.main(["priority", "y", "5", "--state", tmp])
        farm.main(["pause", "box", "--why", "in use", "--state", tmp])
        assert poll() == []
        sched.tick()
        said = wire.read_json(os.path.join(tmp, "status.json"))["machines"]["box"]
        assert said["waits"] == "paused by hand: in use" and said["paused by hand"]["since"]
        farm.main(["resume", "box", "--state", tmp])
        assert poll() == ["b"] and sched.queue["b"]["priority"] == 5
        sched.machines["box"].update(newcomer=True)
        sched.save_machines()
        sched.tick()
        assert "1 queued are of a kind it is not trusted" in \
            sched.status()["machines"]["box"]["waits"]
        sched.queue["a"].update(state="done")
        farm.main(["again", "a", "--state", tmp])
        farm.main(["again", "nothing", "--state", tmp])
        sched.tick()
        again = [r for i, r in sched.queue.items() if i.startswith("again-")]
        assert len(again) == 1 and again[0]["state"] == "queued" and again[0]["name"] == "n-a"
        assert any(x.endswith(".bad") for x in os.listdir(os.path.join(tmp, "inbox")))


def test_kit_imports():
    """The files a machine is sent are enough to start a worker."""
    with tempfile.TemporaryDirectory() as tmp:
        farm.farm_zip(os.path.join(tmp, "farm.zip"))
        with zipfile.ZipFile(os.path.join(tmp, "farm.zip")) as z:
            z.extractall(os.path.join(tmp, "farm"))
        done = subprocess.run(
            [sys.executable, "-I", "-B", "-c",
             "import sys; sys.path.insert(0, sys.argv[1]); import farm, worker, lane, quiet, telemetry",
             os.path.join(tmp, "farm")], capture_output=True, text=True, cwd=tmp, check=False)
        assert done.returncode == 0, done.stderr


def test_startup_movies_and_own_games():
    """What a muted machine leaves out of a copy, and whose sound it mutes."""
    for rel in ("client/data/Movies/BCLogo.bik", "dedi/Data/movies/Opening.bik"):
        assert worker.startup_movie(rel), rel
    for rel in ("client/data/Movies/Loading.bik", "client/data/Movies/back.bik",
                "client/sfx/Opening.bik", "client/stbc.exe"):
        assert not worker.startup_movie(rel), rel
    with tempfile.TemporaryDirectory() as tmp:
        assert quiet.within(os.path.join(tmp, "labs", "stbc.exe"), [tmp])
        assert not quiet.within(tmp + "x" + os.sep + "stbc.exe", [tmp])
        assert not quiet.within("", [tmp])
    top = os.path.abspath(os.sep)       # a lab root that is a drive: "B:\\"
    assert quiet.within(os.path.join(top, "labs", "stbc.exe"), [top])
    if os.name == "nt":
        assert quiet.within("B:\\labs\\stbc.exe", ["B:\\"])
        assert not quiet.within("C:\\labs\\stbc.exe", ["B:\\"])


def test_only_games_in_our_labs_are_muted():
    """A lab root may be a drive: somebody's own game on it is not ours to mute."""
    with tempfile.TemporaryDirectory() as tmp:
        who = worker.Worker.__new__(worker.Worker)
        who.homes = lambda: [tmp]
        game = lambda *parts: os.path.join(tmp, *parts, "client", "stbc.exe")
        for parts in (("labs", "stock-lab40"), ("labs", "mod-x", "stock-lab41")):
            os.makedirs(os.path.join(tmp, *parts))
            assert quiet.within(game(*parts), who.lab_folders()), parts
        for parts in (("Games", "BC"), ("labs", "mine"), ("stock-lab40",)):
            assert not quiet.within(game(*parts), who.lab_folders()), parts
        os.makedirs(os.path.join(tmp, "labs", "stock-lab90"))      # made while it runs
        assert quiet.within(game("labs", "stock-lab90"), who.lab_folders())
    if os.name == "nt":
        assert quiet.within("B:\\labs\\stock-lab40\\client\\stbc.exe", ["B:\\labs\\stock-lab40"])
        assert not quiet.within("B:\\Games\\BC\\stbc.exe", ["B:\\labs\\stock-lab40"])


def test_unheard_games_are_told():
    said, flying = [], [True]
    muter = quiet.Muter(lambda: ["x"], said.append, lambda: flying[0])
    muter.heard([], 100)
    muter.heard([], 100 + quiet.UNHEARD)
    assert not said
    muter.heard([], 101 + quiet.UNHEARD)
    muter.heard([], 200 + quiet.UNHEARD)
    assert len(said) == 1 and "may be heard" in said[0]
    muter.heard([(1, False)], 300)
    flying[0] = False
    muter.heard([], 1000)
    assert len(said) == 1


def test_a_lab_made_anew_stays_without_startup_videos():
    files = {"client/data/Movies/BCLogo.bik": ["a", 1], "client/stbc.exe": ["b", 1]}
    placed = []
    was = wire.restore, wire.place, wire.snapshot

    def cannot(*_):
        raise OSError("held open")

    with tempfile.TemporaryDirectory() as tmp:
        folder = os.path.join(tmp, "lab")
        wire.write_json(os.path.join(folder, "game.id"), "m")
        wire.write_json(os.path.join(folder, "made.json"), {})
        who = worker.Worker.__new__(worker.Worker)
        who.fetched, who.log = {}, lambda _: None
        who.fetch = lambda mark: dict(files)
        who.setting = lambda name, other=None: name == "mute" or other
        who.lab_folder = lambda *_: folder
        who.home = lambda number: tmp
        who.lab_store = lambda *_: None
        try:
            wire.restore = cannot
            wire.place = lambda store, files, folder, shared: (
                placed.append(set(files)), os.makedirs(folder, exist_ok=True))
            wire.snapshot = lambda *_: {}
            who.lab(40, "m")
        finally:
            wire.restore, wire.place, wire.snapshot = was
    assert placed == [{"client/stbc.exe"}], placed


def test_a_muted_worker_takes_the_startup_videos_out_of_an_old_lab():
    with tempfile.TemporaryDirectory() as tmp:
        movies = os.path.join(tmp, "client", "data", "Movies")
        os.makedirs(movies)
        for name in ("BCLogo.bik", "Activision.bik", "back.bik"):
            path = os.path.join(movies, name)
            open(path, "wb").close()
            os.chmod(path, stat.S_IREAD)        # as a file from the worker's store is
        worker.unvoice(tmp)
        assert os.listdir(movies) == ["back.bik"], os.listdir(movies)
        os.chmod(os.path.join(movies, "back.bik"), stat.S_IREAD | stat.S_IWRITE)


def test_no_port_gives_seat_back():
    """A try that gets no port gives its turn and slot back."""
    with tempfile.TemporaryDirectory() as tmp:
        who = worker.Worker.__new__(worker.Worker)
        who.folder, who.counting = tmp, threading.Lock()
        who.log = lambda _: None
        turn, given = threading.BoundedSemaphore(1), []

        class Gate:
            def take(self, undrawn):
                return "slot"

            def give(self, slot):
                given.append(slot)

        who.gate = Gate()
        who.turn = lambda draw: turn
        who.unpack = lambda *_: tmp
        who.check_mark = lambda *_: None
        who.lab = lambda *_: tmp
        who.take_port = lambda number: None
        who.fly({**wire.filled(dict(JOB)), "id": "j"}, 40, threading.Event())
        assert given == ["slot"] and turn.acquire(blocking=False)
        assert "no free port" in wire.read_json(
            os.path.join(tmp, "results", "j", "pending.json"))["note"]


def test_seats_leave_the_campaigns():
    assert worker.free_seat(40, {40}) == 41
    assert worker.free_seat(89, set()) == 89 and worker.free_seat(89, {89}) == 92


def test_session_ids():
    """A long machine name costs letters of the name, never the session's number."""
    name = "a" * 32
    ids = {lane.session_id(x, n) for x in (name, name[:-1] + "b") for n in (0, 1, 12345)}
    assert len(ids) == 6 and all(wire.NAME.fullmatch(x) for x in ids), ids
    assert lane.session_id("box", 7) == "c-box-7"


def test_first_try_judged():
    assert farm.first_try(["a/j-again1", "a/j-r2", "a/j-again2"]) == "a/j-r2"
    assert farm.first_try(["a/j", "a/j-again1"]) == "a/j"
    assert farm.first_try(["a/j-again1"]) == "a/j-again1"


def test_export_names():
    """A DLL with more functions than names: as many are read as there are names."""
    def put(data, at, form, *values):
        struct.pack_into(form, data, at, *values)

    data = bytearray(0x600)
    put(data, 0x3c, "<I", 0x80)
    put(data, 0x86, "<H", 1)                    # sections
    put(data, 0x94, "<H", 0xE0)                 # the optional header's length
    put(data, 0x80 + 24 + 96, "<I", 0x1000)     # where the exports are
    put(data, 0x80 + 24 + 0xE0, "<8sIIII", b".edata", 0x400, 0x1000, 0x400, 0x200)
    put(data, 0x210, "<6I", 1, 3, 2, 0x1100, 0x1120, 0x1140)
    put(data, 0x300, "<3I", 0x30, 0x20, 0x10)   # addresses
    put(data, 0x320, "<2I", 0x1160, 0x1170)     # names
    put(data, 0x340, "<2H", 0, 1)               # which address each has
    data[0x360:0x366], data[0x370:0x375] = b"alpha\0", b"beta\0"
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "x.dll")
        with open(path, "wb") as f:
            f.write(data)
        assert stall_stack.exports(path) == [(0x20, "beta"), (0x30, "alpha")]


def test_campaign_port_is_the_fights_table():
    with tempfile.TemporaryDirectory() as tmp:
        who = worker.Worker.__new__(worker.Worker)
        who.folder, who.held, who.counting = tmp, set(), threading.Lock()
        who.log = lambda _: None
        who.ports = {92: 22690}             # seat 92's own port is the lane's first
        assert who.campaign_port() == 22691 == who.ports["campaign"]
        assert who.take_port(91) != 22691
        who.ports = {n: 22690 + n for n in range(10)}       # all the fights'
        try:
            assert not who.campaign_port()
        except OSError as error:
            assert "no port" in str(error) and "campaign" not in who.ports
        else:
            raise AssertionError("a port of the fights' was given away")


def test_report_per_try():
    """Each try has its own end and exit code; a recording without them says so."""
    with tempfile.TemporaryDirectory() as tmp:
        folders = [os.path.join(tmp, x) for x in ("j", "j-again1", "old")]
        for folder, about in zip(folders, ({"rc": 1, "ended": 100, "began": 60},
                                           {"rc": 0, "ended": 200, "began": 150}, {})):
            wire.write_json(os.path.join(folder, "run.json"), about)
        rows = report.fights_of({"j": {"job": dict(JOB), "ended": 900, "rc": 0,
                                       "worker": "box", "folders": folders}}, 0)
        assert [(r["rc"], r["ended"], r["seconds"]) for r in rows] == \
            [(1, 100, 40), (0, 200, 50), ("not known", "not known", None)], rows
        rows = report.fights_of({"j": {"job": dict(JOB), "ended": 900, "rc": 0,
                                       "worker": "box", "folders": folders}}, 150)
        assert [r["ended"] for r in rows] == [200, "not known"], rows
        who = worker.Worker.__new__(worker.Worker)
        who.folder = tmp
        out = os.path.join(tmp, "try1")
        wire.write_json(os.path.join(out, "run.json"), {})
        open(out + ".console", "w").close()
        who.pack(out, time.time(), 0, (3,))
        about = wire.read_json(os.path.join(out, "run.json"))
        assert about["rc"] == 3 and about["ended"] >= about["began"]


def test_other_pilot_refused():
    """A job flown with another pilot than the references' is queued only if it says so."""
    with tempfile.TemporaryDirectory() as tmp:
        farm_ = scheduler.Farm(tmp, lambda _: None)
        old = farm_.store.add({scheduler.PILOT: b"references'\r\n"})
        new = farm_.store.add({scheduler.PILOT: b"another\n"})
        none = farm_.store.add({"tools/x.py": b"x"})
        real = scheduler.REFERENCE_PILOT
        scheduler.REFERENCE_PILOT = farm_.pilot_of(old)
        try:
            for ident, tools, said in (("a", old, {}), ("b", new, {}), ("c", none, {}),
                                       ("d", new, {"new_pilot": True})):
                farm_.add({"name": ident, "out": tmp, "pin": None, "owner": "o", "group": None,
                           "job": {**JOB, "id": ident, "tools": tools, "programs": old,
                                   "game": old, "mark": mark(JOB["scene"])}, **said})
            states = {k: v["state"] for k, v in farm_.queue.items()}
            assert states == {"a": "queued", "b": "failed", "c": "queued", "d": "queued"}, \
                [(k, v["note"]) for k, v in farm_.queue.items()]
            assert "not for the tables" in farm_.queue["b"]["note"]
            for ident in ("b", "d"):    # handed in again, each as it was
                farm_.queue[ident]["state"] = "failed"
                farm_.order_again(ident)
            again = [v["state"] for k, v in farm_.queue.items() if k.startswith("again-")]
            assert again == ["failed", "queued"], again
            # Told on the board once a job, until a job of its name is accepted: and
            # whoever hands one in gets a command that fails.
            told = [(s["owner"], s["jobs"]) for s in farm_.status()["stuck"]
                    if s["why"].startswith("refused: ")]
            assert told == [("o", 1)], told
            wire.write_json(os.path.join(tmp, "status.json"), farm_.status())
            os.makedirs(os.path.join(tmp, "inbox"), exist_ok=True)
            try:
                farm.hand_in(tmp, [{"job": {"id": "b"}}, {"job": {"id": "a"}}])
            except ValueError as error:
                assert "1 of these 2 jobs refused: its pilot" in str(error), error
                assert "--new-pilot" in str(error) and "other 1 are queued" in str(error)
            else:
                raise AssertionError("a refused job was handed in without a word")
        finally:
            scheduler.REFERENCE_PILOT = real


def test_fight_gives_port_back():
    """However a fight ends, its port is no longer taken; a try whose runner writes no
    run.json gets one that says how it ended."""
    for ends in (0, OSError("broke")):
        with tempfile.TemporaryDirectory() as tmp:
            who = worker.Worker.__new__(worker.Worker)
            who.folder, who.counting, who.gate = tmp, threading.Lock(), None
            who.ports, who.held, who.aloft = {}, set(), {}
            who.log = lambda _: None
            who.turn = lambda draw: None
            who.unpack = lambda *_: tmp
            who.check_mark = who.clear = lambda *_: None
            who.lab = lambda *_: tmp
            who.command = lambda job, tools, programs, lab, number, out: out
            who.environment = lambda *_: {}

            def run_once(out, env, tools, console, stop, seconds, ends=ends):
                assert who.ports == {40: 22640}, who.ports
                open(console, "w").close()
                if ends != 0:
                    raise ends
                return ends

            who.run_once = run_once
            who.fly({**wire.filled(dict(JOB)), "id": "j"}, 40, threading.Event())
            assert who.ports == {}, who.ports
            about = wire.read_json(os.path.join(tmp, "results", "j", "try1", "run.json"))
            assert about["began"], about
            assert (about.get("rc"), "ended" in about) == \
                ((0, True) if ends == 0 else (None, False)), about


def test_renew_round():
    """Originals are added where the farm has no helper like the references', and no more
    than the round's share is ever unfinished."""
    plan = {"jobs": [{"scene": "ram", "ours": 2, "originals": 0, "speed": 4, "drawn": False,
                      "fly with": {"pilot": "p", "helper": "had"}},
                     {"scene": "time", "ours": 1, "originals": 0, "speed": 1, "drawn": True,
                      "fly with": {"pilot": "p", "helper": "gone"}}]}
    sets = renew.sets_of(renew.wanted(plan), lambda mark: mark == "had", "built")
    assert sorted((k, sorted((x["scene"], x["server"]) for x in v)) for k, v in
                  sets.items() if k[1]) == [(("p", "had", False), [("ram", "ours")] * 2)]
    assert sorted((x["scene"], x["server"]) for x in sets["p", None, False]) == \
        [("time", "ours")] + [("time", "stock")] * 3

    old = [{"scene": "rammed", "server": "ours", "speed": 1, "drawn": True, "pilot": "lost",
            "helper": "had"}]
    sets = renew.sets_of(old, lambda mark: True, "built", lambda mark: False)
    assert list(sets) == [(renew.REFERENCE_PILOT, None, False)] and \
        sorted(x["server"] for x in sets[renew.REFERENCE_PILOT, None, False]) == \
        ["ours"] + ["stock"] * 3, sets

    some = {"jobs": [{"scene": "time", "ours": 1, "originals": 1, "speed": 1, "drawn": True,
                      "fly with": {"pilot": "p", "helper": "gone"}}]}
    sets = renew.sets_of(renew.wanted(some), lambda mark: False, "built")
    assert sum(x["server"] == "stock" for v in sets.values() for x in v) == 3, sets

    taken = {"jobs": [{"scene": "late", "ours": 1, "originals": 1, "speed": 1, "drawn": True,
                       "fly with": {"capture": "True"}}]}
    sets = renew.sets_of(renew.wanted(taken), lambda mark: True, "built")
    assert [k[2] for k in sets] == [True], sets

    held, most = {}, []

    def hand_in(records):
        held[records[0]["job"]["id"]] = records[0]
        most.append(sum(x["state"] == "queued" for x in held.values()))

    def queue():
        ident = next(k for k, x in held.items() if x["state"] == "queued")
        held[ident].update(state="done", worker="box", rc=0, note="")
        return held

    for record in held.values():
        record["state"] = "queued"
    records = [{"job": {"id": str(i)}, "name": str(i), "state": "queued"} for i in range(5)]
    ended = renew.fly(records, 2, hand_in, queue, sleep=lambda _: None,
                      say=lambda *a, **k: None)
    assert len(ended) == 5 and max(most) == 2, most


def test_no_leftovers_ended_under_wine():
    """Wine names a hard-linked program's path for another seat's process: end none."""
    real = worker.under_wine
    try:
        worker.under_wine = lambda: True
        with tempfile.TemporaryDirectory() as tmp:
            lab = os.path.join(tmp, "stock-lab40")
            os.makedirs(lab)
            program = os.path.join(lab, os.path.basename(sys.executable))
            if os.name == "nt":
                asked = []
                real_dll, worker.ctypes.WinDLL = worker.ctypes.WinDLL, \
                    lambda *a, **k: asked.append(a)
                try:
                    assert worker.end_leftovers(lab) == [] and not asked, asked
                finally:
                    worker.ctypes.WinDLL = real_dll
            else:
                assert not os.path.exists(program) and worker.end_leftovers(lab) == []
    finally:
        worker.under_wine = real


def test_withdrawn_trust_holds_for_reference():
    with tempfile.TemporaryDirectory() as tmp:
        sched = scheduler.Farm(tmp, lambda _: None)
        sched.machines["here"] = {"paired": 7, "newcomer": True}
        open(sched.path("keys", "here.local"), "w").close()
        fast, slow = ({"pin": None, "job": {**JOB, "speed": s}} for s in (4, 1))
        assert sched.may_take("here", fast)
        wire.write_json(wire.trust_path(tmp, "here", "4"), {"good": False, "paired": 7})
        assert not sched.may_take("here", fast) and sched.may_take("here", slow)
        assert sched.may_take("here", {**fast, "pin": "here"})


def test_server_kit():
    with tempfile.TemporaryDirectory() as tmp:
        os.makedirs(os.path.join(tmp, "boot"))
        with open(os.path.join(tmp, "boot", "python.zip"), "wb") as f:
            f.write(b"x")
        for server in (True, False):
            path = farm.make_kit(tmp, "box", "127.0.0.1", 22190, 1, tmp, server=server)
            assert farm.read_kit(path).get("server") == ("1" if server else None)
        kit = farm.read_kit(farm.make_kit(tmp, "box", "127.0.0.1", 22190, 1, tmp,
                                          settings={"slots": 5, "drawn": None}))
        assert kit["slots"] == "5" and "drawn" not in kit


def test_kit_takes_every_setting():
    """Each number a kit may set has its word on the command line."""
    text = open(farm.__file__, encoding="utf-8").read()
    for key in farm.SETTABLE:
        assert f'arg("--{key.replace("_", "-")}"' in text, key


def test_pool_needs_an_owner():
    for env in ({"FARM": "x"}, {"FARM": "x", "FARM_OWNER": ""},
                {"FARM": "x", "FARM_OWNER": "two words"}):
        assert raises(farm.pool, "t", ["1:ram:ours"], env), env


def test_fair_and_grouped():
    with tempfile.TemporaryDirectory() as tmp:
        f = scheduler.Farm(tmp, log=lambda _: None)

        def add(ident, owner, priority=0, group=None):
            f.queue[ident] = {"job": {**JOB, "id": ident}, "name": ident, "state": "queued",
                              "worker": None, "heard": 0, "lost": 0, "had": [], "note": "",
                              "owner": owner, "priority": priority, "group": group,
                              "pin": None}

        for i in range(4):
            add(f"long{i}", "one", group="g" if i < 2 else None)
        add("short", "two")
        add("urgent", "three", priority=5)
        got = [j["id"] for j in f.poll("a", {"free": 3, "running": []})["jobs"]]
        assert got == ["urgent", "long0", "short"], got
        got = [j["id"] for j in f.poll("b", {"free": 2, "running": []})["jobs"]]
        assert got == ["long2", "long3"], ("long1 goes where long0 went", got)
        f.cancel("one")
        assert f.queue["long1"]["state"] == "failed"
        with open(os.path.join(tmp, "inbox", "x.json"), "w") as out:
            out.write('[{"job": {"command": "calc"}}]')
        f.take_in()
        assert os.listdir(os.path.join(tmp, "inbox")) == ["x.json.bad"]


def test_tidy():
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        marks = []
        for i in range(5):
            marks.append(r.farm.store.add({"a": b"old %d" % i}))
            w.unpack("tools", marks[-1])
            os.utime(os.path.join(folder, "tools", marks[-1][:16]), (1000 + i, 1000 + i))
        w.tidy()
        assert sorted(os.listdir(os.path.join(folder, "tools"))) == \
            sorted(m[:16] for m in marks[2:])
        assert not w.store.has(wire.sha(b"old 0"), 5) and w.store.has(wire.sha(b"old 4"), 5)


def test_qualify():
    import group_judge
    with tempfile.TemporaryDirectory() as tmp:
        lines, good = farm.judge({}, None)
        assert good is None and len(lines) == len(farm.QUALIFY), "nothing to hold it against"
        for scene in farm.QUALIFY:
            for n in range(group_judge.LEAST_REFERENCE):
                wire.write_json(os.path.join(tmp, f"r{n}-{scene}-stock-client", "run.json"),
                                {"began": n % group_judge.SITTINGS * group_judge.APART})
        runs = {(s, v): [f"{s}-{v}"] * group_judge.LEAST for s in farm.QUALIFY for v in wire.SERVERS}
        real = group_judge.judge

        def says(odd, verdict, why=""):
            group_judge.judge = lambda ref, found: (
                (verdict, [why]) if found[0] == odd else ("MATCHED", []))

        try:
            says(None, None)
            assert farm.judge(runs, tmp)[1] is True
            assert farm.judge({**runs, ("ram", "ours"): []}, [tmp])[1] is False
            says("ram-ours", "TOO FEW")
            assert farm.judge(runs, tmp)[1] is False
            # short of its runs only because the original's server went too fast in every
            # try of one: nothing is said of the machine. Any other run left out still does.
            folders = [os.path.join(tmp, f"fast{n}") for n in range(group_judge.LEAST)]
            short = {**runs, ("ram", "stock"): folders}
            for x in folders:
                wire.write_json(os.path.join(x, "run.json"), {})
            for x, why in zip(folders, (f"{wire.TOO_FAST}: 900 pictures a second",
                                        "machine too slow: pictures a second alpha 20")):
                wire.write_json(os.path.join(x, "run.json"), {"spoiled": why})
            says(folders[0], "TOO FEW", f"left out: {folders[0]}: spoiled: {wire.TOO_FAST}")
            assert farm.judge(short, tmp)[1] is None
            # beside a group of which nothing came back, that one decides
            assert farm.judge({**short, ("ram", "ours"): []}, tmp)[1] is False
            # and with all of them too fast there is none to judge: still nothing is said
            for x in folders:
                wire.write_json(os.path.join(x, "run.json"), {"spoiled": wire.TOO_FAST})
            group_judge.judge = lambda ref, found: (
                ("NO COMPARISON", [*(f"left out: {x}: spoiled" for x in folders),
                                   "NO COMPARISON: a group has no run to judge"])
                if found[0] == folders[0] else ("MATCHED", []))
            assert farm.judge(short, tmp)[1] is None
            for x in folders[1:]:
                wire.write_json(os.path.join(x, "run.json"), {})
            wire.write_json(os.path.join(folders[1], "run.json"),
                            {"spoiled": "machine too slow: pictures a second alpha 20"})
            group_judge.judge = lambda ref, found: (
                ("TOO FEW", [f"left out: {x}: spoiled" for x in folders[:2]])
                if found[0] == folders[0] else ("MATCHED", []))
            assert farm.judge(short, tmp)[1] is False
            short[("ram", "stock")] = folders[:-1]      # one did not come back at all
            says(folders[0], "TOO FEW", f"left out: {folders[0]}: spoiled: {wire.TOO_FAST}")
            assert farm.judge(short, tmp)[1] is False
            says("ram-ours", "NO COMPARISON", "NO COMPARISON: not the same helper: a | b")
            assert farm.judge(runs, tmp)[1] is None
            says("ram-ours", "NO COMPARISON", "NO COMPARISON: a group has no run to judge")
            assert farm.judge(runs, tmp)[1] is False
            says("deaths-stock", "DIFFERENT")
            lines, good = farm.judge(runs, tmp, 4)
            assert good is False and "deaths stock at speed 4: DIFFERENT" in lines
            # no original of its own machine: still not trusted, though another is unjudged
            group_judge.judge = lambda ref, found: (
                (group_judge.ELSEWHERE, []) if found[0] == "controls-stock" else
                ("NO COMPARISON", ["not the same helper: a | b"]) if found[0] == "ram-ours" else
                ("MATCHED", []))
            assert farm.judge(runs, tmp)[1] is False
        finally:
            group_judge.judge = real


def test_show():
    """Only drawn fights, and only where asked for, have their windows up."""
    with Round() as r:
        folder, _ = r.join()
        w = worker.Worker(folder)
        for show, draw, small in ((0, True, True), (1, True, False), (1, False, True)):
            w.config["show"] = show
            argv = w.command({**JOB, "draw": draw}, "t", "p", "lab", 60, "out")
            assert ("--minimize" in argv) is small, (show, draw)


def test_bot_fights():
    """A fight of bots takes no lab, game seat or pictures, goes to a machine nobody has
    tried, and only as many at once as it offers."""
    with Round() as r:
        out = os.path.join(r.tmp, "out")
        marks = {"tools": r.farm.store.add({"tools/bot_fight.py": RUNNER.encode(),
                                            "tools/stock_pilot/Local.py": b"any pilot"}),
                 "game": r.marks["game"]}
        builds = [("a", r.marks["programs"], "one"), ("b", r.marks["programs"], "two")]
        records = farm.make_bot_jobs("p", range(1, 4), out, marks, builds)
        assert [x["name"] for x in records[:3]] == ["p1-bots-a", "p1-bots-b", "p2-bots-a"]
        assert records[0]["group"] == records[1]["group"] != records[2]["group"]
        folder, _ = r.join(newcomer=True)
        w = worker.Worker(folder)
        farm.hand_in(r.state, records)
        w.once()
        leased = [x for x in r.farm.queue.values() if x["state"] == "leased"]
        assert len(leased) == worker.BOTS, "its own limit, though it has game seats"
        assert all(x["bots"] and x["lab"] >= worker.BOT_SEATS for x in w.running.values())
        assert r.until(w, lambda q: len(q) == 6 and
                       all(x["state"] == "done" for x in q.values())), r.queue()
        assert not os.path.exists(os.path.join(folder, "labs")), "no game copy"
        argv = wire.read_json(os.path.join(out, "p1-bots-a", "run.json"))["argv"]
        assert argv[argv.index("--seed") + 1] == "1"
        assert argv[argv.index("--ships") + 1] == "galaxy,warbird,sovereign,vorcha"
        job = records[0]["job"]
        for wrong in ({"mark": "bots 1 4 170 ../x"}, {"mark": "bots 1 4 170"},
                      {"mark": "bots 1 99 170 galaxy"},
                      {"mark": "bots 1 9 170 galaxy"}, {"server": "stock"}, {"draw": True}):
            assert raises(wire.check_job, {**job, **wrong}), wrong


def test_bot_fight_limits():
    """No more bots than a server has seats; and no game copy is needed to hand them in."""
    with Round() as r:
        said = subprocess.run(
            [sys.executable, "-B", os.path.join(farm.ROOT, "tools", "bot_fight.py"), "--bin",
             r.tmp, "--out", r.tmp, "--port", "1", "--seed", "1", "--count", "9"],
            capture_output=True, text=True, check=False)
        assert said.returncode == 2 and "1 to 8" in said.stderr, said.stderr
        binaries = os.path.join(r.tmp, "bin")
        os.makedirs(binaries, exist_ok=True)
        for name in ("openbc-server.exe", "openbc-bot.exe"):
            with open(os.path.join(binaries, name), "wb") as f:
                f.write(b"program")
        assert not os.path.exists(os.path.join(r.state, "game.id"))
        assert farm.bot_fights(argparse.Namespace(
            state=r.state, bin=binaries, build="one", against="", against_build="", tag="p",
            seeds="1", out=os.path.join(r.tmp, "out"), count=8, ships="galaxy", seconds=170,
            owner="", priority=0, machine="", wait=False)) in (None, 0)


def test_bot_fight_captains():
    """A ship named for a mission asks for the server's own captains in it: the server is
    started with them and its mission, and they are counted by its log."""
    assert bot_fight.mission_of("mission3") == 3
    assert bot_fight.mission_of("galaxy,warbird") is None
    server, _ = bot_fight.commands("b", "o", 1, 1, 8, "mission3", 60)
    assert server[server.index("--captains") + 1] == "8"
    assert server[server.index("--config") + 1] == os.path.join("o", "server.toml")
    assert server[server.index("--data") + 1] == os.path.join("b", "data", "vanilla-1.1")
    assert os.path.isabs(server[server.index("--manifest") + 1])
    assert "--captains" not in bot_fight.commands("b", "o", 1, 1, 8, "galaxy", 60)[0]
    assert server[server.index("--captain-seed") + 1] == "1"
    said = "[net] slot=1 player name: Captain Arden\n[net] slot=2 player name: Ann\n" \
           "[net] slot=3 player name: Captain Brisco\n" \
           "[net] slot=4 player name: Captain Dray\n"
    assert bot_fight.captains_flew(said, 8) == 0          # a name is not yet a ship
    said += "[game] Captain Arden spawned object (owner=Captain Arden)\n" \
            "[game] Captain Brisco spawned object (owner=Captain Brisco)\n" \
            "[game] Ann spawned object (owner=Ann)\n"
    assert bot_fight.captains_flew(said, 8) == 2
    said += "[net] Player disconnected: 127.0.0.1:5 (slot 1)\n"
    assert bot_fight.captains_flew(said, 8) == 1
    said += "[net] Peer slot 3 timed out (no packets)\n"
    assert bot_fight.captains_flew(said, 8) == 0


def test_load_limits():
    """A drawn job starts beside no more than the machine has shown, and a run it was too
    slow for is marked and flown again, twice at most."""
    with tempfile.TemporaryDirectory() as t:
        s = scheduler.Farm(os.path.join(t, "s"))

        def rec(name, state="queued", draw=False, scene="controls", priority=0):
            job = {**JOB, "id": name, "draw": draw, "scene": scene}
            s.queue[name] = {"job": job, "name": name, "out": t, "pin": "a", "owner": "o",
                             "priority": priority, "group": None, "state": state,
                             "worker": "a" if state == "leased" else None, "rc": None,
                             "note": "", "submitted": 0}
            return s.queue[name]

        for n in range(4):
            rec(f"f{n}", "leased")
        wire.write_json(s.path("beside.json"), {"a": {"drawn": 5, "scenes": {"drain": 3}}})
        rec("small")
        assert s.next_for("a", (False, True))["job"]["id"] == "small"
        rec("heavy", scene="drain", priority=1)
        assert s.next_for("a", (False, True)) is None, "it waits, nothing takes its place"
        del s.queue["heavy"]
        rec("drawn", draw=True, priority=1)
        assert s.next_for("a", (False, True))["job"]["id"] == "drawn", "4 beside"
        rec("f4", "leased"), rec("f5", "leased")
        assert s.next_for("a", (False, True)) is None
        job = {**JOB, "draw": True, "speed": 1}
        assert scheduler.too_slow(job, {"pictures": {"alpha": 59.0, "beta": 50.0}})
        assert not scheduler.too_slow(job, {"pictures": {"alpha": 65.0, "server": 3.0}})
        assert not scheduler.too_slow({**job, "draw": False}, {"pictures": {"alpha": 3.0}})
        assert scheduler.too_slow({**job, "speed": 4}, {"kept up": False})
        record = rec("x", "done")
        for n in (1, 2, 3):
            s.again_slow(record["job"]["id"], record)
            record = s.queue.get(f"x-s{n}", record)
        assert sorted(k for k in s.queue if k.startswith("x")) == ["x", "x-s1", "x-s2"]
        # the fleet's status is still written with a run waiting again
        assert any(j["id"] == "x-s2" for j in s.status()["jobs"])
        assert s.queue["x-s2"]["state"] == "queued"
        assert s.queue["x-s2"]["name"].endswith("-slow2")


def test_review_points():
    """A bot that was left outside or dropped out fails its fight; campaign once keeps
    where records go; two writers of the campaign's settings lose nothing."""
    said = "[bot] Bot: in game\n[bot] Bot2: in game\n"
    assert bot_fight.flew(said, 2) == 2 and bot_fight.flew(said, 4) == 2
    assert bot_fight.flew(said + "[bot] Bot2: closed: server full\n", 2) == 1
    with tempfile.TemporaryDirectory() as t:
        path = os.path.join(t, "campaign.json")
        wire.write_json(path, {"n": 0})

        def add():
            for _ in range(20):
                with wire.locked(path):
                    n = wire.read_json(path)["n"]
                    time.sleep(0.001)
                    wire.write_json(path, {"n": n + 1})

        threads = [threading.Thread(target=add) for _ in range(4)]
        for x in threads:
            x.start()
        for x in threads:
            x.join()
        assert wire.read_json(path) == {"n": 80} and not os.path.exists(path + ".lock")
        config = {}
        args = argparse.Namespace(what="once", out=os.path.join(t, "records"), build="b",
                                  hosts=["barn"])
        farm.set_campaign(args, config, {"programs": "p"})
        assert config["out"] == os.path.abspath(args.out)
        assert config["hosts"]["barn"]["once"] == {"name": "b", "programs": "p"}


def test_drawing_rule():
    """A proven scene is not drawn without a reason; one not proven is drawn three times
    a server, and the rest waits until it is."""
    with tempfile.TemporaryDirectory() as t:
        s = scheduler.Farm(os.path.join(t, "s"))
        wire.write_json(s.path("lists.json"), t)
        with open(os.path.join(t, "undrawn-scenes"), "w", encoding="utf-8") as f:
            f.write("drain\n")

        def rec(name, scene, server="ours", **more):
            job = {**JOB, "id": name, "draw": True, "scene": scene, "server": server}
            s.queue[name] = {"job": job, "name": name, "out": t, "pin": "this-pc", "owner": "o",
                             "priority": 0, "group": None, "state": "queued",
                             "worker": None, "rc": None, "note": "", "submitted": 0, **more}

        rec("p", "drain")
        rec("w", "drain", **{"drawn why": "proof"})
        for n in range(5):
            rec(f"u{n}", "controls")
        rec("o", "controls", "stock")
        assert s.drawing_rule()
        drawn = {k: (v["job"]["draw"], bool(v.get("held"))) for k, v in s.queue.items()}
        assert drawn["p"] == (False, False) and s.queue["p"]["pin"] is None
        assert drawn["w"] == (True, False) and drawn["o"] == (True, False)
        assert [drawn[f"u{n}"] for n in range(5)] == [(True, False)] * 3 + [(False, True)] * 2
        assert s.next_for("this-pc", (False,))["job"]["id"] == "p", "what waits is not given out"
        s.queue["u0"]["state"] = "failed"       # its flight is another's to take
        s.drawing_rule()
        assert s.queue["u3"]["job"]["draw"] and not s.queue["u3"]["held"]
        with open(os.path.join(t, "undrawn-scenes"), "a", encoding="utf-8") as f:
            f.write("controls\n")
        s.drawing_rule()
        assert all(not v["job"]["draw"] and not v.get("held") for k, v in s.queue.items()
                   if k[0] == "u" and v["state"] == "queued")


def test_drawn_client_checks():
    """A client check draws nothing unless asked. Drawn ones go only to a worker whose
    code flies them, their windows minimized where nothing is to be shown."""
    with tempfile.TemporaryDirectory() as t:
        marks = {"programs": "a" * 64, "tools": "b" * 64, "game": "c" * 64}
        def made(**how):
            return farm.make_check_jobs("p", ["seats race"], 1, t, marks, "one", **how)
        def env(job, show=0):
            return worker.Worker.environment(mock.Mock(config={"show": show}), job)
        plain, drawn = made()[0]["job"], made(draw=True)[0]["job"]
        assert plain["draw"] is False and drawn["draw"] is True
        wire.check_job(drawn)
        with mock.patch.dict(os.environ, {"OPENBC_MINIMIZE": "1", "OPENBC_NO_DRAW": "64"}):
            assert env(plain).get("OPENBC_NO_DRAW") == "64"
            assert "OPENBC_MINIMIZE" not in env(plain)
            assert "OPENBC_NO_DRAW" not in env(drawn) and env(drawn)["OPENBC_MINIMIZE"] == "1"
            assert "OPENBC_MINIMIZE" not in env(drawn, show=1)
            assert env(drawn, show=1)["OPENBC_SHOW"] == "1"
            assert "OPENBC_SHOW" not in env(drawn) and "OPENBC_SHOW" not in env(plain, show=1)
        # join and host checks minimize by themselves: not where the windows are to show
        for show, hidden in (({}, True), ({"OPENBC_SHOW": "1"}, False)):
            with mock.patch.dict(os.environ, show), \
                    mock.patch.object(stock_lab, "MINIMIZE", None), \
                    mock.patch.object(stock_lab, "FIRST_WINDOW", 0):
                stock_world.Table(mock.Mock(out=os.path.join(t, f"table{hidden}"), lane=0,
                                            port=22999), 3)
                assert stock_lab.MINIMIZE is hidden
                assert stock_lab.minimized(True) is hidden and not stock_lab.minimized(False)
            assert "OPENBC_MINIMIZE" not in env({**drawn, "runner": "scene"})
        s = scheduler.Farm(os.path.join(t, "s"))
        record = made(draw=True)[0]
        s.queue["0"] = {**record, "state": "queued", "priority": 0, "worker": None,
                        "job": {**record["job"], "id": "0"}}
        s.machines["a"] = {"third": True, "checks": True}
        assert s.next_for("a", (True,)) is None, "older code would refuse the job"
        s.machines["a"]["drawn checks"] = True
        assert s.next_for("a", (True,))["job"]["draw"]


def test_client_checks():
    """A client check is data: a tool and its words from a list, flown undrawn by a
    worker that knows them, with a second lab for the third client."""
    with tempfile.TemporaryDirectory() as t:
        marks = {"programs": "a" * 64, "tools": "b" * 64, "game": "c" * 64}
        records = farm.make_check_jobs("p", ["seats race", "roster names x y z",
                                             "host ports"], 1, t, marks, "one")
        assert [x["name"] for x in records[:2]] == ["p1-seats-race-stock",
                                                    "p1-seats-race-ours"]
        assert records[0]["group"] == records[1]["group"] and records[0]["third"]
        assert records[-1]["pin"] == "this-pc" and records[0]["pin"] is None
        job = records[0]["job"]
        for wrong in ({"mark": "seats race --out x"}, {"mark": "leave"}, {"tap": True},
                      {"scene": "seats"}, {"mark": "roster names x y"}):
            assert raises(wire.check_job, {**job, **wrong}), wrong
        assert wire.check_words("roster names x y z") == ("stock_roster.py",
                                                          ["--names", "x,y,z"])
        assert wire.check_words("roster waiting") == ("stock_roster.py", ["--waiting"])
        assert wire.check_words("host states") == ("stock_host.py", ["--scene", "states"])
        assert wire.check_words("seats halfway after 20") == (
            "stock_seats.py", ["--scene", "halfway", "--after", "20"])
        assert wire.check_words("join 2") == ("stock_join.py",
                                              ["--mission", "2", "--minimize"])
        for mark in ("seats middle", "seats twice after 0", "seats race after 120"):
            wire.check_job({**job, "mark": mark})
        for mark in ("seats race after 121", "join 4", "join"):
            assert raises(wire.check_job, {**job, "mark": mark}), mark
        s = scheduler.Farm(os.path.join(t, "s"))
        for n, record in enumerate(records):
            s.queue[str(n)] = {**record, "state": "queued", "priority": 0, "worker": None,
                               "job": {**record["job"], "id": str(n)}}
        s.machines["a"] = {"third": True}
        assert s.next_for("a", (False,)) is None, "a worker that does not know them"
        s.machines["a"]["checks"] = True
        assert s.next_for("a", (False,))["job"]["mark"] == "seats race"


def test_old_queue_and_alarm():
    """An old queue's jobs have no runner and are still polled past; a poll that fails for
    everybody, or nothing answered while work waits, is an alarm that goes again."""
    with tempfile.TemporaryDirectory() as t:
        os.makedirs(os.path.join(t, "s"))
        old = {k: v for k, v in {**JOB, "draw": True}.items() if k != "runner"}
        wire.write_json(os.path.join(t, "s", "queue.json"), {
            name: {"job": {**old, "id": name}, "name": name, "out": t, "pin": None,
                   "owner": "o", "priority": 0, "group": None, "state": state,
                   "worker": None, "rc": None, "note": "", "submitted": 0}
            for name, state in (("d", "done"), ("q", "queued"))})
        wire.write_json(os.path.join(t, "s", "lists.json"), t)
        with open(os.path.join(t, "undrawn-scenes"), "w", encoding="utf-8") as f:
            f.write("drain\n")
        s = scheduler.Farm(os.path.join(t, "s"), lambda x: None)
        s.take_in()
        s.status()
        assert s.queue["q"]["job"]["runner"] == "scene"
        s.watch()
        path = s.path("ALARM.txt")
        assert not os.path.exists(path)
        s.watch(s.answered + scheduler.QUIET + 1)
        assert os.path.exists(path) and s.status()["alarm"]
        s.watch()
        assert not os.path.exists(path)
        s.broken, s.fault = scheduler.BROKEN, "a: KeyError('runner')"
        s.watch()
        assert "KeyError" in s.alarm and "ALARM" in report.alarm_line(s.folder)


def test_seats_change():
    """The number of seats changes while fights hold some; a fight at speed counts as
    three."""
    s = worker.Seats(2)
    assert s.acquire(0) and s.acquire(0) and not s.acquire(0)
    s.limit = 3
    assert s.acquire(0) and not s.acquire(0)
    s.limit = 1
    s.release()
    s.release()
    assert not s.acquire(0), "over the limit until enough have ended"
    s.release()
    assert s.acquire(0)
    with tempfile.TemporaryDirectory() as t:
        f = scheduler.Farm(os.path.join(t, "s"), lambda x: None)
        for n in range(4):
            job = {**JOB, "id": f"f{n}", "speed": 4, "draw": False}
            f.queue[job["id"]] = {"job": job, "name": job["id"], "out": t, "pin": None,
                                  "owner": "o", "priority": 0, "group": None,
                                  "state": "queued", "worker": None, "rc": None,
                                  "note": "", "submitted": 0}
        out = f.poll("a", {"free": 7, "running": []})
        assert len(out["jobs"]) == 2, "7 seats hold two fights at speed"


def test_pr240_points():
    """A spoiled drawn flight does not use up the three; a pin that was asked for stays;
    a confirmation is not held; a tool is not told what it does not take."""
    with tempfile.TemporaryDirectory() as t:
        s = scheduler.Farm(os.path.join(t, "s"), lambda x: None)
        wire.write_json(s.path("lists.json"), t)
        with open(os.path.join(t, "undrawn-scenes"), "w", encoding="utf-8") as f:
            f.write("drain\n")

        def rec(name, scene, pin, **more):
            job = {**JOB, "id": name, "draw": True, "scene": scene}
            s.queue[name] = {"job": job, "name": name, "out": t, "pin": pin, "owner": "o",
                             "priority": 0, "group": None, "state": "queued",
                             "worker": None, "rc": None, "note": "", "submitted": 0, **more}

        for n in range(3):
            rec(f"d{n}", "controls", None, state="done", slow="too slow")
        rec("again", "controls", None)
        rec("asked", "drain", "attic")
        rec("screen", "drain", "this-pc")
        s.drawing_rule()
        assert s.queue["again"]["job"]["draw"] and not s.queue["again"].get("held")
        assert s.queue["asked"]["pin"] == "attic" and s.queue["screen"]["pin"] is None
        os.makedirs(os.path.join(t, "out", "r-1-slow1"))
        with open(os.path.join(t, "out", "r-1-slow1", "compared-renewal.txt"), "w") as f:
            f.write("TO BE CONFIRMED\n")
        more = renew.to_confirm(os.path.join(t, "out"), [
            {"name": "r-1", "job": {**JOB, "id": "r", "draw": True}}])
        assert len(more) == renew.CONFIRM and all(x["drawn why"] for x in more)
        tools = os.path.join(t, "tree", "tools")
        os.makedirs(tools)
        with open(os.path.join(tools, "stock_join.py"), "w", encoding="utf-8") as f:
            f.write('ap.add_argument("--minimize")\n')
        assert raises(farm.client_checks, argparse.Namespace(
            state=s.folder, bin=t, words=["join 2"], tools=os.path.join(t, "tree")))


def test_release():
    """A machine judged good with more beside it: what it flew below that is released,
    where its own halts allow; nothing else is touched."""
    with tempfile.TemporaryDirectory() as t:
        state = os.path.join(t, "s")
        os.makedirs(os.path.join(state, "trust"))
        wire.write_json(os.path.join(state, "machines.json"), {"a": {"paired": 7}})
        wire.write_json(wire.trust_path(state, "a", "1"),
                        {"good": True, "paired": 7, "at once": 24, "game": JOB["game"]})
        queue = {}
        runs = {"clean": (23, 100, 0), "beyond": (24, 100, 0), "halted": (20, 2000, 0),
                "failed": (20, 100, 1)}
        for name, (beside, halt, rc) in runs.items():
            folder = os.path.join(t, name)
            os.makedirs(folder)
            wire.write_json(os.path.join(folder, "run.json"), {
                "machine": "a", "machine trusted": False, "fights beside": beside,
                "halt ms": {"server": halt}, "rc": rc,
                # "beyond" is from before the pairing: another machine under this name
                "began": 3 if name == "beyond" else 10})
            # another took the job over after "a" had handed its run in
            queue[name] = {"worker": "b" if name == "clean" else "a", "folders": [folder],
                           "job": {**JOB, "runner": "scene", "scene": "drain", "speed": 1,
                                   "draw": False}}
        wire.write_json(os.path.join(state, "queue.json"), queue)
        assert [os.path.basename(x) for x in farm.release(state, "a", False)["released"]] \
            == ["clean"]
        assert not wire.read_json(os.path.join(t, "clean", "run.json"))["machine trusted"]
        assert farm.release(state, "a", False, since=11) == {"released": [], "out": []}
        found = farm.release(state, "a")
        assert len(found["out"]) == 2 and len(found["released"]) == 1
        about = wire.read_json(os.path.join(t, "clean", "run.json"))
        assert about["machine trusted"] and about["trust released"]["judged at once"] == 24
        assert not wire.read_json(os.path.join(t, "beyond", "run.json"))["machine trusted"]
        wire.write_json(wire.trust_path(state, "a", "1"), {"good": False, "paired": 7})
        assert raises(farm.release, state, "a")


def test_third_client():
    """A scene whose third player joins while the second is there gets a second lab for
    the seat, and goes only to a machine that says it can."""
    with Round() as r:
        scenes = {"three": [{"version": 1, "steps": [{"do": "join Gamma"}]}]}
        r.marks["tools"] = r.farm.store.add({"tools/stock_controls.py": RUNNER.encode(),
                                             "docs/validation/scenes.json":
                                             wire.canonical(scenes)})
        out = os.path.join(r.tmp, "out")
        text = json.dumps(scenes["three"][0], sort_keys=True).encode()
        job = {**JOB, **r.marks, "id": "g-0", "scene": "three", "server": "ours",
               "other": "client", "mark": f"three 1 {wire.sha(text)[:8]}"}
        farm.hand_in(r.state, [{"job": job, "name": "g0", "out": out, "pin": None,
                                "owner": "g", "priority": 0, "group": None, "third": True}])
        folder, _ = r.join()
        r.farm.poll("kitchen", {"free": 1, "running": []})
        assert r.farm.queue["g-0"]["state"] == "queued", "it says nothing of a third client"
        w = worker.Worker(folder)
        assert r.until(w, lambda q: q.get("g-0", {}).get("state") == "done"), r.queue()
        argv = wire.read_json(os.path.join(out, "g0", "run.json"))["argv"]
        lab = argv[argv.index("--third") + 1]
        assert lab.endswith("stock-lab140") and os.path.isdir(os.path.join(lab, "client"))


# Those that take the real ports of the seats: one after another, in one process.
PORTS = ("test_campaign_port_is_the_fights_table", "test_leftovers",
         "test_trust_and_yield")
LONG = ("test_campaign_worker", "test_round", "test_scheduler_lost", "test_bot_fights")


def run(names):
    """(name, None or why it failed) of each, in a process of the pool."""
    told = []
    for name in names:
        try:
            globals()[name]()
            told.append((name, None))
        except Exception:
            told.append((name, traceback.format_exc()))
        sys.stdout.flush()
    return told


def main():
    # Each case has folders of its own, and most of their time is waiting.
    names = sorted(k for k in globals() if k.startswith("test_"))
    groups = [list(PORTS)] + [[n] for n in sorted(
        (n for n in names if n not in PORTS), key=lambda n: n not in LONG)]
    with ProcessPoolExecutor(2) as together:
        told = dict(one for some in together.map(run, groups) for one in some)
    passed = 0
    for name in names:
        if told[name] is None:
            passed += 1
        else:
            print(told[name], end="", file=sys.stderr)
            print("FAILED", name)
    print(f"{passed}/{len(names)} passed")
    return 0 if passed == len(names) else 1


if __name__ == "__main__":
    sys.exit(main())
