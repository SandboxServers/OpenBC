"""The persistent campaign: one long session on every host, one after another, in a lane of
its own beside the fights. It takes no slot, no queue holds it up, and a break in the line
does not end it. The session itself is tools/campaign_session.py of the pinned build.

The scheduler keeps, in its folder:
    campaign.json       what farm.py campaign set: the build, where records go, the hosts
    campaign-next.json  each host's next session number
"""

import contextlib
import json
import os
import shutil
import subprocess
import time
import zlib

import wire

LABS = (90, 91)         # the lane's own labs, past any a fight gets
PORT = 22690            # its server's, in the farm's range and past the fights' labs
FLOOR_GB = 100          # free here, below which no new session starts
SOON = 600              # a session broken off within this many seconds of its start ...
WAIT = 900              # ... lets the host wait this long for the next
SILENT = 3600           # past its longest length, a session not heard from is given up
GRACE = 90              # seconds a session has to end after it is asked to
LIVE = ("flown", "joins", "deaths", "findings", "hours")


def is_campaign(record):
    return record["job"].get("runner") == "campaign"


def told(said):
    """A session's live state, or what of it is as it should be."""
    if not isinstance(said, dict):
        return {}
    out = {k: said[k] for k in LIVE if type(said.get(k)) in (int, float)}
    for key in ("server", "ended"):
        if isinstance(said.get(key), str):
            out[key] = said[key][:200]
    if isinstance(said.get("last"), list):
        out["last"] = [str(x)[:200] for x in said["last"][-5:]]
    return out


def session_id(worker, number):
    """c-HOST-N, at most 32 letters as a job's id is: a long name is cut, never the number,
    and a checksum of the whole name keeps two that begin alike apart."""
    ident = f"c-{worker}-{number}"
    if len(ident) <= 32:
        return ident
    tail = f"-{zlib.crc32(worker.encode()):08x}-{number}"
    return f"c-{worker[:30 - len(tail)]}{tail}"


def glimpse(path, default):
    """A file a running session keeps replacing: default if it cannot be read just now.
    Windows refuses to open one in the moment it is replaced."""
    try:
        return wire.read_json(path, default)
    except (OSError, ValueError):
        return default


class SchedulerLane:
    """What the scheduler does for campaigns; mixed into scheduler.Farm."""

    def campaign_config(self):
        return wire.read_json(self.path("campaign.json"), {})

    def campaign_poll(self, worker, said, running, now):
        """What is told of the worker's session, the next one if it has room for it.
        Returns (jobs, idents to end). Call it under the lock."""
        config = self.campaign_config()
        host = (config.get("hosts") or {}).get(worker) or {}
        live, end, mine = said.get("campaign") or {}, [], False
        for ident, record in self.queue.items():
            if not is_campaign(record) or record["worker"] != worker \
                    or record["state"] != "leased":
                continue
            if ident in running:
                mine = True
                if ident in live:
                    record["live"] = told(live[ident])
                if record["started"] < host.get("end", 0):
                    end.append(ident)
            elif now - record["heard"] > 30:
                record.update(state="failed", ended=int(now),
                              note="broken off: the worker no longer has it")
                self.log(f"{ident}: {record['note']}")
                self.save_queue()
            else:
                mine = True
        # once: for its next session only; a host's own build goes before the campaign's
        build = host.get("once") or host.get("build") or config.get("build")
        if mine or not said.get("free campaign") or not host.get("on") or not build \
                or worker in self.paused() \
                or "session" not in (said.get("fields") or []) or not self.campaign_may(worker, now):
            return [], end
        # A session flies beside the others like any flight: the quiet rules hold it too.
        leased = [r for r in self.queue.values()
                  if r["state"] == "leased" and r["worker"] == worker]
        most = self.quiet_most(worker, {"scene": "campaign", "draw": False}, leased)
        if most and len(leased) > min(most):
            return [], end
        counts = wire.read_json(self.path("campaign-next.json"), {})
        number = counts.get(worker, 0)
        job = {"id": session_id(worker, number), "runner": "campaign", "scene": "campaign",
               "mark": "", "server": "ours", "other": "client", "speed": 1, "seed": 0,
               "minutes": 240, "switches": [], "draw": False, "tap": False, "link": {},
               "session": number, "mod": "", "build": build["name"],
               **{k: build[k] for k in ("programs", "tools", "game")}}
        try:        # what was set by hand or by an older farm.py: this host's loss only
            wire.check_job(job)
        except ValueError as error:
            self.log(f"campaign for {worker}: {build['name']!r} cannot be flown: {error}")
            return [], end
        counts[worker] = number + 1
        wire.write_json(self.path("campaign-next.json"), counts)
        self.queue[job["id"]] = {
            "job": job, "name": f"campaign-{worker}-{number:04d}", "out": config["out"],
            "pin": worker, "owner": "campaign", "priority": 0, "group": None,
            "state": "leased", "worker": worker, "heard": now, "started": int(now),
            "lost": 0, "had": [worker], "rc": None, "note": "", "submitted": int(now)}
        self.save_queue()
        if "once" in host:      # read anew: farm.py may have written it since
            path = self.path("campaign.json")
            with wire.locked(path):
                now_set = wire.read_json(path, {})
                theirs = now_set.get("hosts", {}).get(worker, {})
                if theirs.get("once") == host["once"]:
                    del theirs["once"]
                    wire.write_json(path, now_set)
        self.log(f"{job['id']}: session {number} of {build['name']} goes to {worker}")
        return [wire.for_worker(job, said["fields"])], end

    def campaign_may(self, worker, now):
        """Room here for another session's records, and the host's last one did not just
        break off."""
        out = self.campaign_config().get("out")
        try:
            os.makedirs(out, exist_ok=True)
            if shutil.disk_usage(out).free < self.campaign_config().get("floor_gb", FLOOR_GB) * 1e9:
                return False
        except (OSError, TypeError):
            return False
        # and room on the host itself, for the session and for what it flies already
        short = self.disk_short(worker, {"runner": "campaign", "scene": "campaign",
                                         "server": "ours", "draw": False})
        if short:
            if worker not in self.disk_waits:
                self.log(f"campaign for {worker} waits for disk: {short}")
            self.disk_waits[worker] = f"waits for disk: {short}"
            return False
        self.disk_waits.pop(worker, None)
        ended = [r for r in self.queue.values()
                 if is_campaign(r) and r["worker"] == worker and r.get("ended")]
        last = max(ended, key=lambda r: r["ended"], default=None)
        return not (last and last["rc"] != 0 and last["ended"] - last["started"] < SOON
                    and now - last["ended"] < WAIT)

    def campaign_expire(self, record, now):
        """A session goes to nobody else; it is only given up long after its end."""
        if now - record["heard"] > 60 * record["job"]["minutes"] + SILENT:
            record.update(state="failed", ended=int(now),
                          note=f"broken off: {record['worker']} was not heard from")
            self.save_queue()


class WorkerLane:
    """What a worker does for its session; mixed into worker.Worker."""

    def campaign_free(self, why):
        """1 if a session may be given to this worker now."""
        wanted = self.config.get("campaign")
        if wanted is None:          # a worker for drawn fights only takes none
            wanted = self.config["slots"] > 0
        busy = any(r.get("campaign") for r in self.running.values()) or \
            any(os.path.exists(self.path("results", i, "campaign.json")) for i in self.pending())
        return int(bool(wanted) and not why and not busy)

    def fights(self):
        """The running records of fights, without the session."""
        return [r for r in self.running.values() if not r.get("campaign")]

    def campaign_recover(self):
        """A session a restart cut off: what there is of it goes home, as broken off."""
        root = self.path("results")
        for ident in os.listdir(root) if os.path.isdir(root) else []:
            results = os.path.join(root, ident)
            if not os.path.exists(os.path.join(results, "campaign.json")) or \
                    os.path.exists(os.path.join(results, "pending.json")) or \
                    os.path.exists(os.path.join(results, "refused.json")):
                continue
            self.campaign_close(ident, 1, "broken off: the worker was restarted")

    def campaign_close(self, ident, rc, note, began=None):
        """Pack what a session left and note it to be handed over."""
        out, tries = self.path("results", ident, "try1"), []
        if os.path.isdir(out):
            try:
                if not os.path.exists(out + ".console"):
                    open(out + ".console", "wb").close()
                self.pack(out, began or os.path.getmtime(out))
                tries = [1]
            except (OSError, ValueError) as error:
                note = f"{note}; its records could not be packed: {error}"[:400]
        self.log(f"{ident}: rc={rc} {note}")
        wire.write_json(self.path("results", ident, "pending.json"),
                        {"rc": rc, "note": note, "tries": tries})

    def campaign_port(self):
        """The lane's own port, or the next one up that nothing holds and no fight was given:
        noted in the fights' table, under their lock, see Worker.take_port. None free: no
        session."""
        from worker import port_free
        with self.counting:
            taken = {p for n, p in self.ports.items() if n != "campaign"}
            port = next((p for p in range(PORT, PORT + 10)
                         if p not in taken and port_free(p) and port_free(p + 500)), None)
            if port is None:
                raise OSError(f"no port from {PORT} to {PORT + 9} is free")
            self.ports["campaign"] = port
            return port

    def fly_campaign(self, job, stop, end):
        """One session, for hours. stop: the worker ends; end: the session is to."""
        ident, began = job["id"], time.time()
        results = self.path("results", ident)
        out = os.path.join(results, "try1")
        rc, note = 2, ""
        try:
            os.makedirs(results, exist_ok=True)
            wire.write_json(os.path.join(results, "campaign.json"), job)
            tools = self.unpack("tools", job["tools"])
            programs = self.unpack("programs", job["programs"])
            labs = [self.lab(number, job["game"]) for number in LABS]
            script = os.path.join(tools, "tools", "campaign_session.py")
            who = ["--host", self.config["name"], "--session", str(job["session"])]
            env = self.environment(job)
            planned = subprocess.run(
                [self.python, "-E", "-s", "-B", script, *who, "--plan"], cwd=tools, env=env,
                capture_output=True, timeout=120, check=False,
                creationflags=0x08000000 if os.name == "nt" else 0)
            plan = json.loads(planned.stdout.decode().strip().split("\n")[-1])
            hours = float(plan["hours"])
            if not 0 < hours <= 3:
                raise ValueError(f"a session of {hours} h")
            self.live[ident] = told({"hours": hours, "server": plan.get("server"), "flown": 0})
            self.log(f"{ident}: session {job['session']} starts, {hours:g} h "
                     f"on {plan.get('server')}")
            argv = [self.python, "-E", "-s", "-u", "-B", script, *who, "--bin", programs,
                    "--labs", ",".join(labs), "--port", str(self.campaign_port()), "--out", out]
            rc, note = self.session(argv, env, tools, out, ident, stop, end,
                                    3600 * hours + 1800)
        except Exception as error:      # nothing of the fights' is to suffer from it
            note = f"{type(error).__name__}: {error}"[:300]
        finally:
            self.live.pop(ident, None)
            with self.counting:
                self.ports.pop("campaign", None)
        if rc != 0:
            note = f"broken off: {note or 'it ended with ' + str(rc)}"[:400]
        self.campaign_close(ident, rc, note, began)

    def session(self, argv, env, cwd, out, ident, stop, end, seconds):
        """Run it, pass on its live state, ask it to end when it should. (rc, why)."""
        from worker import Tree
        flags = (0x08000000 | 0x4000) if os.name == "nt" else 0
        with open(out + ".console", "wb") as console:
            tree = Tree()
            process = subprocess.Popen(argv, cwd=cwd, env=env, stdout=console,
                                       stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                       creationflags=flags, start_new_session=os.name != "nt")
            tree.add(process)
            over, why, asked, state = time.monotonic() + seconds, "", None, {}
            try:
                while process.poll() is None:
                    state = glimpse(os.path.join(out, "state.json"), state)
                    self.live[ident] = {**self.live.get(ident, {}), **told(state)}
                    if asked is None and (stop.is_set() or end.is_set()
                                          or time.monotonic() > over):
                        why = "the worker was stopped" if stop.is_set() else \
                            "it was told to end" if end.is_set() else "it ran past its end"
                        asked = time.monotonic()
                    if asked is not None:
                        if os.path.isdir(out):
                            with contextlib.suppress(OSError):
                                open(os.path.join(out, "stop"), "w").close()
                        if time.monotonic() - asked > GRACE:
                            return 1, why + ", and did not end by itself"
                    time.sleep(1)
                said = glimpse(os.path.join(out, "session.json"), {})
                why = why or str((said or {}).get("why") or (said or {}).get("ended")
                                 or (state.get("ended") if isinstance(state, dict) else "")
                                 or "")
                return process.returncode, why[:300]
            finally:
                tree.kill(process)
