"""The runner plays a scene through with made-up games: somebody joins halfway, the clock
runs fast and run.json is written. python tests/test_run_scene.py"""
import argparse
import contextlib
import io
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import stock_controls  # noqa: E402

CLOCK = [0.0]


class Window:
    def update(self):
        pass

    def put_away(self):
        pass

    def bring_up(self):
        pass


class Process:
    def wait(self, seconds=None):
        return 0


STARTED = []        # every made-up game of the last run


class Game:
    """What the runner needs of stock_lab's game."""

    def __init__(self, folder, log, role):
        self.role, self.lines, self.window, self.process = role, [], Window(), Process()
        self.frames = os.path.splitext(log)[0] + ".frames"
        self.began = self.ended = 0.0
        self.lost = [{"ship": os.path.basename(log)}]       # each game lost a place once
        STARTED.append(self)

    def doing(self, *a):
        pass

    def __enter__(self):
        return self

    def __exit__(self, *a):
        pass

    def state(self, *a):
        return ["0", "0", "state", "flying"]

    def wait(self, *a):
        return None

    def act(self, *a):
        return "done"

    def order(self, **kw):
        pass

    def poll(self):
        return []

    def last(self, *a):
        return None

    def crashes(self):
        return 0

    def keep_reports(self, path):
        return False


def play(scene, speed, server="stock", third=False):
    """(run.json, steps.json) of a scene played with games that do nothing."""
    saved, environment = {}, dict(os.environ)
    STARTED.clear()

    def put(module, name, value):
        saved.setdefault((module, name), getattr(module, name))
        setattr(module, name, value)

    def later(seconds):
        CLOCK[0] += seconds
    put(stock_controls.game_clock, "now", lambda: CLOCK[0])
    put(stock_controls.game_clock, "sleep", later)
    put(stock_controls.game_clock, "SPEED", int(speed or 1))
    put(stock_controls.stock_lab, "client",
        lambda lab, log, launcher, copy="client", **kw: Game(lab, log, copy))
    put(stock_controls.stock_lab, "StockGame",     # joining through the menus
        lambda folder, options, log, *a, **kw: Game(folder, log, os.path.basename(folder)))
    put(stock_controls.stock_lab, "dedi",
        lambda lab, log, *a, **kw: Game(lab, log, "dedi"))
    put(stock_controls, "facts",
        lambda a, data: {"speed": speed, "no_draw": "64" if speed else None,
                         "server": a.server})
    put(stock_controls, "rates", lambda folder: {
        n: {"middle": 64.0, "slowest": 64.0, "halt": 16, "covered": 0.0, "still": 0}
        for n in ("alpha", "beta", "gamma", "server")})
    try:
        with tempfile.TemporaryDirectory() as folder:
            out = os.path.join(folder, "run")
            a = argparse.Namespace(
                out=out, lab=folder, bin=folder, port=stock_controls.PORT, lane=0,
                minimize=True, own_clock=False, launcher=None, scene=scene, server=server,
                other="client", copy="client", link=None, tap=False, manual=False,
                build=None, third=folder if third else None)
            with contextlib.redirect_stdout(io.StringIO()):
                stock_controls.run(a)
            found = []
            for name in ("run.json", "steps.json"):
                with open(os.path.join(out, name), encoding="utf-8") as f:
                    found.append(json.load(f))
            return found
    finally:
        for (module, name), value in saved.items():
            setattr(module, name, value)
        os.environ.clear()
        os.environ.update(environment)


def lost_places_kept(third):
    """run.json has the lost places of every game that ran, also of those that left, and
    of two that go by the same role."""
    about, _ = play("takeover", None, third=third)
    told = {name: entries[0]["ship"] for name, entries in about["no number"].items()}
    roles = [g.role for g in STARTED]
    return (len(told) == len(STARTED) and len(set(roles)) < len(roles)
            and all(ship == name + ".log" for name, ship in told.items()))


class Started(Exception):
    """The made-up server was started; its command line."""


def server_of(scene):
    """What our server would be started with for a scene."""
    def popen(command, *args, **kw):
        if kw.get("stdout"):
            kw["stdout"].close()        # or the folder cannot be removed on Windows
        raise Started(command)
    saved = stock_controls.subprocess.Popen
    stock_controls.subprocess.Popen = popen
    try:
        play(scene, None, "ours")
    except Started as started:
        return started.args[0]
    finally:
        stock_controls.subprocess.Popen = saved
    return ()


def flown_on_unchanged_data(scene):
    """A starbase scene lowers the starbase by the host's order, never in the data: the
    games read a share of their own maximum, so ours must have the same."""
    args = server_of(scene)
    data = args[args.index("--data") + 1]
    with open(os.path.join(data, "ships", "fedstarbase", "ship.json"), encoding="utf-8") as f:
        hull = json.load(f)["hull_hp"]
    shipped = os.path.join(stock_controls.ROOT, "data", "vanilla-1.1")
    return (os.path.abspath(data) == os.path.abspath(shipped) and hull == 220000.0
            and "--lab-orders" in args)


def main():
    good = cases = 0
    for name, speed in (("takeover", None), ("takeover", "2"), ("match", "2")):
        cases += 1
        try:
            about, steps = play(name, speed)
            ok = len(steps) == len(stock_controls.scenes.SCENES[name][-1]["steps"])
            ok = ok and (not speed or about["kept up"] is True)
        except Exception as error:      # a crash is what this is here to catch
            ok, name = False, f"{name}: {error!r}"
        good += ok
        print("ok  " if ok else "FAIL", name, f"speed {speed}")
    for third in (False, True):
        cases += 1
        try:
            ok = lost_places_kept(third)
        except Exception as error:
            ok = False
            print(repr(error))
        good += ok
        print("ok  " if ok else "FAIL", "lost places of games that left,",
              "Gamma in a third copy" if third else "Gamma in Beta's copy")
    for name in ("starbasefalls", "starbaseshared", "starbaserestart", "starbaseburning",
                 "starbasedyingkill", "starbasetimeup"):
        cases += 1
        try:
            ok = flown_on_unchanged_data(name)
        except Exception as error:
            ok, name = False, f"{name}: {error!r}"
        good += ok
        print("ok  " if ok else "FAIL", name, "on unchanged data, lowered by an order")
    print(f"{good}/{cases} passed")
    return 0 if good == cases else 1


if __name__ == "__main__":
    sys.exit(main())
