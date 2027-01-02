#!/usr/bin/env python3
"""Tests of the runner of the original game, with no game: what a half-written file of
the pilot's gives, and that closing ends the game whatever goes wrong."""
import json
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import stock_lab                                                  # noqa: E402
from stock_lab import StockGame, hold, start_with_us, set_options  # noqa: E402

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


REPORT = ("//=====================================================\n"
          "Current Time: {0}\nException code: C0000005 ACCESS_VIOLATION\n"
          "Fault address:  00000000\n\nCall stack:\nAddress   Frame\n\n")


def crash_reports_are_kept(folder):
    """A game's own crash reports come to its records, an earlier game's do not."""
    g = game(folder)
    g.log.close()
    g.track.close()
    report, kept = os.path.join(g.folder, "stbc.RPT"), os.path.join(folder, "alpha.rpt")
    g.crashed_before = 0
    none = g.keep_reports(kept) or os.path.exists(kept)
    with open(report, "w", encoding="utf-8") as f:
        f.write(REPORT.format("before"))
    g.crashed_before = g.reports()
    earlier = g.keep_reports(kept) or os.path.exists(kept)
    with open(report, "a", encoding="utf-8") as f:
        f.write(REPORT.format("now") + REPORT.format("again"))
    if none or earlier or not g.keep_reports(kept):
        return False
    with open(kept, encoding="utf-8") as f:
        own = f.read() == REPORT.format("now") + REPORT.format("again")
    return own and not g.keep_reports(os.path.join(folder, "nowhere", "alpha.rpt"))


def read_while_nobody_waits(folder):
    """The runner is held elsewhere while the pilot writes many times what its file holds:
    the reader beside it gets every line, once, also with poll() called in between; and
    without it the loss is counted."""
    def write(g, last):
        text = "[Pilot Log]\n" + "".join(f"L{n % 20}={n}\t1.0\tsaid\t{n}\n"
                                         for n in range(max(0, last - 20), last))
        with open(os.path.join(g.folder, "pilot.cfg"), "w", encoding="latin-1") as f:
            f.write(text)

    g = game(folder)
    g.keep_reading()
    try:
        handed = []
        for last in range(10, 130, 10):
            write(g, last)
            time.sleep(0.5)
            if last % 40 == 10:
                handed += g.poll()
        handed += g.poll()
        g.stop.set()
        g.reader.join()
        said = [int(line[3]) for line in g.lines]
        whole = said == list(range(120)) and handed == g.lines and g.dropped == 0
        write(g, 200)
        g.poll()
        ok = whole and g.dropped == 60 and g.missed
    finally:
        g.stop.set()
        g.reader.join()
        g.log.close()
        g.track.close()
    with open(g.log.name, encoding="utf-8") as f:
        ok = ok and len(f.read().splitlines()) == 140
    return ok


def reader_tells_what_it_raised(folder):
    """A reading that fails beside the flight is noted, and the reader goes on."""
    g = game(folder)
    calls = []

    def held():
        calls.append(1)
        if len(calls) == 1:
            raise ValueError("a line no one foresaw")
        return {}

    g.held = held
    g.keep_reading()
    try:
        for n in range(3):
            with open(os.path.join(g.folder, "pilot.cfg"), "w", encoding="latin-1") as f:
                f.write("x" * (n + 1))
            time.sleep(0.5)
    finally:
        g.stop.set()
        g.reader.join()
        g.log.close()
        g.track.close()
    return len(calls) > 1 and "foresaw" in (g.reader_failed or "")


def flying_though_the_word_is_lost(folder):
    """The one line that says "flying" leaves the file unread: the game's own ship
    does as well, but only then."""
    g = StockGame(folder, ["-Name", "Alpha"], os.path.join(folder, "game.log"))
    g.process = type("Running", (), {"poll": lambda self: None})()
    ship = ["ship", "Alpha", "1", "10", "0", "0", "0", "0", "0", "0", "*", "*", "0"]
    says(g, "[Pilot Log]\n" + "".join(f"L{n}=" + "\t".join([str(n), "1.0"] + ship) + "\n" for n in (0, 1)))
    unsaid = g.state("flying", 0.1) is None       # nothing was lost: the word counts
    says(g, "[Pilot Log]\nL5=" + "\t".join(["500", "2.0"] + ship) + "\n")
    ok = unsaid and bool(g.state("flying", 0.1)) and g.state("round over", 0.1) is None
    g.log.close()
    g.track.close()
    return ok


def cut_line(folder):
    """A line the game has not finished is read when it is whole, and only then."""
    g = game(folder)
    ok = says(g, WHOLE[:-20]) == ["state"] and says(g, WHOLE) == ["ship"]
    g.log.close()
    g.track.close()
    return ok


def place_lost(folder):
    """A ship whose place is no number stops nothing: it is noted with time and ship, the
    log keeps the line, the track leaves it out and goes on when the numbers are back."""
    def row(n, at, speed="0"):
        ship = "\t".join(["ship", "Alpha", "7", "-", at, "0", "0", speed, "0", "0", "100", "-", "0"])
        return (f"L{2 * n}={2 * n}\t{n + 1}.5\t{ship}\n"
                f"L{2 * n + 1}={2 * n + 1}\t{n + 1}.5\tparts\t7\t1\t100|50\n")
    g = game(folder)
    kinds = says(g, "[Pilot Log]\n" + row(0, "3") + row(1, "-1.#IO", "-1.#IND") +
                 row(2, "1.#QNAN") + row(3, "4") + row(4, "5", "1.#INF"))
    g.log.close()
    g.track.close()
    with open(os.path.join(folder, "dedi", "game.tsv"), encoding="utf-8") as f:
        track = [line.split("\t")[6] for line in f][1:]
    with open(os.path.join(folder, "dedi", "game.log"), encoding="utf-8") as f:
        kept = "-1.#IO" in f.read()
    told = [(e["ship"], e["from"], e["until"], e["lines"], e["well again"]) for e in g.lost]
    return (kinds == ["ship", "parts"] * 5 and track == ["3", "4"] and kept and
            told == [("Alpha", 2.5, 3.5, 2, 4.5), ("Alpha", 5.5, 5.5, 1, None)])


def port_refused(folder):
    """A taken port stops a run before anything of it starts, at whatever address it is
    held; so does a port of its own without the launcher that would tell the games."""
    def refused(*how):
        try:
            stock_lab.refuse_port(*how)
        except SystemExit as error:
            return str(error)
        return ""
    good = True
    for address in ("127.0.0.1", "0.0.0.0"):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as other:
            other.bind((address, 0))
            port = other.getsockname()[1]
            good = good and "taken" in refused(port, "launcher.exe")
    good = good and not refused(port, "launcher.exe")       # free again
    good = good and "--launcher" in refused(port, None)
    old = os.environ.get("OPENBC_GAME_PORT")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as other:
        other.bind(("127.0.0.1", 0))
        os.environ["OPENBC_GAME_PORT"] = str(other.getsockname()[1])
        try:
            stock_lab.dedi(folder, os.path.join(folder, "host.log"), "launcher.exe")
            good = False
        except SystemExit:
            good = good and not os.path.exists(os.path.join(folder, "host.log"))
        finally:
            os.environ.pop("OPENBC_GAME_PORT")
            if old is not None:
                os.environ["OPENBC_GAME_PORT"] = old
    return good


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


def free(folder):
    try:
        hold(folder).close()
    except RuntimeError:
        return False
    return True


def failed_start_frees_the_folder(folder):
    """A game that could not be started does not keep its folder."""
    g = game(folder)            # there is no options.cfg to read
    try:
        with g:
            return False
    except FileNotFoundError:
        pass
    finally:
        g.log.close()
        g.track.close()
    return free(g.folder)


def lost_settings_free_the_folder(folder):
    """Nor does one whose settings are gone when it ends."""
    g = game(folder)
    g.lock = hold(g.folder)
    g.device = b"Display Device=a card"
    g.process = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
    try:
        g.end()
        return False
    except FileNotFoundError:
        pass
    return free(g.folder) and g.log.closed and g.track.closed


def failed_starts_leave_no_handle(_):
    """What is made for a program that then can't be started is closed again."""
    if os.name != "nt":
        return True
    import ctypes
    kernel = ctypes.WinDLL("kernel32")
    kernel.GetCurrentProcess.restype = ctypes.c_void_p

    def handles():
        n = ctypes.c_ulong()
        kernel.GetProcessHandleCount(ctypes.c_void_p(kernel.GetCurrentProcess()),
                                     ctypes.byref(n))
        return n.value

    def fails():
        try:
            start_with_us(["no such program"])
        except FileNotFoundError:
            return
        raise AssertionError("it started")
    fails()                             # what the first call loads stays
    before = handles()
    for _ in range(50):
        fails()
    return handles() - before < 25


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


RUNNER = """
import subprocess, sys, time
sys.path.insert(0, sys.argv[1])
from stock_lab import start_with_us
starts = "import subprocess, sys, time;" \\
         "p = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(60)']);" \\
         "print(p.pid, flush=True); time.sleep(60)"
kept = start_with_us([sys.executable, "-c", starts], stdout=subprocess.PIPE, text=True)
print(kept[0].pid, kept[0].stdout.readline().strip(), flush=True)
time.sleep(60)
"""


def ends_with_its_runner(folder):
    """A runner that is killed takes its game along, and what the launcher started."""
    if os.name != "nt":
        return True                     # the games run on Windows only
    import ctypes
    kernel = ctypes.WinDLL("kernel32")
    kernel.OpenProcess.restype = ctypes.c_void_p
    path = os.path.join(folder, "runner.py")
    with open(path, "w", encoding="utf-8") as f:
        f.write(RUNNER)
    tools = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools")
    runner = subprocess.Popen([sys.executable, path, tools], stdout=subprocess.PIPE, text=True)
    pids = [int(x) for x in runner.stdout.readline().split()]
    handles = [ctypes.c_void_p(kernel.OpenProcess(0x100000, False, pid)) for pid in pids]
    lived = [kernel.WaitForSingleObject(h, 0) == 0x102 for h in handles]
    runner.kill()
    runner.wait()
    ended = [kernel.WaitForSingleObject(h, 5000) == 0 for h in handles]
    for h in handles:
        kernel.CloseHandle(h)
    runner.stdout.close()
    return len(pids) == 2 and all(h.value for h in handles) and all(lived) and all(ended)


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


def put_back_is_exact(folder):
    """A written value with the byte of a line's end in it leaves nothing behind; a
    line the game has rewritten since still goes back."""
    path = os.path.join(folder, "options.cfg")
    had = b"Game Name-M\x00y\x00\r\nB|2\r\n"
    with open(path, "wb") as f:
        f.write(had)
    wrote = {b"Game Name-": "\u010a".encode("utf-16-le")}
    were = set_options(path, wrote)
    set_options(path, were, wrote)
    with open(path, "rb") as f:
        exact = f.read() == had
    with open(path, "wb") as f:
        f.write(had.replace(b"M\x00y\x00", b"g\x00"))
    set_options(path, were, wrote)
    with open(path, "rb") as f:
        return exact and f.read() == had


def failed_restore_frees_the_folder(folder):
    """A start that fails, and whose settings then can't be put back, lets the folder go."""
    g = game(folder)

    def no(*_):
        raise OSError("full")

    g.begin, g.put_back = no, no
    try:
        with g:
            return False
    except OSError:
        pass
    finally:
        g.log.close()
        g.track.close()
    return free(g.folder)


def clock_starts(folder):
    """No start unless one is asked for; drawn ones are each game's own, within the
    helper's bounds, and are flown again from what was recorded."""
    launcher = os.path.join(folder, "openbc-play.exe")
    os.environ.pop("OPENBC_GAME_START", None)
    stock_lab.STARTS.clear()
    if stock_lab.clock_start(launcher, "Host") is not None or stock_lab.STARTS:
        return False
    os.mkdir(os.path.join(folder, "data"))
    asked = os.path.join(folder, "data", "start.draw")
    open(asked, "w").close()
    chance = stock_lab.random.SystemRandom
    draws = iter((70000, 80000, 90000))     # not the system's chance: it may repeat
    stock_lab.random.SystemRandom = lambda: type("D", (), {"randint": lambda self, a, b: next(draws)})()
    try:
        drawn = [stock_lab.clock_start(launcher, g) for g in ("Host", "Player A", "Host")]
    finally:
        stock_lab.random.SystemRandom = chance
    record = {k: list(v) for k, v in stock_lab.STARTS.items()}
    with open(asked, "w", encoding="utf-8") as f:
        json.dump(record, f)
    stock_lab.STARTS.clear()
    again = [stock_lab.clock_start(launcher, g) for g in ("Host", "Player A", "Host")]
    return again == drawn == [70000, 80000, 90000]


def clock_starts_as_applied(folder):
    """What is recorded is what the helper does: its bounds, its fallback, or nothing."""
    launcher = os.path.join(folder, "openbc-play.exe")
    kept = {k: os.environ.pop(k, None) for k in ("OPENBC_GAME_START", "OPENBC_CLOCK_KEEP_ALL")}
    stock_lab.STARTS.clear()
    try:
        got = []
        for text in ("700000", "90000ms", "5", "600000", " 90000"):
            os.environ["OPENBC_GAME_START"] = text
            got.append(stock_lab.clock_start(launcher, "Host"))
        if got != [60000, 60000, 60000, 600000, 60000] or stock_lab.STARTS != {"Host": got}:
            return False
        stock_lab.STARTS.clear()
        os.environ["OPENBC_GAME_START"] = "90000"
        os.environ["OPENBC_CLOCK_KEEP_ALL"] = "1"
        return stock_lab.clock_start(launcher, "Host") is None and not stock_lab.STARTS
    finally:
        stock_lab.STARTS.clear()
        for name, value in kept.items():
            os.environ.pop(name, None)
            if value is not None:
                os.environ[name] = value


def one_of_each(folder):
    ours = ["-p", "1", "--no-master", "--max", "8", "--data", "d", "-v"]
    return (stock_lab.server_words(ours, ["--max", "3", "--no-master", "-v"])
            == ["-p", "1", "--no-master", "--data", "d", "-v", "--max", "3", "--no-master", "-v"]
            and stock_lab.server_words(ours, []) == ours)


def two_at_once(folder):
    """A scene's "later" orders from a timer while the foreground orders too: every
    action gets its own number, and the file is never taken from under either."""
    game = StockGame.__new__(StockGame)
    game.folder, game.orders, game.acts = folder, {}, 0
    real, failed, numbers = os.replace, [], []

    def slow(source, target):
        time.sleep(0.002)               # long enough for the other to come in between
        real(source, target)
        with open(target, encoding="latin-1") as f:
            numbers.append(int(f.read().split("act=")[1].split()[0]))

    def many(what):
        try:
            for _ in range(25):
                game.give(what)
        except OSError as e:
            failed.append(e)

    os.replace = slow
    try:
        both = [threading.Thread(target=many, args=(w,)) for w in ("quit", "hold")]
        for one in both:
            one.start()
        for one in both:
            one.join()
    finally:
        os.replace = real
    return not failed and numbers == list(range(1, 51))


def main():
    cases = [("a line cut off", cut_line), ("closing after an error", closes),
             ("the display setting", keeps_device), ("the state at once", state_now),
             ("one game to a folder", one_game_to_a_folder),
             ("a taken port stops a run", port_refused),
             ("a failed start frees the folder", failed_start_frees_the_folder),
             ("lost settings free the folder", lost_settings_free_the_folder),
             ("failed starts leave no handle", failed_starts_leave_no_handle),
             ("settings go back exactly", put_back_is_exact),
             ("a failed restore frees the folder", failed_restore_frees_the_folder),
             ("a killed runner takes its game along", ends_with_its_runner),
             ("a game's clock start is drawn and repeated", clock_starts),
             ("the start recorded is the one applied", clock_starts_as_applied)]
    cases.append(("a command line names no option twice", one_of_each))
    cases.append(("two order at once", two_at_once))
    cases.append(("a place that is no number is noted", place_lost))
    cases.append(("flying, though the word for it is lost", flying_though_the_word_is_lost))
    cases.append(("a game's crash reports are kept", crash_reports_are_kept))
    cases.append(("read while nobody waits", read_while_nobody_waits))
    cases.append(("a failing reader says so", reader_tells_what_it_raised))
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
