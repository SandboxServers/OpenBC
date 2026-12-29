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


class Game:
    """What the runner needs of stock_lab's game."""

    def __init__(self, folder, log, role):
        self.role, self.lines, self.window, self.process = role, [], Window(), Process()
        self.frames = os.path.splitext(log)[0] + ".frames"
        self.began = self.ended = 0.0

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


def play(scene, speed):
    """(run.json, steps.json) of a scene played with games that do nothing."""
    saved, environment = {}, dict(os.environ)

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
                minimize=True, own_clock=False, launcher=None, scene=scene, server="stock",
                other="client", copy="client", link=None, tap=False, manual=False,
                build=None)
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
    print(f"{good}/{cases} passed")
    return 0 if good == cases else 1


if __name__ == "__main__":
    sys.exit(main())
