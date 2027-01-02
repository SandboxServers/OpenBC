#!/usr/bin/env python3
"""The part of the players' file against a torpedo's light that outlives it on a ship.

The part is taken out of src/shared/protocol/client_fix.c and run over a stand-in for the
game. In it, as in the game, a ship's parts keep their own list of lights; the list is made
anew when a light is put on or taken off by the torpedo, and before a region marked as
changed is drawn. A torpedo that ends finds its ships in its own region only.

The file is Python 1.5; has_key and exec are put into today's words to run it here.
"""
import os
import sys
import types

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_menu_guard import part                                            # noqa: E402

SHARED = "Multiplayer.MissionShared"
FRAME = 0.05


class Light:
    def __init__(self, region=None):
        self.region, self.gone = region, False

    def UnilluminateEntireSet(self):
        if self in self.region.scene:
            self.region.scene.remove(self)
        self.region.changed = True


class Ship:
    def __init__(self, ident):
        self.ident, self.lit, self.kept = ident, [], []

    def GetObjID(self):
        return self.ident


class Region:
    def __init__(self):
        self.ships, self.scene, self.lights, self.changed = [], [], {}, True

    def GetLight(self, name):
        return self.lights.get(name)

    def CreateAmbientLight(self, r, g, b, dimmer, name):
        assert (r, g, b, dimmer) == (0.0, 0.0, 0.0, 0.0) and name not in self.lights
        self.lights[name] = Light(self)
        self.scene.append(self.lights[name])
        self.changed = True


class Thing:
    """An event or a timer: it keeps what it is told."""
    def __init__(self):
        self.told = {}

    def __getattr__(self, name):
        return lambda value: self.told.__setitem__(name, value)


class Event:
    def __init__(self, ship):
        self.ship = ship

    def GetDestination(self):
        return self.ship


class Game:
    def __init__(self, with_file, multiplayer=True, loads=1):
        self.now, self.timers, self.fired, self.notes = 100.0, [], 0, []
        self.handlers, self.broadcast = {}, {}
        self.here, self.there = Region(), Region()
        self.rendered, self.torpedoes, self.entered = self.here, [], []
        self.regions = (self.here, self.there)
        top = types.SimpleNamespace(AddPythonFuncHandlerForInstance=self.handlers.__setitem__)
        manager = types.SimpleNamespace(
            AddBroadcastPythonFuncHandler=lambda kind, to, name:
                self.broadcast.setdefault(kind, []).append(name))
        app = types.ModuleType("App")
        app.ET_ENTERED_SET = 1
        app.g_kUtopiaModule = types.SimpleNamespace(
            GetRealTime=lambda: self.now, IsMultiplayer=lambda: multiplayer)
        app.UtopiaModule_GetNextEventType = lambda: 77
        app.TGEvent_Create = app.TGTimer_Create = Thing
        app.TopWindow_GetTopWindow = lambda: top
        app.g_kRealtimeTimerManager = types.SimpleNamespace(AddTimer=self.timers.append)
        app.g_kSetManager = types.SimpleNamespace(GetAllSets=lambda: self.regions)
        app.ShipClass_Cast = lambda what: what if isinstance(what, Ship) else None
        app.g_kEventManager = manager
        shared = types.ModuleType(SHARED)
        shared.App = app
        sys.modules.update({"App": app, SHARED: shared,
                            "Multiplayer": types.ModuleType("Multiplayer")})
        sys.OpenBC_note = self.notes.append
        self.shared = shared
        for _ in range(loads if with_file else 0):
            exec(part("light"), {"__name__": "OpenBC_file"})

    def call(self, name, event):
        getattr(self.shared, name.rsplit(".", 1)[1])(None, event)

    def enter(self, ship, region):
        for other in (self.here, self.there):
            if ship in other.ships:
                other.ships.remove(ship)
        region.ships.append(ship)
        region.changed = True
        self.entered.append(ship)

    def fire(self, ship, region, life=60.0):
        light = Light()
        ship.lit.append(light)
        ship.kept = list(ship.lit)
        self.torpedoes.append([self.now + life, ship, region, light])

    def frame(self):
        """Timers, events, the regions, the draw: the game's order."""
        self.now += FRAME
        due = [t for t in self.timers if t.told["SetTimerStart"] <= self.now]
        for timer in due:
            self.timers.remove(timer)
            assert timer.told["SetDuration"] == 0.0 == timer.told["SetDelay"]
            self.fired += 1
            self.call(self.handlers[timer.told["SetEvent"].told["SetEventType"]], None)
        for ship in self.entered:
            for name in self.broadcast.get(1, []):
                self.call(name, Event(ship))
        self.entered = []
        for torpedo in [t for t in self.torpedoes if t[0] <= self.now]:
            self.torpedoes.remove(torpedo)
            _, ship, region, light = torpedo
            light.gone = True
            ship.lit.remove(light)                  # the light lets go of the ship
            if ship in region.ships:
                ship.kept = list(ship.lit)          # only then is its list made anew
        if self.rendered.changed:
            for ship in self.rendered.ships:
                ship.kept = list(ship.lit)
            self.rendered.changed = False
        for ship in self.rendered.ships:
            assert not [light for light in ship.kept if light.gone], "R6025"

    def flies(self, seconds):
        for _ in range(int(seconds / FRAME)):
            self.frame()


def leaves_after_a_shot(game):
    ship = Ship(1)
    game.enter(ship, game.here)
    game.flies(5)
    game.fire(ship, game.here)
    game.flies(1)
    game.enter(ship, game.there)
    game.rendered = game.there
    game.flies(80)


def test_without_the_file_the_game_closes():
    game = Game(False)
    try:
        leaves_after_a_shot(game)
    except AssertionError as error:
        assert str(error) == "R6025"
        assert abs(game.now - 165.0) < 0.2, game.now        # sixty seconds after the shot
        return
    raise AssertionError("nothing happened")


def test_with_it_the_game_goes_on():
    game = Game(True)
    leaves_after_a_shot(game)
    assert not game.notes and not game.there.scene          # our light shines on nothing
    assert not game.timers                                  # and the marking has ended


def test_once_a_frame_and_not_more():
    game = Game(True, loads=3)
    assert len(game.broadcast[1]) == 1
    ship = Ship(1)
    game.enter(ship, game.here)
    game.flies(5)
    assert game.fired == 0                                  # a new ship is no change
    for region in (game.there, game.here, game.there):
        game.enter(ship, region)
        game.flies(3)
        assert len(game.timers) == 1
    game.flies(80)
    assert abs(game.fired - (6 + 65) / FRAME) < 5, game.fired


def test_somebody_else_leaves_and_comes_to_where_i_look():
    game = Game(True)
    other = Ship(2)
    game.rendered = game.there
    game.enter(other, game.here)
    game.flies(5)
    game.fire(other, game.here)
    game.enter(other, game.there)
    game.flies(80)
    assert not game.notes


def test_a_torpedo_that_ends_in_the_frame_of_the_change():
    game = Game(True)
    ship = Ship(1)
    game.enter(ship, game.here)
    game.flies(5)
    game.fire(ship, game.here, life=FRAME)
    game.enter(ship, game.there)
    game.rendered = game.there
    game.there.changed = False              # drawn since the ship came, before its event
    game.flies(1)
    assert not game.notes


def test_a_change_just_after_the_marking_has_ended():
    game = Game(True)
    first, second = Ship(1), Ship(2)
    game.enter(first, game.here)
    game.enter(second, game.here)
    game.flies(5)
    game.enter(first, game.there)
    while game.timers or not game.fired:
        game.frame()
    game.flies(1)
    game.fire(second, game.here)
    game.enter(second, game.there)
    game.rendered = game.there
    game.flies(80)
    assert not game.notes


def test_a_region_first_looked_at_long_after():
    game = Game(True)
    other = Ship(2)
    game.enter(other, game.here)
    game.flies(5)
    game.fire(other, game.here)
    game.enter(other, game.there)
    game.there.changed = False              # drawn once, say, and then looked away from
    game.flies(200)
    game.rendered = game.there
    game.flies(1)


def test_not_in_the_single_player_game():
    game = Game(True, multiplayer=False)
    ship = Ship(1)
    for region in (game.here, game.there, game.here):
        game.enter(ship, region)
        game.flies(1)
    assert game.fired == 0


def test_a_missing_region_or_an_error_stops_nothing():
    game = Game(True)
    ship = Ship(1)
    game.enter(ship, game.here)
    game.flies(1)
    game.enter(ship, game.there)
    game.regions = (types.SimpleNamespace(),)               # knows no lights
    game.flies(1)
    assert game.notes == ["light"] and not game.timers


if __name__ == "__main__":
    tests = [(name, what) for name, what in sorted(globals().items())
             if name.startswith("test_") and callable(what)]
    passed = 0
    for name, what in tests:
        try:
            what()
            passed += 1
        except Exception as error:                                       # noqa: BLE001
            print(name, "FAILED:", repr(error))
    print("%d/%d passed" % (passed, len(tests)))
    sys.exit(passed != len(tests))
