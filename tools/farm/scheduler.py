"""The scheduler: on the PC that wants fights flown. Workers ask it for jobs; it never
calls them. Everything it keeps is in one folder:

    keys/NAME.key   a paired machine's secret
    pending/        pairings not yet taken up, gone after an hour
    boot/           Python and the farm's code, for a new machine
    store/          programs, tools and game copy, by hash
    inbox/          jobs handed in by "farm.py submit"
    queue.json      every job and how far it is
    machines.json   every worker: when last heard, what it has, whether it is trusted
"""
import base64
import glob
import hashlib
import http.server
import json
import os
import re
import secrets
import shutil
import threading
import time
import zipfile

import lane
import report
import wire

LEASE = 90          # seconds without a word after which a job is given to somebody else
LOST = 2            # times a job may be lost that way before it has failed
ROOM_WARN, ROOM_STOP = 40e9, 25e9    # free on a drive recordings go to: said, and nothing more taken
WORKER_FLOOR = 10e9     # bytes a flying machine is to keep free once all it flies is recorded
RECORDING = 2e9         # what a recording is taken to need when none of its kind is here
MEASURED = 600          # seconds a measured size of a kind holds
UPLOAD = 4e9        # bytes: the most one request brings; a larger recording comes in parts
WHOLE = 40e9        # the largest recording taken (an hour with 64 captains made 8.2e9)
UNPACKED = 45e9
BOOT = ("python.zip", "farm.zip")
FIRST_FIELDS = ["id", "runner", "scene", "mark", "server", "other", "speed", "seed",
                "minutes", "switches", "build", "programs", "tools", "game"]
UPLOADS = 2         # recordings read at once
MACHINE_FILE = 20 << 20      # each of a machine's log and load files
PATHS = {"GET": re.compile(r"/v1/bundle/[0-9a-f]{64}"),
         "POST": re.compile(r"/v1/(poll|telemetry|blobs|done/[A-Za-z0-9_-]{1,32}"
                            r"|result/[A-Za-z0-9_-]{1,32}/[1-9]"
                            r"|part/[A-Za-z0-9_-]{1,32}/[1-9]/[0-9]{1,11}-[0-9]{1,11}"
                            r"|whole/[A-Za-z0-9_-]{1,32}/[1-9])")}


PILOT = "tools/stock_pilot/Local.py"
# The pilot the references were flown with (run.json's "pilot"): it changes when they do.
REFERENCE_PILOT = "08a52318d478"
QUEUE_WAIT = 10     # seconds a change of the queue may wait, what is handed in apart
STATUS_WAIT = 10    # seconds between two writings of status.json
SETTLE = 3600       # seconds after which an ended job goes to the archive


def discard(path):
    """Remove a file that another thread may be removing, or reading, just now."""
    try:
        os.remove(path)
    except (FileNotFoundError, PermissionError):
        pass


# Besides jobs and cancellations, the inbox takes these: see order_*.
ORDERS = (".pause", ".priority", ".again")


SLOW_AGAIN = 2      # times a run is flown again that the machine was too slow for
BROKEN = 3          # polls failed in a row, by any machine, that are an alarm
QUIET = 300         # seconds without one poll answered while work waits, also one
FAST_SEATS = wire.FAST_SEATS
DRAWN = 3           # drawn flights a server, of a scene not proven undrawn
# A drawn run surely counts with at most this many beside it (stock_controls.QUIET_BESIDE).
QUIET_BESIDE = 2
EVIDENCE_OWNERS = ("renew", "evidence")     # their jobs are evidence, marked so or not
# Drawn evidence that has waited this long goes first, whatever its priority: the machine
# then starts nothing else until it is quiet enough for it.
STARVED = 900
PICTURES = 55       # a drawn game below this in its middle second did not keep up:
                    # good originals show 59 and more, runs that failed mostly under 40


HOST_PICTURES = 517     # a drawn run whose original server ran faster does not count: at
                        # 1,200 a second and more, shields often read high


def too_slow(job, about):
    """Why the machine was too slow for this run, or its original server too fast, None
    if neither or the run does not say."""
    if job["runner"] != "scene" or not isinstance(about, dict):
        return None
    if job["speed"] != 1:
        return "machine too slow: did not keep up with the speed" \
            if about.get("kept up") is False else None
    pictures = about.get("pictures") if job["draw"] else None
    host = (pictures or {}).get("server")
    if isinstance(host, (int, float)) and host > HOST_PICTURES:
        return f"{wire.TOO_FAST}: {host} pictures a second"
    low = [f"{game} {n}" for game, n in (pictures or {}).items()
           if game != "server" and isinstance(n, (int, float)) and n < PICTURES]
    return f"machine too slow: pictures a second {', '.join(sorted(low))}" if low else None


def held_bytes(run):
    """The bytes of telemetry a worker held back, as a try's run.json says them."""
    try:
        about = wire.read_json(run, {})
        held = about.get("server telemetry held") if isinstance(about, dict) else None
        return sum(int(x) for x in held.values()) if isinstance(held, dict) else 0
    except (OSError, ValueError, TypeError):
        return 0


class Farm(lane.SchedulerLane):
    def __init__(self, folder, log=print):
        self.folder = os.path.abspath(folder)
        self.store = wire.Store(self.path("store"))
        self.old_helpers = {}       # programs bundle: whether its helper is too old
        self.holding_tools = {}     # tools mark: can they hold the original's server
        self.lock = threading.Lock()
        self.guard = wire.Guard()
        self.log = log
        self.pilots = {}    # by tools bundle
        self.skipped = {}   # job id: the error a rule had on it
        self.unwanted = {}  # job id: why its recording is not taken
        self.sizes = {}     # kind of flight: (measured when, bytes its recording needs)
        self.disk_waits = {}    # machine: why no campaign session starts there
        self.building = {}  # parts file: held by the one request that works on it
        self.uploads = threading.BoundedSemaphore(UPLOADS)
        for name in ("keys", "pending", "inbox", "boot", "tmp"):
            os.makedirs(self.path(name), exist_ok=True)
        self.started = time.time()
        self.records, self.paged = threading.Lock(), 0
        self.answered, self.broken, self.fault, self.alarm = time.time(), 0, "", ""
        self.queue, self.archived = {}, {}
        for ident, record, text in wire.read_archive(self.folder):
            self.queue[ident], self.archived[ident] = record, hash(text)
        self.queue.update(wire.read_json(self.path("queue.json"), {}))
        self.saved, self.unsaved, self.status_written = 0.0, False, 0.0
        for record in self.queue.values():
            record.setdefault("worker", None)   # a run handed in again had none
        for record in self.queue.values():      # we were away, not they: a whole lease anew
            if record["state"] == "leased":
                record["heard"] = time.time()
        for record in self.queue.values():      # from before these were asked
            for key, value in (("draw", False), ("tap", False), ("link", {}),
                               ("runner", "scene")):
                record["job"].setdefault(key, value)
        self.machines = wire.read_json(self.path("machines.json"), {})
        for machine in self.machines.values():  # paired before newcomers were marked
            if "paired" in machine:
                machine.setdefault("newcomer", True)
        if not os.path.isdir(self.path("trust")):   # trust once stood in machines.json
            os.makedirs(self.path("trust"))
            for name, machine in self.machines.items():
                for kind, said in (machine.get("qualified") or {}).items():
                    if said:
                        wire.write_json(wire.trust_path(self.folder, name, kind), {
                            **said, "good": True, "paired": machine.get("paired")})

    def path(self, *parts):
        return os.path.join(self.folder, *parts)

    def names(self, name):
        """The key files of this name, however it is spelled: a file system that does not
        tell KITCHEN from kitchen must not make two machines of one."""
        return [x for x in os.listdir(self.path("keys"))
                if x.lower() == name.lower() + ".key"]

    def key(self, worker):
        if not wire.NAME.fullmatch(worker) or worker + ".key" not in self.names(worker):
            return None
        try:
            with open(self.path("keys", worker + ".key"), encoding="ascii") as f:
                return bytes.fromhex(f.read().strip())
        except (OSError, ValueError):
            return None

    # Pairing.

    def pending(self, now=None):
        """The pairings still open, {kit: record}; what has run out is removed."""
        now, out = now or time.time(), {}
        for name in os.listdir(self.path("pending")):
            if not name.endswith(".json"):
                continue
            path = self.path("pending", name)
            record = wire.read_json(path)
            if record and record["expires"] > now:
                out[name[:-5]] = record
            elif record:
                discard(path)
        return out

    def pair(self, asked):
        """Answer a new machine that has the secret of a pairing that is open."""
        kit, name = str(asked.get("kit", "")), str(asked.get("name", ""))
        nonce, proof = str(asked.get("nonce", "")), str(asked.get("proof", ""))
        with self.lock:
            record = self.pending().get(kit)
            if not record or record["name"] != name or not wire.HASH.fullmatch(nonce):
                return None
            once = bytes.fromhex(record["once"])
            if not wire.hmac.compare_digest(proof, wire.pair_hello(once, name, kit, nonce)):
                return None
            if any(x != name + ".key" for x in self.names(name)):
                self.log(f"not paired: {name} is another spelling of a machine there is")
                return None
            ours = secrets.token_hex(32)
            with open(self.path("keys", name + ".key"), "w", encoding="ascii") as f:
                f.write(wire.lasting_key(once, name, nonce, ours).hex())
            discard(self.path("pending", kit + ".json"))        # it works once
            # What the machine of this name had qualified for is not this one's.
            for old in glob.glob(wire.trust_path(self.folder, name, "*")):
                os.remove(old)
            discard(self.path("keys", name + ".local"))     # nor is it this PC's worker
            # Until it has qualified for a kind of fight it gets only jobs for it by name.
            self.machines[name] = {"paired": int(time.time()), "newcomer": True}
            self.save_machines()
        self.log(f"paired: {name}")
        return {"nonce": ours, "proof": wire.pair_answer(once, name, kit, nonce, ours)}

    # Jobs.

    def take_in(self):
        """Read what was handed in. What cannot be read is set aside, not stumbled over."""
        for name in sorted(os.listdir(self.path("inbox"))):
            if not name.endswith((".json", ".cancel", *ORDERS)):
                continue
            path = self.path("inbox", name)
            try:
                if name.endswith(".cancel"):
                    self.cancel(wire.read_json(path))
                elif name.endswith(ORDERS):
                    said = wire.read_json(path)
                    getattr(self, "order_" + name.rsplit(".", 1)[1])(**said)
                else:
                    for record in wire.read_json(path):
                        self.add(record)
                os.remove(path)
            except (ValueError, KeyError, TypeError) as error:
                self.log(f"set aside {name}: {error!r}")
                os.replace(path, path + ".bad")
            self.save_queue(at_once=True)
        try:        # a fault in this rule must never stop the hand-out
            if self.drawing_rule():     # the list grows while the scheduler runs
                self.save_queue()
        except Exception as error:
            self.log(f"ALARM: the drawing rule failed: {error!r}")

    def proven(self):
        """The scenes shown to come out the same undrawn; None if nobody said where the
        list is (farm.py lists)."""
        shared = wire.read_json(self.path("lists.json"))
        if not shared:
            return None
        try:
            with open(os.path.join(shared, "undrawn-scenes"), encoding="utf-8") as f:
                return {x.split()[0] for x in f if x.split()}
        except OSError:
            return None

    def drawing_rule(self):
        """Undrawn is the rule. A scene on the list is not drawn for a job that does not
        say why it must be. One not on it is drawn DRAWN times for the same scene, server,
        tools and, of ours, programs; what else asks to be drawn waits, undrawn, until
        the scene is on the list. Whether anything changed."""
        listed = self.proven()
        if listed is None:
            return False

        def key(job):
            return (job["scene"], job["mark"], job["server"], job["tools"],
                    job["programs"] if job["server"] == "ours" else "")

        used, waiting, changed = {}, [], False
        for order, record in enumerate(self.queue.values()):
            job = record["job"]
            if job["runner"] != "scene" or record.get("drawn why") \
                    or not (job["draw"] or record.get("held")):
                continue
            spoiled = record["state"] == "done" and record.get("slow")  # it shows nothing
            if record["state"] in ("leased", "done") and job["draw"] and not spoiled:
                used[key(job)] = used.get(key(job), 0) + 1
            elif record["state"] == "queued":
                waiting.append(((-record.get("priority", 0), order), record))
        for _, record in sorted(waiting, key=lambda x: x[0]):
            job = record["job"]
            if job["scene"] in listed:
                draw, held = False, False
                if job["draw"] and record.get("pin") == "this-pc":
                    record["pin"] = None        # it was kept where the screen is
            else:
                used[key(job)] = used.get(key(job), 0) + 1
                draw = used[key(job)] <= DRAWN
                held = not draw
            if (job["draw"], bool(record.get("held"))) != (draw, held):
                record["job"] = {**job, "draw": draw}
                record["held"] = held
                record["note"] = f"waits: {job['scene']} is not proven undrawn, and has " \
                    f"its {DRAWN} drawn flights" if held else ""
                changed = True
        return changed

    def pilot_of(self, mark):
        """The mark of the pilot a tools bundle holds, as a recording names it; None if it
        holds none, or the bundle cannot be read and so cannot be flown either."""
        if mark not in self.pilots:
            try:
                with open(self.store.bundle_path(mark), "rb") as f:
                    one = wire.manifest(f.read(), mark).get(PILOT)
                if not one:
                    return None
                with open(self.store.blob(one[0]), "rb") as f:
                    text = f.read().replace(b"\r\n", b"\n")
            except (OSError, ValueError):
                return None
            self.pilots[mark] = hashlib.sha256(text + b"\0").hexdigest()[:12]
        return self.pilots[mark]

    def add(self, record):
        """Queue one job. One that is refused is kept as failed, so that whoever handed
        it in is told."""
        def text(key, or_none=False):
            value = record.get(key)
            return isinstance(value, str) or (or_none and value is None)

        if not (isinstance(record, dict) and isinstance(record.get("job"), dict)
                and text("name") and text("out") and text("pin", True)
                and text("owner", True) and text("group", True) and text("system", True)
                and type(record.get("priority", 0)) is int):
            raise ValueError("not a job's record")
        job = record["job"] = wire.filled(record["job"])
        ident = str(job.get("id", ""))
        if not wire.NAME.fullmatch(ident):
            raise ValueError("a job without a proper id")
        state, note = "queued", ""
        try:
            wire.check_job(job)
            pilot = None if job["runner"] == "bots" else self.pilot_of(job["tools"])
            if pilot not in (None, REFERENCE_PILOT) and record.get("new_pilot") is not True:
                raise ValueError(
                    f"its pilot {pilot} is not the references' {REFERENCE_PILOT}: submit from "
                    "a worktree with theirs, or say it is a new pilot, not for the tables "
                    "(--new-pilot, or OPENBC_NEW_PILOT=1)")
        except ValueError as error:
            state, note = "failed", f"refused: {error}"
            self.log(f"{ident}: {note}")
        self.queue.setdefault(ident, {
            **record, "state": state, "worker": None, "heard": 0, "lost": 0, "had": [],
            "rc": None, "note": note, "submitted": int(time.time())})

    def cancel(self, what):
        """Jobs by owner or by the start of their folder's name, those not yet ended."""
        for record in self.queue.values():
            if record["state"] in ("queued", "leased") and (
                    record.get("owner") == what or record["name"].startswith(what)):
                record.update(state="failed", note="cancelled", ended=int(time.time()))

    # Orders from whoever looks after the farm: farm.py, or mission control.

    def drive_room(self, extra=()):
        """The fullest of the drives recordings go to: {"free gb", "drive", "state"},
        state "stop", "warn" or "". extra: folders to count besides those in the queue."""
        folders = {self.folder, *extra, *(r.get("out") for r in self.queue.values()
                                          if r["state"] in ("queued", "leased"))}
        least, drive = None, ""
        for folder in folders:
            while folder and not os.path.isdir(folder):     # an out not made yet
                folder, child = os.path.dirname(folder), folder
                folder = "" if folder == child else folder
            if folder:
                free = shutil.disk_usage(folder).free
                if least is None or free < least:
                    least, drive = free, os.path.splitdrive(os.path.abspath(folder))[0] or "/"
        state = "" if least is None or least >= ROOM_WARN else \
            "warn" if least >= ROOM_STOP else "stop"
        if state != getattr(self, "room_said", ""):
            self.room_said = state
            self.log({"stop": f"ALARM: {drive} has {least / 1e9:.0f} GB free: no recording is "
                              "taken and no job given out until there is more",
                      "warn": f"{drive} has {least / 1e9:.0f} GB free: below "
                              f"{ROOM_STOP / 1e9:.0f} nothing more is taken",
                      "": "there is room again"}[state])
        return {"free gb": None if least is None else round(least / 1e9, 1),
                "drive": drive, "state": state}

    def fits(self, record, size):
        """Whether a recording of this size may be taken: received and unpacked, it must
        leave ROOM_STOP free, so that none is ever written half."""
        now = self.drive_room([record.get("out")])
        return now["free gb"] is None or now["free gb"] * 1e9 - 2 * size >= ROOM_STOP

    def turn_down(self, ident, why):
        """A recording that is not taken: on the board, and in the log the first time."""
        if self.unwanted.get(ident) != why:
            self.unwanted[ident] = why
            self.log(f"ALARM: the recording of {ident} is not taken: {why}")

    def paused(self):
        """{machine: {"why", "since"}}: those given nothing new until resumed."""
        return wire.read_json(self.path("paused.json"), {})

    def held_back(self, worker, record, paused):
        """Whether a pause keeps this job from the machine. A pause "for" an owner lets
        through that owner's jobs that name the machine, one at a time. paused: paused(),
        read once by whoever asks about many jobs."""
        pause = paused.get(worker)
        if pause is None:
            return False
        return not (pause.get("only") and record.get("pin") == worker
                    and record.get("owner") == pause["only"]
                    and not any(r["state"] == "leased" and r["worker"] == worker
                                and not lane.is_campaign(r) for r in self.queue.values()))

    def order_pause(self, machine, on, why="", only=""):
        if not (isinstance(machine, str) and wire.NAME.fullmatch(machine)
                and isinstance(on, bool) and isinstance(why, str)
                and isinstance(only, str) and (not only or wire.NAME.fullmatch(only))):
            raise ValueError("a pause names a machine and says on or off")
        paused = self.paused()
        if on:
            paused[machine] = {"why": why[:200], "since": int(time.time()),
                               **({"only": only} if only else {})}
        else:
            paused.pop(machine, None)
        wire.write_json(self.path("paused.json"), paused)
        kept = f" (but for {only}'s jobs that name it)" if only else ""
        self.log(f"{machine}: {'paused' + kept + ': ' + why[:200] if on else 'resumed'}")

    def order_priority(self, what, priority):
        """The queued jobs of an owner, of a mark, or whose folder's name begins so."""
        if not (isinstance(what, str) and what and type(priority) is int
                and -1000 <= priority <= 1000):
            raise ValueError("a priority names jobs and a number")
        n = 0
        for record in self.queue.values():
            if record["state"] == "queued" and (
                    what in (record.get("owner"), record["job"].get("mark"))
                    or record["name"].startswith(what)):
                record["priority"] = priority
                n += 1
        self.log(f"priority {priority} for {n} queued jobs of {what[:60]}")

    def order_again(self, id):
        """A finished fight handed in once more, as it was."""
        old = self.queue.get(id)
        if not old or old["state"] not in ("done", "failed") or lane.is_campaign(old):
            raise ValueError(f"no finished fight {str(id)[:40]}")
        ident = "again-" + secrets.token_hex(8)
        self.add({**{k: old.get(k) for k in (
            "name", "out", "pin", "owner", "new_pilot", "system")},
                  "job": {**old["job"], "id": ident}, "group": None,
                  "priority": old.get("priority", 0)})
        self.log(f"{id}: handed in again as {ident}")

    def why_idle(self, name, machine, paused):
        """Why a machine that is heard from has no more to do, "" if nothing keeps it."""
        held = paused.get(name)
        if held:
            return "paused by hand" + (f": {held['why']}" if held["why"] else "")
        if (machine.get("info") or {}).get("paused"):
            return machine["info"]["paused"]
        if machine.get("free") == 0:
            return "all its seats are taken"
        queued = [r for r in self.queue.values() if r["state"] == "queued"]
        if not queued:
            return "nothing is queued"
        counts = {}
        for r in queued:
            if r.get("pin") not in (None, name):
                why = "are for another machine"
            elif not self.may_take(name, r):
                why = "are of a kind it is not trusted for"
            elif r.get("grouped") not in (None, name):
                why = "go with their pair to another machine"
            else:
                return ""
            counts[why] = counts.get(why, 0) + 1
        return "nothing for it: " + ", ".join(f"{n} queued {why}" for why, n in counts.items())

    def expire(self, now=None):
        now = now or time.time()
        for ident, record in self.queue.items():
            if record["state"] == "leased" and lane.is_campaign(record):
                self.campaign_expire(record, now)
            elif record["state"] == "leased" and now - record["heard"] > LEASE:
                record["lost"] += 1
                record["state"] = "failed" if record["lost"] > LOST else "queued"
                record["note"] = f"{record['worker']} was not heard from"
                self.log(f"{ident}: {record['note']}, {record['state']}")
                record["worker"] = None
                self.save_queue()

    def trusted(self, worker):
        paired = self.machines.get(worker, {}).get("paired")
        return wire.trusted(self.folder, worker, paired)

    def trusts(self, worker, job):
        """What the machine qualified for that covers this job: the kind of fight, on the
        game copy it was shown with. None if nothing does."""
        said = self.trusted(worker).get("drawn" if job.get("draw") else str(job.get("speed")))
        # What a machine showed was shown with the game as sold; a modded copy is another
        # one, and its runs are no evidence of the game as sold in any case.
        return said if said and (job.get("mod") or said.get("game") in (None, job.get("game"))) \
            else None

    def holds(self, worker, job):
        """Whether the machine takes this job's game: the game as sold, or a mod it says
        it holds."""
        return not job.get("mod") or job["mod"] in self.machines.get(worker, {}).get("mods", [])

    def alive(self, worker, now):
        return now - max(self.machines.get(worker, {}).get("heard", 0), self.started) < LEASE

    def withdrawn(self, worker, job):
        """Whether it was said of this machine that its fights of this kind do not come out
        right, which holds for the reference too."""
        kind = "bots" if job.get("runner") == "bots" else \
            "drawn" if job.get("draw") else str(job.get("speed"))
        said = wire.read_json(wire.trust_path(self.folder, worker, kind))
        return bool(said) and said.get("good") is False \
            and said.get("paired") == self.machines.get(worker, {}).get("paired")

    def cannot_start(self, worker, job):
        """An openbc-clock.dll from before it could run under a service account (1079ac0;
        old reference runs still name them): no Windows machine that works as one starts a
        game with it. The dll tells by not importing what that change brought."""
        if job.get("runner") == "bots" \
                or not self.machines.get(worker, {}).get("info", {}).get("system", "").startswith(
                "Windows") or os.path.exists(self.path("keys", worker + ".local")):
            return False
        mark = job.get("programs")
        if mark not in self.old_helpers:
            try:
                with open(self.store.bundle_path(mark), "rb") as f:
                    dll = wire.manifest(f.read(), mark).get("openbc-clock.dll")
                if dll:
                    with open(self.store.blob(dll[0]), "rb") as f:
                        data = f.read()
                self.old_helpers[mark] = bool(dll) and b"_wcsnicmp" not in data
            except (OSError, ValueError, TypeError):
                return False        # nothing to tell it by
        return self.old_helpers[mark]

    def cannot_hold(self, worker, job):
        """A machine that holds the original's server does it by the job's own tools, and
        tools from before that would simply fly unheld."""
        if not (self.machines.get(worker, {}).get("holds server") and job.get("draw")
                and job.get("server") == "stock"):
            return False
        mark = job.get("tools")
        if mark not in self.holding_tools:
            try:
                with open(self.store.bundle_path(mark), "rb") as f:
                    lab = wire.manifest(f.read(), mark).get("tools/stock_lab.py")
                with open(self.store.blob(lab[0]), "rb") as f:
                    self.holding_tools[mark] = b"OPENBC_HOST_PICTURES" in f.read()
            except (OSError, ValueError, TypeError):
                return False        # nothing to tell it by
        return not self.holding_tools[mark]

    def system_suits(self, worker, record):
        """Whether the machine's system begins as the job wishes, where it wishes one:
        "Windows-10", "Windows-11", "Windows-2022Server" or so."""
        wish = record.get("system")
        return not wish or self.machines.get(worker, {}).get("info", {}).get(
            "system", "").startswith(wish)

    def never(self, worker, record):
        """Why this machine does not take this queued job as things are; "" if it will,
        in time. Full seats are only a wait."""
        job = record["job"]
        if job["runner"] == "check" and not self.machines.get(worker, {}).get("checks"):
            return "it flies no client checks"
        if job["runner"] == "check" and job.get("draw") \
                and not self.machines.get(worker, {}).get("drawn checks"):
            return "its code flies no drawn client checks"
        if record.get("third") and not self.machines.get(worker, {}).get("third"):
            return "it cannot seat a third client"
        fields = self.machines.get(worker, {}).get("fields")    # unsaid until it asks again
        if fields and wire.for_worker(job, fields) is None:
            return "its worker is too old for what the job asks"
        # An older worker says no number of seats; drawn fights have seats of their own.
        if wire.kind_of(job) is False \
                and (self.machines.get(worker, {}).get("info") or {}).get("slots") == 0:
            return "it has no seat for an undrawn flight"
        if not self.holds(worker, job):
            return f"it does not hold the mod {job['mod']}"
        if not self.system_suits(worker, record):
            return f"the job wants {record['system']}"
        if not self.may_take(worker, record):
            return "not trusted for this kind of fight on this game copy"
        word = {True: "drawn", False: "undrawn"}.get(wire.kind_of(job))     # not bots
        if word and wire.read_json(os.path.join(self.folder, "caps.json"),
                                   {}).get(worker, {}).get(word) == 0:
            return f"caps.json lets it fly none {word}"
        if self.cannot_start(worker, job):
            return "openbc-clock.dll of these programs is from before 1079ac0 and starts " \
                "no game under a service account: rebuild the helper"
        if self.cannot_hold(worker, job):
            return "it holds the original's server, which these tools cannot: file from a " \
                "tree with 32cc26a4 (server_pictures) or later"
        return ""

    def stuck(self, record, now=None, paused=None):
        """Why a queued job will not be flown as things are, "" if some joined machine
        will take it in time."""
        now = now or time.time()
        if record.get("held"):
            return record.get("note") or "held"
        only = record.get("pin")
        if not only and record.get("grouped") and self.alive(record["grouped"], now):
            only = record["grouped"]
        if only and only not in self.machines:
            return f"for {only}, which has not joined"
        able, reasons = [], {}
        for name in [only] if only else sorted(self.machines):
            why = self.never(name, record)
            if why:
                reasons.setdefault(why, []).append(name)
            else:
                able.append(name)
        if not able:
            return "no machine takes it: " + ("; ".join(
                f"{why} ({', '.join(names)})" for why, names in reasons.items())
                or "none has joined")
        paused = self.paused() if paused is None else paused
        if not any(self.alive(n, now) and (n not in paused
                   or record.get("pin") == n and paused[n].get("only") == record.get("owner"))
                   and not (self.machines[n].get("info") or {}).get("paused") for n in able):
            return f"only {', '.join(able)} could take it: not heard from, or paused"
        return ""

    def skip(self, ident, error):
        """A rule failed on one job: that job waits, all others go on. Said once, and an
        alarm while it is queued."""
        if ident not in self.skipped:
            self.skipped[ident] = repr(error)
            self.log(f"ALARM: a rule failed on job {ident}, which is passed over: {error!r}")

    def may_take(self, worker, record):
        """Nobody's ordinary job goes to a machine that joined and has not shown that its
        fights of this kind come out as this PC's do."""
        if record.get("pin") == worker:
            return True
        if self.withdrawn(worker, record["job"]):
            return False
        if record["job"].get("runner") == "bots":   # no game of the original is in it
            return True
        if not self.machines.get(worker, {}).get("newcomer") \
                or os.path.exists(self.path("keys", worker + ".local")):   # the reference
            return True
        return bool(self.trusts(worker, record["job"]))

    def next_for(self, worker, kinds=(False, True), fields=None, now=None, has=(),
                 fast=True, paused=None):
        """The queued job this machine should take now: the most urgent; among those the
        owner who has the fewest flying, so that a long queue starves nobody; then the
        oldest. A job of a group goes where its group went, as long as that machine is
        heard from: a pair waits for nobody who is gone."""
        now = now or time.time()
        paused = self.paused() if paused is None else paused    # a file: not once a job
        flying = {}
        for r in self.queue.values():
            if r["state"] == "leased":
                flying[r.get("owner")] = flying.get(r.get("owner"), 0) + 1
        def suits(ident, record):
            return not (
                (not fast and record["job"].get("speed", 1) > 1
                 and wire.kind_of(record["job"]) is False)
                or ident in has or record["state"] != "queued" or record.get("held")
                or record.get("pin") not in (None, worker)
                or self.held_back(worker, record, paused)
                or wire.kind_of(record["job"]) not in kinds
                or (record.get("third") and not self.machines.get(worker, {}).get("third"))
                or (record["job"]["runner"] == "check"
                    and not self.takes_check(worker, record["job"]))
                or (fields and wire.for_worker(record["job"], fields) is None)
                or not self.holds(worker, record["job"])
                or not self.may_take(worker, record)
                or self.cannot_start(worker, record["job"])
                or self.cannot_hold(worker, record["job"])
                or not self.system_suits(worker, record)
                or (record.get("grouped") not in (None, worker)
                    and self.alive(record["grouped"], now)))

        wanted = []
        for order, (ident, record) in enumerate(self.queue.items()):
            try:
                if suits(ident, record):
                    starved = record["job"].get("draw") and self.evidence(record) \
                        and now - record.get("submitted", now) > STARVED
                    key = (not starved, -record.get("priority", 0),
                           flying.get(record.get("owner"), 0), order)
                    wanted.append((key, ident, record))
            except Exception as error:     # one odd job must not stop the others
                self.skip(ident, error)
        for _, ident, record in sorted(wanted, key=lambda x: x[0]):
            try:
                room, hold = self.room(worker, record["job"], record.get("third"),
                                       record.get("pin") == worker, self.evidence(record))
            except Exception as error:
                self.skip(ident, error)
                continue
            if room:
                try:
                    short = self.disk_short(worker, record["job"])
                except Exception as error:
                    self.skip(ident, error)
                    continue
                if short:       # another machine may take it: the queue says why it waits
                    if not str(record.get("note")).startswith("waits for disk: "):
                        record["note"] = f"waits for disk: {short}"
                        self.log(f"{ident}: {record['note']}")
                        self.save_queue()
                    continue
                return record
            if hold:        # nothing less urgent takes its place, or it never gets one
                break
        return None

    @staticmethod
    def evidence(record):
        return bool(record.get("evidence")) or record.get("owner") in EVIDENCE_OWNERS

    @staticmethod
    def drawn_games(record):
        """The games a flight draws: the original's server, its clients, a third."""
        job = record["job"]
        if job.get("runner") == "world":    # Alpha, Beta and the server, always drawn
            return 2 + (job.get("server") == "stock")
        if not job.get("draw"):
            return 0
        return (job.get("server") == "stock") + (2 if job.get("other") == "client" else 1) \
            + bool(record.get("third"))

    def quiet_most(self, worker, job, leased, evidence=False):
        """The most that may fly beside: what each quiet rule in force says, none if none is."""
        limits = wire.read_json(self.path("beside.json"), {}).get(worker) or {}
        flying = [r["job"] for r in leased]
        scenes = limits.get("scenes", {})
        most = [scenes[j.get("scene")] for j in [job, *flying] if j.get("scene") in scenes]
        if "drawn" in limits and any(j.get("draw") for j in [job, *flying]):
            most.append(limits["drawn"])
        # Drawn evidence flies quiet, from start to end: it takes no more beside it either.
        if (evidence and job.get("draw")) or any(r["job"].get("draw") and self.evidence(r)
                                                 for r in leased):
            most.append(QUIET_BESIDE)
        return most

    def recording_size(self, job, sent=False):
        """What a flight's recording will take: the largest of the last five of its kind
        that are still here, RECORDING if none is. A campaign's session never less. That
        counts the telemetry the worker held back; sent: only what travels here."""
        def kind(j):
            return tuple(j.get(k) for k in ("runner", "scene", "server", "draw"))

        when, size, travels = self.sizes.get(kind(job), (0, 0, 0))
        if time.time() - when < MEASURED:
            return travels if sent else size
        found = []
        done = [r for r in self.queue.values()
                if r["state"] != "queued" and r.get("ended") and kind(r["job"]) == kind(job)]
        for r in sorted(done, key=lambda r: -r["ended"]):
            total, held = 0, 0
            try:
                for at, _, names in os.walk(os.path.join(str(r.get("out")), r["name"])):
                    total += sum(os.path.getsize(os.path.join(at, name)) for name in names)
                    if "run.json" in names:
                        held += held_bytes(os.path.join(at, "run.json"))
            except OSError:     # one being moved away
                continue
            if total:
                found.append((total + held, total))
            if len(found) == 5:
                break
        size = max((all_ for all_, _ in found), default=RECORDING)
        travels = max((one for _, one in found), default=RECORDING)
        if job.get("runner") == "campaign":
            size, travels = max(size, RECORDING), max(travels, RECORDING)
        self.sizes[kind(job)] = (time.time(), size, travels)
        return travels if sent else size

    def disk_short(self, worker, job):
        """Why this machine's disk cannot take the flight's recording beside those of what
        it flies now, None if it can or has not said what is free. A worker that records on
        a lab root says both drives: the recording's zip still comes to its own folder's."""
        info = self.machines.get(worker, {}).get("info") or {}
        free = info.get("lab free gb", info.get("disk free gb"))     # where it records
        if not isinstance(free, (int, float)):
            return None
        need = self.recording_size(job) + sum(
            self.recording_size(r["job"]) for r in self.queue.values()
            if r["state"] == "leased" and r["worker"] == worker)
        if free * 1e9 - need >= WORKER_FLOOR:
            # The zips leave as they are sent, and a worker takes nothing more with too many
            # waiting: room for this one. On one drive the line above asked for more.
            home = info.get("disk free gb")
            if "lab free gb" not in info or not isinstance(home, (int, float)):
                return None
            zipped = self.recording_size(job, sent=True)    # held telemetry stays beside the lab
            if home * 1e9 - zipped >= WORKER_FLOOR:
                return None
            return f"{worker} has {home:.1f} GB free where results go, {zipped / 1e9:.1f} GB" \
                f" are expected and {WORKER_FLOOR / 1e9:.0f} GB stay free"
        return f"{worker} has {free:.1f} GB free, {need / 1e9:.1f} GB of recordings are " \
            f"expected and {WORKER_FLOOR / 1e9:.0f} GB stay free"

    def room(self, worker, job, third=False, pinned=False, evidence=False):
        """(whether job may start here now, whether the machine waits for it). beside.json:
        {machine: {"drawn": N, "scenes": {scene: N}, "games": N}}, the most fights that may
        fly beside a drawn one, and beside one of a scene, as that machine has shown it
        can; games: the most drawn games at once, counted game by game, not flight."""
        def one_port(mark):     # its master server, or the LAN search, has one a machine
            first = mark.split()[:1]        # an ordinary fight has no mark at all
            return first[0] if first and first[0] in ("join", "host") else None
        if job["runner"] == "check" and one_port(job["mark"]) and any(
                r["state"] == "leased" and r["worker"] == worker
                and one_port(r["job"]["mark"]) == one_port(job["mark"])
                for r in self.queue.values()):
            return False, False
        limits = wire.read_json(self.path("beside.json"), {}).get(worker) or {}
        leased = [r for r in self.queue.values()
                  if r["state"] == "leased" and r["worker"] == worker]
        flying = [r["job"] for r in leased]
        games = self.drawn_games({"job": job, "third": third})
        if "games" in limits and games and games + sum(map(self.drawn_games, leased)) \
                > limits["games"]:
            # A smaller one may still fit, but not in place of evidence that waits for room.
            # Evidence too big for the limit by itself waits for no room: it holds nothing.
            return False, bool(evidence and job["draw"] and games <= limits["games"])
        scenes = limits.get("scenes", {})
        most = self.quiet_most(worker, job, leased, evidence)
        # An undrawn fight is evidence only beside as many as the machine was judged with,
        # at its speed.
        # A pinned one is how more gets shown, so it goes as it was asked.
        sped = []
        if not pinned:
            # not a campaign session's: it takes none of the places the number counts
            for j in [job, *(r["job"] for r in leased if not lane.is_campaign(r))]:
                said = not j.get("draw") and self.trusts(worker, j)
                if said and said.get("at once"):
                    sped.append(said["at once"] - 1)
        # A campaign session takes no seat: the judged number is of the flights the
        # worker counts. Quiet rules count it, its fights load the machine all the same.
        seated = sum(not lane.is_campaign(r) for r in leased)
        return (not most or len(flying) <= min(most)) and (not sped or seated <= min(sped)), \
            job["draw"] or job["scene"] in scenes or bool(sped)

    def watch(self, now=None):
        """Nothing is handed out and nobody is told: say so, in ALARM.txt (there only
        while it holds), in the log, and on status.json and the fleet page."""
        now = now or time.time()
        why = ""
        if self.broken >= BROKEN:
            why = f"the last {self.broken} polls failed: {self.fault}"
        elif now - self.answered > QUIET \
                and any(r["state"] == "queued" for r in self.queue.values()):
            why = f"no machine's poll answered for {int(now - self.answered)} s, " \
                "with work waiting"
        if not why:
            waiting = [i for i in self.skipped if self.queue.get(i, {}).get("state") == "queued"]
            if waiting:
                why = f"a rule fails on {len(waiting)} queued jobs, which are passed over: " \
                    f"{waiting[0]}: {self.skipped[waiting[0]]}"
        path = self.path("ALARM.txt")
        if why:
            if not self.alarm:
                self.log(f"ALARM: {why}")
            with open(path, "w", encoding="utf-8") as f:
                f.write(why + "\n")
        else:
            if self.alarm:
                self.log("alarm over: polls are answered")
            if os.path.exists(path):
                os.remove(path)
        self.alarm = why

    def takes_check(self, worker, job):
        """Whether a worker's code flies this client check: older code refuses a drawn one."""
        machine = self.machines.get(worker, {})
        return bool(machine.get("checks") and (not job.get("draw") or machine.get("drawn checks")))

    def poll(self, worker, said, now=None):
        """A worker's sign of life: what it flies, and how many more it can take."""
        now = now or time.time()
        with self.lock:
            self.take_in()
            machine = self.machines.setdefault(worker, {})
            machine["heard"] = int(now)
            machine["third"] = said.get("third") is True     # it can seat a third client
            mods = said.get("mods")
            machine["mods"] = [x for x in mods[:20] if isinstance(x, str) and wire.MOD.fullmatch(x)] \
                if isinstance(mods, list) else []
            machine["checks"] = said.get("checks") is True   # it flies the client checks
            machine["drawn checks"] = said.get("drawn checks") is True
            machine["holds server"] = said.get("holds server") is True
            machine["info"] = {k: v for k, v in said.get("info", {}).items() if k != "computer"}
            machine["fields"] = said.get("fields") or FIRST_FIELDS
            # What it flies and what it has flown and not yet handed over.
            running = [str(x) for x in said.get("running", [])][:1000]
            cancel = []
            for ident in running:
                record = self.queue.get(ident)
                if record and record["state"] == "leased" and record["worker"] == worker:
                    record["heard"] = now
                    stage = stage_said(said.get("stages"), ident)
                    if stage:
                        record["stage"] = stage
                    else:       # a worker that says nothing of it
                        record.pop("stage", None)
                elif record and record["state"] == "queued" and worker in record.get("had", []) \
                        and record.get("note") == f"{worker} was not heard from":
                    # Back after a gap and still at it, and nobody else has been given
                    # it: its lease goes on, instead of hours flown being thrown away.
                    record.update(state="leased", worker=worker, heard=now, note="")
                    record["lost"] = max(0, record["lost"] - 1)
                    self.log(f"{ident}: {worker} is back and still flies it")
                    self.save_queue()
                else:
                    cancel.append(ident)
            # What it was given and no longer says it flies is free again.
            for ident, record in self.queue.items():
                if record["state"] == "leased" and record["worker"] == worker and \
                        ident not in running and now - record["heard"] > 30 \
                    and not lane.is_campaign(record):
                    record["heard"] = 0
            self.expire(now)
            jobs = []
            # False: fights that draw nothing; True: drawn ones, where it can.
            free = {False: min(int(said.get("free", 0)), 40),
                    True: min(int(said.get("free drawn", 0)), 20),
                    "bots": min(int(said.get("free bots", 0)), 20)}
            machine["free"] = max(0, free[False]) + max(0, free[True])
            if any(n > 0 for n in free.values()):
                machine["asked"] = int(now)
            paused = self.paused()      # once for this whole answer
            pause = paused.get(worker)
            if self.drive_room()["state"] == "stop" or \
                    pause is not None and not pause.get("only"):    # "only": see held_back
                free = {False: 0, True: 0, "bots": 0}
            # caps.json, read as it is now: {machine: {"undrawn": n, "drawn": n}}, fewer at
            # once than it asks for, without touching the machine.
            caps = wire.read_json(os.path.join(self.folder, "caps.json"), {}).get(worker, {})
            for drawn, word in ((False, "undrawn"), (True, "drawn")):
                if word in caps:
                    flying = sum(r["state"] == "leased" and r["worker"] == worker
                                 and not lane.is_campaign(r)     # takes no seat
                                 and wire.kind_of(r["job"]) is drawn for r in self.queue.values())
                    free[drawn] = max(0, min(free[drawn], caps[word] - flying))
            # A worker says which fields of a job it knows; the first did not.
            fields = said.get("fields") or FIRST_FIELDS
            # A fight at speed costs what three do: the worker counts it as one.
            free[False] -= (FAST_SEATS - 1) * sum(
                r["state"] == "leased" and r["worker"] == worker and r["job"].get("speed", 1) > 1
                and not r["job"].get("draw") for r in self.queue.values())
            # A fight at speed that was given more seats than there are flies alone.
            if any(r["state"] == "leased" and r["worker"] == worker and r.get("alone")
                   for r in self.queue.values()):
                free = {False: 0, True: 0, "bots": 0}
            while True:
                # A machine with nothing to fly takes one fight at speed however few
                # seats it has: its worker lets that one fly alone.
                idle = not any(r["state"] == "leased" and r["worker"] == worker
                               and not lane.is_campaign(r) for r in self.queue.values())
                record = self.next_for(worker, [k for k, n in free.items() if n > 0],
                                       fields, now, set(running),
                                       fast=free[False] >= FAST_SEATS
                                       or (idle and free[False] > 0), paused=paused)
                if not record:
                    break
                job = record["job"]
                fast = wire.kind_of(job) is False and job.get("speed", 1) > 1
                alone = fast and free[False] < FAST_SEATS
                free[wire.kind_of(job)] -= FAST_SEATS if fast else 1
                record.update(state="leased", worker=worker, heard=now, started=int(now),
                              alone=alone)
                if str(record.get("note")).startswith("waits for disk: "):
                    record["note"] = ""
                if alone:
                    free = {False: 0, True: 0, "bots": 0}
                record["had"] = sorted({*record.get("had", []), worker})
                for other in self.queue.values():       # its group comes to the same
                    if record.get("group") and other.get("group") == record["group"]:
                        other["grouped"] = worker
                jobs.append(wire.for_worker(record["job"], fields))
            sessions, end = self.campaign_poll(worker, said, running, now)
            jobs += sessions
            if jobs:
                self.save_queue()
            machine["running"] = [i for i, r in self.queue.items()
                                  if r["state"] == "leased" and r["worker"] == worker]
            self.save_machines()
        return {"jobs": jobs, "cancel": cancel, **({"end": end} if end else {})}

    def telemetry(self, worker, said, now=None):
        """A worker's log as it grows and its load readings, kept by the machine. The
        readings come with their age and get this PC's time."""
        now = now or time.time()
        folder = self.path("machines", worker)
        os.makedirs(folder, exist_ok=True)
        answer = {}
        with self.records:
            rows = []
            for age, sample in said.get("samples", [])[:200]:
                words = [str(int(now - max(0.0, float(age))))]
                for key in report.LOAD[1:]:
                    value = sample.get(key)
                    if isinstance(value, float):
                        value = round(value, 1)
                    words.append("" if value is None else
                                 str(value).replace("\t", " ").replace("\n", " ")[:2000])
                rows.append("\t".join(words) + "\n")
            if rows:
                self.grow(folder, "load", "tsv", "".join(rows).encode())
            log = said.get("log")
            if log:
                kept = wire.read_json(os.path.join(folder, "log.json"), {})
                at, data = int(log["at"]), base64.b64decode(log["data"], validate=True)
                have = kept.get("at", 0) if kept.get("id") == log["id"] else 0
                if at + len(data) > have:       # else sent again: had already
                    self.grow(folder, "worker", "log", data[max(0, have - at):])
                    have = at + len(data)
                    wire.write_json(os.path.join(folder, "log.json"),
                                    {"id": str(log["id"])[:64], "at": have})
                answer["at"] = have
        return answer

    def grow(self, folder, stem, kind, data):
        """Append, keeping one older file when it has grown to its size."""
        path = os.path.join(folder, f"{stem}.{kind}")
        if os.path.exists(path) and os.path.getsize(path) + len(data) > MACHINE_FILE:
            os.replace(path, os.path.join(folder, f"{stem}.1.{kind}"))
        with open(path, "ab") as f:
            f.write(data)

    def fleet_page(self, now=None):
        now = now or time.time()
        if now - self.paged > 60:
            self.paged = now
            wire.write_bytes(self.path("fleet.html"), report.page(self.folder).encode())

    def may_send(self, worker, ident):
        """The job, if this worker was ever given it and no run of it has ended well or
        been called off: a recording that comes late is not thrown away."""
        record = self.queue.get(ident)
        return record if record and worker in record.get("had", []) and \
            record["state"] != "done" and record["note"] != "cancelled" and \
            self.may_take(worker, record) else None

    def result(self, worker, ident, attempt, source):
        """Unpack the recording of one try where the job said, never over another."""
        with self.lock:
            record = self.may_send(worker, ident)
            if not record or not 1 <= attempt <= 9:
                return None
            if record["worker"] == worker:      # not another's lease
                record["heard"] = time.time()
            # trust is for a machine at a speed; farm.py qualify gives it
            trusted = self.trusts(worker, record["job"]) if record["job"]["runner"] != "bots" \
                else None if self.withdrawn(worker, record["job"]) else {"good": True}
            split = bool(record.get("group")) and any(
                other is not record and other.get("group") == record["group"]
                and other.get("worker") not in (None, worker)
                for other in self.queue.values())
        name = record["name"] + (f"-again{attempt - 1}" if attempt > 1 else "")
        with zipfile.ZipFile(source) as z:
            entries = [e for e in z.infolist() if not e.is_dir()]
            if sum(e.file_size for e in entries) > UNPACKED or \
                    not all(wire.safe_name(e.filename) for e in entries):
                with self.lock:
                    self.turn_down(ident, "too large unpacked, or a name in it is unsafe")
                return None
            now = self.drive_room([record["out"]])
            if now["free gb"] is not None and now["free gb"] * 1e9 - \
                    sum(e.file_size for e in entries) < ROOM_STOP:
                with self.lock:
                    self.turn_down(ident, "too little room here to unpack it")
                raise NoRoom
            # Made, not looked for: of two uploads at once each gets a folder of its own.
            os.makedirs(record["out"], exist_ok=True)
            folder, n = os.path.join(record["out"], name), 1
            while True:
                try:
                    os.mkdir(folder)
                    break
                except FileExistsError:
                    n += 1
                    folder = os.path.join(record["out"], f"{name}-r{n}")
            for e in entries:
                target = wire.inside(folder, e.filename)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                with z.open(e) as packed, open(target, "wb") as f:
                    shutil.copyfileobj(packed, f)
        run = os.path.join(folder, "run.json")
        about = wire.read_json(run)
        slow = too_slow(record["job"], about)
        if slow:        # no grader takes it, and done() hands the job in again
            about["spoiled"] = slow
        session = os.path.join(folder, "session.json")
        if lane.is_campaign(record) and isinstance(wire.read_json(session), dict):
            wire.write_json(session, {**wire.read_json(session), "machine": worker,
                                      "machine trusted": bool(trusted)})
        # Shown with so many at once: with more beside it, a fight is not evidence.
        beside = about.get("fights beside") if isinstance(about, dict) else None
        most = (trusted or {}).get("at once")
        trusted = bool(trusted) and not (most and type(beside) is int and beside >= most)
        if isinstance(about, dict):     # the scheduler's word, not the worker's
            if isinstance(about.get("machine info"), dict):
                about["machine info"].pop("computer", None)
            about.update({"machine": worker, "machine trusted": trusted})
            if split:   # its other half was flown on another machine
                about["pair split"] = True
            wire.write_json(run, about)
        with self.lock:
            record.setdefault("folders", []).append(folder)
            # a sender whose answer got lost asks again, after the parts are gone
            record.setdefault("taken", {})[f"{worker}/{attempt}"] = os.path.basename(folder)
            self.unwanted.pop(ident, None)
            # of each worker's last try; done() takes the one of whoever ends the job
            record.setdefault("slow by", {})[worker] = slow
            self.save_queue()
        return {"folder": os.path.basename(folder)}

    def done(self, worker, ident, said):
        with self.lock:
            record = self.may_send(worker, ident)
            if not record:
                return None
            rc = said.get("rc")
            if rc != 0 and record["state"] == "leased" and record["worker"] != worker:
                # Its lease ran out and another flies the job now: that run decides.
                self.log(f"{ident}: {worker}, late, rc={rc}; {record['worker']} flies it")
                return {}
            record.update(rc=rc, note=str(said.get("note", ""))[:400], worker=worker,
                          state="done" if rc == 0 else "failed", ended=int(time.time()))
            record["slow"] = record.get("slow by", {}).get(worker)
            if record["slow"]:
                record["note"] = record["slow"]
                self.again_slow(ident, record)
            self.save_queue()
        self.log(f"{ident} on {worker}: {record['state']}, rc={rc} {record['note']}")
        return {}

    def again_slow(self, ident, record):
        """The same job once more, the machine having been too slow for it: SLOW_AGAIN
        times at most."""
        times = record.get("slow again", 0) + 1
        if times > SLOW_AGAIN:
            return
        base = record.get("slow of", ident)
        new = f"{base}-s{times}"
        if new in self.queue or not wire.NAME.fullmatch(new):
            return
        kept = {k: v for k, v in record.items() if k not in
                ("worker", "heard", "started", "ended", "had", "folders", "slow", "slow by", "grouped")}
        self.queue[new] = {**kept, "worker": None, "job": {**record["job"], "id": new},
                           "name": f"{record['name']}-slow{times}", "state": "queued",
                           "rc": None, "note": "", "lost": 0, "slow again": times,
                           "slow of": base, "submitted": int(time.time())}
        self.log(f"{ident}: too slow there, handed in again as {new}")

    def tick(self):
        """What is done every few seconds, whether a worker asks or not."""
        with self.lock:
            self.take_in()
            self.expire()
            # farm.py forget takes a machine's key away: then it is not listed either.
            for name, machine in list(self.machines.items()):
                if "paired" in machine and not os.path.exists(self.path("keys", name + ".key")):
                    del self.machines[name]
                    self.save_machines()
            self.flush_queue()
            if time.time() - self.status_written >= STATUS_WAIT:
                wire.write_json(self.path("status.json"), self.status())
                self.status_written = time.time()
        self.pending()

    def status(self):
        """For the board and whoever looks: the machines and the queue."""
        said = wire.read_json(self.path("machines.json"), {})
        paused = self.paused()
        for name, machine in said.items():
            if name in paused:
                machine["paused by hand"] = paused[name]
            machine["waits"] = self.why_idle(name, machine, paused)
        jobs = [{"id": ident, "name": r["name"], "state": r["state"],
                 "scene": r["job"].get("scene"), "server": r["job"].get("server"),
                 "speed": r["job"].get("speed"), "machine": r["worker"],
                 **{k: r.get(k) for k in ("owner", "priority", "rc", "note", "submitted",
                                          "started", "ended", "live")},
                 "runner": r["job"].get("runner"), "session": r["job"].get("session"),
                 "build": r["job"].get("build")}
                for ident, r in self.queue.items()]
        for job in jobs:
            stage = self.queue[job["id"]].get("stage")
            if stage and job["state"] == "leased":
                job["stage"] = stage
        now = int(time.time())
        jobs = [j for j in jobs if j["state"] in ("queued", "leased")
                or now - (j["ended"] or now) < 86400]
        stuck, known = {}, {}
        for job in jobs:
            record = self.queue[job["id"]]
            if record["state"] != "queued" or lane.is_campaign(record):
                continue
            # Jobs alike in all that decides it are asked about once.
            key = json.dumps([record.get(k) for k in (
                "pin", "grouped", "held", "third", "system")] + [
                record.get("held") and record.get("note"), {
                    k: v for k, v in record["job"].items()
                    if k not in ("id", "mark", "seed", "minutes", "server", "other")}],
                sort_keys=True)
            if key not in known:
                try:
                    known[key] = self.stuck(record, now, paused)
                except Exception as error:
                    self.skip(job["id"], error)
                    known[key] = f"a rule of the scheduler fails on it: {error!r}"
            if known[key]:
                job["stuck"] = known[key]
                pair = (job["owner"] or "?", known[key])
                stuck[pair] = stuck.get(pair, 0) + 1
        # A batch refused at the door is told for a day, unless it was handed in again.
        accepted = {r["name"] for r in self.queue.values()
                    if not str(r.get("note")).startswith("refused: ")}
        refused = {(r.get("owner") or "?", r["name"]): r["note"] for r in self.queue.values()
                   if str(r.get("note")).startswith("refused: ")
                   and now - r.get("submitted", 0) < 86400 and r["name"] not in accepted}
        for (owner, _), why in refused.items():     # one handed in twice is one
            stuck[owner, why] = stuck.get((owner, why), 0) + 1
        for ident, why in self.unwanted.items():
            record = self.queue.get(ident) or {}
            pair = (record.get("owner") or "?", f"recording not taken, {why}")
            stuck[pair] = stuck.get(pair, 0) + 1
        waits = [(r.get("owner") or "?", r["note"]) for r in self.queue.values()
                 if r["state"] == "queued" and str(r.get("note")).startswith("waits for disk: ")]
        for pair in waits + [("campaign", w) for w in self.disk_waits.values()]:
            stuck[pair] = stuck.get(pair, 0) + 1
        return {"written": now, "machines": said, "jobs": jobs, "alarm": self.alarm,
                "room": self.drive_room(),
                "stuck": [{"owner": o, "why": w, "jobs": n} for (o, w), n in stuck.items()]}

    def save_queue(self, at_once=False):
        """What is handed in is written at once, the rest within QUEUE_WAIT: some event
        changes the queue every second, and a file of tens of MB written at each of them
        eats the drive's free space."""
        self.unsaved = True
        if not at_once and time.time() - self.saved < QUEUE_WAIT:
            return
        live, settled, lines, now = {}, {}, [], time.time()
        for ident, record in self.queue.items():
            if record["state"] in ("queued", "leased") or \
                    now - (record.get("ended") or record.get("submitted") or 0) < SETTLE:
                live[ident] = record
                continue
            text = json.dumps(record, separators=(",", ":"))
            settled[ident] = hash(text)
            if self.archived.get(ident) != settled[ident]:
                lines.append(f"{ident}\t{text}\n")
        if lines:       # first: until queue.json is replaced it still holds them too
            with open(self.path(wire.ARCHIVE), "a+b") as f:
                if f.seek(0, os.SEEK_END):
                    f.seek(-1, os.SEEK_END)
                    if f.read(1) != b"\n":
                        f.write(b"\n")
                f.write("".join(lines).encode())
                f.flush()
                os.fsync(f.fileno())
        self.archived.update(settled)
        wire.write_bytes(self.path("queue.json"),
                         json.dumps(live, separators=(",", ":")).encode())
        self.saved, self.unsaved = time.time(), False

    def flush_queue(self):
        if self.unsaved and time.time() - self.saved >= QUEUE_WAIT:
            self.save_queue(at_once=True)

    def save_machines(self):
        # For whoever looks; what counts is in trust/, see wire.trusted.
        for name, machine in self.machines.items():
            machine["qualified"] = self.trusted(name)
        wire.write_json(self.path("machines.json"), self.machines)


# "again" too: a worker of the first kit with parts knows no other word, takes any other
# answer for "taken" and clears its copy
LATER = {"busy": True, "again": True}


class NoRoom(Exception):
    """Unpacking the recording would fill the drive: it is asked for again later."""


STAGES = ("flying", "packing", "waiting", "sending", "held")


def stage_said(stages, ident):
    """What a worker says of where a job stands, only as far as it is of the form."""
    said = stages.get(ident) if isinstance(stages, dict) else None
    if not isinstance(said, dict) or said.get("stage") not in STAGES:
        return None
    kept = {"stage": said["stage"]}
    for key in ("since", "sent", "bytes"):
        if type(said.get(key)) is int and 0 <= said[key] < 1 << 50:
            kept[key] = said[key]
    if isinstance(said.get("why"), str):
        kept["why"] = said["why"][:80]
    return kept


class Handler(http.server.BaseHTTPRequestHandler):
    timeout = 60
    server_version, sys_version = "farm", ""

    def log_message(self, *_):
        pass

    def reply(self, status, body=b"", sign=None):
        self.send_response(status)
        self.send_header("Content-Length", str(len(body)))
        if sign:
            key, nonce = sign
            self.send_header("X-Farm-Sign", wire.response_sign(key, nonce, status, body))
        self.end_headers()
        self.wfile.write(body)

    def body(self, limit):
        length = int(self.headers.get("Content-Length", "0"))
        if not 0 <= length <= limit:
            raise ValueError("too long")
        return self.rfile.read(length)

    def do_GET(self):
        self.answer("GET")

    def do_POST(self):
        self.answer("POST")

    def answer(self, method):
        farm = self.server.farm
        try:
            if not wire.private(self.client_address[0]):
                return
            name = self.path.removeprefix("/boot/")
            if method == "GET" and name != self.path:
                # Unsigned: Python and our own code, only while a pairing is open. The
                # file that asks for them knows their hashes.
                if name not in BOOT or not farm.pending():
                    return self.reply(403)
                with open(farm.path("boot", name), "rb") as f:
                    return self.reply(200, f.read())
            if method == "POST" and self.path == "/pair":
                answer = farm.pair(json.loads(self.body(2000)))
                return self.reply(200, wire.canonical(answer)) if answer else self.reply(403)
            self.signed(farm, method)
        except (ValueError, KeyError, TypeError, OSError, zipfile.BadZipFile) as error:
            farm.log(f"refused {method} {self.path[:60]}: {error!r}")
            self.close_connection = True

    def refuse(self, status, sign=None):
        """Say no without keeping what came. It is read off all the same, or the answer
        is lost with the connection: of a signed request up to a whole recording, of anybody
        else's only a little."""
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            length = 0
        if 0 < length <= (WHOLE if sign else 1 << 20):     # an old worker sends it in one
            while length:
                block = self.rfile.read(min(int(length), 1 << 20))
                if not block:
                    break
                length -= len(block)
        self.reply(status, sign=sign)

    def signed(self, farm, method):
        """A worker's request: nothing of it is read before its signature, its time and,
        for a recording, its claim to the job have been looked at."""
        worker = self.headers.get("X-Farm-Worker", "")
        key = farm.key(worker)
        if not key or not (PATHS.get(method) and PATHS[method].fullmatch(self.path)):
            return self.refuse(403)
        with farm.lock:
            said = farm.guard.check(key, self.headers, method, self.path)
        if not said:
            return self.refuse(403)
        nonce = self.headers["X-Farm-Nonce"]
        if said == "clock":         # tell it the time, signed, so that it can allow for it
            if int(self.headers.get("Content-Length", "0")) <= 1 << 20:
                self.body(1 << 20)
            answer = wire.canonical({"time": int(time.time())})
            return self.reply(403, answer, (key, nonce))
        if self.path.startswith("/v1/result/"):
            return self.upload(farm, worker, key, nonce)
        if self.path.startswith("/v1/part/"):
            return self.part(farm, worker, key, nonce)
        data = self.body(1 << 20)
        if wire.sha(data) != self.headers["X-Farm-Body"]:
            return self.reply(403, sign=(key, nonce))
        out = self.route(farm, worker, method, data)
        self.reply(200 if out is not None else 404, out or b"", (key, nonce))

    def upload(self, farm, worker, key, nonce):
        """A recording: to a file, not to memory, and only a few at once."""
        _, _, _, ident, attempt = self.path.split("/")
        size = int(self.headers.get("Content-Length", "0"))
        if size < 0:
            return self.refuse(400, (key, nonce))
        no = 0
        with farm.lock:
            record = farm.may_send(worker, ident)
            if not record:
                no = 404
            elif not farm.fits(record, size):
                farm.turn_down(ident, "too little room here")
                no = 507        # it keeps it and tries again
            elif size > UPLOAD:     # a worker without parts: it keeps it and tries again
                farm.turn_down(ident, f"{size / 1e9:.1f} GB in one piece: that machine's "
                                      "worker is to be updated")
                no = 413
        if no:
            return self.refuse(no, (key, nonce))
        if not farm.uploads.acquire(blocking=False):
            return self.refuse(503, (key, nonce))       # it tries again
        kept = farm.path("tmp", f"{worker}-{nonce}.zip")
        try:
            with open(kept, "wb") as f:
                self.receive(f, size)
            if wire.sha_file(kept) != self.headers["X-Farm-Body"]:
                return self.reply(403, sign=(key, nonce))
            try:
                out = farm.result(worker, ident, int(attempt), kept)
            except NoRoom:
                return self.reply(507, sign=(key, nonce))
            out = None if out is None else wire.canonical(out)
            self.reply(200 if out is not None else 404, out or b"", (key, nonce))
        finally:
            farm.uploads.release()
            if os.path.exists(kept):
                os.remove(kept)

    def receive(self, f, left):
        while left:
            block = self.rfile.read(min(left, 1 << 20))
            if not block:
                raise ValueError("cut off")
            f.write(block)
            left -= len(block)

    def part(self, farm, worker, key, nonce):
        """A piece of a large recording, added to what is here of it. The answer says how
        much is here, which is where the worker goes on, also after either was restarted."""
        _, _, _, ident, attempt, where = self.path.split("/")
        at, total = map(int, where.split("-"))
        size = int(self.headers.get("Content-Length", "0"))
        if size < 0:
            return self.refuse(400, (key, nonce))
        kept = farm.path("tmp", f"part-{worker}-{ident}-{attempt}.zip")
        # one request at a time works on a recording: two would append a piece twice
        mine = farm.building.setdefault(kept, threading.Lock())
        if not mine.acquire(blocking=False):
            return self.refuse(503, (key, nonce))       # it tries again
        try:
            no, have = 0, 0
            with farm.lock:
                record = farm.may_send(worker, ident)
                if not record:
                    if os.path.exists(kept):
                        os.remove(kept)
                    no = 404
                else:
                    have = os.path.getsize(kept) if os.path.exists(kept) else 0
                    if total > WHOLE:
                        farm.turn_down(ident, f"{total / 1e9:.1f} GB, more than "
                                              f"{WHOLE / 1e9:.0f}")
                        no = 413
                    elif size > UPLOAD or at + size > total:
                        no = 413
                    elif not farm.fits(record, total - have):
                        farm.turn_down(ident,
                                       f"too little room here for {total / 1e9:.1f} GB")
                        no = 507
            if no:
                return self.refuse(no, (key, nonce))
            if not farm.uploads.acquire(blocking=False):
                return self.refuse(503, (key, nonce))
            try:
                if at == have and size:
                    piece = kept + f".{nonce}"
                    try:
                        with open(piece, "wb") as f:
                            self.receive(f, size)
                        if wire.sha_file(piece) != self.headers["X-Farm-Body"]:
                            return self.reply(403, sign=(key, nonce))
                        with open(kept, "ab") as f, open(piece, "rb") as new:
                            shutil.copyfileobj(new, f)
                        have += size
                    finally:
                        if os.path.exists(piece):
                            os.remove(piece)
                else:           # not where we are: read it off and say where we are
                    with open(os.devnull, "wb") as f:
                        self.receive(f, size)
                self.reply(200, wire.canonical({"have": have}), (key, nonce))
            finally:
                farm.uploads.release()
        finally:
            mine.release()

    def whole(self, farm, worker, ident, attempt, said):
        """All parts are here: the sum of the whole decides. {"busy"} and {"full"}: ask
        again later."""
        kept = farm.path("tmp", f"part-{worker}-{ident}-{attempt}.zip")
        mine = farm.building.setdefault(kept, threading.Lock())
        if not mine.acquire(blocking=False):
            return wire.canonical(LATER)
        try:
            with farm.lock:
                record = farm.may_send(worker, ident)
                if not record:      # called off since its parts came: they go
                    if os.path.exists(kept):
                        os.remove(kept)
                    return None
                taken = record.get("taken", {}).get(f"{worker}/{attempt}")
            if not os.path.exists(kept):
                return wire.canonical({"folder": taken}) if taken else None
            if not farm.uploads.acquire(blocking=False):    # unpacking counts too
                return wire.canonical(LATER)
            try:
                good = wire.sha_file(kept) == said["sha"]
                try:
                    out = farm.result(worker, ident, int(attempt), kept) if good \
                        else {"again": True}
                except NoRoom:
                    return wire.canonical({**LATER, "full": True})
                os.remove(kept)         # taken, or to be sent from the start
                return None if out is None else wire.canonical(out)
            finally:
                farm.uploads.release()
        finally:
            mine.release()

    def route(self, farm, worker, method, data):
        words = self.path.strip("/").split("/")
        if method == "GET" and words[:2] == ["v1", "bundle"]:
            path = farm.store.bundle_path(words[2])
            if not os.path.exists(path):
                return None
            with open(path, "rb") as f:
                return f.read()
        if method != "POST" or words[0] != "v1":
            return None
        if words[1] == "blobs":
            want = json.loads(data)["want"]
            if len(want) > wire.BATCH_FILES:
                return None
            found, total = [], 0
            for mark in want:
                with open(farm.store.blob(mark), "rb") as f:
                    found.append(f.read())
                total += len(found[-1])
                if total > 2 * wire.BATCH and len(found) > 1:
                    return None
            return wire.pack(found)
        if words[1] == "whole":
            return self.whole(farm, worker, words[2], words[3], json.loads(data))
        if words[1] == "telemetry":
            return wire.canonical(farm.telemetry(worker, json.loads(data)))
        if words[1] == "poll":
            try:
                out = wire.canonical(farm.poll(worker, json.loads(data)))
            except Exception as error:
                farm.broken, farm.fault = farm.broken + 1, f"{worker}: {error!r}"
                raise
            farm.broken, farm.answered = 0, time.time()
            return out
        if words[1] != "done":
            return None
        out = farm.done(worker, words[2], json.loads(data))
        return None if out is None else wire.canonical(out)


class Server(http.server.ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = os.name != "nt"   # on Windows it lets two listen on one port

    def __init__(self, farm, address, port):
        if not wire.private(address):
            raise ValueError(f"will not listen on {address}: not a private address")
        self.farm = farm
        super().__init__((address, port), Handler)

    def handle_error(self, request, client_address):
        self.farm.log(f"a connection from {client_address[0]} broke off")


def serve(folder, address, port):
    def log(text):
        line = time.strftime("%Y-%m-%d %H:%M:%S ") + text
        print(line, flush=True)
        with open(os.path.join(folder, "scheduler.log"), "a", encoding="utf-8") as f:
            f.write(line + "\n")

    farm = Farm(folder, log)
    stop = farm.path("stop")
    if os.path.exists(stop):
        os.remove(stop)
    # Until then every request is refused for its time (wire.Guard): better not to answer.
    time.sleep(max(0, farm.guard.started + wire.AHEAD + 1 - time.time()))
    with Server(farm, address, port) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        log(f"listening on {address}:{server.server_address[1]}")
        try:
            while not os.path.exists(stop):
                try:
                    farm.tick()
                    farm.fleet_page()
                except Exception as error:  # nothing handed in is a reason to stop
                    log(f"will try again: {error!r}")
                try:
                    farm.watch()        # apart: the fault may be in the tick
                except Exception as error:
                    log(f"ALARM: the watch itself failed: {error!r}")
                time.sleep(2)
        except KeyboardInterrupt:
            pass
        server.shutdown()
        with farm.lock:
            farm.save_queue(at_once=True)
    log("stopped")
