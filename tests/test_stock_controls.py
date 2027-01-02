"""The comparison of two runs has to see what differs: python tests/test_stock_controls.py"""
import argparse
import contextlib
import copy
import io
import json
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import types
from concurrent.futures import ProcessPoolExecutor
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import scenes  # noqa: E402
import stock_controls  # noqa: E402
import test_world_check  # noqa: E402
import world_check  # noqa: E402

# the made-up records carry four systems, whatever the ship
world_check.WHOLE = dict.fromkeys(world_check.WHOLE, 4)
from stock_controls import DIFFERENT, INCONCLUSIVE, MATCHED, NO_COMPARISON  # noqa: E402

NUMBERS = {"Alpha": 2, "Beta": 3}


def test_drop_answers():
    """A player dropped or closed is answered "gone"; a scene that expects another
    word can never complete."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs",
                        "validation", "scenes.json")
    with open(path, encoding="utf-8") as f:
        scenes = json.load(f)
    wrong = [f"{name} {v['version']}: {s['do']} -> {s['answer']}"
             for name, versions in scenes.items() for v in versions for s in v["steps"]
             if s["do"].split()[0] in ("drop", "close") and s["answer"] != "gone"]
    assert not wrong, wrong


def test_switching_that_fails_ends_the_run():
    """What is switched while somebody joins is ordered from a thread of its own, whose
    failure must not be lost."""
    for error in (OSError("the game is gone"), SystemExit("no answer")):
        game = mock.Mock()
        game.give.side_effect = [None, error]
        try:
            with stock_controls.switching(game, "cloak", 0.001, 1) as times:
                deadline = time.monotonic() + 10
                while game.give.call_count < 2 and time.monotonic() < deadline:
                    time.sleep(0.001)
        except SystemExit as e:
            assert "cloak was not switched" in str(e) and str(error) in str(e), e
        else:
            raise AssertionError(f"{error!r} was lost")
        assert [on for _, on in times] == [1]
    game = mock.Mock()
    with stock_controls.switching(game, "cloak", 60.0, 0) as times:
        while not times:
            time.sleep(0.001)
    assert [c.args for c in game.give.call_args_list] == [("cloak 0",)]
    # What fails in the block itself is told, not this.
    game.give.side_effect = OSError("the game is gone")
    try:
        with stock_controls.switching(game, "cloak", 60.0, 0):
            raise ValueError("nobody came in")
    except ValueError as e:
        assert "nobody" in str(e)
    else:
        raise AssertionError("the block's own failure was lost")


def test_games_crashed():
    """Also counted for a run that failed at a join: run()'s finally once read a count
    that only the last step set, and died of that in place of saying why."""
    game = mock.Mock()
    game.crashes.return_value = 2
    assert stock_controls.games_crashed([], []) == 0
    assert stock_controls.games_crashed([1], [game]) == 3
    # A watched game that fell without a report counts once; one with a report not twice.
    quiet = mock.Mock()
    quiet.crashes.return_value = 0
    sides = {"alpha": quiet, "beta": game}
    assert stock_controls.games_crashed([], [quiet, game], sides, lambda name: True) == 3
    game.crashes.side_effect = PermissionError("the report is held")
    assert stock_controls.games_crashed([1], [game]) is None


def test_shared_addresses():
    """No scene puts two who are in the game on one address: the original takes one."""
    wrong = {name: said for name, versions in scenes.SCENES.items()
             if (said := scenes.shared_addresses(versions[-1]))}
    assert not wrong, wrong

    def said(*steps):
        return scenes.shared_addresses({"players": ["Alpha", "Beta"],
                                        "steps": [{"do": s} for s in steps]})

    first = "crowd 3 90 galaxy 0,40,0"      # .3 to .5
    assert said(first, "crowd 2 40 galaxy 0,-40,0 1 Delta 127.0.0.4")
    assert not said(first, "crowd 2 40 galaxy 0,-40,0 1 Delta 127.0.0.13")
    assert said(first, "join Gamma") and said("join Gamma", first)
    assert said("captains 2 60", "crowd 1 90")
    assert said("crowd 1 9 galaxy 0,0,0 0 Delta 127.0.0.2")     # Beta's
    assert not said(first, "wait for the bots to go", "crowd 1 90")
    assert not said("captains 2 60", "wait for the bots to go", "join Gamma")
    assert not said("join Gamma", "leave Gamma", "join Gamma")
    assert said("crowd 1 90", "crowd 1 90")
    beta = "crowd 1 9 galaxy 0,0,0 0 Delta 127.0.0.2"
    for goes in ("leave Beta", "drop Beta", "close Beta", "host boot Beta"):
        assert not said(goes, beta) and said(goes, beta, "join Beta")


def test_spoiled():
    """A run something outside it may have hit counts as not flown, at any speed."""
    assert stock_controls.outside_limit({"speed": None}) is None
    assert "ended" in stock_controls.outside_limit({"spoiled": "games ended"})


def test_past_ghosts():
    """The ghost an original client keeps at a restart is read past, on either server."""
    scene = {"steps": [{"do": "do hold"}, {"do": "restart"}, {"do": "do hold"}]}
    old = {"id": "31", "at": [10.0, 15.0, 0.0], "systems": "of the old ship"}
    steps = [{"ended": 100.0 + i, "alpha": {"ships": {"Beta": dict(old)}}} for i in range(3)]
    row = ["1", "100.5", "ship", "Beta1", "65", "3", "0.0", "15.0", "0.0", "0", "0", "0", "*",
           "100.00", "0", "0 1 0"]
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "alpha.log"), "w", encoding="utf-8") as f:
            f.write("\t".join(row) + "\n")
        ours, said = stock_controls.past_ghosts(copy.deepcopy(steps), scene,
                                                {"server": "ours"}, folder)
        assert said and ours[1]["alpha"]["ships"]["Beta"]["id"] == "65"
        theirs, said = stock_controls.past_ghosts(copy.deepcopy(steps), scene,
                                                  {"server": "stock"}, folder)
    ships = [step["alpha"]["ships"]["Beta"] for step in theirs]
    assert said and ships[0] == old
    assert [(s["id"], s["at"], s["as"]) for s in ships[1:]] == [("65", [0.0, 15.0, 0.0], "Beta1")] * 2
    assert "systems" not in ships[1]


def test_ghost_no_number():
    """A new ship whose place is no number is read as the player's all the same, and the
    ghost's place does not stand for it: the step then says what it lacks."""
    scene = {"steps": [{"do": "do hold"}, {"do": "restart"}]}
    old = {"id": "31", "at": [0.0, 15.0, 0.0], "hull": "50.00", "systems": "of the old ship"}
    steps = [{"ended": 100.0 + i, "alpha": {"state": "flying", "ships": {"Beta": dict(old)}}}
             for i in range(2)]
    row = ["1", "100.5", "ship", "Beta1", "65", "3", "-1.#IO", "-1.#IO", "-1.#IO", "0", "0",
           "0", "*", "100.00", "0", "0 1 0"]
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "alpha.log"), "w", encoding="utf-8") as f:
            f.write("\t".join(row) + "\n")
        read, said = stock_controls.past_ghosts(steps, scene, {"server": "ours"}, folder)
    ship = read[1]["alpha"]["ships"]["Beta"]
    assert said and (ship["id"], ship["at"], ship["hull"]) == ("65", None, "*")
    assert "systems" not in ship and read[0]["alpha"]["ships"]["Beta"] == old
    lacks = stock_controls.missing([{"look": "", "events": []}] * 2, [["Beta"]] * 2, [read], 1)
    assert lacks == {("alpha", "Beta", "at"): {0}}


def test_ghost_place():
    """The pilot sets a new ship back where the ghost stands: read at its own place."""
    scene = {"steps": [{"do": "do hold"}, {"do": "restart"}]}
    steps = [{"ended": 100.0 + i, "alpha": {"ships": {"Beta": {"id": "31", "at": [0.0, 15.0, 0.0]}}}}
             for i in range(2)]
    row = ["1", "100.5", "ship", "Beta1", "65", "3", "-10.0", "15.0", "0.0", "0", "0", "0", "*",
           "100.00", "0", "0 1 0"]
    with tempfile.TemporaryDirectory() as folder:
        for name, line in (("alpha.log", row), ("beta.log", ["1", "100.4", "moved over", "10.0"])):
            with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                f.write("\t".join(line) + "\n")
        theirs, _ = stock_controls.past_ghosts(steps, scene, {"server": "stock"}, folder)
    assert theirs[1]["alpha"]["ships"]["Beta"]["at"] == [0.0, 15.0, 0.0]


def test_round_over():
    """After the round no ship is asked about; over on one side only is a difference."""
    def screen(state, points, at):
        return {"state": state, "silent": 0.0, "messages": [], "players": "2:Alpha",
                "scores": f"2:0 2:0 2:{points} ",
                "ships": {"Alpha": {"at": at, "hull": None, "shields": None, "dead": None,
                                    "gear": None, "id": None}}}

    def grade(original, ours):
        rules = [{"do": "wait", "look": "place hurt scores", "events": ["Alpha moves"]}]
        runs = [[{"alpha": original}], [{"alpha": original}], [{"alpha": ours}]]
        (events, numbers, path, evidence), = stock_controls.grade(
            rules, {}, runs, [["Alpha"]], ["a", "b", "c"], {}, stock_controls.collections.Counter())
        return events, numbers, path, evidence

    over = screen("round over", 100, None)
    nothing = ([], [])
    assert grade(over, over) == (nothing, nothing, nothing, nothing)
    # the score is still compared
    assert grade(over, screen("round over", 90, None))[1][0]
    flying = screen("flying", 100, [0.0, 0.0, 0.0])
    assert any("the round is on on ours, over on the original" in line
               for line in grade(over, flying)[1][0])
    assert any("the round is over on ours" in line for line in grade(flying, over)[1][0])


def test_events_some_originals_show():
    """An event only some originals show is judged like a number."""
    def screen(hull):
        return {"state": "flying", "silent": 0.0, "messages": [], "players": "2:Alpha",
                "scores": "2:0 2:0 2:0 ",
                "ships": {"Alpha": {"at": [0.0, 0.0, 0.0], "hull": hull, "shields": None,
                                    "dead": "0", "gear": "x=1", "id": "1"}}}

    def grade(originals, ours):
        rules = [{"do": "wait", "look": "", "events": ["Alpha hull falls"]}]
        runs = [[{"alpha": screen(hull)}] for hull in originals + [ours]]
        (events, _, _, _), = stock_controls.grade(
            rules, {}, runs, [["Alpha"]], [str(i) for i in range(len(runs))], {},
            stock_controls.collections.Counter())
        return events

    hit, whole = "50.00", "*"
    assert grade([hit, hit, whole, whole], whole) == ([], [])
    assert grade([hit, hit, hit, whole], whole)[1]
    assert grade([hit, hit], whole)[0]
    assert "never on the original" in grade([whole, whole], hit)[0][0]
    assert grade([whole, whole], whole)[1]


def test_no_reading_under_fire_or_of_another_life():
    """A ship's condition counts when nobody fires at it and it is the same life."""
    def screen(hull, phasers="1/0", ident="1", dead="0"):
        def ship(h, gear, i, d):
            return {"at": [0.0, 0.0, 0.0], "hull": h, "shields": "100", "dead": d,
                    "gear": gear, "id": i, "systems": []}
        return {"state": "flying", "silent": 0.0, "messages": [], "players": "2:Alpha",
                "scores": "2:0 2:0 2:0 ",
                "ships": {"Alpha": ship(hull, "phasers=1/0", ident, dead),
                          "Beta": ship("100", f"phasers={phasers} target=Alpha", "9", "0")}}

    def grade(*steps):
        """steps: (original, ours) screens of each step; three runs of the original."""
        rules = [{"do": "wait", "look": "hurt", "events": []} for _ in steps]
        runs = [[{"beta": a} for a, _ in steps] for _ in range(3)]
        runs.append([{"beta": b} for _, b in steps])
        return list(stock_controls.grade(rules, {}, runs, [["Alpha", "Beta"]] * len(steps),
                                         ["a", "b", "c", "d"], {},
                                         stock_controls.collections.Counter()))

    # read while the phasers fire: not counted, and the reading after them is
    first, last = grade((screen("80", "1/1"), screen("70", "1/1")),
                        (screen("60"), screen("60")))
    assert not first[1][0] and not last[1][0] and not last[3][1]
    first, last = grade((screen("80", "1/1"), screen("70", "1/1")),
                        (screen("60"), screen("50")))
    assert last[1][0]
    # never read with the fire off: no match can come of it
    (only,) = grade((screen("80", "1/1"), screen("70", "1/1")))
    assert only[3][1]
    # another life on ours than on every original is not compared, and is said
    first, last = grade((screen("60"), screen("60")),
                        (screen("60"), screen("100", ident="2")))
    assert not last[1][0] and any("not the same life" in x for x in last[1][1])
    # a row cleared as stale is no other ship: the reading after it still counts
    gone = screen("60", ident=None)
    gone["ships"]["Alpha"].update(hull=None, shields=None, dead=None, gear=None)
    *_, last = grade((screen("60"), screen("60")), (screen("60"), gone),
                     (screen("60"), screen("40")))
    assert last[1][0]
    # read quietly, then under fire: it was read
    *_, last = grade((screen("60"), screen("60")), (screen("60", "1/1"), screen("60", "1/1")))
    assert not last[3][1]


def test_another_fight_is_of_one_life_of_runs_that_show_it():
    def screen(hull, ident="1", dead="0"):
        return {"state": "flying", "silent": 0.0, "messages": [], "players": "2:Alpha",
                "scores": "2:0 2:0 2:0 ",
                "ships": {"Alpha": {"at": [0.0, 0.0, 0.0], "hull": hull, "shields": "100",
                                    "dead": dead, "gear": "x=1", "id": ident, "systems": []}}}

    def grade(*steps):
        """steps: (the originals' screens, ours) at each step."""
        rules = [{"do": "wait", "look": "hurt", "events": []} for _ in steps]
        runs = [[{"alpha": originals[n]} for originals, _ in steps]
                for n in range(len(steps[0][0]))]
        runs.append([{"alpha": ours} for _, ours in steps])
        return list(stock_controls.grade(rules, {}, runs, [["Alpha"]] * len(steps),
                                         [str(i) for i in range(len(runs))], {},
                                         stock_controls.collections.Counter()))

    # the paired original shows a dead ship: it says nothing about another fight
    (only,) = grade(([screen("100", dead="1"), screen("40"), screen("40")], screen("60")))
    assert only[1][0] and not any("another fight" in x for x in only[3][1])
    # left out for another fight, then a new ship in every game: that one is compared
    first, last = grade(
        ([screen("100"), screen("60"), screen("60")], screen("60")),
        ([screen("40", "2")] * 3, screen("20", "7")))
    assert any("another fight" in x for x in first[3][1])
    assert last[1][0]


def test_hurt_on_one_side_only_is_another_fight():
    """Where the original both does and does not hurt a part, a pair that did not do the
    same says nothing; where it never does what ours did, that is a difference."""
    def screen(part):
        return {"state": "flying", "silent": 0.0, "messages": [], "players": "2:Alpha",
                "scores": "2:0 2:0 2:0 ",
                "ships": {"Alpha": {"at": [0.0, 0.0, 0.0], "hull": "*", "shields": "100",
                                    "dead": "0", "gear": "x=1", "id": "1",
                                    "systems": [part]}}}

    def grade(originals, ours):
        rules = [{"do": "wait", "look": "hurt", "events": []}]
        runs = [[{"alpha": screen(x)}] for x in originals + [ours]]
        (_, numbers, _, evidence), = stock_controls.grade(
            rules, {}, runs, [["Alpha"]], [str(i) for i in range(len(runs))], {},
            stock_controls.collections.Counter())
        return numbers[0], evidence[1]

    wrong, missing = grade([100.0, 40.0, 40.0], 40.0)
    assert not wrong and "another fight" in missing[0]
    wrong, missing = grade([40.0, 100.0, 100.0], 100.0)
    assert not wrong and missing
    wrong, missing = grade([100.0, 100.0, 100.0], 40.0)
    assert wrong and not missing
    wrong, missing = grade([40.0, 40.0, 40.0], 60.0)
    assert wrong and not missing


def test_who_is_turned_away():
    rule = {"do": "return Beta", "answer": "got in"}
    assert stock_controls.turned_away(rule, {"answer": "not let in"})
    assert stock_controls.turned_away({"do": "join Gamma"}, {"answer": "not let in"})
    assert not stock_controls.turned_away(rule, {"answer": "got in"})
    assert not stock_controls.turned_away({"do": "kill Beta"}, {"answer": "not let in"})


def test_a_refusal_is_a_run_that_can_be_graded():
    """A whole run in which somebody is turned away: graded, without a screen for them."""
    for name, what in (("killback", "return Beta"), ("housemate", "join Gamma")):
        scene, steps = stock_controls.scenes.SCENES[name][0], play(name)
        at = next(i for i, r in enumerate(scene["steps"]) if r["do"] == what)
        steps[at]["answer"] = "not let in"
        if what == "return Beta":           # no screen of Beta's from then on
            for step in steps[at:]:
                step.pop("beta", None)
        assert stock_controls.invalid(steps, scene) is None, stock_controls.invalid(steps, scene)
        # without the exemption it is an order gone wrong
        with mock.patch.object(stock_controls, "turned_away", lambda *a: False):
            assert stock_controls.invalid(steps, scene)


def test_runs_are_compared_by_who_all_of_them_had():
    scene, let_in = stock_controls.scenes.SCENES["killback"][0], play("killback")
    refused = copy.deepcopy(let_in)
    refused[2]["answer"] = "not let in"
    for step in refused[2:]:
        step.pop("beta", None)
    there = stock_controls.compared(scene, [let_in, refused])
    assert [sorted(t) for t in there] == [["Alpha", "Beta"], ["Alpha"], ["Alpha"], ["Alpha"]]
    assert all("beta" not in step for step in stock_controls.only(let_in, there)[1:])
    assert "beta" in let_in[2], "the run itself is not changed"


def stopper(on_signal):
    """A program that stands in for our server: it goes when asked, or does not."""
    code = ("import signal, sys, time\n"
            "s = getattr(signal, 'SIGBREAK', signal.SIGTERM)\n"
            f"signal.signal(s, {on_signal})\n"
            "print('ready', flush=True)\n"
            "while True: time.sleep(0.05)\n")
    # started as the runner starts our server, by the name it gives it
    program = stock_controls.start_program([sys.executable, "-c", code], "openbc-server.exe",
                                           stdout=subprocess.PIPE, stdin=subprocess.DEVNULL)
    assert program.stdout.readline().strip() == b"ready"
    return program


def assert_asked(program):
    """Gone of its own accord. Under Wine the runner does not ask, and kills."""
    if stock_controls.under_wine():
        assert program.how == "killed" and program.poll() is not None, program.how
    else:
        assert program.how == "asked" and program.returncode == 0, (program.how,
                                                                    program.returncode)


def test_our_server_goes_when_asked():
    program = stopper("lambda *a: sys.exit(0)")
    stock_controls.end(program, 10)
    program.stdout.close()
    assert_asked(program)


def test_a_server_that_waits_is_asked_again():
    """As ours does for goodbyes from games that are closed: the second ask ends the wait."""
    program = stopper("lambda *a, seen=[]: sys.exit(0) if seen else seen.append(1)")
    stock_controls.end(program, 10)
    program.stdout.close()
    assert_asked(program)


def test_a_server_that_does_not_go_is_killed():
    program = stopper("signal.SIG_IGN")
    stock_controls.end(program, 0.5)
    program.stdout.close()
    assert program.how == "killed" and program.poll() is not None, program.how


def test_our_server_is_told_on_its_console():
    """Where no Ctrl+Break reaches it: its own shutdown command, typed into it."""
    heard = "import sys; sys.exit(0 if sys.stdin.readline() == 'shutdown 0\\n' else 1)"
    program = subprocess.Popen([sys.executable, "-c", heard], stdin=subprocess.PIPE)
    program.console = True
    stock_controls.end(program, 10)
    assert program.how == "asked" and program.returncode == 0, (program.how,
                                                                program.returncode)


def test_captains_behind_a_launcher():
    server = [(2, 1, b"openbc-server.exe"), (3, 2, b"openbc-bot.exe")]
    other = [(8, 7, b"openbc-server.exe"), (9, 8, b"openbc-bot.exe")]
    assert stock_controls.captains_of(server + other, 2) == [3]     # the server itself
    assert stock_controls.captains_of(server + other, 1) == [3]     # its launcher
    assert stock_controls.captains_of(server + other, 5) == []


def test_no_list_of_processes_is_no_freeze():
    import stock_door

    class Kernel:
        def __init__(self, shot, first):
            self.shot, self.first, self.closed = shot, first, []

        def CreateToolhelp32Snapshot(self, *a):
            return self.shot

        def Process32FirstW(self, *a):
            return self.first

        def Process32NextW(self, *a):
            return 0

        def CloseHandle(self, h):
            self.closed.append(h)

    for kernel in (Kernel(None, 1), Kernel(5, 0)):
        try:
            stock_door.family(1, kernel)
        except SystemExit:
            assert kernel.closed == ([5] if kernel.shot else [])
        else:
            raise AssertionError("an unlisted family was taken for whole")


def test_a_refusal_for_another_reason_is_no_proof():
    rule = stock_controls.scenes.SCENES["killother"][-1]["steps"][2]
    by_name = "slot=3 is not a player of ours coming back: server full"
    at_door = "Server full, refusing 127.0.0.2:1"
    assert stock_controls.refused_as(rule, "not let in", by_name, "ours") == "not let in"
    other = stock_controls.refused_as(rule, "not let in", at_door, "ours")
    assert other != "not let in"
    assert not stock_controls.turned_away(rule, {"answer": other})   # so: not graded
    assert stock_controls.refused_as(rule, "not let in", "", "stock") == "not let in"
    assert stock_controls.refused_as(rule, "joined", at_door, "ours") == "joined"


def test_the_round_is_on_only_when_flying():
    row = lambda state, at=10.0: ["1", str(at), "state", state]
    assert stock_controls.round_is_on(row("flying"), 5.0)
    for state in ("round over", "no game", "joining", "ship 7 chosen", "dead"):
        assert not stock_controls.round_is_on(row(state), 5.0), state
    assert not stock_controls.round_is_on(row("flying", 4.0), 5.0)


def test_who_is_killed_is_not_there_until_back():
    scene = stock_controls.scenes.SCENES["killback"][0]
    there = list(stock_controls.present(scene))
    assert [sorted(t) for t in there] == [["Alpha", "Beta"], ["Alpha"],
                                          ["Alpha", "Beta"], ["Alpha", "Beta"]]


def test_a_game_is_stopped_whole_or_not_at_all():
    import stock_door

    class Game:
        class process:
            pid = 1

    def tried(opens, stops):
        done, waited = [], []
        api = (lambda pid: pid if pid in opens else None,
               lambda h: h in stops,
               lambda h: done.append(("go on", h)), lambda h: done.append(("close", h)))
        with mock.patch.object(stock_door, "family", return_value=[1, 2]):
            try:
                stock_door.freeze(Game, 60, waited.append, api)
            except SystemExit:
                return "refused", done, waited
        return "stopped", done, waited

    assert tried({1, 2}, {1, 2}) == ("stopped", [("go on", 1), ("go on", 2), ("close", 1),
                                                 ("close", 2)], [60])
    assert tried({1}, {1, 2}) == ("refused", [("go on", 1), ("close", 1)], [])
    assert tried({1, 2}, {1}) == ("refused", [("go on", 1), ("close", 1), ("close", 2)], [])


def test_server_rounds():
    assert stock_controls.server_rounds({"steps": [{"do": "restart"}]}) == ["--restart-after", "0"]
    assert stock_controls.server_rounds({"steps": [{"do": "do hold"}]}) == ["--restart-after", "0"]
    assert stock_controls.server_rounds({"setup": {"restart_after": 30}}) == ["--restart-after", "30"]


def test_past_returns():
    """A returner's old row is read past; nothing else about a score is."""
    def step(scores, players):
        return {"alpha": {"scores": scores, "players": players}}

    was = step("2:0,3:0 2:1,3:1 ", "2:Alpha,3:Beta")
    gone = step("2:0,3:0 2:1,3:1 ", "2:Alpha")

    def run(back, later=None):
        return [copy.deepcopy(was), copy.deepcopy(gone), step(back, "2:Alpha,4:Beta"),
                step(later or back, "2:Alpha,4:Beta")]

    theirs = run("2:0,3:0,4:0 2:1,3:1,4:0 ", "2:0,3:0,4:0 2:1,3:1,4:1 ")
    ours = run("2:0,3:0,4:0 2:1,3:1,4:1 4:0", "2:0,3:0,4:0 2:1,3:1,4:2 4:0")
    assert stock_controls.past_returns(ours, [theirs, theirs])
    assert [s["alpha"]["scores"] for s in ours[2:]] == [s["alpha"]["scores"] for s in theirs[2:]]

    # Another number of deaths, a newcomer who never played, an original that kept it too:
    for back, originals in (("2:0,3:0,4:0 2:1,3:1,4:2 4:0", [theirs]),
                            ("2:0,3:0,4:0 2:1,3:1,4:1 4:0", [run("2:0,3:0,4:0 2:1,3:1,4:1 ")])):
        ours = run(back)
        assert not stock_controls.past_returns(ours, originals)
        assert ours == run(back)
    new = [step("2:0 2:1 ", "2:Alpha"), step("2:0,4:0 2:1,4:1 ", "2:Alpha,4:Beta")]
    assert not stock_controls.past_returns(copy.deepcopy(new), [new])
    # and another name under the new number is not the one who left
    other = run("2:0,3:0,4:0 2:1,3:1,4:1 4:0")
    for s in other[2:]:
        s["alpha"]["players"] = "2:Alpha,4:Gamma"
    assert not stock_controls.past_returns(other, [theirs])

    # A new round empties the table: nothing is left to take off, and what is earned
    # after it is compared as it is.
    fresh = step("2:0,3:0,4:0 2:0,3:0,4:0 2:0,4:0", "2:Alpha,4:Beta")
    scored = step("2:1,3:0,4:0 2:0,3:0,4:1 2:1500,4:0", "2:Alpha,4:Beta")
    original = [step("2:0,3:0,4:0 2:0,3:0,4:0 2:0", "2:Alpha,4:Beta"),
                step("2:1,3:0,4:0 2:0,3:0,4:1 2:1500", "2:Alpha,4:Beta")]
    ours = run("2:0,3:0,4:0 2:1,3:1,4:1 4:0") + copy.deepcopy([fresh, scored])
    assert stock_controls.past_returns(ours, [theirs + original])
    assert [s["alpha"]["scores"] for s in ours[4:]] == [s["alpha"]["scores"] for s in original]

    # The first look at the new round may already show what was earned in it: a count
    # below the carried one says the round is new, and so does a round that was over
    for scores, state in (("2:0,3:0,4:0 2:0,3:0,4:0 2:0,4:1500", None),
                          ("2:0,3:0,4:1 2:0,3:0,4:1 2:0,4:1500", "over")):
        fresh = step(scores, "2:Alpha,4:Beta")
        ours = run("2:0,3:0,4:0 2:1,3:1,4:1 4:0") + [copy.deepcopy(fresh)]
        original = theirs + [copy.deepcopy(fresh)]
        if state:
            ours[3]["alpha"]["state"] = original[3]["alpha"]["state"] = "round over"
        assert stock_controls.past_returns(ours, [original])
        assert ours[4] == original[4], scores

    # A bot's name comes back like any other, and its row is still read past when it is gone
    def bot(back):
        return [step("2:0,4:0 2:0,4:1 ", "2:Alpha,4:Gamma"),
                step("2:0,4:0 2:0,4:1 ", "2:Alpha"),
                step(back, "2:Alpha,5:Gamma"),
                step(back, "2:Alpha")]

    original, ours = bot("2:0,4:0,5:0 2:0,4:1,5:0 "), bot("2:0,4:0,5:0 2:0,4:1,5:1 5:0")
    assert stock_controls.past_returns(ours, [original])
    assert ours == original

    # Damage paid to an earlier number after its player came back goes on with them
    def paid(tables):
        return [step(x, "2:Alpha" if x is None else f"2:Alpha,{n}:Beta") for n, x in tables]

    original = paid([(3, "2:0,3:0 2:0,3:1 2:0"), (4, "2:0,3:0,4:0 2:0,3:1,4:0 2:0"),
                     (4, "2:0,3:0,4:0 2:0,3:1,4:1 2:0,3:400"),
                     (5, "2:0,3:0,4:0,5:0 2:0,3:1,4:1,5:0 2:0,3:400")])
    ours = paid([(3, "2:0,3:0 2:0,3:1 2:0"), (4, "2:0,3:0,4:0 2:0,3:1,4:1 2:0"),
                 (4, "2:0,3:0,4:0 2:0,3:1,4:2 2:0,3:400"),
                 (5, "2:0,3:0,4:0,5:0 2:0,3:1,4:2,5:2 2:0,3:400,5:400")])
    assert stock_controls.past_returns(ours, [original])
    assert ours == original

    # One who has left keeps their place in the new round's table, where the original has one
    def gone(back, table):
        return [step("2:0,4:0 2:0,4:1 4:0", "2:Alpha,4:Gamma"),
                step("2:0,4:0 2:0,4:1 4:0", "2:Alpha"),
                step(back, "2:Alpha,5:Gamma"),
                step(table, "2:Alpha,6:Gamma")]

    original = gone("2:0,4:0,5:0 2:0,4:1,5:0 4:0", "2:0,4:0,5:0,6:0 2:0,4:0,5:0,6:0 4:0")
    ours = gone("2:0,4:0,5:0 2:0,4:1,5:1 4:0,5:0", "2:0,4:0,5:0,6:0 2:0,4:0,5:0,6:0 4:0,5:0")
    assert stock_controls.past_returns(ours, [original])
    assert ours == original


def test_early_end():
    """A kept score ends our round sooner: exactly the messages of what did not happen."""
    def step(table, state, scored):
        return {"alpha": {"scores": table, "players": "3:Alpha,4:Beta", "state": state,
                          "messages": [["54", ""]] * scored
                          + ([["56", ""]] if state == "round over" else [])}}

    def run(first, back, end, scored, state="round over"):
        opening = {"alpha": {"scores": first, "players": "2:Alpha,4:Beta", "state": "flying",
                             "messages": []}}
        return [opening, step(back, "flying", 0), step(end, state, scored)]

    def check(limits, original, ours, excused):
        for bad, scored, state in ours:
            one = bad(scored, state)
            messages = copy.deepcopy(one[2]["alpha"]["messages"])
            stock_controls.past_returns(one, [original], limits)
            if excused:
                assert one[2]["alpha"]["messages"] == original[2]["alpha"]["messages"]
                excused = False
            else:
                assert one[2]["alpha"]["messages"] == messages, (limits, scored, state)

    # Alpha had one kill and 1500 points under number 2, ours keeps them. A limit of
    # 1 is 10000 points: the original needs seven kills of 1500, ours six.
    original = run("2:1 2:0 2:1500", "2:1,3:0 2:0,3:0 2:1500",
                   "2:1,3:7 2:0,3:6,4:7 2:1500,3:10500", 13)

    def scored_ours(end="2:1,3:7 2:0,3:5,4:6 2:1500,3:10500"):
        return lambda scored, state: run("2:1 2:0 2:1500", "2:1,3:1 2:0 2:1500,3:1500",
                                         end, scored, state)

    six = scored_ours()
    check({"frags": 1}, original, [(six, 11, "round over"),
                                   (six, 10, "round over"), (six, 12, "round over"),
                                   (six, 11, "flying")], True)
    # two kills short where the kept points are worth one; a limit not reached with them
    two = scored_ours("2:1,3:6 2:0,3:4,4:5 2:1500,3:9000")
    check({"frags": 1}, original, [(two, 9, "round over")], False)
    check({"frags": 2}, original, [(six, 11, "round over")], False)
    check(None, original, [(six, 11, "round over")], False)
    # A limit of three kills: the kept one is one of them
    original = run("2:1 2:0 2:1500", "2:1,3:0 2:0,3:0 2:1500",
                   "2:1,3:3 2:0,3:2,4:3 2:1500,3:4500", 5)
    kills = scored_ours("2:1,3:3 2:0,3:1,4:2 2:1500,3:4500")
    check({"frags": 3, "points": 0}, original,
          [(kills, 3, "round over"), (kills, 2, "round over")], True)


def test_ineligible_repeats():
    """A copy, or a run that would not be judged, confirms nothing."""
    with tempfile.TemporaryDirectory() as folder:
        paths = [os.path.join(folder, n) for n in ("a", "b")]
        for path in paths:
            os.mkdir(path)
            with open(os.path.join(path, "steps.json"), "w", encoding="utf-8") as f:
                f.write("[]")
        assert stock_controls.twice(paths)
    scene = scenes.SCENES["shields"][0]
    there = stock_controls.map_name(scene["setup"]["map"])
    steps = [{"alpha": {"map": there}}]
    with mock.patch.object(stock_controls, "invalid", lambda *a: None):
        unfit = stock_controls.unfit
        assert unfit(steps, {"server": "ours"}, scene) is None
        assert "wrote no record" in unfit([], {}, scene)
        assert "keep up" in unfit(steps, {"speed": 4}, scene)
        assert "keep up" in unfit(steps, {"kept up": False}, scene)
        assert "map" in unfit([{"alpha": {"map": "Multi7"}}], {"server": "ours"}, scene)


def test_a_ship_after_a_restart_is_held_to_its_own_game():
    """DIFF-48: where every original flies another player's ship off although it stands
    in its own game, ours has to have it where that game does, and is different if not."""
    def screen(beta):
        ships = {name: {"at": at, "hull": None, "shields": None, "dead": "0", "gear": None,
                        "id": None} for name, at in (("Alpha", [0.0, 0.0, 0.0]),
                                                     ("Beta", beta))}
        return {"state": "flying", "silent": 0.0, "messages": [], "scores": "",
                "players": "2:Alpha,3:Beta", "ships": ships}

    still, off = [0.0, 30.0, 0.0], [0.0, -170.0, 0.0]

    def run(alpha_has):
        return [{"alpha": screen(still), "beta": screen(still)},
                {"alpha": screen(alpha_has), "beta": screen(still)}]

    def grade(originals, ours, first="restart"):
        rules = [{"do": do, "look": "place", "events": []} for do in (first, "wait")]
        judged = set()
        out = list(stock_controls.grade(
            rules, {}, [*originals, ours], [["Alpha", "Beta"]] * 2,
            [str(n) for n in range(len(originals) + 1)], {},
            stock_controls.collections.Counter(), own_game=judged))
        lines = [line for _, numbers, path, _ in out
                 for line in numbers[0] + numbers[1] + path[0] + path[1]]
        return lines, judged

    flown_off = [run(off), run(off), run(off)]
    wrong, judged = grade(flown_off, run(still))
    assert not wrong and judged, wrong      # neither different nor unclear
    # ours wrong: where the originals have it, or anywhere else, is a difference
    for at in (off, [0.0, 40.0, 0.0]):
        wrong, _ = grade(flown_off, run(at))
        assert any("from its own game's (DIFF-48)" in line for line in wrong), at
    # before a restart, and where one original has it right, the originals are the measure
    assert not grade(flown_off, run(off), first="wait")[1]
    wrong, judged = grade([run(off), run(still), run(off)], run(still))
    assert not judged and not any("path" in line for line in wrong), wrong
    # the distance does not tell two runs' readings apart
    read = [stock_controls.readings([(([line], []),)]) for line in grade(
        flown_off, run([0.0, 40.0, 0.0]))[0] + grade(flown_off, run([0.0, 41.0, 0.0]))[0]
        if "path" in line]
    assert len(read) == 2 and read[0] == read[1], read


def test_path_reading():
    """A path is one reading per screen and ship: the distance does not tell two apart."""
    def read(n, way):
        line = f"alpha sees Beta's path {n} from the original's, towards {way}: [1.0, 2.0, 3.0]"
        return stock_controls.readings([(([line], []),)])

    assert read(40, "+x") == read(41, "+x") != read(40, "-x")
    assert list(read(40, "+x")) == [(0, "alpha sees Beta's path")]


def test_known_differences():
    """A recorded difference is named, and only that step, reading and pair of values."""
    one = [{"scene": "shields", "step": 9, "do": "fire secondary 0", "reading": "Beta's system 31",
            "original": [94.12, 94.51], "ours": 100.0, "check": "SHIELD-05"}]
    found = stock_controls.recorded
    at = (9, "fire secondary 0", "Beta's system 31", 100.0, [94.51, 94.12])
    assert found(one, *at) is one[0]
    for i, other in ((0, 8), (1, "fire secondary 1"), (2, "Beta's system 30"), (3, 99.0),
                     (4, [100.0, 94.12]), (4, [80.0])):
        changed = list(at)
        changed[i] = other
        assert found(one, *changed) is None, changed
    assert stock_controls.known_differences("shields")
    assert not stock_controls.known_differences("controls")


def test_nothing_is_excused_between_originals():
    """A proof of one original run against another, as of a new pilot, reads no
    difference of OpenBC's past."""
    for calibrate, asked in ((True, 0), (False, 1)):
        with mock.patch.object(stock_controls, "known_differences", return_value=[]) as known:
            compare("controls", play("controls"), play("controls"), calibrate=calibrate,
                    about=lambda i, c=calibrate: {"server": "stock" if c or i != 1 else "ours",
                                                  "scene": scenes.name_of(
                                                      "controls", scenes.SCENES["controls"][0])})
        assert known.call_count == asked, (calibrate, known.call_count)


def test_telemetry_is_asked_for_by_a_file():
    with tempfile.TemporaryDirectory() as folder:
        a = argparse.Namespace(bin=folder, out=os.path.join(folder, "run7"), build="abc",
                               scene="controls")
        ask = stock_controls.telemetry_options
        assert ask(a, "openbc-server.exe", 0) == ([], {})
        os.makedirs(os.path.join(folder, "data"))
        with open(os.path.join(folder, "data", "telemetry.on"), "w", encoding="utf-8"):
            pass
        first, second = (ask(a, "openbc-server.exe", 0)[0], ask(a, "openbc-bot.exe", 1)[0])
        assert first[:2] == ["--telemetry",
                             "file:" + os.path.join(a.out, "telemetry-server-0.jsonl.zst")]
        assert os.path.basename(second[1]) == "telemetry-bot-1.jsonl.zst"
        assert first[first.index("--telemetry-run") + 1] == "run7"
        assert ask(a, "openbc-replay.exe", 0) == ([], {})


def test_systems():
    """What steps.json leaves out: each system, as the screen had it when the step was read."""
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "alpha.tsv"), "w", encoding="utf-8") as f:
            f.write("header\n")
            for ms, systems in ((1000, "100|100,100"), (2000, "100|40,100"), (9000, "0|0,0")):
                f.write(f"{ms}\tstock:client\tship\t0x00000001\tBeta\t-\t0\t0\t0\t0\t"
                        f"100\t100,100,100,100,100,100\t{systems}\t-\n")
        step = {"ended": 3.0, "beta": None,
                "alpha": {"ships": {"Beta": {"id": "1", "hull": "*", "shields": ""}}}}
        stock_controls.with_systems([{"alpha": step["alpha"]}, step], folder)
        assert step["alpha"]["ships"]["Beta"]["systems"] == [100.0, 40.0, 100.0]
        found = stock_controls.measured(step, "alpha", "hurt")
        assert found["Beta's system 1"] == ("system", 40.0, 100.0)
        assert not stock_controls.measured(step, "alpha", "gear")
        # A screen without the other ship's settings still has its systems.
        lacking = {("alpha", "Beta", "gear")}
        assert stock_controls.known_of(found, "alpha", lacking) == found
        # A player who came back may run another copy of the game: its rows count,
        # not the last ones of the game that left.
        for stem, ms, systems in (("beta", 1000, "10|10,10"), ("beta2", 2500, "100|70,100")):
            with open(os.path.join(folder, stem + ".tsv"), "w", encoding="utf-8") as f:
                f.write(f"header\n{ms}\tstock:client\tship\t0x00000001\tAlpha\t-\t0\t0\t0"
                        f"\t0\t100\t100,100,100,100,100,100\t{systems}\t-\n")
        back = {"ended": 3.0, "alpha": None, "beta": {"ships": {"Alpha": {"id": "1"}}}}
        stock_controls.with_systems([back], folder)
        assert back["beta"]["ships"]["Alpha"]["systems"] == [100.0, 70.0, 100.0]


FAKE_BOT = """
import os, sys, time
seen = 0
while True:
    try:
        with open(sys.argv[1]) as f:
            lines = f.read().splitlines()
    except PermissionError:     # just being replaced: the bot looks again too
        continue
    for line in lines[seen:]:
        number, words = line.split(" ", 1)
        print("chatter")
        print("order", number, "failed" if words == "fly x" else "done", flush=True)
        if words == "quit":
            sys.exit(0)
    seen = len(lines)
    time.sleep(0.05)
"""


def test_bot_seat():
    """What the scene tells Beta's seat reaches a bot, and its answer comes back."""
    with tempfile.TemporaryDirectory() as top:
        orders, output = (os.path.join(top, x) for x in ("beta.orders", "bot.out"))
        open(orders, "w").close()
        with open(output, "w") as out:
            process = subprocess.Popen([sys.executable, "-c", FAKE_BOT, orders], stdout=out)
        seat = stock_controls.BotSeat(process, orders, output)
        try:
            assert seat.act("fly 50") == "done"
            assert seat.act("fly x") == "failed"
            assert seat.quit() and process.returncode == 0
            assert seat.act("fly 0", 1) == "no answer"
        finally:
            if process.poll() is None:
                process.kill()


def test_confirm():
    """One run that differs is to be confirmed; a second that differs the same way makes
    it DIFFERENT; what no original does by chance is DIFFERENT at once."""
    def ammo(n):
        return changed(SHIELDS, ship("Alpha", gear=f"ammo={n}"), sides=("alpha",))

    for again, expect in (([], stock_controls.TO_CONFIRM), ([SHIELDS], stock_controls.TO_CONFIRM),
                          ([ammo(3)], DIFFERENT), ([ammo(2)], DIFFERENT)):     # the same way will do
        found = compare("shields", SHIELDS, ammo(2), again=again)
        assert found == expect, (len(again), found, expect)
    def way(ours):
        line = f"alpha sees Beta's hull: original 50.0 | ours {ours}"
        return stock_controls.readings([(([line], []),)])[0, "alpha sees Beta's hull"][0]

    assert way(40.0) != way(60.0) and way(60.0) == way(70.0)
    # what no original does by chance is sure from one run
    for line, sure in (("alpha sees players: a | b", True), ("beta sees messages: a | b", True),
                       ("alpha sees deaths: a | b", True),
                       ("alpha: 'Beta gone' did not happen on ours", True),
                       ("alpha does not see Beta's hull in every run", True),
                       ("alpha: 'Beta shield 1 falls' did not happen on ours", False),
                       ("alpha sees Alpha's ammo: 0 | 2", False)):
        found = stock_controls.readings([(([line], []),)])
        assert [s for _, s in found.values()] == [sure], line
    # originals against originals: nothing to say but that
    assert compare("shields", SHIELDS, SHIELDS, again=[]) == MATCHED


def test_confirm_readings():
    """Two runs off the same way confirm each other, whatever the two numbers are; a
    difference already recorded as known confirms nothing else."""
    def hull(**of):
        steps = SHIELDS
        for name, value in of.items():
            # the last step only: earlier, hull events would differ too
            steps = changed(steps, ship(name, hull=value), first=9)
        return steps

    assert compare("shields", SHIELDS, hull(Beta=40.0), again=[hull(Beta=30.0)]) == DIFFERENT
    real = stock_controls.recorded
    stock_controls.recorded = lambda d, step, do, key, *a: \
        {"check": "KNOWN-01"} if d and key == "Alpha's hull" else None
    try:
        both = hull(Alpha=40.0, Beta=40.0)
        found = compare("shields", SHIELDS, both, again=[hull(Alpha=40.0)])
        assert found == stock_controls.TO_CONFIRM, found
    finally:
        stock_controls.recorded = real


def test_what_stops():
    """Our server stopping is DIFFERENT at once; a crashed game is to be confirmed."""
    def about(**ours):
        return lambda i: {**record()(i), **(ours if i == 1 else {})}

    cut = SHIELDS[:3]                                   # the scene did not get to its end
    assert compare("shields", SHIELDS, cut, about=about(**{"server stopped": True})) \
        == DIFFERENT
    assert compare("shields", SHIELDS, cut, about=about(**{"games crashed": 1}),
                   again=[]) == stock_controls.TO_CONFIRM
    assert compare("shields", SHIELDS, cut, about=about(**{"games crashed": 1})) == DIFFERENT
    assert compare("shields", SHIELDS, cut, about=about(**{"games crashed": 0})) \
        == NO_COMPARISON
    # nothing that counts neither way says that ours differs
    for more in ({"spoiled": "ended by hand"}, {"kept up": False}):
        assert compare("shields", SHIELDS, cut,
                       about=about(**{"server stopped": True}, **more)) == NO_COMPARISON, more
    ran = {"openbc_build": "a", "games crashed": 1, "server": "ours"}
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
            f.write(json.dumps(dict(record()(1), **ran, **{"kept up": False})))
        with contextlib.redirect_stdout(io.StringIO()):
            assert stock_controls.broke([record()(0), dict(record()(1), **ran)], [folder],
                                        "a", "b") == stock_controls.TO_CONFIRM
    # a further run of another build that crashed confirms nothing
    ours = {"openbc_build": "a", "games crashed": 1}
    with tempfile.TemporaryDirectory() as folder:
        runs = [dict(record()(1), **ours), record()(0)]
        for n, (build, server) in enumerate((("b", "ours"), ("a", "stock"), ("a", "ours"))):
            os.mkdir(os.path.join(folder, str(n)))
            with open(os.path.join(folder, str(n), "run.json"), "w", encoding="utf-8") as f:
                f.write(json.dumps(dict(runs[0], openbc_build=build, server=server)))
        again = [os.path.join(folder, str(n)) for n in range(3)]
        judged = [runs[1], runs[0]]
        with contextlib.redirect_stdout(io.StringIO()):
            assert stock_controls.broke(judged, again[:2], "a", "b") == stock_controls.TO_CONFIRM
            assert stock_controls.broke(judged, again, "a", "b") == DIFFERENT
        # nor one of a machine that was not judged fit to fly it
        with open(os.path.join(again[2], "run.json"), "w", encoding="utf-8") as f:
            f.write(json.dumps(dict(runs[0], **{"machine trusted": False})))
        with contextlib.redirect_stdout(io.StringIO()):
            assert stock_controls.broke(judged, again, "a", "b") == stock_controls.TO_CONFIRM


def test_a_stopped_game_is_no_clean_run():
    """A game that stood still is named like a crash, and the run is no match."""
    ours = {"openbc_build": "a", "server": "ours", "games crashed": 0}
    with tempfile.TemporaryDirectory() as folder:
        runs = [record()(0), dict(record()(1), **ours)]
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            assert stock_controls.broke(runs, [], "a", folder) is None
            assert stock_controls.broke([runs[0], dict(runs[1], **{"games hung": ["client"]})],
                                        [], "a", folder) == stock_controls.TO_CONFIRM
            with open(os.path.join(folder, "hang.txt"), "w", encoding="utf-8") as f:
                f.write("beta has said nothing for 9 s\n")
            assert stock_controls.broke(runs, [], "a", folder) == stock_controls.TO_CONFIRM
        assert "STOPPED GAME (beta) on ours" in said.getvalue(), said.getvalue()
        with open(os.path.join(folder, "hang.txt"), "w", encoding="utf-8") as f:
            f.write("process 1 stbc.exe, 39 modules\n")        # a report that names no game
        with contextlib.redirect_stdout(io.StringIO()):
            assert stock_controls.broke(runs, [], "a", folder) is None

    # further runs: one of the same build that stopped confirms, one of another does not;
    # a stop beside a crash is confirmed by a stop alone, and the original's are counted
    with tempfile.TemporaryDirectory() as root:
        def made(name, note, **about):
            path = os.path.join(root, name)
            os.mkdir(path)
            with open(os.path.join(path, "run.json"), "w", encoding="utf-8") as f:
                f.write(json.dumps(dict(record()(1), **dict(ours, **about))))
            if note:
                with open(os.path.join(path, "hang.txt"), "w", encoding="utf-8") as f:
                    f.write(note)
            return path
        stop = "beta has said nothing for 9 s\n"
        two = made("two", stop)
        same, other = made("same", stop), made("other", stop, openbc_build="b")
        original = made("original", "client was silent at the end\n", server="stock")
        runs = [record()(0), dict(record()(1), **ours)]
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            assert stock_controls.broke(runs, [other], "a", two) == stock_controls.TO_CONFIRM
            assert stock_controls.broke(runs, [other, same], "a", two,
                                        originals=[original]) == DIFFERENT
            crashed = [runs[0], dict(runs[1], **{"games crashed": 1})]
            assert stock_controls.broke(crashed, [same], "a", two) == DIFFERENT
        assert "on the original in 1 of 1" in said.getvalue(), said.getvalue()


def test_capture():
    """A file among the programs switches the capture on, and a run with it is not held
    against one without."""
    with tempfile.TemporaryDirectory() as folder, mock.patch.dict(os.environ, clear=False):
        os.environ.pop("OPENBC_PILOT_TRACE", None)
        os.environ.pop("OPENBC_PACKET_LOG", None)
        launcher = os.path.join(folder, "openbc-play.exe")
        assert not stock_controls.stock_lab.capturing(launcher)
        os.makedirs(os.path.join(folder, "data"))
        open(os.path.join(folder, "data", "capture.on"), "w", encoding="utf-8").close()
        assert stock_controls.stock_lab.capturing(launcher)
    said = lambda i: {**record()(i), **({"capture": True} if i == 1 else {})}
    assert compare("shields", SHIELDS, SHIELDS, about=said) == NO_COMPARISON


def test_fine_time():
    """A pilot's time that only moves in steps of 128 s is replaced, a fine one kept."""
    fine = stock_controls.stock_lab.fine_time
    coarse, good = ["1", "1798531968.000", "state"], ["2", "1798531968.001", "state"]
    fine(coarse)
    fine(good)
    assert coarse[1] != "1798531968.000" and good[1] == "1798531968.001"


def test_quiet_round():
    """After the round a screen writes nothing: forgiven only if it still takes orders."""
    screen = {"errors": [], "state": "round over", "silent": 40.0, "map": "Multi1",
              "players": "1:a", "scores": "x", "ships": {}}
    step = {"what": "do hold", "answer": "ordered", "alpha": screen}
    scene = {"steps": [{"do": "do hold", "answer": "ordered"}], "players": ["Alpha"]}
    def said():
        return stock_controls.invalid([step], scene) or ""
    screen["heard"] = True                  # quiet, but still listening
    assert "wrote nothing" not in said(), said()
    screen["heard"] = False                 # hung after the round's end
    assert "wrote nothing" in said()
    del screen["heard"]                     # an older recording, never asked
    assert "wrote nothing" in said()
    screen.update(heard=True, state="flying")
    assert "wrote nothing" in said()

    class Game:
        def __init__(self, listens):
            self.lines, self.listens, self.orders = [["0", "1.0", "state"]], listens, {}

        def order(self, **changes):
            self.orders.update(changes)
            if self.listens:
                self.lines.append(["1", "2.0", "orders", str(changes)])

        def wait(self, test, seconds):
            return next((f for f in self.lines if test(f)), None)

    assert stock_controls.heard(Game(True)) and not stock_controls.heard(Game(False))


def test_a_join_that_is_missed_does_not_count():
    """INT-04: deaths long before the newcomer is there say nothing about joining
    during them, and what the newcomer's own screen shows is compared."""
    scene = {"setup": {"dies_as_joins": {"ships": ["Alpha", "Beta"], "before": 2, "after": 3}}}

    def run(died, scores="2:0", wreck="0", listed=True):
        d = tempfile.mkdtemp()
        rows = [["0", "100.0", "players", "2:Alpha,3:Beta,4:Gamma" if listed else "2:Alpha,3:Beta"]]
        for name, ident in (("Alpha", "1"), ("Beta", "2")):
            rows.append(["0", str(100.0 + died), "ship", name, ident] + ["0"] * 9 + ["1", "0"])
        gamma = [["0", "101.0", "ship", "Gamma", "3"] + ["0"] * 10,
                 ["0", "101.0", "ship", "Alpha", "1"] + ["0"] * 9 + [wreck, "0"]]
        for who, lines in (("alpha", rows), ("gamma", gamma)):
            with open(os.path.join(d, who + ".log"), "w", encoding="utf-8") as f:
                f.write("".join("\t".join(r) + "\n" for r in lines))
        return d, [{"gamma": {"scores": scores, "players": "x"}}]

    folders = [run(1.0), run(-14.0), run(9.0), run(1.0, listed=False)]
    try:
        assert stock_controls.join_missed(folders[0][0], scene) is None
        assert "outside the join" in stock_controls.join_missed(folders[1][0], scene)
        assert "outside the join" in stock_controls.join_missed(folders[2][0], scene)
        assert "did not get in" in stock_controls.join_missed(folders[3][0], scene)
        assert stock_controls.join_missed(folders[1][0], {"setup": {}}) is None
    finally:
        for d, _ in folders:
            shutil.rmtree(d)

    same = [run(1.0), run(1.0, wreck="1"), run(1.0)]
    other = run(1.0, scores="2:1")
    try:
        for ours, differs in ((same[2], []), (same[1], []),
                              (other, ["scores: original 2:0 | ours 2:1"])):
            runs, names = zip((same[0][1], same[0][0]), (same[1][1], same[1][0]),
                              (ours[1], ours[0]))
            assert stock_controls.newcomer_differs(runs, names, scene) == differs, differs
    finally:
        for d, _ in same + [other]:
            shutil.rmtree(d)


def test_a_later_order_that_fails():
    """An order that fails in the timer's thread, never comes due, or is not read by the
    pilot fails its step: the scene must not pass with "scheduled" when nothing was done."""
    def line(kind, *rest):
        return ["1", "0.0", kind, *rest]

    read = line("orders", "{'do': 'hold', 'act': '7 selfdestruct'}")
    done = line("act", "selfdestruct", "done")

    class Game:
        def __init__(self, fails, lines):
            self.fails, self.lines, self.given = fails, lines, []

        def give(self, what):
            if self.fails:
                raise PermissionError("cannot write orders.cfg")
            self.given.append(what)
            return 7

        def wait(self, found, seconds):
            return None

    unread = "failed: the pilot never answered it"
    for fails, seconds, lines, answer in (
            (False, 0, [read, done], "scheduled"),
            (False, 0, [], unread),
            # the next order replaced it before the pilot looked: an answer to another
            (False, 0, [line("orders", "{'act': '8 selfdestruct'}"), done], unread),
            (False, 0, [done, read], unread),
            (False, 0, [read, line("act", "selfdestruct", "failed")],
             "failed: the pilot said failed"),
            (True, 0, [], "failed: cannot write orders.cfg"),
            (False, 600, [], "failed: the scene ended before it was due")):
        game, step = Game(fails, lines), {"what": "later", "answer": "scheduled"}
        pending = stock_controls.order_later(game, seconds, "selfdestruct")
        if not seconds:
            pending[0].join()
        stock_controls.settle_later([(step, pending)])
        assert step["answer"] == answer, step
        assert game.given == ([] if fails or seconds else ["selfdestruct"])


def test_bots_that_come_in_later_need_no_pilot():
    def broken():
        raise RuntimeError("no bot")
    came = []
    for seconds, join, answer in (
            (0, lambda: came.append(1), "scheduled"),
            (0, broken, "failed: no bot"),
            (600, lambda: came.append(2), "failed: the scene ended before it was due")):
        step = {"what": "later", "answer": "scheduled"}
        pending = stock_controls.join_later(seconds, join)
        if not seconds:
            pending[0].join()
        stock_controls.settle_later([(step, pending)])
        assert step["answer"] == answer, step
    assert came == [1]


def test_an_answer_is_waited_for_reading_each_line_once():
    looked = []

    class Line(list):
        def __getitem__(self, at):
            if at == 2:
                looked.append(self[0])
            return list.__getitem__(self, at)

    class Game:
        def __init__(self):
            self.lines = [Line([n, "0.0", "ship"]) for n in range(50)]

        def wait(self, found, seconds):
            self.lines.append(Line([50, "0.0", "orders", "{'act': '7 selfdestruct'}"]))
            self.lines.append(Line([51, "0.0", "act", "selfdestruct", "done"]))
            return next((f for f in self.lines if found(f)), None)

    assert stock_controls.answered(Game(), 7, "selfdestruct") == "done"
    assert [n for i, n in enumerate(looked) if n not in looked[:i]] == list(range(52))
    assert len([n for n in looked if n < 50]) == 50, "a line of before was read again"


def test_a_scene_that_fails_takes_its_later_orders_back():
    """A step that raises ends the scene from its finally part: an order not yet due must
    not reach a game being closed, and the games close even if settling fails."""
    done = []

    class Game:
        def give(self, what):
            done.append(what)

        def __exit__(self, *exc):   # the order has to be taken back before this
            done.append(("closed", pending[0].finished.is_set()))

    for step in ({"what": "later", "answer": "scheduled"}, {}):    # {} makes settling fail
        game = Game()
        pending = stock_controls.order_later(game, 600, "selfdestruct")
        assert stock_controls.tear_down([(step, pending)], [game], [], []) is None
        assert done == [("closed", True)], (step, done)
        done.clear()


def test_player_name():
    """A menu join takes the name from options.cfg: it has to be there, and be ours."""
    name = stock_controls.stock_lab.with_player_name
    ours = b"Player Name-" + "Beta".encode("utf-16-le") + b"\r\n"
    head = b"[Multiplayer Options]\r\n"
    assert name(head + b"x=1\r\n", "Beta") == head + ours + b"x=1\r\n"
    old = b"Player Name-" + "Ace".encode("utf-16-le") + b"\r\n"
    assert name(head + old + b"x=1\r\n", "Beta") == head + ours + b"x=1\r\n"
    assert name(b"[General Options]\r\n", "Beta").endswith(head + ours)
    box = stock_controls.stock_lab.with_password
    empty = head + b"Password-\0\0\r\nx=1\r\n"
    full = head + b"Password-" + "ab".encode("utf-16-le") + b"\r\nx=1\r\n"
    assert box(empty, "ab") == full
    assert box(full, "") == empty
    assert box(head + b"x=1\r\n", "ab") == full


def test_names():
    """A player the scene names has to be in the lists under that name."""
    scene = scenes.SCENES["shields"][0]
    ace = changed(SHIELDS, lambda s: s.update(players=s["players"].replace("Beta", "Ace")))
    assert stock_controls.invalid(SHIELDS, scene) is None
    assert "Beta never appears" in stock_controls.invalid(ace, scene)


def play(name):
    """A made-up run of a scene in which everything happens that has to."""
    scene, steps = scenes.SCENES[name][0], []
    there = list(scene["players"])
    numbers = dict(NUMBERS)
    # a third player is listed and scored only where the scene grades their score
    if any(e.split()[:2] in (["Gamma", k] for k in ("kills", "deaths", "points"))
           for r in scene["steps"] for e in r["events"]):
        numbers["Gamma"] = 4
    ships = {n: {"gear": {"power": ["100"] * 12}, "hull": 100.0, "shields": [100.0] * 6,
                 "at": [0.0, 0.0, 0.0], "id": 1, "dead": "0"} for n in NUMBERS}
    score = {n: {"kills": 0, "deaths": 0, "points": 0} for n in numbers}
    state, bots = "flying", []
    removed = set()         # out of every list, its own game still on a screen
    for rule in scene["steps"]:
        heard = {n: [] for n in numbers}
        words = rule["do"].split()
        if words[0] == "stall" and f"{words[1]} gone" in rule["events"]:
            removed.add(words[1])
        if words[0] in ("join", "return") and words[1] in numbers:  # others: no screen graded
            there.append(words[1])
            if words[2:] == ["with", "Gamma"] and "Gamma" in numbers:
                there.append("Gamma")
        elif words[0] == "leave" and words[1] not in numbers:
            pass
        elif (words[0] in ("leave", "drop", "close", "kill") or words[:2] == ["host", "boot"]) \
                and words[-1] in numbers:
            there.remove(words[-1])
            numbers[words[-1]] += 1         # the next one to come gets another
        for event in rule["events"]:
            who, *what = event.split()
            if who not in numbers and who != "round":      # a bot of a crowd
                if what[0] == "here":
                    bots.append(who)
                elif who in bots:
                    bots.remove(who)
            elif who == "round":
                state = "round over" if what[0] == "over" else "flying"
            elif what[0] == "hull" and what[1] == "falls":
                ships[who]["hull"] -= 8.0
            elif what[0] == "shield" and what[2] == "falls":
                ships[who]["shields"][int(what[1])] -= 16.0
            elif what[0] in ("kills", "deaths"):
                score[who][what[0]] += int({"rise": "1", "fall": "-1"}.get(what[1], what[1]))
            elif what[0] == "points":
                score[who]["points"] += 1600 if what[1] == "rise" else -1600
            elif what[0] == "hears":
                heard[who].append([what[1], f"from 2: {rule['do']}"])
            elif what == ["new", "ship"]:
                ships[who].update(id=ships[who]["id"] + 1, hull=100.0, shields=[100.0] * 6)
            elif what[0] == "moves":
                ships[who]["at"][1] += 5.0
            elif "=" in what[0]:
                key, _, value = what[0].partition("=")
                if key.startswith("power["):
                    ships[who]["gear"]["power"][int(key[6:-1])] = value
                else:
                    ships[who]["gear"][key] = value
        if words[-3:] == ["fire", "primary", "0"]:   # a game then shows its phasers off
            who = words[0].capitalize() if len(words) == 4 else "Alpha"
            if "phasers" in ships.get(who, {"gear": {}})["gear"]:
                ships[who]["gear"]["phasers"] = "1/0"
        step = {"what": rule["do"], "answer": rule["answer"], "alpha": None, "beta": None}
        for n in there:
            step[n.lower()] = {
                "silent": 0.5, "state": state, "errors": [],
                "map": stock_controls.map_name(scene["setup"]["map"]),
                "messages": copy.deepcopy(heard[n]),
                "players": ",".join(["1:Unknown"] + [f"{numbers[x]}:{x}" for x in there
                                                     if x not in removed]
                                    + [f"{4 + i}:{x}" for i, x in enumerate(sorted(bots))]),
                "scores": " ".join(",".join(f"{numbers[x]}:{score[x][k]}" for x in there)
                                   for k in ("kills", "deaths", "points")),
                "ships": {x: {"gear": " ".join(
                    f"{k}={','.join(v) if k == 'power' else v}"
                    for k, v in s["gear"].items()),
                    "hull": "*" if s["hull"] == 100.0 else f"{s['hull']:.2f}",
                    "shields": ",".join(f"{v:.2f}" for v in s["shields"]),
                    "at": list(s["at"]), "id": str(s["id"]), "dead": s["dead"]}
                    for x, s in ships.items()}}
        if name == "shields" and len(steps) >= 1:       # Alpha is told that they went off
            other = step["alpha"]["ships"]["Beta"]
            other["gear"] = other["gear"].replace("power=100,100", "power=100,-100")
        steps.append(step)
    return steps


def compare(name, original, ours, *more, about=None, said=None, calibrate=False, line=-1,
            world=None, starbase=None, again=None):
    """What the comparison says of these runs. Without more of the original's, two more are
    like the first. Without again, a second run of ours is like the first, to confirm it."""
    runs = [original, ours, *(more or [original, original])]
    with tempfile.TemporaryDirectory() as folder:
        paths = [os.path.join(folder, str(i)) for i in range(len(runs))]
        for i, (path, steps) in enumerate(zip(paths, runs)):
            os.mkdir(path)
            seen = world(i) if world else {}            # what every screen listed
            if seen is not None:
                if any(r["do"] == "join Gamma" for r in scenes.SCENES[name][0]["steps"]):
                    seen = {"views": ("alpha", "beta", "server", "gamma"), **seen}
                test_world_check.run(path, **seen)
                # over the time of those records
                each = test_world_check.SECONDS / max(1, len(steps))
                steps = [{**s, "began": test_world_check.T0 + i * each,
                          "ended": test_world_check.T0 + (i + 1) * each}
                         for i, s in enumerate(steps)]
            if starbase and starbase(i):        # where Alpha's game says the Starbase is
                with open(os.path.join(path, "alpha.tsv"), "w", encoding="utf-8") as f:
                    f.write("1000\tstock:client\tship\t0x3FFFFFFF\tStarbase\t-\t"
                            + "\t".join(str(x) for x in starbase(i)) + "\t0\n")
            with open(os.path.join(path, "steps.json"), "w", encoding="utf-8") as f:
                f.write(json.dumps(steps))
                f.write("\n" * i)       # each run is a recording of its own
            if about:
                with open(os.path.join(path, "run.json"), "w", encoding="utf-8") as f:
                    f.write(json.dumps(about(i)))
        twins = []
        for n, steps in enumerate([ours] if again is None else again):
            twins.append(shutil.copytree(paths[1], os.path.join(folder, f"again{n}")))
            if again is not None:
                with open(os.path.join(twins[-1], "steps.json"), "w", encoding="utf-8") as f:
                    with open(os.path.join(paths[1], "steps.json"), encoding="utf-8") as g:
                        stamps = json.load(g)
                    json.dump([{**s, **{k: t[k] for k in ("began", "ended") if k in t}}
                               for s, t in zip(steps, stamps)], f)
            with open(os.path.join(twins[-1], "steps.json"), "a", encoding="utf-8") as f:
                f.write("\n" * (len(runs) + n))     # a flight of its own, not a copy
        out = io.StringIO()
        # The made-up records hold no moment of a join; test_a_join_that_is_missed_does_not_count
        # is where that is asked for.
        with contextlib.redirect_stdout(out), \
                mock.patch.object(stock_controls, "join_missed", lambda *_: None), \
                mock.patch.object(stock_controls, "newcomer_differs", lambda *_: []):
            verdict = stock_controls.compare(paths[0], paths[1], paths[2:],
                                             None if about else name, calibrate, twins)
        if said is not None:
            said.append(out.getvalue().strip().split("\n")[line])
        return verdict


BASES = ([-300.0, -90.0, -240.0], [50.0, 380.0, 60.0], [-190.0, -130.0, -300.0],
         [-360.0, -110.0, 4.0])


def beside(base, moved=True):
    """A run of starbasecloak with the Starbase there. In the step that puts Alpha beside
    it, Beta's screen still has Alpha on its way."""
    steps = play("starbasecloak")
    at = [a + b for a, b in zip(base, (0.0, -230.0, 0.0))] if moved else [0.0, 0.0, 0.0]
    for i, step in enumerate(steps):
        for side in ("alpha", "beta"):
            if step[side] and "Alpha" in step[side]["ships"]:
                on_the_way = i == 0 and side == "beta"
                step[side]["ships"]["Alpha"]["at"] = [x * 0.6 for x in at] if on_the_way else list(at)
    return steps


def astray(steps, by=None, degrees=0.0, sides=("alpha", "beta"), first=2):
    """The same run with Alpha elsewhere from the Starbase from a step on: moved by so
    much, or swung round it."""
    steps = copy.deepcopy(steps)
    turn = math.radians(degrees)
    base = [a - b for a, b in zip(steps[1]["alpha"]["ships"]["Alpha"]["at"],
                                  (0.0, -230.0, 0.0))]
    for step in steps[first:]:
        for side in sides:
            ship = step[side] and step[side]["ships"].get("Alpha")
            if ship:
                x, y, z = (a - b for a, b in zip(ship["at"], base))
                x, y = (x * math.cos(turn) - y * math.sin(turn),
                        x * math.sin(turn) + y * math.cos(turn))
                ship["at"] = [a + b for a, b in zip(base, (x, y, z))]
                ship["at"] = [a + b for a, b in zip(ship["at"], by or (0.0, 0.0, 0.0))]
    return steps


def starbases(results):
    """Comparisons where the Starbase is elsewhere in every run: (what, got, want)."""
    place = BASES.__getitem__
    there = [beside(place(i)) for i in range(4)]        # ours, then three of the original's
    runs = [there[1], there[0], there[2], there[3]]
    where = lambda i: place((1, 0, 2, 3)[i])
    yield ("a ship beside the Starbase is placed from it",
           compare("starbasecloak", *runs, starbase=where), MATCHED)
    yield ("one that did not get there still shows",
           compare("starbasecloak", runs[0], beside(place(0), moved=False), *runs[2:],
                   starbase=where), DIFFERENT)
    for what, ours in (("40 units further from it", astray(runs[1], by=(0.0, -40.0, 0.0))),
                       ("40 units higher", astray(runs[1], by=(0.0, 0.0, 40.0))),
                       ("20 degrees round it", astray(runs[1], degrees=20.0)),
                       ("elsewhere on the other screen only",
                        astray(runs[1], by=(40.0, 0.0, 0.0), sides=("beta",)))):
        yield (f"beside the Starbase, {what} is still told",
               compare("starbasecloak", runs[0], ours, *runs[2:], starbase=where), DIFFERENT)
    yield ("without a record of the Starbase, on every side, nothing matches",
           compare("starbasecloak", *runs), INCONCLUSIVE)
    yield ("nor without ours", compare("starbasecloak", *runs,
                                       starbase=lambda i: None if i == 1 else where(i)),
           INCONCLUSIVE)


def told(name, about):
    """The last line of the comparison of runs like the made-up one of a scene."""
    said = []
    compare(name, SHIELDS, SHIELDS, about=about, said=said)
    return said[0]


def changed(steps, change, first=0, sides=("alpha", "beta")):
    """A copy of a run with something changed on the screens from a step on."""
    steps = copy.deepcopy(steps)
    for step in steps[first:]:
        for side in sides:
            if step[side]:
                change(step[side])
    return steps


def once(steps, i, change, sides=("alpha", "beta")):
    return changed(steps[:i + 1], change, i, sides) + steps[i + 1:]


def ship(name="Beta", **values):
    return lambda s: s["ships"][name].update(values)


def score(old, new):
    def change(s):
        assert old in s["scores"], s["scores"]
        s["scores"] = s["scores"].replace(old, new)
    return change


def answer(steps, i, text):
    steps = copy.deepcopy(steps)
    steps[i]["answer"] = text
    return steps


def without(steps, i, side):
    steps = copy.deepcopy(steps)
    steps[i][side] = None
    return steps


SHIELDS, DEATHS, TEAMS, LATE = map(play, ("shields", "deaths", "teams", "late"))
KILL = 2                                # the step of DEATHS with the torpedo kill
FULL = ",".join(["100.00"] * 6)
UNHURT = changed(SHIELDS, ship(hull="*", shields=FULL))


def kills(n):
    return changed(DEATHS, score("2:1,3:0 ", f"2:{n},3:0 "), KILL)


def points(n):
    return changed(DEATHS, score("2:1600", f"2:{n}"), KILL)


def hull(*values):
    """SHIELDS with Beta's hull as given after the steps from the first burst on."""
    steps = copy.deepcopy(SHIELDS)
    for step, value in zip(steps[2:], values):
        for side in ("alpha", "beta"):
            step[side]["ships"]["Beta"]["hull"] = str(value)
    return steps


def flips(steps, i):
    """Alpha's ship is somewhere else on the other player's screen."""
    return once(steps, i, ship("Alpha", at=[9.0, 0.0, 0.0]), ("beta",))


def kept_back():
    """SHIELDS when Beta's game told nobody that the shields went off, so they hold."""
    steps = hull(*[100.0] * 8)
    for i, value in enumerate((84, 84, 84, 68, 68, 68, 68, 52), 2):
        for side in ("alpha", "beta"):
            steps[i][side]["ships"]["Beta"].update(
                hull="*", shields=f"100.00,{value:.2f},100.00,100.00,100.00,100.00")
    return changed(steps, lambda s: s["ships"]["Beta"].update(
        gear=s["ships"]["Beta"]["gear"].replace("power=100,-100", "power=100,100")))


def flown(step, gap, silent=0.5):
    """DEATHS with Alpha's ship elsewhere from a step on, and gap behind that for Beta."""
    steps = changed(DEATHS, ship("Alpha", at=[0.0, 50.0, 0.0]), step)
    return once(steps, step, lambda s: (s.update(silent=silent), s["ships"]["Alpha"].update(
        at=[0.0, 50.0 - gap, 0.0])), ("beta",))


KEPT = kept_back()
SPARED = answer(once(DEATHS, KILL, score("3:1", "3:0")), KILL, "never lost")

CASES = [       # name, scene, original, ours, more of the original's, verdict
    # What a reviewer got past the comparison (LAB-07)
    ("both cut after two of ten steps", "shields", SHIELDS[:2], SHIELDS[:2], (),
     NO_COMPARISON),
    ("no damage on either side", "shields", UNHURT, UNHURT, (), INCONCLUSIVE),
    ("no hull damage on ours", "shields", SHIELDS, changed(SHIELDS, ship(hull="*")), (),
     DIFFERENT),
    ("kills 1, 2, 1 against 3", "deaths", kills(1), kills(3), (kills(2), kills(1)),
     DIFFERENT),                    # a value no run of the original showed is a flag
    ("a returning player with another number", "late", LATE,
     changed(LATE, lambda s: s.update(players=s["players"].replace("4:", "3:"))), (),
     DIFFERENT),
    # The run
    ("nothing recorded", "shields", [], [], (), NO_COMPARISON),
    ("a step skipped on ours", "shields", SHIELDS, SHIELDS[:3] + SHIELDS[4:], (),
     NO_COMPARISON),
    ("a step too many", "shields", SHIELDS, SHIELDS + SHIELDS[-1:], (), NO_COMPARISON),
    ("a player missing", "shields", SHIELDS, without(SHIELDS, 4, "beta"), (), NO_COMPARISON),
    ("a player missing in both", "shields", without(SHIELDS, 4, "beta"),
     without(SHIELDS, 4, "beta"), (), NO_COMPARISON),
    ("a player there too early", "late", LATE, LATE[8:9] + LATE[1:], (), NO_COMPARISON),
    ("a pilot failed", "shields", SHIELDS,
     changed(SHIELDS, lambda s: s.update(errors=["boom"]), 5), (), NO_COMPARISON),
    ("an order for no ship", "shields", answer(SHIELDS, 2, "no ship"), SHIELDS, (),
     NO_COMPARISON),
    ("the same in another run of the original", "shields", SHIELDS, SHIELDS,
     (SHIELDS, answer(SHIELDS, 2, "no ship")), NO_COMPARISON),
    ("another run of the original cut", "shields", SHIELDS, SHIELDS, (SHIELDS, SHIELDS[:5]),
     NO_COMPARISON),
    ("a log that was empty", "shields", changed(SHIELDS, lambda s: s.update(state=None)),
     SHIELDS, (), NO_COMPARISON),
    ("a log that stopped", "shields", SHIELDS,
     changed(SHIELDS, lambda s: s.update(silent=30.0), 6), (), NO_COMPARISON),
    ("another map", "shields", SHIELDS, changed(SHIELDS, lambda s: s.update(map="Multi1")),
     (), NO_COMPARISON),
    ("another map on both", "shields",
     *[changed(SHIELDS, lambda s: s.update(map="Multi1"))] * 2, (), NO_COMPARISON),
    ("no map recorded", "shields", SHIELDS, changed(SHIELDS, lambda s: s.update(map=None)),
     (), NO_COMPARISON),
    ("one more run of the original only", "shields", SHIELDS, SHIELDS, (SHIELDS,),
     INCONCLUSIVE),
    # The event
    ("nobody killed on ours", "deaths", DEATHS, SPARED, (), DIFFERENT),
    ("nobody killed on either", "deaths", SPARED, SPARED, (), INCONCLUSIVE),
    ("the other ship hit", "shields", SHIELDS, changed(changed(
        SHIELDS, ship(hull="*")), ship("Alpha", hull="92.00"), 2), (), DIFFERENT),
    ("another shield hit", "shields", SHIELDS, changed(
        SHIELDS, ship(shields="84.00" + FULL[6:]), 5), (), DIFFERENT),
    ("hull up instead of down", "shields", hull(90, 90, 90, 90, 90, 90, 90, 90),
     hull(100, 90, 90, 90, 90, 90, 90, 90), (), DIFFERENT),
    ("no new ship", "deaths", DEATHS, changed(DEATHS, ship(id="1"), KILL), (), DIFFERENT),
    ("somebody hears what is not for him", "teams", TEAMS,
     once(TEAMS, 0, lambda s: s.update(messages=[["45", "from 2: our side"]]), ("beta",)),
     (), DIFFERENT),
    ("a player who does not leave", "late", LATE,
     changed(LATE, lambda s: s.update(players="1:Unknown,2:Alpha,3:Beta"), 10), (),
     DIFFERENT),
    # The number
    ("one kill more on ours", "deaths", DEATHS, kills(2), (), DIFFERENT),
    ("points among the original's", "deaths", points(1585), points(1590),
     (points(1596), points(1615)), MATCHED),
    ("points a little outside", "deaths", points(1585), points(1560),
     (points(1596), points(1615)), MATCHED),
    ("points far outside", "deaths", points(1585), points(1507),
     (points(1596), points(1615)), DIFFERENT),
    ("points in a gap of the original's", "deaths", points(1430), points(1560),
     (points(1461), points(1698)), DIFFERENT),
    ("points the original is unsure of", "deaths", points(1430), points(1430),
     (points(1461), points(1698)), MATCHED),
    ("hull a little lower", "shields", SHIELDS, hull(90.5, 90.5, 90.5, 90.5, 90.5), (),
     MATCHED),
    ("95 percent of hull left against 1", "shields", hull(95, 95, 95, 95, 95, 95, 95, 95),
     hull(1, 1, 1, 1, 1, 1, 1, 1), (), DIFFERENT),
    ("half of the hull damage", "shields", SHIELDS, hull(96, 96, 96, 96, 96, 96, 96, 96), (),
     DIFFERENT),
    ("damage where the original has none", "shields", SHIELDS,
     changed(SHIELDS, ship("Alpha", hull="99.00"), 2), (), DIFFERENT),
    ("a dead ship on ours", "deaths", DEATHS, changed(DEATHS, ship("Alpha", dead="1"), 6), (),
     DIFFERENT),
    ("another place on the other screen", "deaths", DEATHS, flips(DEATHS, KILL), (),
     DIFFERENT),
    ("a place the original is unsure of", "deaths", DEATHS, DEATHS,
     (DEATHS, flips(DEATHS, KILL)), MATCHED),
    ("a place no original agrees on", "deaths", *[flips(DEATHS, KILL)] * 2, (),
     INCONCLUSIVE),
    # What the game leaves to chance: whether others hear that a system went off
    ("shields kept up on ours, two runs like it", "shields", SHIELDS, KEPT,
     (KEPT, KEPT), INCONCLUSIVE),
    ("shields kept up on ours, three runs like it", "shields", KEPT, KEPT,
     (SHIELDS, KEPT, KEPT), MATCHED),
    ("shields kept up on ours, no run like it", "shields", SHIELDS, KEPT, (),
     NO_COMPARISON),
    ("shields kept up, but the hull hit on ours", "shields", KEPT,
     changed(KEPT, ship(hull="92.00"), 2), (), DIFFERENT),
    ("shields down, but no hull hit on ours", "shields", SHIELDS,
     changed(SHIELDS, ship(hull="*"), 2), (KEPT, SHIELDS, SHIELDS), DIFFERENT),
    # Where a ship is that flies
    ("a flying ship a little behind", "deaths", flown(KILL, 0), flown(KILL, 4.5), (), MATCHED),
    ("a flying ship far behind", "deaths", flown(KILL, 0), flown(KILL, 9), (), DIFFERENT),
    ("a flying ship seen a second earlier", "deaths", flown(KILL, 0), flown(KILL, 9, 1.5), (),
     MATCHED),
    ("a setting only one original has", "shields", SHIELDS, SHIELDS,
     (SHIELDS, changed(SHIELDS, ship("Alpha", gear="ammo=1"), sides=("alpha",))),
     MATCHED),
    ("a setting no run of the original has, and they differ", "shields", SHIELDS,
     changed(SHIELDS, ship("Alpha", gear="ammo=2"), sides=("alpha",)),
     (SHIELDS, changed(SHIELDS, ship("Alpha", gear="ammo=1"), sides=("alpha",))),
     DIFFERENT),
    ("a setting one original showed once, and they differ", "shields", SHIELDS,
     changed(SHIELDS, ship("Alpha", gear="ammo=1"), sides=("alpha",)),
     (SHIELDS, changed(SHIELDS, ship("Alpha", gear="ammo=1"), sides=("alpha",))),
     INCONCLUSIVE),
]


# What a reviewer got past the comparison a second time: each must no longer match.
def without_field(steps, field):
    return changed(steps, lambda s: s["ships"]["Beta"].update({field: None}))


def shifted(steps, by=500.0):
    def change(s):
        for x in s["ships"].values():
            x["at"] = [x["at"][0] + by, *x["at"][1:]]
    return changed(steps, change)


def stale(steps, age, dead="0"):
    """Beta's row is this old on both screens from the fourth step on."""
    return changed(steps, lambda s: s["ships"]["Beta"].update(age=age, dead=dead), 3)


ALTERED = [     # name, scene, original, ours, more of the original's, verdict
    *[(f"Beta's {field} missing in all four", "shields", *[without_field(SHIELDS, field)] * 2,
       (without_field(SHIELDS, field),) * 2, INCONCLUSIVE)
      for field in ("hull", "at", "shields", "gear")],
    ("Beta's hull missing on ours only", "shields", SHIELDS, without_field(SHIELDS, "hull"), (),
     INCONCLUSIVE),
    ("Beta's row on ours is old", "shields", SHIELDS, stale(SHIELDS, 30.0), (), INCONCLUSIVE),
    ("an old row in all four", "shields", *[stale(SHIELDS, 30.0)] * 2,
     (stale(SHIELDS, 30.0),) * 2, INCONCLUSIVE),
    ("a row a second old", "shields", SHIELDS, stale(SHIELDS, 1.0), (), MATCHED),
    ("another player's ship as Beta's", "shields", SHIELDS,
     changed(SHIELDS, ship(player="7"), 3), (), INCONCLUSIVE),
    ("both screens of ours 500 units off", "shields", SHIELDS, shifted(SHIELDS), (), DIFFERENT),
    ("both screens of ours 500 units off, after a kill", "deaths", DEATHS, shifted(DEATHS), (),
     DIFFERENT),
    ("all four 500 units off alike", "shields", *[shifted(SHIELDS)] * 2,
     (shifted(SHIELDS),) * 2, MATCHED),
]


def record(**changes):
    """run.json for each of the runs; changes are for ours."""
    name = "shields"
    base = {"scene": scenes.name_of(name, scenes.SCENES[name][0]), "pilot": "p",
            "helper": "h", "other": "client"}
    return lambda i: {**base, "server": "ours" if i == 1 else "stock",
                      **(changes if i == 1 else {})}


def fast(speed=4, halt=30, **of_ours):
    """Every run at speed and in time, with such a longest halt, None for none recorded."""
    halts = {} if halt is None else {"halt ms": {"alpha": 20, "beta": halt}}
    return lambda i: {**record()(i), "speed": speed, "kept up": True, **halts,
                      **(of_ours if i == 1 else {})}


RECORDS = [     # name, run.json, verdict
    ("runs that say what they are", record(), MATCHED),
    ("another pilot", record(pilot="q"), NO_COMPARISON),
    ("a mod on one side", record(mod="x"), NO_COMPARISON),
    ("the same mod on both sides", lambda i: {**record()(i), "mod": "x"}, MATCHED),
    ("another clock helper", record(helper="none"), NO_COMPARISON),
    ("another scene", record(scene="deaths 1 00000000"), NO_COMPARISON),
    ("a scene changed since", lambda i: {**record()(i), "scene": "shields 1 00000000"},
     NO_COMPARISON),
    ("the original twice", record(server="stock"), NO_COMPARISON),
    ("nothing known of ours", lambda i: {} if i == 1 else record()(i), NO_COMPARISON),
    ("another reference build", record(reference_build="other"), NO_COMPARISON),
    ("another client build", record(client_build="other"), NO_COMPARISON),
    ("another slow link", record(link=[50, 90]), NO_COMPARISON),
    ("only the original's packets tapped, with no delay",
     lambda i: {**record()(i), "link": None if i == 1 else [0, 0]}, MATCHED),
    ("and a link that loses packets is another link",
     lambda i: {**record()(i), "link": None if i == 1 else [0, 0, 5.0]}, NO_COMPARISON),
    ("both at speed, in time and within the limit", fast(), MATCHED),
    ("at speed, no halt recorded on either side", fast(halt=None), NO_COMPARISON),
    ("at speed, both halted too long", fast(halt=751), NO_COMPARISON),
    ("at speed, of one game no halt is known",
     fast(**{"halt ms": {"alpha": 20, "beta": None}}), NO_COMPARISON),
    ("but it was there only for a moment",
     fast(**{"halt ms": {"alpha": 20, "beta": None}, "not judged": ["beta"]}), MATCHED),
    ("a speed a little above the scene's", fast(speed=4.5), NO_COMPARISON),
    ("faster than the scene is shown to hold", fast(speed=8), NO_COMPARISON),
    ("only ours halted too long", fast(**{"halt ms": {"alpha": 751}}), NO_COMPARISON),
    ("too long, whatever the run says of itself",
     fast(halt=751, **{"within limit": True}), NO_COMPARISON),
    ("at speed, one too slow",
     lambda i: {**fast()(i), "kept up": i != 1}, NO_COMPARISON),
    ("too slow, whatever is said of the speed", record(**{"kept up": False}), NO_COMPARISON),
    ("at speed, and nothing says whether in time", lambda i: {**record()(i), "speed": 4},
     NO_COMPARISON),
    ("another reference build and a host error",
     record(reference_build="other", host_errors=["boom"]), NO_COMPARISON),
]


def full(taken=(), **changes):
    """run.json of a recording of today, with what is taken away gone from every run."""
    everything = {"records": 3, "client_scripts": "s", "reference_build": "r",
                  "client_build": "c"}

    def about(i):
        said = {**record()(i), **everything, **(changes if i == 1 else {})}
        return {k: v for k, v in said.items() if k not in taken}
    return about


RECORDS += [("another scripts digest", full(client_scripts="t"), NO_COMPARISON),
            ("a recording of today that says it all", full(), MATCHED),
            ("another locale and a window not minimized",
             full(locale="x", minimized=False), MATCHED)]
# What both sides lack agrees perfectly: it has to be there.
RECORDS += [(f"no {key} in any run", full(taken=(key,)), NO_COMPARISON)
            for key in ("scene", "pilot", "helper", "client_scripts", "reference_build",
                        "client_build")]
RECORDS += [("scripts that could not be read in any run",
             lambda i: {**full()(i), "client_scripts": "None"}, NO_COMPARISON)]


def undone(steps, i):
    """A run in which nothing comes of a step: all is as after the step before."""
    steps = copy.deepcopy(steps)
    for side in ("alpha", "beta"):
        if steps[i][side] and i and steps[i - 1][side]:
            steps[i][side] = {**copy.deepcopy(steps[i - 1][side]), "messages": []}
    return steps


class Game:
    """A copy of the game that does nothing but report."""
    clock = 0.0
    crashes, last = lambda self: 0, stock_controls.stock_lab.StockGame.last
    keep_reports = lambda self, path: False         # it writes none

    def __init__(self, role, **orders):
        self.role, self.orders, self.window, self.lines = role, orders, self, []
        self.lost = []
        self.began, self.ended = 0.0, 3.0        # real seconds in the run
        error = "TypeError: not a number (line 7 of RebuildPlayerList)"
        self.say("error", error) if role == "dedi" else self.say("scores", "2:0 2:0 ")

    def say(self, *what):
        self.lines.append(["0", str(Game.clock), *what])

    def __enter__(self):
        return self

    def nothing(self, *_, **__):
        return True
    __exit__ = doing = update = poll = state = nothing

    def act(self, what):
        return "done"


def recorded(speed=1, slow=None):
    """run.json of a run with such games instead of the real ones, and what it did. At a
    speed the games write how many pictures they handed over, slow half of what they should."""
    class Clock:
        time = staticmethod(lambda: Game.clock)

        @staticmethod
        def sleep(seconds):
            Game.clock += seconds
    lab, real, games = stock_controls.stock_lab, stock_controls.time, []
    clock = stock_controls.game_clock
    ticks = clock.now, clock.sleep
    environment = dict(os.environ)

    def make(role, **orders):
        games.append(Game(role, **orders))
        name = orders.get("name", role).lower()
        games[-1].frames = os.path.join(out, name + ".frames")
        with open(games[-1].frames, "w", encoding="ascii") as f:
            f.write("1000\t%d\t0\t80\t1\t1\t16\n" % (32 if name == slow else 64) * 9)
        games[-1].began, games[-1].ended = 0.0, 9.0 / speed     # as long as its lines cover
        return games[-1]
    kept = lab.dedi, lab.client, lab.refuse_port
    with tempfile.TemporaryDirectory() as folder:
        out = os.path.join(folder, "out")
        sys.argv = ["", folder, "--server", "stock", "--scene", "shields", "--out", out]
        if speed != 1:
            helper = os.path.join(folder, "openbc-clock.dll")
            with open(helper, "wb") as f:
                f.write(b"OPENBC_GAME_SPEED OPENBC_NO_DRAW")
            sys.argv += ["--launcher", os.path.join(folder, "openbc-play.exe")]
            os.environ["OPENBC_NO_DRAW"] = "64"
        try:
            clock.SPEED = speed
            stock_controls.time = Clock
            clock.now, clock.sleep = Clock.time, Clock.sleep
            lab.refuse_port = lambda *_: None        # no game, so no port
            lab.dedi = lambda *_, **orders: make("dedi", **orders)
            lab.client = lambda *_, **orders: make("client", **orders)
            with contextlib.redirect_stdout(io.StringIO()):
                stock_controls.main()
        finally:
            stock_controls.time = real
            clock.now, clock.sleep = ticks
            clock.SPEED = 1
            os.environ.clear()
            os.environ.update(environment)
            lab.dedi, lab.client, lab.refuse_port = kept
        steps, about = stock_controls.load(out)
    return [s["what"] for s in steps], about, [g.orders for g in games]


def scene_by_itself(name):
    """(name, what a whole run of it is held to be, the steps that may come to nothing on
    both without the comparison noticing; None for a scene judged by its packets alone)."""
    run, steps = play(name), scenes.SCENES[name][0]["steps"]
    middle = lambda _: (0.0, 0.0, 0.0)      # for the scenes that put a ship beside it
    whole = compare(name, run, run, starbase=middle)
    if not any(r["events"] for r in steps):
        return name, whole, None
    if name in ("contribreturns", "leaveralive", "leaverwreck", "leaverbeam", "leaverseat",
                "leaverseatfree", "twoback", "twobackapart"):
        # by packets too, or by what the shots did; flown before its events named the leave
        return name, whole, None
    # What the screens listed was held together just above and is the same for every step.
    with mock.patch.object(stock_controls.world_check, "against_originals", return_value=[]):
        return name, whole, [
            r["do"] for i, r in enumerate(steps)
            # a cease fire the scene claims nothing of: play() alone turns the phasers off
            if not (r["do"].endswith("fire primary 0") and not r["events"])
            and undone(run, i)[i]["alpha"] != run[i]["alpha"]
            and compare(name, undone(run, i), undone(run, i), world=lambda _: None,
                        starbase=middle) == MATCHED]


def case(at):
    """The verdict on the at-th of CASES and then ALTERED, for a process of the pool."""
    _, scene, original, ours, more, _ = (CASES + ALTERED)[at]
    return compare(scene, original, ours, *more)


def test_tractor_announced():
    """A beam only its holder's screen shows was told to nobody."""
    def check(name, got, want):
        assert got == want, f"{name}: {got!r}, not {want!r}"

    def gear(ship, mode):
        return f"1\t2.0\tgear\t{ship}\ttractor={mode} alert=2\n"
    with tempfile.TemporaryDirectory() as folder:
        def write(name, *rows):
            with open(os.path.join(folder, name + ".log"), "w", encoding="utf-8") as f:
                f.write("".join(rows))

        def said():
            return stock_controls.tractor_announced(folder)
        write("alpha", gear("Alpha", "1/1"))
        check("no other copy to say", said(), None)
        write("beta", gear("Alpha", "1/0"), gear("Beta", "1/0"))
        check("only its holder shows it", said(), "Alpha no")
        write("beta", gear("Alpha", "0/1"), gear("Beta", "1/1"))
        write("server", gear("Beta", "1/1"))
        check("two beams, both told", said(), "Alpha yes, Beta yes")
        write("alpha", gear("Alpha", "1/0"))
        write("beta", gear("Beta", "1/0"))
        write("server")
        check("no beam at all", said(), None)

    step = {"alpha": {"ships": {"Alpha": {"gear": "tractor=1/1 alert=2"},
                                "Beta": {"gear": None}}}}
    check("the beam alone is compared", stock_controls.seen(step, "alpha", "beam"),
          {"Alpha's tractor": "1/1"})


def test_orders_name_one_system():
    """A system's name is one word in an order, with _ for its spaces: a name in two words
    damages nothing, which towhurt 2 was flown with."""
    for name, versions in stock_controls.scenes.SCENES.items():
        for step in versions[-1]["steps"]:
            words = step["do"].split()
            words = words[1:] if words[0] in ("host", "beta", "gamma") else words
            if words[0] == "condition":
                assert len(words) == 4, f"{name}: {step['do']}"


def test_watch_join():
    """Pictures while joining: only those that differ are kept, until the game flies."""
    class Window:
        minimize, shots = True, iter([None, b"menu", b"menu", b"loading", b"space"])

        def bring_up(self):
            pass

        def photograph(self, path):
            data = next(self.shots)
            if data:
                with open(path, "wb") as f:
                    f.write(data)
            return bool(data)

    class Game:
        window, looks = Window(), 0
        process = type("P", (), {"poll": lambda self: None})()
        lines = [["0", "1", "told", "Loading..."]]

        def in_state(self, name):
            assert name == "flying", name
            self.looks += 1
            return self.looks == 5

    with tempfile.TemporaryDirectory() as folder:
        assert stock_controls.watch_join(Game(), folder, "joining", 60)
        with open(os.path.join(folder, "joining.tsv"), encoding="utf-8") as f:
            lines = f.read().splitlines()
        assert [x.split("\t")[0] for x in lines] == \
            ["joining-000.png", "joining-001.png", "joining-002.png"], lines
        assert lines[0].endswith("told Loading...")
        assert len([x for x in os.listdir(folder) if x.endswith(".png")]) == 3


def test_silent_games(results):
    """A game still running and long silent at a scene's end has hung."""
    class Game:
        def __init__(self, role, folder, ended=None):
            self.role, self.folder = role, folder
            self.process = type("P", (), {"poll": lambda s: ended})()

    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "pilot.cfg")
        with open(path, "w", encoding="utf-8"):
            pass
        said = [Game("client", folder), Game("dedi", folder), Game("client2", folder, ended=0)]
        results.append(stock_controls.silent(said) == [])
        os.utime(path, (time.time() - 60, time.time() - 60))
        results.append(stock_controls.silent(said) == ["client"])


def main():
    # A hundred scenes and the cases take minutes in a row
    with ProcessPoolExecutor(4) as together:
        ahead = together.map(case, range(len(CASES) + len(ALTERED)))
        scenes_ahead = together.map(scene_by_itself, scenes.SCENES)
        return checks(ahead, scenes_ahead)


def seats_by_the_menus_button(check):
    """The pilot sets the seats with the host menu's button, so the number told goes with them."""
    with open(os.path.join(os.path.dirname(stock_controls.__file__), "stock_pilot", "Local.py"),
              encoding="latin-1") as f:
        text = f.read().replace("\r\n", "\n")
    text = text[text.index("def Seats("):]
    text = text[:text.index("\n\n\n")]

    def seats(wanted):
        host = types.SimpleNamespace(seats=8)
        host.GetMaxPlayers = lambda: host.seats
        host.SetMaxPlayers = lambda n: setattr(host, "seats", n)
        menu = types.SimpleNamespace(g_iPlayerLimit=8)

        def press(_pane, _event):       # as the original's: round from 2 to 8
            menu.g_iPlayerLimit = 2 if menu.g_iPlayerLimit >= 8 else menu.g_iPlayerLimit + 1
            host.seats = menu.g_iPlayerLimit

        menu.HandlePlayerLimitClicked = press
        space = {}
        exec(text, space)
        space["Seats"](menu, host, wanted)
        return host.seats, menu.g_iPlayerLimit

    check("four seats, and four told", seats(4), (4, 4))
    check("two and eight", (seats(2), seats(8)), ((2, 2), (8, 8)))
    check("more than the menu has: the seats alone", seats(12)[0], 12)


def the_helm_taken_by_hand(check):
    """The pilot's hand and target keys go through the game's own key handlers, which end an order."""
    with open(os.path.join(os.path.dirname(stock_controls.__file__), "stock_pilot", "Local.py"),
              encoding="latin-1") as f:
        text = f.read().replace("\r\n", "\n")
    branch = text[text.index('    elif sWhat == "hand":'):text.index('    elif sWhat == "probe":')]
    keys = text[text.index('    elif sWhat == "cycle":'):text.index('    elif sWhat == "hand":')]
    code = "def Act(pShip, sWhat, lArgs):\n    if 0:\n        pass\n" + keys + branch
    did = []
    event = types.SimpleNamespace()
    event.SetFloat = lambda v: setattr(event, "value", v)
    handlers = types.ModuleType("TacticalInterfaceHandlers")
    handlers.TurnShip = lambda _ship, *down: did.append(("turn",) + down)
    handlers.SetImpulse = lambda _pane, e: did.append(("throttle", e.value))
    handlers.TargetNextEnemy = lambda pane, e: did.append(("enemy", e))
    handlers.TargetTargetsAttacker = lambda pane, e: did.append(("attacker", e))
    space = {"string": types.SimpleNamespace(atof=float), "Silent": object, "Log": lambda *_: None,
             "App": types.SimpleNamespace(TGFloatEvent_Create=lambda: event)}
    exec(code, space)
    sys.modules["TacticalInterfaceHandlers"] = handlers
    try:
        ship = types.SimpleNamespace(GetAI=lambda: None)
        for what, arg in (("hand", "left"), ("hand", "stop"), ("hand", "30"), ("hand", "-22"),
                          ("cycle", "enemy"), ("cycle", "attacker")):
            space["Act"](ship, what, [arg])
    finally:
        del sys.modules["TacticalInterfaceHandlers"]
    check("steering keys and throttle", did[:4], [("turn", 1, 0, 0, 0, 0, 0), ("turn", 0, 0, 0, 0, 0, 0),
                                                  ("throttle", 0.3), ("throttle", -0.22)])
    check("the enemy keys", did[4:], [("enemy", None), ("attacker", None)])


def ships_the_host_adds(check):
    """The pilot presses a mod's own buttons once for every ship, and only where there are any."""
    with open(os.path.join(os.path.dirname(stock_controls.__file__), "stock_pilot", "Local.py"),
              encoding="latin-1") as f:
        text = f.read().replace("\r\n", "\n")
    text = text[text.index("g_bAdded = 0\n"):]
    text = text[:text.index("\n\n\n")]

    def added(mission, menus=()):
        pressed, orders = [], {"team1ships": "5,7", "team2ships": "9"}
        module = types.SimpleNamespace(g_iSpecies=0)
        for name in mission:
            setattr(module, name, lambda name=name: pressed.append((name, module.g_iSpecies)))
        sys.modules["Made.Mission"] = module
        space = {"Order": lambda word, other: orders.get(word, other), "Log": lambda *_: None,
                 "string": types.SimpleNamespace(split=str.split, atoi=int)}
        exec(text, space)
        try:
            for _ in range(2):
                space["Added"](types.SimpleNamespace(__name__="Made.MissionMenus",
                                                     **dict.fromkeys(menus)))
        finally:
            del sys.modules["Made.Mission"]
        return pressed
    check("each ship is added once", added(("AddToTeam1", "AddToTeam2")),
          [("AddToTeam1", 5), ("AddToTeam1", 7), ("AddToTeam2", 9)])
    check("a mode without such buttons", added(()), [])
    check("a mode with a list of its own", added(("AddToTeam1", "AddToTeam2"), ("groupTeam1",)), [])


# scenes with a ship the original game does not have
OF_A_MOD = ("allsides", "allsidesdown", "allsidesfight", "borgbolts", "borground", "breenhit",
            "breendown", "boprearmod", "krenimhit", "krenimdown", "krenimlast", "wavedefense",
            "wavebase", "captainsfight",
            "aideathmatch", "aideathmatchfleet",
            "aideathmatchscreen", "aideathmatchwindow", "wavewhole", "wavetwice",
            "aidmliveone8", "aidmlivetwo8", "aidmlivewindow8", "aidmhits", "aidmplanet",
            "orionborg", "orionbreen",
            "orionbreenklingon", "orionplasma", "orionround",
            "orionbreenborg", "orionfmpa", "orionhellbore", "orionsnare", "orionweb",
            "orionroundfirst", "orionroundfilm", "orionsidesfrags", "orionteamfrags",
            "orionentbird", "orionentnx", "orionentraptor", "orionfest7", "orionfest8",
            "orionfilmalone", "orionfilmkill", "orionteams10",
            "orionaidmalone", "orionaidmadds", "orionaidmcrowd", "orionaidmaddsfilm",
            "orionaidmaddsfirst", "orionwaves", "orionwavesfilm", "orionwavesfirst", "captainduel",
            "orionbanks", "orionbeamslong", "orionbeamsshort", "orionentnxhits",
            "orionaidmduel", "aidmrectangle", "aidmcube",
            "orionbasefires", "orionbasefiresfilm", "orionbasehits", "orionsiege", "orionsiegefilm",
            *(f"orionmap{n:02}" for n in range(1, 37) if n not in (16, 21)))


def checks(verdicts, by_scene):
    results = []

    def check(name, got, want):
        results.append(got == want)
        print("ok  " if got == want else f"FAIL ({got} instead of {want})", name)

    test_games_crashed()
    test_shared_addresses()
    test_switching_that_fails_ends_the_run()
    test_watch_join()
    test_a_join_that_is_missed_does_not_count()
    test_a_later_order_that_fails()
    test_a_scene_that_fails_takes_its_later_orders_back()
    test_an_answer_is_waited_for_reading_each_line_once()
    test_past_ghosts()
    test_ghost_no_number()
    test_a_ship_after_a_restart_is_held_to_its_own_game()
    test_past_returns()
    test_ghost_place()
    test_server_rounds()
    test_no_reading_under_fire_or_of_another_life()
    test_hurt_on_one_side_only_is_another_fight()
    test_another_fight_is_of_one_life_of_runs_that_show_it()
    test_who_is_turned_away()
    test_a_refusal_is_a_run_that_can_be_graded()
    test_runs_are_compared_by_who_all_of_them_had()
    test_captains_behind_a_launcher()
    test_our_server_goes_when_asked()
    test_our_server_is_told_on_its_console()
    test_a_server_that_waits_is_asked_again()
    test_a_server_that_does_not_go_is_killed()
    test_no_list_of_processes_is_no_freeze()
    test_a_refusal_for_another_reason_is_no_proof()
    test_the_round_is_on_only_when_flying()
    test_who_is_killed_is_not_there_until_back()
    test_a_game_is_stopped_whole_or_not_at_all()
    test_early_end()
    test_round_over()
    test_events_some_originals_show()
    for (name, *_, want), got in zip(CASES + ALTERED, verdicts):
        check(name, got, want)
    for name, got, want in starbases(results):
        check(name, got, want)
    helped = record()
    said = told("shields", lambda i: {**helped(i), "host_errors": [] if i == 1 else ["boom"]})
    check("a match says that the original's host was helped", "assisted" in said, True)
    check("and a run that was not says nothing", "assisted" in told("shields", helped), False)
    # Where a scene says so, the original's points may fall in groups
    for step in scenes.SCENES["deaths"][0]["steps"]:
        step["groups"] = ["points"]
    low, high = (points(1440), points(1450)), (points(1680), points(1690))
    said = []
    check("points like a run of one group of the original's",
          compare("deaths", points(1440), points(1685), low[1], *high, said=said), MATCHED)
    check("and the groups are counted", "1680 to 1690 (original 2, ours 1)" in said[0], True)
    check("points between the groups",
          compare("deaths", points(1440), points(1560), low[1], *high), DIFFERENT)
    check("like a run of a group, though the other was seen once",
          compare("deaths", points(1440), points(1445), low[1], high[0]), MATCHED)
    for step in scenes.SCENES["deaths"][0]["steps"]:
        del step["groups"]
    check("and without the scene's word, like one run is like the original",
          compare("deaths", points(1440), points(1685), low[1], *high), MATCHED)
    for name, about, want in RECORDS:
        check(name, compare("shields", SHIELDS, SHIELDS, about=about), want)
    starts = lambda at: lambda i: {**record()(i), "game start ms": {"Host": [at + i]}}
    check("games started apart, each at its own values, are alike",
          compare("shields", SHIELDS, SHIELDS, about=starts(90000)), MATCHED)
    check("and are not held against games started alike",
          compare("shields", SHIELDS, SHIELDS,
                  about=lambda i: starts(90000)(i) if i == 1 else record()(i)), NO_COMPARISON)
    named = lambda i: {**record()(i), "game start ms": {"Host": [60000], "Alpha": [60000]}}
    check("60000 named on purpose is no drawn start",
          compare("shields", SHIELDS, SHIELDS,
                  about=lambda i: named(i) if i == 1 else record()(i)), MATCHED)
    ten = {"machine info": {"system": "Windows-10-x"}}
    check("and leaves Windows 10 silent at alert 0",
          stock_controls.silent_at_alert_0({**ten, **named(0)}), True)
    said = []
    compare("shields", SHIELDS, SHIELDS,
            about=lambda i: {**record()(i), **({"mend_first_switch": True} if i == 1 else {})},
            said=said)
    check("a run with a defect of the original mended is no pair against it",
          "--mend-first-switch" in said[-1], True)
    said = []
    compare("shields", SHIELDS, SHIELDS, about=full(locale="x"), said=said)
    check("what may differ is named", "not the same locale" in said[-1], True)
    said = []
    compare("shields", SHIELDS, SHIELDS, about=record(), said=said)
    check("an older recording without scripts says so",
          "clients' scripts" in said[-1], True)
    for changes, noted in (({"no_draw": "64"}, True), ({}, False)):
        said = []
        compare("shields", SHIELDS, SHIELDS, about=record(**changes), said=said, line=0)
        check("drawn against undrawn is said", said[0].startswith("note: drawn and"), noted)
    lost = test_world_check.spoil("alpha", test_world_check.BETA, 10, 30,
                                  at=(900.0, 15.0, 0.0))
    for name, world, want in (
            ("ours alone saw a ship elsewhere", {1: {"change": lost}}, INCONCLUSIVE),
            ("and so did the original, as long",
             {0: {"change": lost}, 1: {"change": lost}}, MATCHED),
            ("ours has no host to hold hull against",
             {1: {"views": ("alpha", "beta")}}, INCONCLUSIVE),
            ("a run of ours without records of what was seen", {1: None}, INCONCLUSIVE),
            ("nor one of the original", {2: None}, INCONCLUSIVE),
            ("nobody has them", {0: None, 1: None, 2: None, 3: None}, INCONCLUSIVE)):
        check(name, compare("shields", SHIELDS, SHIELDS,
                            world=lambda i, w=world: w.get(i, {})), want)
    check("what was seen takes no difference away",
          compare("shields", SHIELDS, changed(SHIELDS, ship(hull="50.00")),
                  world=lambda i: {"change": lost} if i == 1 else {}), DIFFERENT)
    for name, whole, idle in by_scene:
        # How many systems a mod's ship has is not known here, so no run is held whole
        check(f"{name}: all that has to happen does", whole,
              INCONCLUSIVE if name in OF_A_MOD else MATCHED)
        if idle is not None:
            check(f"{name}: no step may come to nothing on both", idle, [])
    # What a mod's copy lacks is made, and what the original wrote comes along
    with tempfile.TemporaryDirectory() as lab, tempfile.TemporaryDirectory() as out:
        setup = {"folders": ["scripts/Waves/Empty"], "keep": ["scripts/made.pyc", "scripts/not.pyc"]}
        stock_controls.empty_folders(setup, lab)
        check("the empty folders are in every copy",
              [os.path.isdir(os.path.join(lab, copy, "scripts", "Waves", "Empty"))
               for copy in ("client", "client2", "dedi")], [True] * 3)
        with open(os.path.join(lab, "dedi", "scripts", "made.pyc"), "wb") as f:
            f.write(b"made")
        stock_controls.bring_kept(setup, lab, out)
        check("what it wrote is kept", os.listdir(out), ["made.pyc"])
        for name in ("../beside", "scripts/../../beside", os.path.abspath(out), "."):
            for act in (lambda: stock_controls.empty_folders({"folders": [name]}, lab),
                        lambda: stock_controls.bring_kept({"keep": [name]}, lab, out)):
                try:
                    act()
                    said = "done"
                except ValueError:
                    said = "refused"
                check(f"a scene does not lead out of the game: {name}", said, "refused")
        check("and nothing was made there", sorted(os.listdir(lab)), ["client", "client2", "dedi"])
    ships_the_host_adds(check)
    seats_by_the_menus_button(check)
    the_helm_taken_by_hand(check)
    # Both servers are told of the same ships nobody flies: ours by name, the original by number
    with tempfile.TemporaryDirectory() as data:
        for number, name in ((7, "Falke"), (9, "Habicht"), (12, "Turm")):
            os.makedirs(os.path.join(data, "ships", name))
            with open(os.path.join(data, "ships", name, "ship.json"), "w") as f:
                json.dump({"name": name, "species_id": number}, f)
        setup = {"computer_ships": [[9, 9], [7, 12]], "captain_ships": ["Falke"]}
        check("our server's file names the ships", stock_controls.own_settings(setup, data),
              '[server]\ncaptain_ships = ["Falke"]\n[game]\nteam1_ships = ["Habicht", "Habicht"]\n'
              'team2_ships = ["Falke", "Turm"]\n')
        check("the original's pilot has their numbers", stock_controls.computer_ships(setup),
              {"team1ships": "9,9", "team2ships": "7,12"})
        # The pilot reads only the words of its list; one left out is dropped without a word
        with open(os.path.join(os.path.dirname(os.path.abspath(stock_controls.__file__)),
                               "stock_pilot", "Local.py")) as f:
            pilot = f.read()
        listed = set(re.findall(r'"(\w+)"', pilot[pilot.index("WORDS = ("):].split(")")[0]))
        asked = set(re.findall(r'\bOrder\("(\w+)"', pilot)) | set(stock_controls.computer_ships(setup))
        check("the pilot reads every order it asks for", sorted(asked - listed), [])
        with mock.patch.object(stock_controls.stock_hang, "report", side_effect=OSError("gone")):
            check("a stopped game nobody can look into ends no flight",
                  stock_controls.where_it_stands(mock.Mock(), data), None)
        game = mock.Mock(folder=data)
        with open(os.path.join(data, "pilot.cfg"), "w") as f:
            f.write("")
        os.utime(os.path.join(data, "pilot.cfg"), (1, 1))
        with mock.patch.object(stock_controls, "where_it_stands") as look:
            stock_controls.look_when_still("alpha", game, data, threading.Event(), 0.0)
            check("a game that stands still is looked into, but not for ever",
                  look.call_count, stock_controls.LOOKS)
            over = threading.Event()
            over.set()
            stock_controls.look_when_still("alpha", game, data, over, 0.0)
            check("and not after the scene", look.call_count, stock_controls.LOOKS)
        sizes = iter([{"commit": 5, "working": 3}, "no list: 5", {"commit": 7, "working": 4}])
        with mock.patch.object(stock_controls.stock_lab, "job_memory", side_effect=lambda job: next(sizes)):
            sides = {"alpha": mock.Mock(), "beta": mock.Mock()}
            first = stock_controls.memory_of(sides, data)
            stock_controls.memory_of({"alpha": mock.Mock(), "gamma": object()}, data)
        with open(os.path.join(data, "memory.tsv"), encoding="utf-8") as f:
            rows = [line.rstrip("\n").split("\t")[1:] for line in f]
        check("each look at the games' memory is on disk at once", rows,
              [["alpha", "5", "3"], ["beta", "no list: 5"], ["alpha", "7", "4"],
               ["gamma", "no job: object"]])
        check("and the step has it as before", first,
              {"alpha": {"commit": 5, "working": 3}, "beta": "no list: 5"})
        with mock.patch.object(stock_controls.stock_lab, "job_memory", return_value="x"):
            check("a folder that is gone ends no flight",
                  stock_controls.memory_of({"alpha": mock.Mock()}, os.path.join(data, "gone")), {"alpha": "x"})
        # 7 starts 8 starts 9; 10 is the same program in another copy's folder
        family = [(8, 7, "play.exe"), (9, 8, "Game.exe"), (10, 1, "game.exe"), (7, 1, "python.exe")]
        check("a game is found by who started it",
              stock_controls.stock_hang.started_by(family, 7, "game.exe"), [9])
        check("a scene without them says nothing",
              (stock_controls.own_settings({}, data), stock_controls.computer_ships({})), ("", {}))
    # Calibrating, the second run is the original's as well (LAB-04, LAB-11)
    for server, want in (("stock", MATCHED), ("ours", NO_COMPARISON)):
        check(f"calibrating against a run of {server}",
              compare("shields", SHIELDS, SHIELDS, about=record(server=server), calibrate=True),
              want)
    left = [{"alpha": {"players": "2:Alpha,3:Beta", "scores": "2:1,3:1"}},
            {"alpha": {"players": "2:Alpha", "scores": "2:1,3:1"}}]
    check("a score set apart stays apart when its player has gone",
          stock_controls.without(left, 1, "alpha", {"apart": ["Beta"]})["alpha"]["scores"],
          "2:1")
    check("a person can be asked every step of the manual scene",
          [r["do"] for r in scenes.SCENES["manual"][-1]["steps"]
           if r["do"] not in stock_controls.ASK], [])
    # A run whose runner died leaves logs and no records
    died = lambda i: {} if i == 1 else record()(i)
    check("a run that did not finish", compare("shields", SHIELDS, [], about=died), NO_COMPARISON)
    check("and one that wrote no run.json", compare("shields", SHIELDS, SHIELDS, about=died),
          NO_COMPARISON)
    done, about, orders = recorded()
    def screens(own, other):
        return {x: {"silent": 0.5, "ships": {"Alpha": {"at": [0.0, y, 0.0]}}}
                for x, y in (("alpha", own), ("beta", other))}

    for own, other, before, want in ((20.0, 13.0, 0.0, True), (20.0, 12.0, 0.0, False),
                                     (20.0, 17.5, 20.0, True), (20.0, 16.5, 20.0, False)):
        check(f"{own - other} apart, {'under way' if own != before else 'at rest'}",
              stock_controls.together(screens(own, other), screens(before, before), "Alpha"), want)
    check("a run does the steps of its scene", done, [s["what"] for s in SHIELDS])
    check("a run says which scene", scenes.find(about["scene"]), scenes.SCENES["shields"][-1])
    check("and that the host stepped over an error", len(about["host_errors"]), 1)
    check("and its pilot and helper", [len(about["pilot"]), about["helper"]], [12, "none"])
    check("the seed is told as unknown, and a locale", [about["seed"], bool(about["locale"])],
          ["unknown", True])
    with tempfile.TemporaryDirectory() as folder:
        def put(name, data):
            with open(os.path.join(folder, name), "wb") as f:
                f.write(data)
        check("no scripts, no mark", stock_controls.scripts_digest(folder), None)
        put("App.pyc", b"one")
        first = stock_controls.scripts_digest(folder)
        put("Local.py", b"the pilot")
        put("Local.pyc", b"made from it")
        check("the lab's own do not count", stock_controls.scripts_digest(folder), first)
        put("App.pyc", b"two")
        check("a changed script of the game does",
              stock_controls.scripts_digest(folder) == first, False)
    check("each player has the ship and place of the scene",
          [(o.get("name"), o.get("ship"), o.get("at")) for o in orders],
          [(None, None, None), ("Alpha", 7, "0 0 0"), ("Beta", 5, "0 15 0")])
    # A fight at speed counts only if every game is known to have kept up
    with tempfile.TemporaryDirectory() as folder:
        def game(name, lines, real=True):
            with open(os.path.join(folder, name + ".frames"), "w", encoding="ascii") as f:
                f.write("".join("%d\t%d\t0\t80\t1\t1\t%d\n" % x for x in lines))
        loading, good = [(4000, 36, 900), (4000, 160, 500)], (4000, 256, 16)
        game("alpha", loading + [good] * 8)
        game("slow", loading + [(4000, 120, 40)] * 8)
        game("cut", loading)                    # froze as soon as it had loaded
        game("middle", loading + [good] * 3)    # stopped in the middle
        game("still", loading + [good] * 4 + [(4000, 0, 0)] * 4)  # turns, shows nothing
        game("moment", loading)                 # was there no longer than that
        found = stock_controls.rates(folder)
        slow, unjudged, halts = stock_controls.pace(
            {"alpha": 10.5, "slow": 10.0, "cut": 10.0, "middle": 10.0, "still": 10.0,
             "moment": 2.5, "silent": 10.0}, found, 64, 4)
        check("loading is left out; the slowest second and the longest halt are told",
              (found["alpha"]["middle"], found["alpha"]["slowest"], found["alpha"]["halt"]),
              (64.0, 64.0, 16))
        check("too few pictures, or none counted, is not keeping up",
              sorted(slow), ["cut", "middle", "silent", "slow", "still"])
        check("only a game there for a moment goes unjudged", unjudged, ["moment"])
        check("a halt to the end is told, though no picture follows it",
              (halts["cut"], halts["middle"], halts["still"], halts["alpha"]),
              (32000, 20000, 16000, 16))
    # and such a run is recorded to its end
    for late, kept_up in ((None, True), ("beta", False)):
        done, about, _ = recorded(4, late)
        check("a run at speed is recorded, " + ("one game slow" if late else "all in time"),
              (len(done), about.get("speed"), about.get("kept up")), (len(SHIELDS), 4, kept_up))
        check("and it is said to be within its limit", about.get("within limit"), True)
    check("a scene without a limit has no run at speed that counts",
          stock_controls.outside_limit({"scene": "nosuchscene 1 0", "speed": 4, "halt ms": {"a": 1}}),
          "scene 'nosuchscene' has no limit for runs at speed")
    check("at speed 1 there is nothing to keep to",
          stock_controls.outside_limit({"scene": "nosuchscene 1 0", "speed": None}), None)
    # A game or server that does not close must not keep the others open (LAB-10)
    closed = []

    def broken(error):
        def close():
            raise error
        return close
    with contextlib.redirect_stdout(io.StringIO()):
        stopped = stock_controls.close_all([
            broken(IndexError("cut line")), lambda: closed.append(1),
            broken(KeyboardInterrupt()), lambda: closed.append(2)])
    check("all are closed, whatever the others do", closed, [1, 2])
    check("and an interrupt is not lost", type(stopped), KeyboardInterrupt)
    with contextlib.redirect_stdout(io.StringIO()):
        mild = [broken(IndexError("cut line")), broken(OSError("busy"))]
        kinds = [type(stock_controls.close_all(mild)),
                 type(stock_controls.close_all(mild, every=True))]
    check("another failure is given back where it is asked for", kinds,
          [type(None), IndexError])
    kept = Game.__exit__
    closed = []

    def leave(self, *_):
        closed.append(self.role)
        if len(closed) == 1:
            raise IndexError("cut line")
    Game.__exit__ = leave
    try:
        done, about, _ = recorded()
    finally:
        Game.__exit__ = kept
    check("a run whose first game fails to close ends the others", len(closed), 3)
    check("and is still recorded", [len(done), bool(about)], [len(SHIELDS), True])

    with tempfile.TemporaryDirectory() as where:
        def write(path, text):
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="ascii") as f:
                f.write(text)
        lab, third = os.path.join(where, "lab"), os.path.join(where, "third")
        games = [os.path.join(lab, "client"), os.path.join(lab, "client2"),
                 os.path.join(third, "client")]
        for game in games:
            write(os.path.join(game, "stbc.exe"), "program")
            write(os.path.join(game, "scripts", "a.pyc"), "script")
        asked = argparse.Namespace(
            lab=lab, third=None, copy="client", other="client", server="stock",
            scene=next(iter(scenes.SCENES)), launcher=None, own_clock=False, bin=where,
            build=None, link=None, tap=True, minimize=False, manual=False)

        def of(third_lab):
            asked.third = third_lab
            found = stock_controls.facts(asked, where)
            return found["client_build"], found["client_scripts"]
        without, alike = of(None), of(third)
        check("a third lab of the same files is recorded as without one", alike, without)
        write(os.path.join(games[2], "stbc.exe"), "another program")
        check("Gamma's program is noticed", of(third)[0] != without[0], True)
        write(os.path.join(games[2], "scripts", "a.pyc"), "another script")
        check("and its scripts", of(third)[1] != without[1], True)
        check("and neither without a third", of(None), without)
        asked.server = "ours"
        write(os.path.join(where, "openbc-server.exe"), "ours")
        with mock.patch.dict(os.environ, {"OPENBC_MOD": "pebbles-1"}):
            check("a build without a list of scripts runs none", stock_controls.mod_scripts(asked), None)
            write(os.path.join(where, "manifests", "known-scripts.txt"), "")
            check("one with it runs the mod's", stock_controls.mod_scripts(asked), games[1])
            check("and it is written down", stock_controls.facts(asked, where)["scripts"], True)
        check("a stock flight never does", [stock_controls.mod_scripts(asked),
              "scripts" in stock_controls.facts(asked, where)], [None, False])

    test_drop_answers()
    test_spoiled()
    test_telemetry_is_asked_for_by_a_file()
    test_systems()
    test_bot_seat()
    test_known_differences()
    test_nothing_is_excused_between_originals()
    test_tractor_announced()
    test_orders_name_one_system()
    test_bots_that_come_in_later_need_no_pilot()
    results.append(True)

    test_ineligible_repeats()
    test_path_reading()
    test_confirm()
    test_what_stops()
    test_a_stopped_game_is_no_clean_run()
    test_capture()
    test_player_name()
    test_quiet_round()
    test_fine_time()
    test_names()
    test_confirm_readings()
    test_silent_games(results)
    results.append(True)

    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
