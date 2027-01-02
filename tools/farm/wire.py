"""What the farm's scheduler and its workers have in common: who may talk, how a request is
signed, how two machines agree on a key, and how files are passed on by their hashes.

Python's standard library only. Nothing here opens a socket.
"""
import contextlib
import errno
import glob
import tempfile
import hashlib
import hmac
import ipaddress
import json
import os
import re
import secrets
import shutil
import sys
import time

# The house's own networks and this PC. Nothing else is talked to or listened to.
NETWORKS = [ipaddress.ip_network(n) for n in
            ("127.0.0.0/8", "10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")]
PORT = 22190
SKEW = 90           # seconds a request's time may be behind
AHEAD = 5           # and ahead: a refused clock is told the right time, and tries again
NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9_-]{0,31}")
SCENE = re.compile(r"[a-z0-9][a-z0-9_-]{0,31}")
HASH = re.compile(r"[0-9a-f]{64}")
SERVERS = ("stock", "ours")
OTHERS = ("client", "bot")
# tools/stock_controls.py, tools/stock_world.py and tools/campaign_session.py
RUNNERS = ("scene", "world", "campaign", "bots", "check")
# "bots SEED COUNT SECONDS SHIP...": all a fight of bots takes (tools/bot_fight.py)
BOTS = re.compile(r"bots (\d{1,6}) ([1-8]) (\d{2,4})((?: [a-z0-9]{2,20}){1,8})")
# "seats race", "seats halfway after 20", "roster names a b c", "host states", "join 2": a
# client check and the words it takes (tools/stock_seats.py, stock_roster.py,
# stock_host.py, stock_join.py). Nothing else is run. A join also takes, in this order,
# "port 22140" (to 22199: the server listens there, away from every port in use here),
# "restart" (the flight's own server is ended and started again) and "password" or
# "password wrong" (a fixed test word; a job names none).
CHECK = re.compile(r"seats (race|halfway|twice|middle)( after (1[01][0-9]|120|[1-9]?[0-9]))?"
                   r"|roster( waiting| names( [A-Za-z0-9]{1,20}){3})?"
                   r"|host (states|altered|defaults|ports)|join [1235]( port 221[4-9][0-9])?( restart)?( password( wrong)?)?"
                   r"( again( after (1[01][0-9]|120|[1-9]?[0-9]))?)?"
                   r"|door( quiet (1[01][0-9]|120|[1-9]?[0-9]))?"
                   r"|files (app|ship|hardpoint|missing|extra|multiplayer( (OK|Cancel))?)")
# The join words a worker from before them cannot run, and what one that can says.
JOIN_MORE = re.compile(r"join [1235] .*\b(port|restart|password)\b")
KNOWS_JOIN_MORE = "join words 2"
WORLD = ("planet", "sun", "nebula", "tow")
# What a job may switch on in the runner's environment, by name: nothing else.
SWITCHES = {"clear-wreck": "OPENBC_CLEAR_WRECK", "pilot-trace": "OPENBC_PILOT_TRACE",
            "packet-log": "OPENBC_PACKET_LOG"}      # tracing: set to 1 for the runner
MARK = re.compile(r"[a-z0-9][a-z0-9_-]{0,31} [0-9]{1,3} [0-9a-f]{8}")   # scenes.name_of
BUNDLES = ("programs", "tools", "game")

# how a run is marked whose original server ran too fast to count (scheduler.too_slow)
TOO_FAST = "original server too fast"


def private(address):
    try:
        ip = ipaddress.ip_address(address)
    except ValueError:
        return False
    return ip.version == 4 and any(ip in n for n in NETWORKS)


def parse_address(text):
    """"192.168.1.2:22190" as (address, port); the address has to be private."""
    host, _, port = text.partition(":")
    if not private(host):
        raise ValueError(f"{host!r} is not an address of this PC or a private network")
    return host, int(port or PORT)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def sha_file(path):
    mark = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            mark.update(block)
    return mark.hexdigest()


def _mac(key, *parts):
    return hmac.new(key, "\n".join(parts).encode(), hashlib.sha256).hexdigest()


def request_headers(key, worker, method, path, body=b"", now=None, mark=None):
    """The body's hash is in a header and signed with the rest, so that the scheduler
    knows who asks before it reads what they send."""
    t, nonce = str(int(now or time.time())), secrets.token_hex(12)
    mark = mark or sha(body)
    return {"X-Farm-Worker": worker, "X-Farm-Time": t, "X-Farm-Nonce": nonce,
            "X-Farm-Body": mark,
            "X-Farm-Sign": _mac(key, "request", method, path, t, nonce, worker, mark)}


def response_sign(key, nonce, status, body):
    """The answer is signed too: a worker runs what the scheduler sends."""
    return _mac(key, "response", nonce, str(status), sha(body))


class Guard:
    """Lets a signed request through once. One let in before a restart is stamped at most
    AHEAD after it, so only later times pass: forgetting the numbers over a restart lets
    nothing in a second time."""

    def __init__(self, started=None):
        self.started = int(time.time() if started is None else started)
        self.seen = {}

    def check(self, key, headers, method, path, now=None):
        """"ok" lets it in, once; "clock" is the machine's own request with a time too far
        off; None is anything else. The caller holds the body to the header's hash."""
        now = time.time() if now is None else now
        worker = headers.get("X-Farm-Worker", "")
        t, nonce = headers.get("X-Farm-Time", ""), headers.get("X-Farm-Nonce", "")
        mark, sign = headers.get("X-Farm-Body", ""), headers.get("X-Farm-Sign", "")
        if not (key and NAME.fullmatch(worker) and t.isdigit() and len(t) < 12 and
                re.fullmatch(r"[0-9a-f]{24}", nonce) and HASH.fullmatch(mark)
                and HASH.fullmatch(sign)):
            return None
        want = _mac(key, "request", method, path, t, nonce, worker, mark)
        if not hmac.compare_digest(want, sign):
            return None
        if not -AHEAD <= now - int(t) <= SKEW or int(t) <= self.started + AHEAD:
            return "clock"
        if (worker, nonce) in self.seen:
            return None
        for old in [k for k, when in self.seen.items() if now - when > 2 * SKEW]:
            del self.seen[old]
        self.seen[worker, nonce] = now
        return "ok"


# Pairing. The file made for a new machine holds a secret that is good for one pairing and
# for an hour. It is never sent: both sides prove that they have it, and make the machine's
# lasting key from it and a random number of each.


def pair_hello(once, name, kit, theirs):
    return _mac(once, "worker", name, kit, theirs)


def pair_answer(once, name, kit, theirs, ours):
    return _mac(once, "scheduler", name, kit, theirs, ours)


def lasting_key(once, name, theirs, ours):
    return bytes.fromhex(_mac(once, "farm key", name, theirs, ours))


# Files.

RESERVED = {"con", "prn", "aux", "nul", *(f"{p}{i}" for p in ("com", "lpt") for i in range(10))}


BATCH = 32 << 20        # bytes of files asked for at once, unless one alone is larger
BATCH_FILES = 1000


def batches(sizes):
    """{hash: size} in lists small enough to ask for at once."""
    out, total = [], 0
    for mark, size in sizes.items():
        if not out or total + size > BATCH or len(out[-1]) >= BATCH_FILES:
            out.append([])
            total = 0
        out[-1].append(mark)
        total += size
    return out


def pack(contents):
    """Several files as one answer: each with its length before it."""
    return b"".join(len(one).to_bytes(8, "big") + one for one in contents)


def unpack(data):
    at = 0
    while at < len(data):
        end = at + 8 + int.from_bytes(data[at:at + 8], "big")
        if end > len(data):
            raise ValueError("an answer is cut short")
        yield data[at + 8:end]
        at = end


def safe_name(rel):
    """Whether a path from somebody else stays inside the folder it is put in, on any
    system: forward slashes, no drive, no way up, no names that Windows reads otherwise."""
    if not isinstance(rel, str) or not rel or len(rel) > 240:
        return False
    return all(part and part not in (".", "..") and part[-1] not in ". "
               and not any(c in '<>:"|?*\\' or ord(c) < 32 for c in part)
               and part.split(".")[0].strip().lower() not in RESERVED
               for part in rel.split("/"))


def inside(root, rel):
    if not safe_name(rel):
        raise ValueError(f"not a path inside the folder: {rel!r}")
    return os.path.join(root, *rel.split("/"))


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":")).encode()


def write_bytes(path, data):
    """Put a file in place in one step, with a staging file of this write's own: another
    writer of the same file has another."""
    folder = os.path.dirname(os.path.abspath(path))
    os.makedirs(folder, exist_ok=True)
    handle, staged = tempfile.mkstemp(suffix=".new", dir=folder)
    with open(handle, "wb") as f:
        f.write(data)
    for attempt in range(50):
        try:
            os.replace(staged, path)
            return
        except PermissionError:     # somebody is reading it, on Windows
            if attempt == 49:
                os.remove(staged)
                raise
            time.sleep(0.05)


def write_json(path, value):
    write_bytes(path, json.dumps(value, indent=1).encode())


@contextlib.contextmanager
def locked(path, wait=30.0):
    """One writer of a file at a time, across programs: who reads it to write it back
    holds this meanwhile. A lock older than wait was left by one that died."""
    lock, until = path + ".lock", time.time() + wait
    while True:
        try:
            os.close(os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY))
            break
        except (FileExistsError, PermissionError):     # held, or just being removed
            try:
                if time.time() - os.path.getmtime(lock) > wait:
                    os.remove(lock)
            except OSError:
                pass
            if time.time() > until:
                raise
            time.sleep(0.02)
    try:
        yield
    finally:
        os.remove(lock)


def scene_versions(tools, name):
    """A scene's versions in a job's tools: in scenes.json, or in a file of its own."""
    docs = os.path.join(tools, "docs", "validation")
    return ((read_json(os.path.join(docs, "scenes.json")) or {}).get(name)
            or read_json(os.path.join(docs, "scenes", name + ".json")) or [])


def read_json(path, default=None):
    for attempt in range(50):
        try:
            with open(path, encoding="utf-8") as f:
                return json.load(f)
        except FileNotFoundError:
            return default
        except PermissionError:     # it is just being replaced, on Windows
            if attempt == 49:
                raise
            time.sleep(0.05)


# The queue on disk is two files. queue.json holds what is queued, flying or just ended;
# ended.jsonl what is settled, a job a line, appended to and never rewritten, so that the
# file written every few seconds stays small. In both, the later word of a job counts, and
# queue.json has the last.
ARCHIVE = "ended.jsonl"


def read_archive(state):
    """[(id, record, the record's text)] of ended.jsonl, oldest first. A line cut short by
    a stop is passed over: its job is still in queue.json then."""
    try:
        with open(os.path.join(state, ARCHIVE), "rb") as f:
            lines = f.read().split(b"\n")
    except FileNotFoundError:
        return []
    out = []
    for line in lines:
        try:
            ident, text = line.decode("utf-8").split("\t", 1)
            out.append((ident, json.loads(text), text))
        except (ValueError, UnicodeDecodeError):
            continue
    return out


def read_queue(state):
    """{id: record} of every job, for whoever looks. queue.json first: a job leaves it only
    once it is in the archive."""
    queue = read_json(os.path.join(state, "queue.json"), {})
    return {**{ident: record for ident, record, _ in read_archive(state)}, **queue}


def trust_path(state, name, kind):
    """One file for a machine and a kind of fight ("1", "4", "drawn"): farm.py qualify
    writes it while the scheduler runs, and neither overwrites what the other wrote."""
    return os.path.join(state, "trust", f"{name}.{kind}.json")


def trusted(state, name, paired):
    """{kind: what was said} for what this machine has qualified for since it was last
    paired (paired: when; None for one that never was, this PC)."""
    out = {}
    for path in glob.glob(trust_path(state, glob.escape(name), "*")):
        said = read_json(path)
        if said and said.get("good") and said.get("paired") == paired:
            out[os.path.basename(path).split(".")[1]] = said
    return out


class Store:
    """Files kept by their hash, and bundles: which file goes where."""

    def __init__(self, root):
        self.root = os.path.abspath(root)

    def blob(self, mark):
        if not HASH.fullmatch(mark):
            raise ValueError("not a hash")
        return os.path.join(self.root, "blobs", mark[:2], mark)

    def has(self, mark, size):
        try:
            return os.path.getsize(self.blob(mark)) == size
        except OSError:
            return False

    def put(self, data):
        mark = sha(data)
        if not self.has(mark, len(data)):
            write_bytes(self.blob(mark), data)
        return mark

    def bundle_path(self, mark):
        if not HASH.fullmatch(mark):
            raise ValueError("not a hash")
        return os.path.join(self.root, "bundles", mark + ".json")

    def add(self, files):
        """A bundle from {where it goes: a path on this PC, or the contents as bytes}."""
        out = {}
        for rel, source in sorted(files.items()):
            if not safe_name(rel):
                raise ValueError(f"cannot be passed on: {rel!r}")
            if isinstance(source, str):
                with open(source, "rb") as f:
                    source = f.read()
            out[rel] = [self.put(source), len(source)]
        data = canonical({"files": out})
        mark = sha(data)
        path = self.bundle_path(mark)
        if not os.path.exists(path):
            write_bytes(path, data)
        return mark


def manifest(data, mark):
    """The files of a bundle that came from somebody else, checked against the hash that
    was asked for: {where it goes: [hash, size]}."""
    if sha(data) != mark:
        raise ValueError("the bundle is not the one asked for")
    files = json.loads(data)["files"]
    for rel, (one, size) in files.items():
        if not (safe_name(rel) and HASH.fullmatch(one) and isinstance(size, int) and size >= 0):
            raise ValueError(f"bad entry in a bundle: {rel!r}")
    return files


def remove(path):
    """Delete a file, also one that was made unwritable."""
    try:
        os.remove(path)
    except PermissionError:
        os.chmod(path, 0o644)
        os.remove(path)


def remove_tree(folder):
    """Delete a folder of ours with whatever is unwritable in it. Gone or partly left."""
    def again(function, path, _):
        try:
            os.chmod(path, 0o755)
            function(path)
        except OSError:
            pass
    if sys.version_info >= (3, 12):
        shutil.rmtree(folder, onexc=again)
    else:
        shutil.rmtree(folder, onerror=again)


def place(store, files, folder, shared=lambda rel: False):
    """Put a bundle's files into a folder. A shared one is linked to the store and made
    unwritable, for those that are never written to; every other is copied anew. A file
    system without links is an error, not a reason to fill the disk with copies."""
    for rel, (mark, size) in files.items():
        target = inside(folder, rel)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        source = store.blob(mark)
        if shared(rel):
            if os.path.exists(target):
                if os.path.samefile(source, target):
                    continue
                remove(target)
            os.chmod(source, 0o444)
            try:
                os.link(source, target)
            except OSError as error:
                # NTFS gives one file 1023 names, and a game has many files alike:
                # past that, and only then, a copy.
                if error.errno != errno.EMLINK and getattr(error, "winerror", 0) != 1142:
                    raise
                shutil.copyfile(source, target)
                os.chmod(target, 0o444)
            continue
        if os.path.exists(target) and sha_file(target) == mark:
            continue            # it may be running, and cannot be written then
        shutil.copyfile(source, target)


def listing(folder, under=""):
    """(path from folder with /, DirEntry) of every file and folder in it. A directory's
    listing gives size and time without asking for each file, which is slow on some."""
    with os.scandir(os.path.join(folder, under)) as entries:
        for entry in entries:
            rel = under + entry.name
            yield rel, entry
            if entry.is_dir(follow_symlinks=False):
                yield from listing(folder, rel + "/")


def seen(entry):
    stat = entry.stat(follow_symlinks=False)
    return [stat.st_size, stat.st_mtime_ns]


def snapshot(files, folder, shared):
    """How the copies of a bundle just put into folder look: {path: [size, time]}."""
    return {rel: seen(entry) for rel, entry in listing(folder)
            if rel in files and not shared(rel)}


def restore(store, files, folder, made, shared=lambda rel: False):
    """A folder a fight used, as it was when made: what it added goes, what it changed or
    removed is put back, what it left alone is left. made: snapshot() of then. Returns the
    number of files put back or removed, and leaves made as the folder now is. The folder's
    own notes (files directly in it) are kept."""
    keep = {rel: files[rel] for rel in files}
    parents = {rel.rsplit("/", n)[0] for rel in files for n in range(1, rel.count("/") + 1)}
    there, gone, changed = set(), [], 0
    for rel, entry in listing(folder):
        if "/" not in rel and not entry.is_dir(follow_symlinks=False) and rel not in keep:
            continue
        if entry.is_dir(follow_symlinks=False):
            if rel not in parents:
                gone.append((rel, True))
        elif rel in keep and (made.get(rel) == seen(entry) if not shared(rel)
                              else entry.stat().st_size == keep[rel][1]):
            there.add(rel)
        elif rel not in keep:
            gone.append((rel, False))
    for rel, is_folder in reversed(gone):       # what is inside before the folder
        path = os.path.join(folder, *rel.split("/"))
        os.rmdir(path) if is_folder else remove(path)
        changed += 1
    back = {rel: one for rel, one in keep.items() if rel not in there}
    place(store, back, folder, shared)
    for rel in back:
        if not shared(rel):
            stat = os.stat(os.path.join(folder, *rel.split("/")))
            made[rel] = [stat.st_size, stat.st_mtime_ns]
    return changed + len(back)


FIELDS = ["id", "runner", "scene", "mark", "server", "other", "speed", "seed", "minutes",
          "switches", "draw", "tap", "link", "build", "programs", "tools", "game",
          "session", "mod"]
# A modded game's name (run.json "mod"), "" for the game as sold.
MOD = re.compile(r"([a-z0-9][a-z0-9.+_-]{0,59})?")


def check_link(link):
    """{} for this PC's own network, or what a slow one does: delay [least, most] ms,
    lose and dup in percent, burst in packets, cut [at, seconds]."""
    def number(x, most):
        return type(x) in (int, float) and 0 <= x <= most

    limits = {"delay": 2000, "lose": 100, "dup": 100, "burst": 1000, "cut": 3600}
    if not isinstance(link, dict) or not set(link) <= set(limits):
        raise ValueError("not a link")
    for key, value in link.items():
        pair = key in ("delay", "cut")
        if not (pair == isinstance(value, list) and (not pair or len(value) == 2) and
                all(number(x, limits[key]) for x in (value if pair else [value]))):
            raise ValueError(f"a link's {key} is not to be trusted: {value!r}")
    return link


def parse_link(words):
    """The words of pool.py's LINK: "LEAST MOST [--lose P] [--dup P] [--burst N]
    [--cut AT SECONDS] [--tap]". Returns (link, tap)."""
    words, link, tap = words.split(), {}, False
    if words and not words[0].startswith("--"):
        link["delay"], words = [int(words[0]), int(words[1])], words[2:]
    while words:
        flag = words.pop(0)
        if flag == "--tap":
            tap = True
        elif flag == "--cut":
            link["cut"] = [float(words.pop(0)), float(words.pop(0))]
        elif flag in ("--lose", "--dup", "--burst"):
            link[flag[2:]] = float(words.pop(0))
        else:
            raise ValueError(f"LINK: {flag} is not known")
    return check_link(link), tap


# What a job may leave out, with what it then means. Every field added to jobs from now on
# goes here too: sessions merge this code at different times, and machines that joined
# earlier keep the code they got.
OPTIONAL = {"runner": "scene", "switches": [], "minutes": 30, "draw": False, "tap": False,
            "link": {}, "session": 0, "mod": ""}


def filled(job):
    return {**{k: type(v)(v) for k, v in OPTIONAL.items()}, **job} \
        if isinstance(job, dict) else job


def for_worker(job, fields):
    """The job as a worker that knows these fields can read it, or None if it asks for
    something that worker does not know."""
    if job.get("runner") == "check" and JOIN_MORE.match(job["mark"]) \
            and KNOWS_JOIN_MORE not in fields:
        return None
    if any(k not in fields and job[k] != OPTIONAL.get(k) for k in job):
        return None
    return {k: v for k, v in job.items() if k in fields}


FAST_SEATS = 3      # what an undrawn fight at speed takes of a machine's seats


def kind_of(job):
    """What a machine takes a job as: "bots", else whether it is drawn."""
    return "bots" if job["runner"] == "bots" else bool(job.get("draw"))


def check_words(mark):
    """(the tool, what it is told) for a client check's mark."""
    tool, *words = mark.split()
    if tool == "roster":
        if words[:1] == ["names"]:
            return "stock_roster.py", ["--names", ",".join(words[1:])]
        return "stock_roster.py", ["--waiting"] if words else []
    if tool == "join":
        mission, rest, more = words[0], words[1:], []
        if rest[:1] == ["port"]:
            more, rest = ["--server-port", rest[1]], rest[2:]
        if rest[:1] == ["restart"]:
            more, rest = more + ["--restart"], rest[1:]
        if rest[:1] == ["password"]:
            wrong = rest[1:2] == ["wrong"]
            more, rest = more + ["--password", "wrong" if wrong else "right"], rest[1 + wrong:]
        if rest[:1] == ["again"]:
            more += ["--again"]
        if rest[1:2] == ["after"]:      # seconds at the menu before going back in
            more += ["--again-wait", rest[2]]
        return "stock_join.py", ["--mission", mission, "--minimize", *more]
    if tool == "door":
        return "stock_door.py", ["--quiet", words[1]] if words else []
    if tool == "files":
        answer = ["--answer", words[1]] if words[1:] else []
        return "stock_files.py", ["--change", words[0], *answer]
    after = ["--after", words[2]] if words[1:2] == ["after"] else []
    return f"stock_{tool}.py", ["--scene", words[0], *after]


def needs_third(setup):
    """Whether somebody joins while Beta's client is still there, which takes a third copy
    of the game: a lab has two, so a second lab is made for the seat."""
    beta = True
    for step in setup.get("steps", []):
        words = step["do"].split()
        if words[:2] in (["leave", "Beta"], ["join", "Beta"]):
            beta = words[0] == "join"
        elif words[:2] == ["join", "Gamma"] and beta:
            return True
    return False


BUILD = re.compile(r"[A-Za-z0-9 ._()+-]{0,80}")     # a build's name in a job


def check_job(job):
    """A job is data. Anything that is not exactly what is expected is refused."""
    want = {"id": NAME, "runner": RUNNERS, "scene": SCENE,
            # capitals: players' names in a roster check; each runner holds its own rule below
            "mark": re.compile(r"[A-Za-z0-9 _-]{0,200}"), "server": SERVERS,
            "other": OTHERS, "speed": int, "seed": int, "minutes": int, "switches": list,
            "draw": bool, "tap": bool, "link": dict,
            "build": BUILD,
            "programs": HASH, "tools": HASH, "game": HASH, "session": int, "mod": MOD}
    if not isinstance(job, dict) or set(job) != set(want):
        raise ValueError("a job does not have the fields it should")
    for key, rule in want.items():
        value = job[key]
        if rule is int or rule is bool:
            good = type(value) is rule
        elif rule is dict:
            check_link(value)
            good = True
        elif rule is list:
            good = isinstance(value, list) and all(
                isinstance(x, str) and x in SWITCHES for x in value)
        elif isinstance(rule, tuple):
            good = value in rule
        else:
            good = isinstance(value, str) and rule.fullmatch(value) is not None
        if not good:
            raise ValueError(f"a job's {key} is not to be trusted: {value!r}")
    if not (1 <= job["speed"] <= 4 and 0 <= job["seed"] <= 9 and 1 <= job["minutes"] <= 720):
        raise ValueError("a job's numbers are out of range")
    if job["speed"] > 1 and (job["draw"] or job["tap"] or job["link"]):
        raise ValueError("a run at speed draws nothing and has no link")
    if not 0 <= job["session"] < 1000000:
        raise ValueError("a job's numbers are out of range")
    if job["runner"] == "campaign":
        if job["scene"] != "campaign" or job["mark"] or job["speed"] != 1 or job["draw"] \
                or job["tap"] or job["link"]:
            raise ValueError("not a job for campaign_session.py")
    elif job["runner"] == "bots":
        if job["scene"] != "bots" or not BOTS.fullmatch(job["mark"]) or job["server"] != "ours" \
                or job["speed"] != 1 or job["draw"] or job["tap"] or job["link"] or job["switches"]:
            raise ValueError("not a job for bot_fight.py")
    elif job["runner"] == "check":
        if job["scene"] != "check" or not CHECK.fullmatch(job["mark"]) or job["speed"] != 1 \
                or job["tap"] or job["link"] or job["switches"]:
            raise ValueError("not a job for a client check")
    elif job["runner"] == "world":
        if job["scene"] not in WORLD or job["mark"] or job["speed"] != 1 or job["tap"] \
                or job["link"]:
            raise ValueError("not a job for stock_world.py")
    elif not (MARK.fullmatch(job["mark"]) and job["mark"].split(" ")[0] == job["scene"]):
        raise ValueError("a job's mark is not its scene's")
    return job
