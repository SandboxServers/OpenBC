#!/usr/bin/env python3
"""A join is not the client's word: the runs that flew while our server had turned the
ship down, and a removal that has to be the right player's."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import stock_controls                                       # noqa: E402
from stock_join import ROOT, as_expected, class_name, joined, proof  # noqa: E402
from stock_join import rejoin_limit                         # noqa: E402

CONNECT = "[INFO ] [net] Player connected from 127.0.0.1:1 -> slot 1 (1/8), connect key 1\n"
UP = "[INFO ] [game] slot=1 ship initialized: Nova (species=3, hull=6000, repair_obj=0x1)\n"
DOWN = "[WARN ] [cheat] slot=1 ship created with systems a Nova has not, rejecting\n"
WRONG = "[INFO ] [handshake] slot=1 refused: wrong file scripts/ships/Akira.pyc\n"


def run(server, **changes):
    return dict(dict(server=server, flew=True, missing=[], proof="ship accepted",
                     seen="seen by another"), **changes)


def test_the_servers_word():
    assert proof(CONNECT + UP) == "ship accepted"
    assert proof(CONNECT + DOWN) == "ship rejected"             # flew, and was turned down
    assert proof(CONNECT + UP + DOWN) == "ship rejected"
    assert proof(CONNECT) == "connected"
    assert proof("") == "never connected"                       # proves nothing of a gate
    assert proof(CONNECT + WRONG) == "refused: wrong file scripts/ships/Akira.pyc"
    assert proof(CONNECT + UP.replace("species=3", "species=29")) == "another ship than taken"
    assert proof(CONNECT + UP, spawns=2) == "connected"         # back, and no second ship
    assert proof(CONNECT + UP + UP, spawns=2) == "ship accepted"
    # a player who comes back may sit elsewhere; the witness's lines are not the player's
    second = lambda text: text.replace("slot=1", "slot=2").replace("-> slot 1", "-> slot 2")
    assert proof(CONNECT + UP + second(CONNECT) + second(UP), spawns=2) == "ship accepted"
    assert proof(CONNECT + UP + second(CONNECT) + second(DOWN), spawns=2) == "ship rejected"
    witness = second(CONNECT) + "[INFO ] [net] slot=2 player name: Witness\n"
    assert proof(CONNECT + UP + witness + second(DOWN)) == "ship accepted"
    assert proof(CONNECT + DOWN + witness + second(UP)) == "ship rejected"


def test_joined():
    assert joined(run("ours")) and joined(run("stock"))
    assert not joined(run("ours", proof="ship rejected"))
    assert not joined(run("stock", seen="not seen by another"))
    assert not joined(run("ours", flew=False))


def test_the_ship_by_name():
    data = os.path.join(ROOT, "data", "vanilla-1.1")
    assert class_name(data, 3) == "Galaxy" and class_name(data, 9999) is None
    assert proof(CONNECT + UP, name="Nova") == "ship accepted"
    assert proof(CONNECT + UP, name="Freighter") == "another ship than taken"


def test_a_refusal_needs_the_gate():
    def refused(said, flew=False):
        return as_expected(run("ours", expect="refused", flew=flew, proof=said))
    assert refused("refused: wrong file scripts/ships/Akira.pyc")
    assert not refused("never connected") and not refused("connected")
    assert not refused("refused: wrong file x", flew=True)


def test_the_right_player_left():
    said = ["network status 4, boot reason 4, host 1"]
    ask = stock_controls.booted_answer
    assert ask("done", "1:Unknown,2:Alpha", said) == "booted"
    assert ask("no player", "1:Unknown,2:Alpha", said) == "not booted"
    assert ask("done", "1:Unknown,3:Beta", said) == "not booted"      # the wrong one left
    assert ask("done", "1:Unknown,2:Alpha", []) == "not booted"       # it was told nothing
    assert ask("done", None, said) == "not booted"


def test_a_delayed_rejoin_has_its_delay_on_top():
    assert rejoin_limit("start", 90, 120) == 210     # or a wait over the limit never passes
    assert rejoin_limit("in", 90, 120) == 90 == rejoin_limit("start", 90, 0)


def test_a_wrong_password_is_kept_out():
    asked = {"expect": "kept out", "flew": False, "reached": ["menu", "found", "start"],
             "crashes": []}
    assert as_expected(asked)
    assert not as_expected({**asked, "reached": ["menu"]})      # it never asked
    assert not as_expected({**asked, "flew": True})
    assert not as_expected({**asked, "crashes": ["dump"]})


if __name__ == "__main__":
    test_the_servers_word()
    test_joined()
    test_the_ship_by_name()
    test_a_refusal_needs_the_gate()
    test_the_right_player_left()
    test_a_delayed_rejoin_has_its_delay_on_top()
    test_a_wrong_password_is_kept_out()
    print("7/7 passed")
