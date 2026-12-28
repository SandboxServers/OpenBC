#!/usr/bin/env python3
"""Tests of the runner of the original game, with no game: what a half-written file of
the pilot's gives, and that closing ends the game whatever goes wrong."""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from stock_lab import StockGame, hold                        # noqa: E402

SHIP = "\t".join(["1.0", "ship", "Alpha", "7", "-", "0", "0", "0", "0", "0", "0", "100",
                  "-", "0"])
WHOLE = f"[Pilot Log]\nL0=0\t1.0\tstate\tflying\nL1=1\t{SHIP}\n"


def game(folder):
    folder = os.path.join(folder, "dedi")       # the name says it is a host
    os.mkdir(folder)
    g = StockGame(folder, ["-Dedicated"], os.path.join(folder, "game.log"))
    g.window.update = lambda: None
    return g


def says(g, text):
    with open(os.path.join(g.folder, "pilot.cfg"), "w", encoding="latin-1") as f:
        f.write(text)
    return [line[2] for line in g.poll()]


def cut_line(folder):
    """A line the game has not finished is read when it is whole, and only then."""
    g = game(folder)
    ok = says(g, WHOLE[:-20]) == ["state"] and says(g, WHOLE) == ["ship"]
    g.log.close()
    g.track.close()
    return ok


def closes(folder):
    """The game is ended also when reading its last report fails."""
    g = game(folder)
    g.process = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])

    def fail():
        raise IndexError("a broken report")
    g.poll = fail
    try:
        g.__exit__()
    except IndexError:
        pass
    ended = g.process.poll() is not None
    g.process.kill()
    return ended and g.log.closed and g.track.closed


def one_game_to_a_folder(folder):
    """A second game in a folder is refused, until the first one's lock is let go; a
    process that dies lets go by itself."""
    first = hold(folder)
    try:
        hold(folder).close()
        return False
    except RuntimeError:
        pass
    first.close()
    hold(folder).close()
    code = ("import sys, time; sys.path.insert(0, sys.argv[2]); import stock_lab; "
            "l = stock_lab.hold(sys.argv[1]); print('held', flush=True); time.sleep(60)")
    tools = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools")
    other = subprocess.Popen([sys.executable, "-c", code, folder, tools],
                             stdout=subprocess.PIPE, text=True)
    try:
        if other.stdout.readline().strip() != "held":
            return False
        try:
            hold(folder).close()
            return False
        except RuntimeError:
            pass
    finally:
        other.kill()
        other.wait()
        other.stdout.close()
    hold(folder).close()
    return True


def keeps_device(folder):
    """A game not drawn leaves the copy's display setting as it found it."""
    g = game(folder)
    path = os.path.join(g.folder, "options.cfg")
    g.device = b"Display Device=a card"
    with open(path, "wb") as f:
        f.write(b"[Graphics Options]\r\nDisplay Device=nothing\r\nDisplay Depth|32\r\n")
    g.keep_device()
    g.log.close()
    g.track.close()
    with open(path, "rb") as f:
        return f.read() == (b"[Graphics Options]\r\nDisplay Device=a card\r\n"
                            b"Display Depth|32\r\n")


def state_now(folder):
    """The state it is in is told without waiting: the last one it reported."""
    g = game(folder)
    before = g.in_state("flying")
    says(g, WHOLE)
    flying = g.in_state("flying")
    says(g, WHOLE + "L2=2\tstate\tno game\n".replace("L2=2\t", "L2=2\t2.0\t"))
    gone = g.in_state("flying")
    g.log.close()
    g.track.close()
    return not before and flying and not gone


def main():
    cases = [("a line cut off", cut_line), ("closing after an error", closes),
             ("the display setting", keeps_device), ("the state at once", state_now),
             ("one game to a folder", one_game_to_a_folder)]
    good = 0
    for name, case in cases:
        with tempfile.TemporaryDirectory() as folder:
            ok = case(folder)
        good += ok
        print("ok  " if ok else "FAIL", name)
    print(f"{good}/{len(cases)} passed")
    return 0 if good == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main())
