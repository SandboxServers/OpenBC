#!/usr/bin/env python3
"""A small test farm: other PCs in the house fly the lab's undrawn fights.
See docs/guides/test-farm.md.

On the PC that hands out work (S is its folder, say B:/openbc/farm):

    farm.py scheduler --state S --listen 192.168.1.10   runs until stopped
    farm.py game --state S --from build-win/stock-lab    a clean copy of the game to serve
    farm.py kit KITCHEN --state S --out E:/              the file for a new machine
    farm.py submit --state S --bin BIN --out OUT TAG n:scene:server[:other] ...
    farm.py status --state S
    farm.py qualify KITCHEN --state S --bin BIN --out OUT --reference RUNS
    farm.py forget KITCHEN --state S                     its key stops working
    farm.py stop --state S

On a worker the join file does all of it; after that, in its openbc-farm folder:
start the join file again to work, stop-worker.cmd to end at once.
"""
import argparse
import glob
import json
import os
import re
import secrets
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)        # -E -s leaves the script's folder; be sure of it
import report                   # noqa: E402
import wire                     # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
GAMES = ("dedi", "client", "client2")
# What a copy of the game gathers while it is used, and nobody else should get.
NOT_SERVED = ("pilot.cfg", "orders.cfg", "lab.lock", "stbc.rpt", "screen shots", "saves",
              "masterserver.txt", "masterserver.original.txt", "local.py", "local.pyc")
NOT_SERVED_ENDS = (".log", ".bmp", ".jpg", ".dmp", ".new")
# Settings that say who and where: the lab's games are told these when started.
OWN_SETTINGS = (b"game path=", b"data path=", b"captain name", b"player name", b"game name",
                b"password", b"direct join address", b"display device=")
QUALIFY = ("controls", "deaths", "ram")     # scenes with a known verdict: MATCHED


def grader_of_groups():
    """tools/group_judge.py, whose numbers these are. Not at the top: a worker's kit has no
    tools but the farm's."""
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import group_judge
    return group_judge


def clean_options(data):
    """options.cfg without the pilot's sections and without names and paths."""
    out, pilot = [], False
    for line in data.split(b"\n"):
        if line.startswith(b"["):
            pilot = line.startswith(b"[Pilot ")
        if not pilot and not line.lower().startswith(OWN_SETTINGS):
            out.append(line)
    return b"\n".join(out)


def game_files(lab):
    """A clean copy of a lab's game, {where it goes: path or contents}."""
    out = {}
    for game in GAMES:
        top = os.path.join(lab, game)
        if not os.path.exists(os.path.join(top, "stbc.exe")):
            raise ValueError(f"no copy of the game in {top}")
        for path, folders, names in os.walk(top):
            folders[:] = [f for f in folders if f.lower() not in NOT_SERVED]
            for name in names:
                low = name.lower()
                if low in NOT_SERVED or low.endswith(NOT_SERVED_ENDS):
                    continue
                full = os.path.join(path, name)
                rel = os.path.relpath(full, lab).replace(os.sep, "/")
                if rel.lower() == f"{game}/options.cfg":
                    with open(full, "rb") as f:
                        out[rel] = clean_options(f.read())
                else:
                    out[rel] = full
        out[f"{game}/masterserver.txt"] = b"127.0.0.1\n"
    return out


def under(root, *patterns):
    out = {}
    for pattern in patterns:
        for full in glob.glob(os.path.join(root, *pattern.split("/")), recursive=True):
            if os.path.isfile(full) and "__pycache__" not in full:
                out[os.path.relpath(full, root).replace(os.sep, "/")] = full
    return out


def tools_files(root):
    """The runner and what it reads, from this worktree."""
    return under(root, "tools/*.py", "tools/stock_pilot/Local.py",
                 "docs/validation/scenes.json", "docs/validation/scenes/*.json",
                 "docs/validation/speed-limits.json",
                 "manifests/vanilla-1.1-answers.txt", "manifests/vanilla-1.1.json",
                 "manifests/known-scripts.txt",     # a server is started from here
                 "data/vanilla-1.1/**")


def programs_files(folder, need=("openbc-server.exe", "openbc-play.exe", "openbc-clock.dll",
                                "openbc-bot.exe")):
    out = under(folder, "*.exe", "*.dll", "data/**", "commit.txt",  # what it was built from
                "manifests/known-scripts.txt",      # and a mod's it may run
                "openbc-server", "openbc-bot")      # the Linux ones, see native_server.py
    for name in need:
        if name not in out:
            raise ValueError(f"{folder} has no {name}")
    return out


def built_when(exe):
    """When a program was built: a Windows one says so itself, which a copy keeps."""
    with open(exe, "rb") as f:
        head = f.read(4096)
    if head[:2] == b"MZ" and len(head) > 0x40:
        at = int.from_bytes(head[0x3c:0x40], "little")
        stamp = int.from_bytes(head[at + 8:at + 12], "little")
        if head[at:at + 4] == b"PE\0\0" and stamp > 1_000_000_000:
            return stamp
    return os.path.getmtime(exe)


def stale_server(folder, root=ROOT, build=""):
    """Is the server in this folder the one of the commit its commit.txt names? Raises
    ValueError where it is not, and gives what is to be said where that cannot be told.
    Without a commit.txt a program that names its commit is held against build, the
    job's label, where that label is a commit and nothing else."""
    sources = ("--", "src", "include", "Makefile")

    def git(*words):
        return subprocess.run(["git", "-C", root, *words], capture_output=True, text=True)

    names = ["openbc-server.exe"]
    if os.path.exists(os.path.join(folder, "data", "server.native")):
        names.append("openbc-server")       # the Linux one flies then, see native_server

    def says(name):
        with open(os.path.join(folder, name), "rb") as f:
            return re.search(rb"([0-9a-f]{7,40}) 20\d\d-\d\d-\d\d(\+?)", f.read())

    try:
        with open(os.path.join(folder, "commit.txt"), encoding="utf-8") as f:
            commit = f.read().split()[0]
    except (OSError, IndexError):
        if re.fullmatch(r"[0-9a-f]{7,40}", build or ""):
            for name in names:
                stamp = says(name)
                built = stamp and stamp.group(1).decode()
                if built and git("diff", "--quiet", built, build, *sources).returncode == 1:
                    raise ValueError(f"{os.path.join(folder, name)} was built from {built}, "
                                     f"not from the build {build} the job names: a stale build")
        return "no commit.txt: nothing says what this server was built from"
    # when the sources last changed on this line of the history: a merge counts from
    # when it was made, and a commit that leaves them alone does not count
    changed = git("log", "-1", "--first-parent", "--format=%ct", commit, *sources)
    if changed.returncode or not changed.stdout.strip():
        return f"commit.txt names {commit}, which {root} does not know"
    warnings = []
    for name in names:
        exe = os.path.join(folder, name)
        stamp = says(name)
        if stamp:       # it says itself
            built, changed_files = stamp.group(1).decode(), stamp.group(2)
            differ = git("diff", "--quiet", built, commit, *sources).returncode
            if differ == 1:
                raise ValueError(f"{exe} was built from {built}, not from {commit} as its "
                                 "commit.txt says: a stale build")
            if differ:      # git's own trouble, a commit it does not have
                warnings.append(f"{exe} names {built}, which git cannot hold against "
                                f"{commit}: it may be stale")
            if changed_files:
                warnings.append(f"{exe} was built from CHANGED FILES on top of {built}: "
                                "it need not be what that commit builds")
            continue
        if built_when(exe) < int(changed.stdout):
            raise ValueError(f"{exe} is older than the sources of {commit}: a stale build")
        weak = "" if name.endswith(".exe") else (", and that is its file's age, which a "
                                                  "copy can renew: a weak sign")
        warnings.append(f"{exe} does not say which commit it is from; only its age fits "
                        f"{commit}{weak}")
    return "; ".join(warnings) or None


def python_zip(target, prefix=None):
    """This PC's Python, cut down, as a folder that runs from anywhere: nothing to install."""
    prefix = prefix or sys.base_prefix
    skip = {"__pycache__", "site-packages", "test", "tests", "idlelib", "tkinter",
            "turtledemo", "ensurepip", "tcl"}
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as z:
        for name in os.listdir(prefix):
            if name.lower().endswith((".exe", ".dll")):
                z.write(os.path.join(prefix, name), name)
        for folder in ("DLLs", "Lib"):
            for path, folders, names in os.walk(os.path.join(prefix, folder)):
                folders[:] = [f for f in folders if f not in skip]
                for name in names:
                    low = name.lower()
                    if low.startswith(("tk", "tcl", "_tkinter")) or low.endswith(".pdb"):
                        continue
                    full = os.path.join(path, name)
                    z.write(full, os.path.relpath(full, prefix).replace(os.sep, "/"))


# What a machine is sent: all that farm.py and the worker import, see test_kit_imports.
KIT = ("farm.py", "wire.py", "worker.py", "telemetry.py", "lane.py", "report.py",
       "quiet.py")


def farm_zip(target):
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as z:
        for name in KIT:
            z.write(os.path.join(HERE, name), name)
        # loads a flight's telemetry from the machine that flew it (worker.hand_in)
        z.write(os.path.join(HERE, "..", "telemetry", "store.py"), "store.py")


JOIN = r"""@echo off
rem OpenBC test farm: joins this PC, "@NAME@". Carry this file over yourself; do not mail
rem or post it. It works once, until @UNTIL@.
rem name=@NAME@
rem scheduler=@ADDRESS@
rem kit=@KIT@
rem once=@ONCE@
setlocal
set "here=%~dp0openbc-farm"
if exist "%here%\worker.key" goto run
mkdir "%here%" 2>nul
cd /d "%here%" || goto fail
echo Downloading from @ADDRESS@ ...
%SystemRoot%\System32\curl.exe --noproxy "*" -sSf -o python.zip http://@ADDRESS@/boot/python.zip || goto fail
%SystemRoot%\System32\certutil.exe -hashfile python.zip SHA256 | %SystemRoot%\System32\findstr.exe /i /x "@PYTHON@" >nul || goto bad
%SystemRoot%\System32\curl.exe --noproxy "*" -sSf -o farm.zip http://@ADDRESS@/boot/farm.zip || goto fail
%SystemRoot%\System32\certutil.exe -hashfile farm.zip SHA256 | %SystemRoot%\System32\findstr.exe /i /x "@FARM@" >nul || goto bad
mkdir python 2>nul
mkdir farm 2>nul
%SystemRoot%\System32\tar.exe -xf python.zip -C python || goto fail
%SystemRoot%\System32\tar.exe -xf farm.zip -C farm || goto fail
del python.zip farm.zip
python\python.exe -E -s -B farm\farm.py join --dir . --kit "%~f0" || goto fail
:run
rem A kit for a machine nobody sits at only joins: a task or a service starts the worker,
rem under the account meant for it and not under whoever installs.
%SystemRoot%\System32\findstr.exe /b /l /c:"rem server=1" "%~f0" >nul && exit /b 0
cd /d "%here%" || goto fail
python\python.exe -E -s -B farm\farm.py work --dir .
pause
exit /b
:bad
echo The download is not what this file expects. Nothing was run.
:fail
echo Not done. See above.
pause
exit /b 1
"""


# What a machine nobody sits at is set to: always working, nothing drawn, few to begin with.
SERVER = {"idle_minutes": 0, "drawn": 0, "slots": 2}
SETTABLE = ("slots", "drawn", "idle_minutes", "first_lab", "min_free_lab_gb", "show", "campaign", "ahead")      # numbers a kit may set


def make_kit(state, name, address, port, hours, out, python=None, server=False,
             settings=None):
    """settings: worker.json values to start with, of SETTABLE.
    Writes join-NAME.cmd; returns its path."""
    if not wire.NAME.fullmatch(name) or not wire.safe_name(name):   # no NUL, COM1, ...
        raise ValueError("a machine's name: letters, digits, - and _, at most 32, and not "
                         "one Windows keeps for itself")
    wire.parse_address(f"{address}:{port}")
    keys = os.path.join(state, "keys")
    for other in os.listdir(keys) if os.path.isdir(keys) else []:
        if other.lower() == name.lower() + ".key" and other != name + ".key":
            raise ValueError(f"there is a machine {other[:-4]}: names differ in more "
                             "than capital letters")
    boot = os.path.join(state, "boot")
    os.makedirs(boot, exist_ok=True)
    python_path = os.path.join(boot, "python.zip")
    if python or not os.path.exists(python_path):
        python_zip(python_path, python)
    farm_zip(os.path.join(boot, "farm.zip"))
    once, kit = secrets.token_hex(32), secrets.token_hex(8)
    expires = time.time() + 3600 * hours
    wire.write_json(os.path.join(state, "pending", kit + ".json"),
                    {"name": name, "once": once, "expires": expires})
    text = JOIN
    for word, value in (("NAME", name), ("ADDRESS", f"{address}:{port}"), ("KIT", kit),
                        ("ONCE", once), ("UNTIL", time.strftime("%H:%M on %Y-%m-%d",
                                                                time.localtime(expires))),
                        ("PYTHON", wire.sha_file(python_path)),
                        ("FARM", wire.sha_file(os.path.join(boot, "farm.zip")))):
        text = text.replace(f"@{word}@", value)
    if server:
        text = text.replace("rem once=", "rem server=1\nrem once=")
    for key, value in (settings or {}).items():
        if value is not None:
            assert key in SETTABLE
            text = text.replace("rem once=", f"rem {key}={int(value)}\nrem once=")
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, f"join-{name}.cmd")
    with open(path, "w", encoding="ascii", newline="\r\n") as f:
        f.write(text)
    return path


def read_kit(path):
    with open(path, "rb") as f:
        lines = f.read().decode("ascii").splitlines()
    found = dict(x[4:].split("=", 1) for x in lines if x.startswith("rem ") and "=" in x)
    want = ("name", "scheduler", "kit", "once")
    return {**{k: found[k] for k in want},
            **{k: found[k] for k in ("server", *SETTABLE) if k in found}}


def use_up(path, once):
    """Take the secret out of the join file, without moving anything in it: it is running."""
    with open(path, "rb") as f:
        data = f.read()
    with open(path, "r+b") as f:
        f.write(data.replace(once.encode(), b"used".ljust(len(once), b"-")))


def join(folder, kit_path, extra=None):
    """Pair this machine, after it has been looked at."""
    import urllib.request
    import worker
    kit = read_kit(kit_path)
    config = {"name": kit["name"], "scheduler": kit["scheduler"], **worker.DEFAULTS,
              **(SERVER if kit.get("server") else {}),
              **{k: int(kit[k]) for k in SETTABLE if k in kit}, **(extra or {})}
    wrong, notes = worker.preflight(folder, config)
    print("This PC:", json.dumps(worker.machine_info(folder)))
    for text in notes:
        print("note:", text)
    if wrong:
        print("Not joined. What is missing:", *("  - " + x for x in wrong), sep="\n")
        return 1
    once, nonce = bytes.fromhex(kit["once"]), secrets.token_hex(32)
    host, port = wire.parse_address(kit["scheduler"])
    asked = {"kit": kit["kit"], "name": kit["name"], "nonce": nonce,
             "proof": wire.pair_hello(once, kit["name"], kit["kit"], nonce)}
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open(f"http://{host}:{port}/pair", wire.canonical(asked), 30) as answer:
            said = json.loads(answer.read())
    except OSError as error:
        print(f"Not joined: the scheduler did not take this file ({error}). It works once "
              "and for a limited time: make a new one.")
        return 1
    if not wire.hmac.compare_digest(said["proof"], wire.pair_answer(
            once, kit["name"], kit["kit"], nonce, said["nonce"])):
        print("Not joined: the answer is not from the scheduler that made this file.")
        return 1
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "worker.key"), "w", encoding="ascii") as f:
        f.write(wire.lasting_key(once, kit["name"], nonce, said["nonce"]).hex())
    wire.write_json(os.path.join(folder, "worker.json"), config)
    with open(os.path.join(folder, "stop-worker.cmd"), "w", encoding="ascii",
              newline="\r\n") as f:
        f.write('@echo off\ntype nul > "%~dp0stop"\necho Asked the worker to stop.\n')
    use_up(kit_path, kit["once"])
    print(f"Joined as {kit['name']}.")
    return 0


def start_file(state, address, port):
    """Writes start-scheduler.cmd in the scheduler's folder: a shortcut to it in
    shell:startup starts the scheduler at logon."""
    wire.parse_address(f"{address}:{port}")
    path = os.path.join(os.path.abspath(state), "start-scheduler.cmd")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\r\n") as f:
        f.write(f'@echo off\nchcp 65001 >nul\n"{sys.executable}" -B '
                f'"{os.path.join(HERE, "farm.py")}" scheduler --state "{os.path.abspath(state)}" '
                f'--listen {address} --port {port}\npause\n')
    return path


def scene_lists(shared):
    """(scenes flown without drawing, {scene: highest speed}) as the lab lists them."""
    def read(name):
        try:
            with open(os.path.join(shared, name), encoding="utf-8") as f:
                return [x.split() for x in f.read().splitlines() if x.split()]
        except OSError:
            return []
    return ({x[0] for x in read("undrawn-scenes")},
            {x[0]: int(x[1]) for x in read("speed-scenes") if len(x) == 2})


def make_jobs(tag, words, out, marks, build, speed=1, seed=0, pin=None, lists=None,
              owner=None, priority=0, switches=(), minutes=30, paired=False, draw=False,
              link=None, tap=False, new_pilot=False, why=""):
    """Records for the inbox, from n:scene:server[:other] as pool.py has them; the folders
    are named as pool.py names them, so that the same scripts grade them. paired: the
    jobs of one n and scene are flown on one machine. With lists, a scene not listed as
    the same undrawn is flown drawn, as pool.py does."""
    sys.path.insert(0, os.path.join(ROOT, "tools"))     # on the scheduler's PC only
    import scenes
    records = []
    stamp = f"{int(time.time()):x}{secrets.token_hex(2)}"
    for i, word in enumerate(words):
        n, scene, server, *other = word.split(":")
        other = other[0] if other else "client"
        world = scene in wire.WORLD
        if not world and scene not in scenes.SCENES:
            raise ValueError(f"{scene}: not a scene of stock_controls.py or stock_world.py")
        third = other == "client" and not world and wire.needs_third(scenes.SCENES[scene][-1])
        drawn = draw
        if lists:
            undrawn, speeds = lists
            drawn = draw or scene not in undrawn
            if draw and scene in undrawn and i == next(
                    k for k, w in enumerate(words) if w.split(":")[1] == scene):
                print(f"note: {scene} is trusted without pictures (undrawn-scenes): flown drawn "
                      "as asked, it waits for this PC's screen", file=sys.stderr)
            if speed > 1 and (drawn or speed > speeds.get(scene, 1)):
                raise ValueError(f"{scene} is not listed for speed {speed}")
        job = {"id": f"j{stamp}-{i}", "runner": "world" if world else "scene",
               "scene": scene, "server": server, "other": other, "speed": speed,
               "seed": seed, "minutes": minutes, "switches": list(switches), "draw": drawn,
               "link": link or {}, "tap": tap, "session": 0, "mod": "",
               "mark": "" if world else scenes.name_of(scene, scenes.SCENES[scene][-1]),
               "build": build.replace("/", "-"), **marks}    # a branch in it is welcome
        wire.check_job(job)
        records.append({"job": job,
                        "name": f"{tag}{n}-{scene}-{server}" + ("" if world else f"-{other}"),
                        "out": os.path.abspath(out), "pin": pin,
                        "owner": owner or tag, "priority": priority,
                        **({"third": True} if third else {}),
                        **({"new_pilot": True} if new_pilot else {}),
                        **({"drawn why": why[:200]} if why and drawn else {}),
                        "group": f"{stamp}-{n}-{scene}" if paired else None})
    return records


def hand_in(state, records):
    path = os.path.join(state, "inbox", records[0]["job"]["id"] + ".json")
    wire.write_json(path, records)
    idents = {r["job"]["id"] for r in records}
    never = never_flown(state, idents)
    refused = {why: n for why, n in never.items() if why.startswith("refused: ")}
    if refused:     # they are failed already: whoever hands in must not go on unawares
        rest = len(records) - sum(refused.values())
        raise ValueError("; ".join(f"{n} of these {len(records)} jobs {why}"
                                   for why, n in refused.items())
                         + (f". The other {rest} are queued." if rest else ". None is queued."))
    for why, n in never.items():
        print(f"WARNING: {n} of these {len(records)} jobs will not be flown as things are: "
              f"{why}", flush=True)


def never_flown(state, idents, patience=15):
    """{why: how many} of the jobs just handed in that the scheduler refused ("refused:
    ...") or says no machine will fly; {} at once where no scheduler is writing its status."""
    path = os.path.join(state, "status.json")
    until = time.time() + patience
    while True:
        status = wire.read_json(path, {})
        if time.time() - status.get("written", 0) > 60:
            return {}
        seen = [j for j in status.get("jobs", []) if j.get("id") in idents]
        if len(seen) >= len(idents) or time.time() > until:
            found = {}
            for job in seen:
                why = job.get("stuck")
                if job.get("state") == "failed" and str(job.get("note")).startswith("refused: "):
                    why = job["note"]
                if why:
                    found[why] = found.get(why, 0) + 1
            return found
        time.sleep(1)


def wait(state, idents, every=5, say=None):
    told = set()
    while len(told) < len(idents):
        queue = wire.read_queue(state)
        for ident in idents:
            record = queue.get(ident)
            if record and (record["state"] in ("done", "failed") or record.get("held")) \
                    and ident not in told:
                told.add(ident)
                print(say(record) if say else
                      f"{record['name']}: {record['state']} on {record['worker']}, "
                      f"rc={record['rc']} {record['note']}", flush=True)
        if len(told) < len(idents):
            time.sleep(every)
    return queue


def wish_system(records, system):
    """These jobs go only to machines whose system begins with system, as "Windows-10"."""
    if system:
        for record in records:
            record["system"] = system


def pool(tag, words, env=os.environ):
    """As the shared pool.py, with its environment and its words: OUT, BIN, BUILD, OTHER,
    OPENBC_GAME_SPEED, DRAW, LINK; FARM is the scheduler's folder."""
    state, owner = env.get("FARM"), env.get("FARM_OWNER", "")
    if not state:
        raise ValueError("FARM: the scheduler's folder")
    if not wire.NAME.fullmatch(owner):
        raise ValueError("FARM_OWNER: whose jobs these are, the session's short word "
                         "(m0, combat, headless, ...): see docs/guides/test-farm.md")
    link, tap = wire.parse_link(env.get("LINK", ""))
    other = env.get("OTHER", "client")
    words = [w if w.count(":") > 2 else f"{w}:{other}" for w in words]
    speed = int(env.get("OPENBC_GAME_SPEED") or 1)
    shared = wire.read_json(os.path.join(state, "lists.json"))
    if not shared:
        raise ValueError("farm.py lists first: where undrawn-scenes is")
    args = argparse.Namespace(bin=env["BIN"])
    records = make_jobs(tag, words, env["OUT"], register(state, args), env.get("BUILD", ""),
                        speed, lists=scene_lists(shared), owner=owner,
                        priority=int(env.get("FARM_PRIORITY") or 0),
                        switches=[k for k, name in sorted(wire.SWITCHES.items()) if env.get(name)],
                        paired=True, link=link, tap=tap,
                        draw=bool(env.get("DRAW") or env.get("DRAW_WHY")),
                        why=env.get("DRAW_WHY", ""),
                        new_pilot=bool(env.get("OPENBC_NEW_PILOT")))
    wish_system(records, env.get("FARM_SYSTEM"))
    hand_in(state, records)

    def say(record):
        took = (record.get("ended") or 0) - (record.get("started") or record.get("ended") or 0)
        n = record["name"][len(tag):].split("-")[0]
        return (f"{n} {record['job']['scene']} {record['job']['server']}: rc={record['rc']} "
                f"{took} s {record['note']}")

    queue = wait(state, [r["job"]["id"] for r in records], say=say)
    return 0 if all(queue[r["job"]["id"]]["state"] == "done" for r in records) else 1


def tunnel_command(host, port, ssh="ssh"):
    """ssh that lets a worker on host reach this PC's scheduler at its own 127.0.0.1:port,
    with nothing opened on either side but the ssh both have already."""
    if not wire.re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._@-]{0,62}", host):
        raise ValueError("a host is a name from ~/.ssh/config")
    return [ssh, "-N", "-T", "-o", "BatchMode=yes", "-o", "ExitOnForwardFailure=yes",
            "-o", "ServerAliveInterval=15", "-o", "ServerAliveCountMax=3",
            "-o", "ConnectTimeout=20", "-R", f"127.0.0.1:{port}:127.0.0.1:{port}", host]


TUNNEL_WAIT = 60    # the longest a tunnel that keeps failing is left closed


def tunnel(state, hosts, port, command=tunnel_command):
    """Keep a tunnel to each host, opened again when it drops, until tunnel.stop."""
    stop = os.path.join(state, "tunnel.stop")
    if os.path.exists(stop):
        os.remove(stop)
    lines = {host: command(host, port) for host in hosts}
    running, again = {}, {host: (0.0, 5) for host in hosts}     # not before, wait
    try:
        while not os.path.exists(stop):
            for host, line in lines.items():
                process, began = running.get(host, (None, 0.0))
                if process and process.poll() is None:
                    continue
                if process:
                    wait = 5 if time.time() - began > 60 else \
                        min(again[host][1] * 2, TUNNEL_WAIT)
                    print(f"{host}: the tunnel ended ({process.returncode}), again in "
                          f"{wait} s", flush=True)
                    if wait == TUNNEL_WAIT:     # it keeps failing: say what to look at
                        print(f"{host}: still no tunnel. If ssh says the port forwarding "
                              f"failed, a dead ssh session of ours there may still hold port "
                              f"{port}: see docs/guides/test-farm.md", flush=True)
                    again[host] = (time.time() + wait, wait)
                    del running[host]
                if time.time() >= again[host][0]:
                    running[host] = (subprocess.Popen(line, stdin=subprocess.DEVNULL),
                                     time.time())
            time.sleep(1)
    except KeyboardInterrupt:
        pass
    finally:
        for process, _ in running.values():
            process.kill()


def local(state, folder, address, port, gate=None, slots=None, drawn=0, name="this-pc"):
    """A worker on the scheduler's own PC: paired by writing both ends at once. It works
    all the time, at normal priority, and shares the lab's slots through gate."""
    wire.parse_address(f"{address}:{port}")
    key = secrets.token_hex(32)
    for where, file in ((os.path.join(state, "keys"), name + ".key"), (folder, "worker.key")):
        os.makedirs(where, exist_ok=True)
        with open(os.path.join(where, file), "w", encoding="ascii") as f:
            f.write(key)
    # This PC is what others are judged against: never a newcomer, whatever it did before.
    open(os.path.join(state, "keys", name + ".local"), "w").close()
    wire.write_json(os.path.join(folder, "worker.json"),
                    {"name": name, "scheduler": f"{address}:{port}", "slots": slots,
                     "drawn": drawn,
                     "idle_minutes": 0, "priority": "normal",
                     "gate": gate and os.path.abspath(gate)})


def make_bot_jobs(tag, seeds, out, marks, builds, count=4, ships=("galaxy", "warbird",
                  "sovereign", "vorcha"), seconds=170, owner=None, priority=0, pin=None):
    """Records for the inbox: fights of bots only. builds: (label, programs' hash, name of
    the build) each; more than one flies every seed with each, on one machine."""
    records = []
    stamp = f"{int(time.time()):x}{secrets.token_hex(2)}"
    for i, seed in enumerate(seeds):
        for j, (label, programs, build) in enumerate(builds):
            job = {"id": f"j{stamp}-{i}-{j}", "runner": "bots", "scene": "bots",
                   "server": "ours", "other": "bot", "speed": 1, "seed": 0,
                   "minutes": seconds // 60 + 4, "switches": [], "draw": False, "tap": False,
                   "link": {}, "session": 0, "mod": "", "build": build.replace("/", "-"),
                   "mark": " ".join(["bots", str(seed), str(count), str(seconds), *ships]),
                   **marks, "programs": programs}
            wire.check_job(job)
            records.append({"job": job, "name": f"{tag}{seed}-bots" + (f"-{label}" if label else ""),
                            "out": os.path.abspath(out), "pin": pin, "owner": owner or tag,
                            "priority": priority,
                            "group": f"{stamp}-{seed}" if len(builds) > 1 else None})
    return records


def make_check_jobs(tag, words, runs, out, marks, build, servers=("stock", "ours"),
                    pin=None, owner=None, priority=0, draw=False):
    """Records for the client checks: each of words ("seats race"), runs times a server,
    the two of a run on one machine. host ports asks Windows, so it flies on this PC."""
    records = []
    stamp = f"{int(time.time()):x}{secrets.token_hex(2)}"
    for i, word in enumerate(words):
        label = word.replace(" ", "-")
        for n in range(1, runs + 1):
            for server in servers:
                job = {"id": f"k{stamp}-{len(records)}", "runner": "check", "scene": "check",
                       "server": server, "other": "client", "speed": 1, "seed": 0,
                       "minutes": 30, "switches": [], "draw": draw, "tap": False,
                       "link": {}, "session": 0, "mod": "", "mark": word,
                       "build": build.replace("/", "-"), **marks}
                wire.check_job(job)
                records.append({"job": job, "name": f"{tag}{n}-{label}-{server}",
                                "out": os.path.abspath(out),
                                "pin": pin or ("this-pc" if word == "host ports" else None),
                                "owner": owner or tag, "priority": priority,
                                "third": not word.startswith("join "),
                                "new_pilot": True, "group": f"{stamp}-{i}-{n}"})
    return records


def client_checks(a):
    """farm.py check: hand them in, and with --wait wait for them."""
    marks = register(a.state, argparse.Namespace(bin=a.bin))
    for word in a.words:
        tool, told_it = wire.check_words(word)
        with open(os.path.join(a.tools or ROOT, "tools", tool), encoding="utf-8") as f:
            text = f.read()
        unknown = [x for x in told_it if not x.isdigit() and "," not in x
                   and f'"{x}"' not in text]
        if unknown:
            raise ValueError(f"{tool} of {a.tools or ROOT} does not take {unknown[0]}: "
                             f"{word!r} needs another --tools")
    if a.tools:     # the branch that has the checks, unpacked
        files = tools_files(a.tools)
        missing = sorted({wire.check_words(w)[0] for w in a.words}
                         - {os.path.basename(x) for x in files})
        if missing:
            raise ValueError(f"{a.tools} has no {', '.join(missing)}")
        marks["tools"] = wire.Store(os.path.join(a.state, "store")).add(files)
    records = make_check_jobs(a.tag, a.words, a.runs, a.out, marks, a.build,
                              a.servers.split(","), a.machine, a.owner, a.priority, a.drawn)
    hand_in(a.state, records)
    print(f"{len(records)} checks handed in")
    if a.wait:
        queue = wait(a.state, [r["job"]["id"] for r in records])
        return 0 if all(queue[r["job"]["id"]]["state"] == "done" for r in records) else 1
    return 0


def bot_fights(a):
    """farm.py bots: hand them in, and with --wait wait for them."""
    store = wire.Store(os.path.join(a.state, "store"))
    # A job names a game; a fight of bots never fetches it, so none yet is an empty one.
    game = wire.read_json(os.path.join(a.state, "game.id")) or store.add({})
    tools = store.add(tools_files(ROOT))
    folders = [("a", a.bin, a.build)]
    if a.against:
        folders.append(("b", a.against, a.against_build))
    builds = [(label if a.against else "",
               store.add(programs_files(folder, ("openbc-server.exe", "openbc-bot.exe"))), name)
              for label, folder, name in folders]
    first, _, last = a.seeds.partition("-")
    records = make_bot_jobs(a.tag, range(int(first), int(last or first) + 1), a.out,
                            {"tools": tools, "game": game}, builds, a.count,
                            a.ships.split(","), a.seconds, a.owner, a.priority, a.machine)
    hand_in(a.state, records)
    print(f"{len(records)} fights handed in")
    if a.wait:
        queue = wait(a.state, [r["job"]["id"] for r in records],
                     say=lambda r: f"{r['name']}: rc={r['rc']} {r['note']}")
        return 0 if all(queue[r["job"]["id"]]["state"] == "done" for r in records) else 1
    return 0


def register(state, args):
    """The bundles for a submission; returns their hashes."""
    store = wire.Store(os.path.join(state, "store"))
    game = wire.read_json(os.path.join(state, "game.id"))
    if not game:
        raise ValueError("no game copy yet: farm.py game --from a lab")
    programs = programs_files(args.bin)
    warning = stale_server(args.bin, build=getattr(args, "build", ""))
    if warning:
        print(f"WARNING: {warning}", file=sys.stderr)
    # the file list too: a server that tells starts in a folder of its programs alone
    lists = {**under(ROOT, "manifests/*.json"), **under(args.bin, "manifests/*.json")}
    return {"programs": store.add({**lists, **programs}),
            "tools": store.add(tools_files(ROOT)), "game": game}


def mark_modded(state, records, mod, lab):
    """These jobs are of a modded game, the copy in lab: its files are kept beside the
    stock game's and go only to the machines that hold the mod."""
    if not (mod and lab):
        raise ValueError("--mod and --game go together")
    game = wire.Store(os.path.join(state, "store")).add(game_files(lab))
    for record in records:
        record["job"].update(mod=mod, game=game)
        wire.check_job(record["job"])


def would_be(state, game, programs, scenes_flown):
    """What run.json would say, of all the grader wants alike, for a fight of these
    programs on the game copy the workers fetch: {key: value or, for scene, {scene: it}}."""
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import scenes
    import stock_controls
    store = wire.Store(os.path.join(state, "store"))
    with open(store.bundle_path(game), "rb") as f:
        files = wire.manifest(f.read(), game)
    wanted = {rel: mark for rel, mark in files.items()
              if rel.lower().endswith("/stbc.exe") or "/scripts/" in rel.lower()}
    with tempfile.TemporaryDirectory() as tmp:
        wire.place(store, wanted, tmp)

        def both(mark, *under):
            return " ".join(sorted({str(mark(os.path.join(tmp, x, *under)))
                                    for x in ("client", "client2")}))

        return {
            **({"capture": True} if stock_controls.stock_lab.capturing(
                os.path.join(programs, "openbc-play.exe")) else {}),
            "scene": {x: scenes.name_of(x, scenes.SCENES[x][-1]) for x in scenes_flown},
            "records": stock_controls.RECORDS,
            "pilot": stock_controls.digest(stock_controls.stock_lab.PILOT),
            "helper": str(stock_controls.digest(
                os.path.join(programs, "openbc-play.exe"),
                os.path.join(programs, "openbc-clock.dll"))),
            "client_scripts": both(stock_controls.scripts_digest, "scripts"),
            "client_build": both(stock_controls.digest, "stbc.exe"),
            "reference_build": stock_controls.digest(os.path.join(tmp, "dedi", "stbc.exe")),
        }


def references(reference, scene):
    """The runs of the original to hold a scene against, and those left out: a run that
    itself halted longer than the scene allows says nothing about another. reference: the
    folders they lie in."""
    with open(os.path.join(ROOT, "docs", "validation", "speed-limits.json"),
              encoding="utf-8") as f:
        limit = json.load(f).get(scene, {}).get("halt_ms")
    counted, left_out = [], []
    for where in [reference] if isinstance(reference, str) else reference or []:
        for folder in sorted(glob.glob(os.path.join(where, f"*-{scene}-stock-*"))):
            halts = wire.read_json(os.path.join(folder, "run.json"), {}).get("halt ms") or {}
            worst = max((x for x in halts.values() if x is not None), default=0)
            (left_out if limit and worst > limit else counted).append(folder)
    return counted, left_out


def too_few(scene, counted, halted):
    """What is wrong with a scene's reference, None if it is enough."""
    group_judge = grader_of_groups()
    sittings = group_judge.sittings(
        [wire.read_json(os.path.join(x, "run.json"), {}) for x in counted])
    if len(counted) >= group_judge.LEAST_REFERENCE and sittings >= group_judge.SITTINGS:
        return None
    return (f"{scene}: {len(counted)} runs of the original from {sittings} sittings to hold "
            f"it against, {group_judge.LEAST_REFERENCE} from {group_judge.SITTINGS} are needed"
            + (f" ({len(halted)} more halted too long to count)" if halted else ""))


def unlike(expected, reference):
    """Why runs made as expected could not be held against the reference, [] if they can.
    Asked before anything is flown: the grader would only say it afterwards."""
    out = []
    for scene, name in expected["scene"].items():
        found, halted = references(reference, scene)
        few = too_few(scene, found, halted)
        if few:
            out.append(few)
            continue
        for folder in found:
            about = wire.read_json(os.path.join(folder, "run.json"), {})
            for key, value in {**expected, "scene": name}.items():
                if about.get(key) != value:
                    out.append(f"{folder}: not the same {key}: {about.get(key)} there, "
                               f"{value} here")
    return out


def judge(runs, reference, speed=1):
    """What a new machine's runs say: all of one scene on one server held together against
    all runs of the original flown on this PC, as tools/group_judge.py does. Nothing is
    flown again: dropping the odd run would hide what is measured. runs: {(scene, server):
    [folders]}. ([lines], trusted); trusted is None where nothing shows a difference and
    not all could be judged, which says nothing about the machine."""
    group_judge = grader_of_groups()
    lines, verdicts = [], []
    for scene in QUALIFY:
        theirs, halted = references(reference, scene)
        lines += [f"{scene}: of the original, not counted for halting too long: {x}"
                  for x in halted]
        few = too_few(scene, theirs, halted)
        if few:
            lines.append(few)
            verdicts.append(None)
            continue
        for server in wire.SERVERS:
            found = runs.get((scene, server), [])
            verdict, said = group_judge.judge(theirs, found) if found else (
                group_judge.TOO_FEW, ["TOO FEW: no run came back"])
            lines += [f"{scene} {server} at speed {speed}: {verdict}", *said]
            if verdict == group_judge.NO_COMPARISON and any(
                    "not the same" in x or "both servers" in x for x in said):
                verdict = None      # not the machine's doing
            short = verdict == group_judge.TOO_FEW or (
                verdict == group_judge.NO_COMPARISON and any("no run to judge" in x for x in said))
            if short and only_hosts_too_fast(found, said):
                verdict = None      # nor is this: the original ran fast in every try
            verdicts.append(verdict and verdict == group_judge.MATCHED)
            # A new machine has no originals of its own: that it differs from this PC's
            # is what keeps it from being trusted.
            if verdict in (group_judge.DIFFERENT, group_judge.ELSEWHERE):
                verdicts.append(group_judge.DIFFERENT)
    if group_judge.DIFFERENT in verdicts or False in verdicts:     # one that failed decides
        return lines, False
    return lines, None if None in verdicts else all(verdicts)


def only_hosts_too_fast(found, said):
    """Whether a group is short of its runs for nothing but originals' servers that ran too
    fast to count: enough came back, and every one the grader left out is such a run. A run
    the machine was too slow for, and one that did not fly, still count against it."""
    left = [x for x in found if any(line.startswith(f"left out: {x}: ") for line in said)]
    fast = [x for x in left if str(wire.read_json(os.path.join(x, "run.json"), {}).get(
        "spoiled", "")).startswith(wire.TOO_FAST)]
    return bool(left) and fast == left and len(found) >= grader_of_groups().LEAST


def campaign(args):
    """Set what the campaign flies and where; the scheduler reads it at the next poll."""
    path = os.path.join(args.state, "campaign.json")
    os.makedirs(args.state, exist_ok=True)
    config = wire.read_json(path, {})
    marks = None
    if args.what in ("build", "once", "keep"):
        if args.what != "build" and not (args.hosts and args.tools
                                        and all(wire.NAME.fullmatch(x) for x in args.hosts)):
            raise ValueError(f"campaign {args.what} takes HOSTS, --bin, --build and --tools")
        if not args.bin or not args.build or not (args.out or config.get("out")):
            raise ValueError("campaign build takes --bin, --build and, the first time, --out")
        args.build = args.build.replace("/", "-")    # as a job's build is written
        if not wire.BUILD.fullmatch(args.build):
            raise ValueError(f"{args.build}: a build's name is letters, digits, . _ ( ) + -")
        marks = register(args.state, args)
        if args.tools:
            files = tools_files(args.tools)
            if "tools/campaign_session.py" not in files:
                raise ValueError(f"{args.tools} has no tools/campaign_session.py")
            marks["tools"] = wire.Store(os.path.join(args.state, "store")).add(files)
        wanted = ("data/vanilla-1.1/**", "manifests/*.json", "manifests/vanilla-1.1-answers.txt")
        # What lies with the programs is what they were tried with: it goes before ours.
        files = {**under(ROOT, *wanted), **programs_files(args.bin), **under(args.bin, *wanted)}
        marks["programs"] = wire.Store(os.path.join(args.state, "store")).add(files)
    # The programs are read above, which takes a while; the settings are held only now.
    with wire.locked(path):
        config = wire.read_json(path, {})
        set_campaign(args, config, marks)
        if args.what != "status":
            wire.write_json(path, config)
    hosts = config.get("hosts", {})
    print(f"build: {(config.get('build') or {}).get('name', 'none yet')}; on: "
          + (", ".join(sorted(k for k, v in hosts.items() if v.get("on"))) or "no host"))
    return 0


def set_campaign(args, config, marks):
    """Change the settings as args say."""
    hosts = config.setdefault("hosts", {})
    if args.what in ("build", "once", "keep"):
        if args.out:        # once too: a session without a place for its records never starts
            config["out"] = os.path.abspath(args.out)
        if args.what != "build":
            for name in args.hosts:     # keep: theirs until campaign build names them
                hosts.setdefault(name, {})["build" if args.what == "keep" else "once"] = {
                    "name": args.build, **marks}
        else:
            config["build"] = {"name": args.build, **marks}
            for name in args.hosts:
                hosts.get(name, {}).pop("build", None)
    elif args.what in ("start", "stop"):
        if not args.hosts or not all(wire.NAME.fullmatch(x) for x in args.hosts):
            raise ValueError("name the hosts")
        for name in args.hosts:
            host = hosts.setdefault(name, {})
            host["on"] = args.what == "start"
            if args.now:
                host["end"] = int(time.time())


def fleet_report(args):
    since = report.seconds_of(args.since)
    print(*report.write(args.state, args.out or os.path.join(args.state, "report"), since),
          sep="\n")
    return 0


def first_try(folders):
    """The folder of a job's first try among those that came home (later ones are -againN)."""
    return next((x for x in folders if not re.search(r"-again\d+(-r\d+)?$", x)), folders[0])


def qualify(args):
    out = os.path.abspath(args.out)
    marks = register(args.state, args)
    # Taken before flying: a machine paired anew meanwhile is not the one that qualified.
    paired = wire.read_json(os.path.join(args.state, "machines.json"), {}).get(
        args.name, {}).get("paired")
    differ = unlike(would_be(args.state, marks["game"], args.bin, QUALIFY), args.reference)
    if differ:
        print("Nothing flown: the runs could not be held against the reference.",
              *differ[:12], sep="\n  ")
        return 2
    flown = []      # the game copy the jobs named

    def fly(keys, tag):
        words = [f"{n}:{scene}:{server}" for n, (scene, server) in enumerate(keys, 1)]
        records = make_jobs(f"q-{args.name}-x{args.speed}-{tag}", words, out, marks,
                            args.build, args.speed, pin=args.name, draw=args.drawn,
                            why="qualifies drawn flights" if args.drawn else "")
        flown.append(records[0]["job"]["game"])
        hand_in(args.state, records)
        ends = {r["job"]["id"]: r["job"]["id"] for r in records}
        while True:
            queue = wait(args.state, list(ends.values()))
            # A run whose original server went too fast says nothing of the machine: the
            # scheduler hands the job in again, and that one is waited for in its place.
            again = {}
            for first, last in ends.items():
                done = queue[last]
                if str(done.get("slow") or "").startswith(wire.TOO_FAST):
                    base = done.get("slow of", last)
                    new = f"{base}-s{done.get('slow again', 0) + 1}"
                    if new in queue:
                        again[first] = new
            if not again:
                break
            ends.update(again)
        runs = {}
        for r in records:
            done = queue[ends[r["job"]["id"]]]
            # A run that did not fly the first time is what the machine did: a later try
            # that did is not put in its place.
            if done.get("folders"):
                runs.setdefault((r["job"]["scene"], r["job"]["server"]), []).append(
                    first_try(done["folders"]))
        return runs

    keys = [(scene, server) for scene in QUALIFY for server in wire.SERVERS
            for _ in range(grader_of_groups().LEAST)]
    flew = fly(keys, "")
    lines, good = judge(flew, args.reference, args.speed)
    print(*lines, sep="\n")
    if good is None:
        print(f"{args.name} could not be judged: what it says of its trust is left as it was")
        return 2
    kind = "drawn" if args.drawn else str(args.speed)
    # How many it was shown to fly at once: the middle of what its runs had beside them.
    beside = sorted(wire.read_json(os.path.join(x, "run.json"), {}).get("fights beside", 0)
                    for found in flew.values() for x in found)
    at_once = beside[len(beside) // 2] + 1 if beside else 1
    wire.write_json(wire.trust_path(args.state, args.name, kind), {
        "when": int(time.time()), "game": flown[0], "good": good, "paired": paired,
        "at once": at_once})
    print(f"shown with {at_once} fights at once: with more beside, its fights are not evidence")
    print(f"{args.name} is {'now trusted' if good else 'NOT trusted'} "
          + ("drawn" if args.drawn else f"at speed {args.speed}"))
    return 0 if good else 1


HALT_MS = 500       # for a scene speed-limits.json says nothing of


def release(state, name, write=True, since=0):
    """A machine judged good with more beside it than before: what it flew with fewer than
    that, and was marked for, is trusted after all, run by run, where its own halts are
    within the scene's limit. since: only what began then or later, for a machine that was
    changed since. {"released", "out": folders}; each run.json says why."""
    trust = wire.read_json(wire.trust_path(state, name, "1"), {})
    paired = wire.read_json(os.path.join(state, "machines.json"), {}).get(name, {}).get("paired")
    if not trust.get("good") or trust.get("paired") != paired or not trust.get("at once"):
        raise ValueError(f"{name} is not judged good at speed 1 as it is paired now")
    with open(os.path.join(ROOT, "docs", "validation", "speed-limits.json"),
              encoding="utf-8") as f:
        limits = json.load(f)
    since = max(since, paired or 0)     # before that, the name was another machine's
    found = {"released": [], "out": []}
    for record in wire.read_queue(state).values():
        job = record["job"]
        # not by the job's worker: one whose lease ran out may have handed a run in
        if job.get("runner", "scene") != "scene" or job.get("speed") != 1 or job.get("draw") or job.get("game") != trust["game"]:
            continue
        for folder in record.get("folders", []):
            path = os.path.join(folder, "run.json")
            about = wire.read_json(path)
            if not isinstance(about, dict) or about.get("machine") != name \
                    or about.get("machine trusted") is not False:
                continue
            if about.get("began", 0) < since:
                continue        # flown on the machine as it was before
            beside = about.get("fights beside")
            halts = [x for x in (about.get("halt ms") or {}).values() if x is not None]
            limit = limits.get(job["scene"], {}).get("halt_ms", HALT_MS)
            if type(beside) is not int or beside >= trust["at once"] or about.get("rc") != 0 \
                    or about.get("spoiled") or not halts or max(halts) > limit:
                found["out"].append(folder)
                continue
            found["released"].append(folder)
            if write:
                about["machine trusted"] = True
                about["trust released"] = {
                    "when": int(time.time()), "judged at once": trust["at once"],
                    "beside": beside, "worst halt ms": max(halts), "limit": limit,
                    "why": "the machine was judged good at this many fights after this run"}
                wire.write_json(path, about)
    return found


def status(state):
    queue = wire.read_queue(state)
    counts = {}
    for record in queue.values():
        state_of = "not flown (setup)" if report.setup(record) else record["state"]
        counts[state_of] = counts.get(state_of, 0) + 1
    try:
        with open(os.path.join(state, "ALARM.txt"), encoding="utf-8") as f:
            print("ALARM:", f.read().strip())
    except OSError:
        pass
    print("jobs:", ", ".join(f"{n} {s}" for s, n in sorted(counts.items())) or "none")
    for name, m in sorted(wire.read_json(os.path.join(state, "machines.json"), {}).items()):
        heard = m.get("heard")
        info = m.get("info", {})
        trusted = sorted(k for k, v in (m.get("qualified") or {}).items() if v)
        flies = [i for i in m.get("running", []) if not i.startswith("c-")]
        print(f"{name}: " + (f"heard {time.time() - heard:.0f} s ago" if heard else
                             "never heard from")
              + (f", asked for work {time.time() - m['asked']:.0f} s ago" if m.get("asked")
                 else "")
              + f", flies {len(flies)}/{info.get('slots', '?')}"
              + (f", waits: {info['paused']}" if info.get("paused") else "")
              + (f", holds {info['held gb']} GB of telemetry" if info.get("held gb") else "")
              + (f", trusted: {', '.join(trusted)}" if trusted else
                 ", not yet trusted"))
    for s in wire.read_json(os.path.join(state, "status.json"), {}).get("stuck", []):
        print(f"not flown: {s['jobs']} jobs of {s['owner']}: {s['why']}")


def order(state, kind, said):
    """Leave an order in the scheduler's inbox: it reads it within seconds."""
    wire.write_json(os.path.join(state, "inbox", f"{secrets.token_hex(8)}.{kind}"), said)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="do", required=True)

    def command(name, *args, **kwargs):
        p = sub.add_parser(name)
        for flags, options in args:
            p.add_argument(*flags, **options)
        return p

    def arg(*flags, **options):
        return flags, options

    state = arg("--state", required=True, help="the scheduler's folder")
    folder = arg("--dir", required=True, help="the worker's folder")
    flown = (arg("--bin", required=True, help="our programs, as bins.sh keeps them"),
             arg("--out", required=True, help="where recordings go"),
             arg("--build", default="", help="a name for this build, as its commit"))
    command("scheduler", state, arg("--listen", default="127.0.0.1"),
            arg("--port", type=int, default=wire.PORT))
    command("game", state, arg("--from", dest="lab", required=True))
    command("kit", arg("name"), state, arg("--out", required=True),
            arg("--address", help="of this PC in the house's network"),
            arg("--port", type=int, default=wire.PORT),
            arg("--hours", type=float, default=1.0),
            arg("--server", action="store_true", help="nobody sits at it: see SERVER"),
            arg("--slots", type=int), arg("--drawn", type=int),
            arg("--idle-minutes", type=int),
            arg("--first-lab", type=int, help="for a second worker on one machine"),
            arg("--show", type=int, help="1: drawn fights are up on the screen to watch"),
            arg("--min-free-lab-gb", type=int,
                help="no new flights while a seat drive has less free"),
            arg("--campaign", type=int), arg("--ahead", type=int))
    command("join", folder, arg("--kit", required=True))
    command("work", folder)
    command("status", state)
    command("lists", arg("folder"), state)
    command("local", state, folder, arg("--address", default="127.0.0.1"),
            arg("--port", type=int, default=wire.PORT), arg("--gate"),
            arg("--slots", type=int), arg("--drawn", type=int, default=0))
    command("tunnel", arg("hosts", nargs="+", help="names from ~/.ssh/config"), state,
            arg("--port", type=int, default=wire.PORT))
    command("pool", arg("tag"), arg("labs"), arg("jobs", nargs="+"))
    command("cancel", arg("what", help="an owner, or how a folder's name begins"), state)
    command("forget", arg("name"), state)
    for name in ("pause", "resume"):
        command(name, arg("hosts", nargs="+"), state, arg("--why", default=""),
                *([arg("--only", default="", help="an owner whose jobs that name the host "
                       "it still takes, one at a time")] if name == "pause" else []))
    command("priority", arg("what", help="an owner, a mark, or how a name begins"),
            arg("priority", type=int), state)
    command("again", arg("id", help="a finished job"), state)
    command("campaign", arg("what", choices=("build", "once", "keep", "start", "stop", "status")),
            arg("hosts", nargs="*"), state, arg("--bin"), arg("--build", default=""),
            arg("--out", help="where the sessions' records go"),
            arg("--now", action="store_true", help="end the sessions that run"),
            arg("--tools", help="build: the worktree whose tools/ fly it, if not this one"))
    command("report", state, arg("--since", default="24h", help="as 90m, 24h, 7d"),
            arg("--out", help="default: report/ in the scheduler's folder"))
    command("stop", arg("--state"), arg("--dir"))
    command("submit", state, *flown, arg("tag"), arg("jobs", nargs="+"),
            arg("--speed", type=int, default=1), arg("--seed", type=int, default=0),
            arg("--machine", help="only this one"),
            arg("--system", help="only machines whose system begins so, as Windows-10"),
            arg("--lists", help="folder with undrawn-scenes and speed-scenes to hold to"),
            arg("--wait", action="store_true"), arg("--owner"),
            arg("--priority", type=int, default=0), arg("--minutes", type=int, default=30),
            arg("--switch", action="append", default=[], choices=sorted(wire.SWITCHES)),
            arg("--paired", action="store_true", help="one n and scene on one machine"),
            arg("--drawn", action="store_true"),
            arg("--why", default="", help="why they must be drawn, for a scene proven undrawn"),
            arg("--link", default="", help="as pool.py's LINK: \"40 90 --lose 3\""),
            arg("--new-pilot", action="store_true",
                help="flown with another pilot than the references': not for the tables"),
            arg("--mod", default="", help="a mod's label: only machines that hold it fly these"),
            arg("--game", help="with --mod: the lab that has the modded game"))
    command("check", state, *flown, arg("tag"),
            arg("words", nargs="+", help='as "seats race" "roster" "host states"'),
            arg("--runs", type=int, default=1, help="flights of each, a server"),
            arg("--servers", default="stock,ours"),
            arg("--tools", help="a tree whose tools/ have the checks"),
            arg("--owner"), arg("--priority", type=int, default=0), arg("--machine"),
            arg("--drawn", action="store_true", help="with pictures; else they draw nothing"),
            arg("--wait", action="store_true"))
    command("bots", state, *flown, arg("tag"),
            arg("--seeds", required=True, help="as 1-12: a fight each"),
            arg("--against", help="a second build's programs: every seed with both"),
            arg("--against-build", default=""), arg("--count", type=int, default=4),
            arg("--ships", default="galaxy,warbird,sovereign,vorcha"),
            arg("--seconds", type=int, default=170), arg("--owner"),
            arg("--priority", type=int, default=0), arg("--machine"),
            arg("--wait", action="store_true"))
    command("startup", state, arg("--listen", required=True),
            arg("--port", type=int, default=wire.PORT))
    command("release", arg("name"), state,
            arg("--dry-run", action="store_true", help="say only what would be released"),
            arg("--since", help='only what began then or later, as "2026-12-29 05:05"'))
    command("qualify", arg("name"), state, *flown, arg("--speed", type=int, default=1),
            arg("--drawn", action="store_true"),
            arg("--reference", action="append",
                help="a folder of runs on the original flown on this PC; more than once"))
    a = ap.parse_args(argv)

    if a.do == "scheduler":
        import scheduler
        scheduler.serve(os.path.abspath(a.state), a.listen, a.port)
    elif a.do == "startup":
        print(start_file(a.state, a.listen, a.port))
    elif a.do == "game":
        mark = wire.Store(os.path.join(a.state, "store")).add(game_files(a.lab))
        wire.write_json(os.path.join(a.state, "game.id"), mark)
        print(f"game copy {mark[:16]} kept in {a.state}")
    elif a.do == "kit":
        if not a.address:
            ap.error("--address: this PC's address in the house (ipconfig), "
                     "the one the scheduler listens on")
        path = make_kit(a.state, a.name, a.address, a.port, a.hours, a.out,
                        server=a.server, settings={k: getattr(a, k) for k in SETTABLE})
        print(f"{path}: carry it to {a.name} and start it there within {a.hours:g} h. "
              "Do not mail or post it.")
    elif a.do == "join":
        return join(a.dir, a.kit)
    elif a.do == "work":
        import worker
        worker.Worker(a.dir).work()
    elif a.do == "campaign":
        return campaign(a)
    elif a.do == "report":
        return fleet_report(a)
    elif a.do == "status":
        status(a.state)
    elif a.do == "lists":
        wire.write_json(os.path.join(a.state, "lists.json"), os.path.abspath(a.folder))
    elif a.do == "local":
        local(a.state, a.dir, a.address, a.port, a.gate, a.slots, a.drawn)
    elif a.do == "tunnel":
        tunnel(a.state, a.hosts, a.port)
    elif a.do == "bots":
        return bot_fights(a)
    elif a.do == "check":
        return client_checks(a)
    elif a.do == "pool":
        return pool(a.tag, a.jobs)
    elif a.do == "cancel":
        wire.write_json(os.path.join(a.state, "inbox", secrets.token_hex(8) + ".cancel"),
                        a.what)
    elif a.do in ("pause", "resume"):
        for host in a.hosts:
            order(a.state, "pause", {"machine": host, "on": a.do == "pause", "why": a.why,
                                     **({"only": a.only} if getattr(a, "only", "") else {})})
    elif a.do == "priority":
        order(a.state, "priority", {"what": a.what, "priority": a.priority})
    elif a.do == "again":
        order(a.state, "again", {"id": a.id})
    elif a.do == "forget":
        if not wire.NAME.fullmatch(a.name):
            ap.error("no such name")
        os.remove(os.path.join(a.state, "keys", a.name + ".key"))
        # Another machine of this name is not this PC's own worker: it proves itself.
        local_mark = os.path.join(a.state, "keys", a.name + ".local")
        if os.path.exists(local_mark):
            wire.remove(local_mark)
        print(f"{a.name} is forgotten; delete its folder there to remove it")
    elif a.do == "stop":
        target = a.state or a.dir
        if not target:
            ap.error("--state or --dir")
        open(os.path.join(target, "stop"), "w").close()
    elif a.do == "submit":
        link, tap = wire.parse_link(a.link)
        records = make_jobs(a.tag, a.jobs, a.out, register(a.state, a), a.build, a.speed,
                            a.seed, a.machine, scene_lists(a.lists) if a.lists else None,
                            a.owner, a.priority, a.switch, a.minutes, a.paired, a.drawn,
                            link, tap,
                            a.new_pilot or bool(os.environ.get("OPENBC_NEW_PILOT")), a.why)
        wish_system(records, a.system)
        if a.mod or a.game:
            mark_modded(a.state, records, a.mod, a.game)
        hand_in(a.state, records)
        print(f"{len(records)} jobs handed in")
        if a.wait:
            queue = wait(a.state, [r["job"]["id"] for r in records])
            return 0 if all(queue[r["job"]["id"]]["state"] == "done" for r in records) else 1
    elif a.do == "qualify":
        return qualify(a)
    elif a.do == "release":
        since = time.mktime(time.strptime(a.since, "%Y-%m-%d %H:%M")) if a.since else 0
        found = release(a.state, a.name, not a.dry_run, since)
        for kind, folders in found.items():
            print(f"{a.name}: {len(folders)} {kind}")
        print(*(f"out: {x}" for x in found["out"]), sep="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
