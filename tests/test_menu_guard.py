#!/usr/bin/env python3
"""The guard of the players' file for a mod's menu that asks a ship that is gone what it is.

The part is taken out of src/shared/protocol/client_fix.c and run over stand-ins for the
game and for such a menu. The stand-in of the game deletes its ships at a round's end as
the game does: it goes through the list while it takes them out of it, so that from three
ships on the menu is told of one that is there no more. The menu is our own.

The file is Python 1.5; has_key and exec are put into today's words to run it here.
"""
import os
import re
import sys
import types

SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                      "src", "shared", "protocol", "client_fix.c")
MENU = "Multiplayer.Episode.Mission4.Mission4Menus"
SHARED = "Multiplayer.MissionMenusShared"
NAMES = ("Multiplayer", "Multiplayer.Episode", "Multiplayer.Episode.Mission4", MENU, SHARED)


def part(name):
    text = open(SOURCE, encoding="utf-8").read()
    start = text.index("static const char *const %s[] = {" % name)
    end = text.index("\n};", start)
    code = "\n".join(eval(found) for found in           # a C string reads the same
                     re.findall(r'^\s*("(?:[^"\\]|\\.)*"),\s*$', text[start:end], re.M))
    code = re.sub(r"(\w+)\.has_key\(([^()]*)\)", r"(\2 in \1)", code)
    return re.sub(r"exec (\w+) in (\w+)", r"exec(\1, \2)", code)


class Ship:
    def __init__(self, name):
        self.name = name

    def IsTypeOf(self, kind):
        return 1


class Event:
    def __init__(self, ship):
        self.ship = ship

    def GetDestination(self):
        return self.ship


class Game:
    """One player's game: its modules, and the errors that would open the console."""

    def __init__(self, mod):
        for name in NAMES + ("OpenBC_file",):
            sys.modules.pop(name, None)
        for name in ("OpenBC_guard", "OpenBC_note"):
            sys.__dict__.pop(name, None)
        self.notes, self.errors, self.told, self.made = [], [], [], []
        sys.OpenBC_note = self.notes.append
        for name in NAMES:
            if name != MENU:
                sys.modules[name] = types.ModuleType(name)
        sys.modules[SHARED].CreateShip = self.create
        self.mod, self.menu = mod, None

    def create(self, kind):
        self.made.append(kind)
        return "ship %d" % kind

    def joins(self, with_file):
        if with_file:
            exec(part("menus"), {"__name__": "OpenBC_file"})

    def picks_a_ship(self):
        """As the mod does it: the mission is loaded by now, and listens after this."""
        if self.mod and self.menu is None:
            self.menu = sys.modules[MENU] = types.ModuleType(MENU)

            def handler(pObject, pEvent):
                ship = pEvent.GetDestination()
                if ship.IsTypeOf(1):
                    self.told.append(ship.name)
            self.menu.myObjectDestroyedHandler = handler
        return sys.modules[SHARED].CreateShip(7)

    def round_ends(self, ships):
        """As the game does it. What stays is what its walk has passed over."""
        items, left = [Ship("ship %d" % i) for i in range(ships)], ships
        there = list(items)
        for k in range(ships):
            ship = items[k]
            if ship in there:
                there.remove(ship)
                at = items.index(ship)
                items[at:left - 1] = items[at + 1:left]
                left -= 1
            else:
                ship = None
            try:
                sys.modules[MENU].myObjectDestroyedHandler("window", Event(ship))
            except Exception as error:
                self.errors.append(str(error))
        return [ship.name for ship in there]


def test_without_the_file_the_menu_fails_from_three_ships_on():
    for ships, errors in ((1, 0), (2, 0), (3, 1), (4, 1), (5, 2), (8, 3)):
        game = Game(True)
        game.joins(False)
        game.picks_a_ship()
        game.round_ends(ships)
        assert len(game.errors) == errors, (ships, game.errors)


def test_with_it_nothing_fails_and_the_menu_hears_the_same():
    for ships in range(1, 17):
        bare, guarded = Game(True), None
        bare.picks_a_ship()
        stayed = bare.round_ends(ships)
        guarded = Game(True)
        guarded.joins(True)
        assert guarded.picks_a_ship() == "ship 7" and guarded.made == [7]
        assert guarded.round_ends(ships) == stayed
        assert guarded.told == bare.told and len(bare.told) > 0
        assert not guarded.errors and not guarded.notes, guarded.errors + guarded.notes


def test_it_is_put_on_once():
    game = Game(True)
    game.joins(True)
    game.picks_a_ship()
    first, made = game.menu.myObjectDestroyedHandler, sys.modules[SHARED].CreateShip
    game.picks_a_ship()
    game.joins(True)                    # the file once more, as a newer one is taken
    game.picks_a_ship()
    assert game.menu.myObjectDestroyedHandler is first
    assert sys.modules[SHARED].CreateShip is made and game.made == [7, 7, 7]


def test_other_faults_of_the_menu_are_not_hidden():
    game = Game(True)
    game.joins(True)
    game.picks_a_ship()
    try:
        game.menu.myObjectDestroyedHandler("window", Event("no ship at all"))
    except AttributeError:
        return
    assert 0, "the menu's own fault was swallowed"


def test_without_the_mod_a_ship_is_made_as_ever():
    game = Game(False)
    game.joins(True)
    assert game.picks_a_ship() == "ship 7"
    assert not game.notes and MENU not in sys.modules


def test_a_menu_without_such_a_handler_is_left_alone():
    game = Game(False)
    game.joins(True)
    menu = sys.modules[MENU] = types.ModuleType(MENU)
    before = dict(menu.__dict__)
    assert game.picks_a_ship() == "ship 7"
    assert menu.__dict__ == before and not game.notes


def main():
    found = [(name, call) for name, call in sorted(globals().items())
             if name.startswith("test_") and callable(call)]
    passed = 0
    for name, call in found:
        try:
            call()
            passed += 1
        except Exception as error:
            print("  %s: %s: %s" % (name, type(error).__name__, error))
    print("%d/%d passed" % (passed, len(found)))
    return 0 if passed == len(found) else 1


if __name__ == "__main__":
    sys.exit(main())
