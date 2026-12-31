#!/usr/bin/env python3
"""The docking of the players' file, step by step with things missing.

The file's scripts are taken out of src/shared/protocol/client_fix.c and run over
stand-ins for the game's own steps, which fail where the game's fail. A script error
stops a game in a window, so no step may raise, and what the docking takes (the
controls, the camera) has to be given back, and once.

The file is Python 1.5; has_key and apply are put into today's words to run it here.
"""
import os
import re
import sys
import types

SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                      "src", "shared", "protocol", "client_fix.c")


def snippet(name):
    text = open(SOURCE, encoding="utf-8").read()
    start = text.index('"%s = \\"\\"\\""' % name)
    end = text.index('"\\"\\"\\"",', start + 5)
    lines = [eval(found) for found in                       # a C string reads the same
             re.findall(r'^\s*("(?:[^"\\]|\\.)*"),\s*$', text[start:end], re.M)][1:]
    code = "\n".join(lines)
    return re.sub(r"(\w+)\.has_key\(([^()]*(?:\([^()]*\))?)\)", r"(\2 in \1)", code)


class Ship:
    def __init__(self, world, ident):
        self.world, self.ident, self.scale, self.dying, self.collides = world, ident, 1.0, 0, 1
        self.here = world.sets["Starbase12"]

    def GetObjID(self):
        return self.ident

    def GetContainingSet(self):
        return self.here

    def IsDying(self):
        return self.dying

    def SetScale(self, scale):
        self.scale = scale

    def EnableCollisionsWith(self, other, on):
        self.collides = on

    def RemoveVisibleDamage(self):
        pass

    def GetSensorSubsystem(self):
        return None


class Set:
    def __init__(self, name):
        self.name, self.objects, self.cameras = name, {}, []

    def GetName(self):
        return self.name

    def GetObject(self, name):
        return self.objects.get(name)

    def GetCamera(self, name):
        return name in self.cameras

    def DeleteCameraFromSet(self, name):
        self.cameras.remove(name)


class World:
    """One game: a station, a player's ship, and what a docking takes."""

    def __init__(self):
        self.sets = {"Starbase12": Set("Starbase12")}
        self.sets["Starbase12"].objects["Starbase 12"] = object()
        self.ship = self.player = Ship(self, 7)
        self.cutscene = 0               # 1 while the game has the controls
        self.ended = 0                  # times it was given back
        self.rendered = "Starbase12"
        self.timers = []
        self.notes = []
        self.ran = []
        self.app = self.make_app()
        self.mission_lib = types.SimpleNamespace(
            GetPlayer=lambda: self.player, EndCutscene=self.end,
            GetMission=lambda: types.SimpleNamespace(RemoveHandlerForInstance=lambda *a: None),
            CreateTimer=self.timer)
        sys.OpenBC_note = self.notes.append
        sys.OpenBC_docking = None
        sys.OpenBC_dockTimer = None

    def make_app(self):
        world = self

        class Manager:
            GetSet = staticmethod(lambda name: world.sets.get(name))
            GetRenderedSet = staticmethod(lambda: world.sets.get(world.rendered)
                                          or Set(world.rendered))

            @staticmethod
            def MakeRenderedSet(name):
                world.rendered = name

        return types.SimpleNamespace(
            g_kSetManager=Manager,
            g_kRealtimeTimerManager=types.SimpleNamespace(
                DeleteTimer=lambda ident: world.timers.remove(ident)),
            g_kUtopiaModule=types.SimpleNamespace(GetRealTime=lambda: 10.0),
            UtopiaModule_GetNextEventType=lambda: 1234,
            ShipClass_Cast=lambda thing: thing,
            ShipClass_GetObject=lambda where, name: where.GetObject(name) if where else None,
            TGObject_GetTGObjectPtr=lambda ident: (
                world.ship if world.ship and world.ship.ident == ident else None),
            ObjectClass_GetObjectByID=lambda where, ident: None)

    def timer(self, *args):
        self.timers.append(len(self.ran) + 100)
        return types.SimpleNamespace(GetObjID=lambda: self.timers[-1])

    def start(self):
        self.cutscene = 1

    def end(self, action=None):
        self.ended += self.cutscene
        self.cutscene = 0

    # the game's own steps, failing where they fail

    def game_steps(self):
        def cutscene(ship, station):
            where = ship.GetContainingSet()
            if not self.app.ShipClass_GetObject(where, station):
                return
            self.start()
            if "DockingCam" in where.cameras:
                raise KeyError("camera already there")
            where.cameras.append("DockingCam")
            ship.SetScale(0.5)
            space["g_dRestoreScaleDict"][ship.GetObjID()] = 1.0
            ship.EnableCollisionsWith(None, 0)

        def positions(ship, station):
            ship.GetContainingSet().GetName()

        def stop(ship):
            ship.GetObjID()

        def prepare(ship, station, fade):
            ship.GetContainingSet().GetName()

        def finished(ship, station, bridge, tactical):
            space["g_dRestoreScaleDict"].pop(ship.GetObjID(), None)
            ship.SetScale(1.0)
            ship.EnableCollisionsWith(None, 1)
            self.end()
            where = ship.GetContainingSet()
            if where:
                if "DockingCam" not in where.cameras:
                    raise KeyError("camera ended twice")
                where.DeleteCameraFromSet("DockingCam")

        space = {"App": self.app, "MissionLib": self.mission_lib, "__name__": "dock",
                 "OpenBC_Here": lambda: 1, "g_kRestoreTranslateDict": {},
                 "g_dRestoreScaleDict": {}, "SetupCutscene": cutscene,
                 "SetupDockPositions": positions, "StopShip": stop,
                 "PrepareUndock": prepare, "FinishedUndocking": finished}
        return space


STEPS = ("SetupCutscene", "SetupDockPositions", "StopShip", "PrepareUndock",
         "FinishedUndocking")


def arguments(step, ship):
    return {"SetupCutscene": (ship, "Starbase 12"), "SetupDockPositions": (ship, "Starbase 12"),
            "StopShip": (ship,), "PrepareUndock": (ship, "Starbase 12", 0),
            "FinishedUndocking": (ship, "Starbase 12", 0, 1)}[step]


def station_gone(world):
    world.sets["Starbase12"].objects.clear()


def camera_gone(world):
    del world.sets["Starbase12"].cameras[:]


def out_of_set(world):
    world.ship.here = None


def set_gone(world):
    world.ship.here = None
    del world.sets["Starbase12"]


def ship_dying(world):
    world.ship.dying = 1


def ship_new(world):
    world.ship = world.player = Ship(world, 8) if "Starbase12" in world.sets else None


def player_gone(world):
    world.player = None


def nothing(world):
    pass


MISSING = (nothing, station_gone, camera_gone, out_of_set, set_gone, ship_dying, ship_new,
           player_gone)


def run(before, spoil, tick):
    """A docking in which something goes missing before a step. The game's steps run on
    with the ship they were given, as its AI does; the watch ticks between, or never."""
    world = World()
    space = world.game_steps()
    exec(snippet("_sUndock"), space)
    ship = world.ship
    for step in STEPS:
        if step == before:
            spoil(world)
        space[step](*arguments(step, ship))
        world.ran.append(step)
        if tick and step != STEPS[-1]:
            space["OpenBC_Watch"](None, None)
    if tick:
        space["OpenBC_Watch"](None, None)
    return world


def test_every_step_with_each_thing_missing():
    for before in STEPS:
        for spoil in MISSING:
            for tick in (1, 0):
                case = "%s before %s, watch %s" % (spoil.__name__, before, bool(tick))
                world = run(before, spoil, tick)
                assert not world.cutscene, case + ": the controls were not given back"
                assert world.ended <= 1, case + ": given back twice"
                assert not world.timers, case + ": the watch still runs"
                left = world.sets.get("Starbase12")
                assert not left or not left.cameras, case + ": the camera stayed"


def test_a_whole_docking():
    world = run(None, nothing, 1)
    assert world.ended == 1 and not world.notes and world.ship.scale == 1.0
    assert world.ship.collides == 1


def test_lost_on_the_way_gives_the_ship_back_its_size_at_once():
    world = World()
    space = world.game_steps()
    exec(snippet("_sUndock"), space)
    space["SetupCutscene"](world.ship, "Starbase 12")
    world.rendered = "FedOutpostSet_Graff"
    world.ship.dying = 1
    space["OpenBC_Watch"](None, None)
    assert world.ended == 1 and world.ship.scale == 1.0 and world.rendered == "Starbase12"
    space["FinishedUndocking"](world.ship, "Starbase 12", 0, 1)     # flight DK33
    assert world.ended == 1 and not world.notes


def test_docking_again_before_the_first_is_over():
    world = World()
    space = world.game_steps()
    exec(snippet("_sUndock"), space)
    space["SetupCutscene"](world.ship, "Starbase 12")
    space["SetupCutscene"](world.ship, "Starbase 12")
    space["FinishedUndocking"](world.ship, "Starbase 12", 0, 1)
    assert not world.cutscene and not world.notes and not world.sets["Starbase12"].cameras


def test_a_camera_left_over_from_before():
    world = World()
    space = world.game_steps()
    exec(snippet("_sUndock"), space)
    world.sets["Starbase12"].cameras.append("DockingCam")
    space["SetupCutscene"](world.ship, "Starbase 12")
    space["FinishedUndocking"](world.ship, "Starbase 12", 0, 1)
    assert world.ended == 1 and not world.notes


def test_the_way_out_does_not_touch_a_station_that_is_gone():
    world = World()
    touched = []

    class Gone:
        def GetContainingSet(self):
            touched.append(1)
            raise AttributeError("gone")

    space = {"App": world.app, "OpenBC_Here": lambda: 1,
             "SetupExitPositions": lambda ship, station: station.GetContainingSet(),
             "Undocked": lambda ship, station: ship.GetContainingSet().GetName()}
    exec(snippet("_sExit"), space)
    station_gone(world)
    space["SetupExitPositions"](world.ship, Gone())
    out_of_set(world)
    space["Undocked"](world.ship, "Starbase 12")
    assert not touched


def test_reload_and_greeting_bear_what_is_gone():
    world = World()

    def strict(*args):
        raise AssertionError("the game's own check")

    space = {"App": world.app, "MissionLib": world.mission_lib, "OpenBC_Here": lambda: 1,
             "ReloadShip": strict}
    exec(snippet("_sReload"), space)
    for spoil in (nothing, ship_new, player_gone):
        world = World()
        space.update(App=world.app, MissionLib=world.mission_lib)
        spoil(world)
        assert space["ReloadShip"](None, 7) == 0, spoil.__name__
    space = {"App": world.app, "OpenBC_Here": lambda: 1, "SayGreeting": strict,
             "SetupEventHandlers": lambda: None, "RemoveEventHandlers": lambda: None}
    exec(snippet("_sRoom"), space)
    assert space["SayGreeting"](None) == 0


def main():
    found = [value for name, value in sorted(globals().items()) if name.startswith("test_")]
    passed = 0
    for test in found:
        try:
            test()
            passed += 1
        except Exception as error:
            print(test.__name__, "FAILED:", repr(error))
    print("%d/%d passed" % (passed, len(found)))
    return 0 if passed == len(found) else 1


if __name__ == "__main__":
    sys.exit(main())
