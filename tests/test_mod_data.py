#!/usr/bin/env python3
"""tools/mod_data.py on two tiny made-up games, and what its reader refuses to do."""
import glob
import json
import os
import struct
import sys
import tempfile
import time
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "tools")]
import mod_data                                                 # noqa: E402
import nif                                                      # noqa: E402
import script_reader                                            # noqa: E402
from test_nif import GOOD as A_BOX, SIDES, mesh, node, shape    # noqa: E402
from test_nif import model as nif_model                         # noqa: E402
from test_damage_rule import voxel_file                         # noqa: E402
from script_reader import Files, Reader, Unreadable             # noqa: E402
from test_pyc15 import op, pyc                                  # noqa: E402

LOAD = ('\tprop = App.g_kModelPropertyManager.FindByName("%s", '
        "App.TGModelPropertyManager.LOCAL_TEMPLATES)\n"
        '\tif (prop != None):\n\t\tpObj.AddToSet("Scene Root", prop)\n')


def ship_file(hull, before="", species="305"):
    """A ship with a gun in each of two systems whose names end alike. One name of a
    variable is used twice, and what is no system stands between the systems."""
    made = f"""import App
import GlobalPropertyTemplates
{before}Hull = App.HullProperty_Create("Hull")
Hull.SetMaxCondition({hull}.000000)
Hull.SetPosition(0.0, 3.0, 4.0)
Kind = App.ShipProperty_Create("Kind")
Kind.SetStationary({int(hull == 900)})
Kind.SetSpecies({species})
Kind.SetAIString("Charge")
App.g_kModelPropertyManager.RegisterLocalTemplate(Hull)
Marker = App.PositionOrientationProperty_Create("Marker")
SmallGuns = App.WeaponSystemProperty_Create("Small Guns")
SmallGuns.SetWeaponSystemType(SmallGuns.WST_PULSE)
SmallGuns.SetSingleFire(1)
Guns = App.WeaponSystemProperty_Create("Guns")
Guns.SetWeaponSystemType(Guns.WST_PHASER)
Guns.SetSingleFire(0)
Gun = App.PhaserProperty_Create("Beam")
Gun.SetMaxDamage(10.0)
GunForward = App.TGPoint3()
GunForward.SetXYZ(0.0, 1.0, 0.0)
GunUp = App.TGPoint3()
GunUp.SetXYZ(0.0, 0.0, 1.0)
Gun.SetOrientation(GunForward, GunUp)
Gun = App.PulseWeaponProperty_Create("Cannon")
Gun.SetMaxDamage(-20.0)
Gun.SetModuleName("Tactical.Projectiles.Dart")
Tubes = App.TorpedoSystemProperty_Create("Tubes")
Tubes.SetMaxTorpedoes(0, 30)
Tubes.SetTorpedoScript(0, "Tactical.Projectiles.Pebble")
Tubes.SetMaxTorpedoes(1, 5)
Tubes.SetTorpedoScript(1, "Tactical.Projectiles.Lost")
Tubes.SetNormalPowerPerSecond(15.0)
Screen = App.ShieldProperty_Create("Screen")
Screen.SetNormalPowerPerSecond(60.0)
Tow = App.WeaponSystemProperty_Create("Tow")
Tow.SetWeaponSystemType(Tow.WST_TRACTOR)
Tow.SetNormalPowerPerSecond(40.0)
Veil = App.CloakingSubsystemProperty_Create("Veil")
Veil.SetNormalPowerPerSecond(70.0)
"""
    return made + "def LoadPropertySet(pObj):\n\t\"Text.\"\n" + "".join(
        LOAD % name for name in ("Hull", "Kind", "Marker", "Small Guns", "Guns", "Beam", "Cannon",
                                 "Tubes", "Screen", "Tow", "Veil"))


def model(name):
    return ("import App\ndef GetShipStats():\n\tkShipStats = {\n"
            f'\t\t"Name": "{name}",\n\t\t"HardpointFile": "{name.lower()}hp",\n\t\t"Species": 1\n\t}}\n'
            "\treturn kShipStats\n")


def projectile(damage, constant, lifetime="", given=""):
    values = zip(("GetLaunchSpeed", "GetDamage", "GetPowerCost", "GetGuidanceLifetime",
                  "GetMaxAngularAccel"), ("30.0", damage, "20.0", "6.0", "0.15"))
    return ("import App\ndef Create(pTorp):\n\tpTorp.SetDamageRadiusFactor(0.5)\n"
            "\timport Multiplayer.SpeciesToTorp\n"
            f"\tpTorp.SetNetType(Multiplayer.SpeciesToTorp.{constant})\n{given}\treturn 0\n"
            + (f"def GetLifetime():\n\treturn {lifetime}\n" if lifetime else "")
            + "".join(f"def {name}():\n\treturn {value}\n" for name, value in values))


RING = '''import App
import Ring_S
def Initialize():
	pSet = App.SetClass_Create()
	App.g_kSetManager.AddSet(pSet, "Ring")
	pSun = App.Sun_Create(1000 / 3, 500.0, 100.0)
	pSet.AddObjectToSet(pSun, "Sun")
	App.g_kSystemWrapper.SetRandomSeed(7)
	for i in range(3):
		if i == 1:
			continue
		pPlanet = App.Planet_Create(90.0 + i, "a.nif")
		pPlanet.SetTranslateXYZ(100.0 * i, App.g_kSystemWrapper.GetRandomNumber(50), 0.0)
		pSet.AddObjectToSet(pPlanet, "Planet %d" % i)
	try:
		import Ring_T
		Ring_T.Initialize(pSet)
	except ImportError:
		pass
	Ring_S.Initialize(pSet)
def GetSetName():
	return "Ring"
'''
RING_S = '''import App
import loadspacehelper
def Initialize(pSet):
	if (App.g_kUtopiaModule.IsMultiplayer() == 0 or App.g_kUtopiaModule.IsHost() == 1):
		loadspacehelper.CreateShip("Buoy", pSet, "Buoy 1", "")
'''
MENU = '''import Systems.Utils
def CreateMenus():
	return Systems.Utils.CreateSystemMenu("Ring", "Systems.Ring.Ring", "Systems.Ring.Far")
'''
START = '''import App
import loadspacehelper
import Choices
%sdef InitNetwork(iToID):
	kStream = App.TGBufferStream()
	kStream.WriteChar(chr(53))
	kStream.WriteChar(chr(Shared.g_iPlayerLimit))
	kStream.WriteChar(chr(Shared.g_iSystem))
	if (Shared.g_iTimeLimit == -1):
		kStream.WriteChar(chr(255))
	else:
		kStream.WriteChar(chr(Shared.g_iTimeLimit))
		kStream.WriteInt(Shared.g_iTimeLeft + int(App.g_kUtopiaModule.GetGameTime()))
	if (Shared.g_iFragLimit == -1):
		kStream.WriteChar(chr(255))
	else:
		kStream.WriteChar(chr(Shared.g_iFragLimit))
%s	pMessage.SetDataFromStream(kStream)
	kStream.WriteChar(chr(9))
%s'''
BASE = '''def CreateStarbase():
	pSet = Shared.g_pStartingSet
	if pSet:
		try:
			Which = Choices.%s
		except:
			Which = "H"
		if Which == "T":
			pBase = loadspacehelper.CreateShip("Tower", pSet, "Base", "")
		elif Which == "H":
			pBase = loadspacehelper.CreateShip("Heron", pSet, "Base", "")
		else:
			pBase = loadspacehelper.CreateShip("Nobody", pSet, "Base", "")
'''
WAVES = "def Wave():\n\tpShip = loadspacehelper.CreateShip(\"Heron\", None, \"One\", \"\")\n"
BYTE = "\tkStream.WriteChar(chr(Shared.g_SpecMode))\n"
EFFECTS = '''import App
def ObjectExploding(pObject):
	if (pObject.GetLifeTime() > 1000000.0):
		fLeft = float(App.g_kSystemWrapper.GetRandomNumber(100))
		fLeft = fLeft / 50.0 + 4.0
		pObject.SetLifeTime(fLeft)
	else:
		fLeft = pObject.GetLifeTime()
'''
WRITTEN = {
    "Effects.py": EFFECTS,
    "Choices.py": 'sBase = "T"\nsOther = "X"\n',
    "Multiplayer/SpeciesToShip.py": '''import App
UNKNOWN = 0
TOWER = 419
MAX_FLYABLE_SHIPS = 3
kSpeciesTuple = ((None, 0, "Neutral", 0), ("Heron", App.SPECIES_X, "Blue", 1),
	("Absent", 2, "Red", 1), ("Copycat", 3, "Red", 1), ("Tower", 4, "Red", 1))
''',
    "Multiplayer/SpeciesToTorp.py": '''PEBBLE = 1
DART = 2
WISP = 3
kSpeciesTuple = ((0, None), (PEBBLE, "Pebble"), (DART, "Dart"), (WISP, "Wisp"))
''',
    # kSpeciesTuple = ((0, None), (1, "Menu")), and only compiled
    "Multiplayer/SpeciesToSystem.pyc": pyc(
        [op(100, 0), op(100, 1), op(102, 2), op(100, 2), op(100, 3), op(102, 2), op(102, 2),
         op(90, 0), op(100, 1), op(83)], (0, None, 1, "Menu"), ("kSpeciesTuple",)),
    "Multiplayer/Episode/Mission1/Mission1.py": START % ("", "", ""),
    "Multiplayer/Episode/Mission2/Mission2.py": START % ("g_kTeamDictionary = {}\n", "", ""),
    "ships/Heron.py": model("Heron"),
    "ships/Copycat.py": model("Copycat"),
    "ships/Tower.py": model("Tower"),
    "ships/Hardpoints/HeronHP.py": ship_file(500),
    "ships/Hardpoints/copycathp.py": ship_file(
        1, 'if not "x" in dir(App):\n\tParentModule = __import__("ships.Hardpoints.heronhp")\n'),
    "ships/Hardpoints/towerhp.py": ship_file(
        900, "Path = \"Multiplayer.SpeciesToShip\"\nThere = __import__(Path)\n"
        "Species = There.TOWER\n", "Species"),
    "Tactical/Projectiles/Pebble.py": projectile("50.0", "PEBBLE"),
    "Tactical/Projectiles/Dart.py": projectile("5.0", "DART"),
    "Tactical/Projectiles/Wisp.py": projectile("App.Luck()", "WISP"),
    "Systems/Menu/Menu.py": MENU,
    "Systems/Ring/Ring.py": RING,
    "Systems/Ring/Ring_S.py": RING_S,
    "ships/Hardpoints/heronhp.pyc": b"no compiled file",
}

LISTS = '''import nt
import string
ShipListVar = []
def Fill(Folders):
	global ShipListVar
	ShipListVar = []
	for i in Folders:
		for i in nt.listdir("scripts/Custom/Lists/" + i):
			xi = string.split(i, ".")
			if xi[1] == "pyc":
				continue
			ShipListVar.append(xi[0])
def Old():
	Fill(["Small", "Large"])
def New():
	Fill(["Large"])
'''
COUNTING = '''import nt
import string
import Custom.Lists.Lists
kSpeciesTuple = [(None, 0, "Neutral", 0)]
for i in Custom.Lists.Lists.ShipListVar:
	Type = __import__("Custom.Ships." + i)
	kSpeciesTuple.append(Type.SpeciesInfo)
'''
SHIP_CARD = ("from Custom.Types import *\nName = \"%s\"\nInfo = Name, SMALL, \"Blue\", 1\n"
             "SpeciesInfo = Info\n")
FOLDERS = {
    **WRITTEN,
    "Multiplayer/SpeciesToShip.py": COUNTING,
    "Multiplayer/Episode/Mission1/Mission1.py":
        START % ("import Custom.Lists.Lists\nCustom.Lists.Lists.Old()\n", "", ""),
    "Multiplayer/Episode/Mission2/Mission2.py":
        START % ("import Custom.Lists.Lists\nCustom.Lists.Lists.New()\n", "", ""),
    "Custom/Lists/Lists.py": LISTS,
    "Custom/Types.py": "SMALL = 1\n",
    "Custom/Ships/Heron.py": SHIP_CARD % "Heron",
    "Custom/Ships/Tower.py": SHIP_CARD % "Tower",
    "Custom/Ships/apple.py": SHIP_CARD % "apple",
    "Custom/Lists/Small/Tower.py": "", "Custom/Lists/Small/Tower.pyc": "",
    "Custom/Lists/Small/apple.py": "",
    "Custom/Lists/Large/Heron.py": "",
}


# What the game has compiled once it was started.
STARTED = {"App.pyc": b"app", "Autoexec.pyc": b"auto", "ships/Any.pyc": b"any",
           "mainmenu/menu.pyc": b"menu", "Multiplayer/Any.pyc": b"any"}


def write(folder, files):
    for name, text in {**(STARTED if files else {}), **files}.items():
        if text is None:
            continue
        path = os.path.join(folder, "scripts", *name.split("/"))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(text if isinstance(text, bytes) else text.encode())


def made(files, mode="Mission1"):
    """(report, what was written) of a game with these scripts."""
    with tempfile.TemporaryDirectory() as folder:
        write(os.path.join(folder, "game"), files)
        out = os.path.join(folder, "out")
        report = mod_data.make(os.path.join(folder, "game"), out, mode)
        found = {}
        for path, _, names in os.walk(out):
            for name in names:
                if name.endswith(".json"):
                    full = os.path.join(path, name)
                    with open(full, encoding="utf-8") as f:
                        found[os.path.relpath(full, out).replace(os.sep, "/")] = json.load(f)
        return report, found


def stops(files, mode="Mission1"):
    """What it says when it stops; it must not have written anything."""
    with tempfile.TemporaryDirectory() as folder:
        write(folder, files)
        try:
            mod_data.make(folder, os.path.join(folder, "out"), mode)
        except SystemExit as e:
            assert not os.path.exists(os.path.join(folder, "out"))
            return str(e)
    raise AssertionError("it went on")


def test_a_list_written_out():
    report, found = made(WRITTEN)
    assert found["manifest.json"]["ships"] == ["heron", "tower"], found["manifest.json"]
    assert found["manifest.json"]["projectiles"] == ["pebble", "dart"]
    heron, tower = found["ships/heron/ship.json"], found["ships/tower/ship.json"]
    assert (heron["species_id"], heron["faction"], heron["hull_hp"]) == (1, "Blue", 500.0)
    assert tower["species_id"] == 4 and tower["flyable"] is False and "flyable" not in heron
    assert "data_checksum" not in heron and "radius" not in heron
    # What the game's scripts ask a ship for: a number, or its name in the mod's own list.
    assert heron["species"] == 305 and "stationary" not in heron
    assert tower["species"] == 419 and tower["stationary"] is True
    assert heron["attack_script"] == "Charge"
    # Slot 1 has a projectile that is not there.
    assert heron["torpedo_types"] == [1, 0] and heron["torpedo_store"] == [30, 5]
    assert heron["pulses_single"] and not heron["phasers_single"]
    pebble = found["projectiles/pebble.json"]
    assert (pebble["net_type_id"], pebble["wire_kind"], pebble["damage"]) == (1, 1, 50.0)
    for text in ("Ships: 2 of 4", "ship 2 Absent: there is no script ships.Absent",
                 "ship 3 Copycat: it builds on another ship's file",
                 "projectile 3 Wisp: GetDamage gives no plain number",
                 "torpedo slot 1 has 'Lost'", "written out in the script",
                 "Mode settings read: Mission1, Mission2. That is no promise"):
        assert text in report, (text, report)
    assert found["gamemodes/mission2.json"]["teams"] is True
    assert found["gamemodes/mission1.json"]["teams"] is False


def test_a_projectile_the_list_spells_wrong():
    """The ship names the real script, and that one names its number."""
    files = {name: text for name, text in WRITTEN.items() if not name.endswith("/Dart.py")}
    files["Tactical/Projectiles/Dartt.py"] = projectile("5.0", "DART")
    report, found = made(files)
    assert found["manifest.json"]["projectiles"] == ["pebble", "dartt"], found["manifest.json"]
    dart = found["projectiles/dartt.json"]
    assert (dart["net_type_id"], dart["damage"]) == (2, 5.0)
    assert "Dartt says it has this number" in report, report
    # Two that say so: neither is taken.
    report, found = made({**files, "Tactical/Projectiles/Darts.py": projectile("7.0", "DART")})
    assert found["manifest.json"]["projectiles"] == ["pebble"]
    assert "there is no script Tactical.Projectiles.Dart" in report, report


def test_a_lifetime_counts_only_where_it_is_given():
    def lasts(*lifetime):
        _, found = made({**WRITTEN, "Tactical/Projectiles/Dart.py":
                         projectile("5.0", "DART", *lifetime)})
        return found["projectiles/dart.json"]["lifetime"]
    given = "\tpTorp.SetLifetime(GetLifetime())\n"
    assert lasts("8.0", given) == 8.0
    assert lasts("0.01") == 0.0 and lasts("App.Luck()") == 0.0 and lasts() == 0.0


def test_what_a_mission_is_comes_from_its_script():
    where = "Multiplayer/Episode/Mission%d/Mission%d.py"
    loop = "\tfor x in Shared.g_kMaps:\n\t\tkStream.WriteInt(x)\n"
    report, found = made({**WRITTEN, **{where % (n, n): START % s for n, s in {
        3: ("", BYTE, ""), 4: ("", loop, ""), 5: ("", "", BASE % "sBase"),
        6: ("", "", BASE % "sMissing" + WAVES), 7: ("", "", BASE % "sOther")}.items()}})
    modes = {n: found.get(f"gamemodes/mission{n}.json") for n in range(1, 8)}
    assert "spectators" not in modes[1] and "starbase" not in modes[1]
    assert modes[3]["spectators"] is True
    assert modes[5]["starbase"] == 4 and modes[6]["starbase"] == 1, modes
    # The server refuses these and says why: it must not start what it cannot tell a player of.
    assert "message the server does not know" in modes[4]["unsupported"], modes[4]
    assert "Nobody is not in the list" in modes[7]["unsupported"], modes[7]
    assert not any("unsupported" in modes[n] for n in (1, 2, 3, 5, 6)), modes
    assert modes[6]["by_script"] is True and "by_script" not in modes[5], modes
    for text in ("Mode settings read: Mission1, Mission2, Mission3, Mission5, Mission6.",
                 "mission Mission4: it starts with a message",
                 "mission Mission7: its starbase Nobody is not in the list",
                 "Mission6: it has ships the computer flies"):
        assert text in report, (text, report)
    assert "Mission5: it has ships" not in report


def test_a_start_message_is_known_by_what_it_says():
    """The same kinds of values in the same places are not yet the same message."""
    script, where = START % ("", "", ""), mod_data.mission_script
    shared = ("import App\nSTART = App.MAX_MESSAGE_TYPES + %d\ng_iSystem = 1\n")

    def told(text, number=10, more=""):
        with tempfile.TemporaryDirectory() as folder:
            write(folder, {"M.py": text, "Shared.py": shared % number + more})
            files = Files(os.path.join(folder, "scripts"))
            return where.start_message(files, files.tree("M"))
    named = script.replace("chr(53)", "chr(Shared.START)")
    assert told(script) == told(named) == where.ORIGINAL, told(script)
    assert told(START % ("", BYTE, "")) == where.SPECTATORS
    assert told(named, 11) != where.ORIGINAL
    assert told(named, more="def Other():\n\tglobal START\n\tSTART = 9\n") != where.ORIGINAL
    seats, system = "chr(Shared.g_iPlayerLimit)", "chr(Shared.g_iSystem)"
    for old, new in (
            ("chr(53)", "chr(54)"), ("chr(53)", "chr(Shared.g_iWhat)"),
            (seats, system), (system, seats), (system, "chr(1)"),
            (system, "chr(Other.g_iSystem + 1)"),
            ("(Shared.g_iTimeLimit == -1)", "(Shared.g_iTimeLimit == 0)"),
            ("(Shared.g_iTimeLimit == -1)", "(Shared.g_iTimeLimit != -1)"),
            ("(Shared.g_iTimeLimit == -1)", "(Shared.g_iFragLimit == -1)"),
            ("(Shared.g_iTimeLimit == -1)", "(Other.g_iTimeLimit == -1)"),
            ("(Shared.g_iTimeLimit == -1)", "Shared.g_iTimeLimit"),
            ("g_iTimeLeft + int(App.g_kUtopiaModule.GetGameTime())", "g_iTimeLeft"),
            ("chr(Shared.g_iFragLimit)", "chr(Shared.g_iFragLimit * 2)"),
            ("\tkStream = App", "\tShared.g_iSystem = 4\n\tkStream = App"),
            ("\tpMessage.SetDataFromStream(kStream)\n", ""),
            ("\tpMessage.SetData", "\tif Shared.g_x:\n\t\tpMessage.SetData")):
        assert old in script, old
        assert told(script.replace(old, new, 1)) not in (where.ORIGINAL, where.SPECTATORS), new


def test_a_start_message_with_several_maps():
    """Its own script writes it, so it is known only where the script is run."""
    one = "\tkStream.WriteChar(chr(Shared.g_iSystem))\n"
    maps = ("\tkStream.WriteInt(Menus.lastSystem)\n\tfor it in Menus.g_iSystem:\n"
            "\t\tkStream.WriteInt(it)\n\tkStream.WriteInt(0)\n")
    where = "Multiplayer/Episode/Mission%d/Mission%d.py"
    assert START.count(one) == 1

    def script(text, waves=WAVES):
        return START.replace(one, "") % ("", text, waves)
    _, found = made({**WRITTEN, **{where % (n, n): s for n, s in {
        3: script(maps), 4: script(maps, ""),
        5: script(maps.replace("WriteInt(it)", "WriteInt(it + 1)")),
        6: script(maps.replace("WriteInt(it)", "WriteInt(that)")),
        7: script(maps.replace("WriteInt(0)", "WriteInt(1)")),
        8: script(maps.replace("lastSystem", "firstSystem")),
        9: script(maps.replace("\t\tkStream", "\t\tif it:\n\t\t\tkStream"))}.items()}})
    modes = {n: found[f"gamemodes/mission{n}.json"] for n in range(3, 10)}
    assert modes[3]["by_script"] is True and "unsupported" not in modes[3], modes[3]
    assert all("unsupported" in modes[n] for n in range(4, 10)), modes


def test_a_start_message_that_says_which_ships_players_have():
    """Its own script writes this one too, with a longer number for the last limit."""
    where = "Multiplayer/Episode/Mission%d/Mission%d.py"
    first = "\tkStream.WriteChar(chr(53))\n"
    last = ("\t\tkStream.WriteChar(chr(255))\n\telse:\n"
            "\t\tkStream.WriteChar(chr(Shared.g_iFragLimit))\n")
    longer = last.replace("WriteChar(chr(255))", "WriteInt(int(255))").replace(
        "WriteChar(chr(Shared.g_iFragLimit))", "WriteInt(int(Shared.g_iFragLimit))")
    assert START.count(first) == START.count(last) == 1 and longer.count("WriteInt") == 2

    def script(who="g_iDefenders", limit=longer, waves=WAVES):
        return START.replace(first, first + f"\tkStream.WriteInt({who})\n").replace(
            last, limit) % ("", "", waves)
    _, found = made({**WRITTEN, **{where % (n, n): s for n, s in {
        3: script(), 4: script(waves=""), 5: script("g_iAttackers"),
        6: script(limit=last)}.items()}})
    modes = {n: found[f"gamemodes/mission{n}.json"] for n in range(3, 7)}
    assert modes[3]["by_script"] is True and "unsupported" not in modes[3], modes[3]
    assert all("unsupported" in modes[n] for n in (4, 5, 6)), modes


def test_a_starbase_chosen_in_the_missions_own_folder():
    """A script beside the mission is found before one of that name further up."""
    where = "Multiplayer/Episode/Mission%d/%s.py"
    script = START % ("", "", BASE % "sWhich")
    _, found = made({**WRITTEN, "Choices.py": 'sWhich = "H"\n',
                     where % (3, "Mission3"): script, where % (3, "Choices"): 'sWhich = "T"\n',
                     where % (4, "Mission4"): script})
    assert found["gamemodes/mission3.json"]["starbase"] == 4, found["gamemodes/mission3.json"]
    assert found["gamemodes/mission4.json"]["starbase"] == 1, found["gamemodes/mission4.json"]


def test_timings_come_from_the_scripts():
    cloak = "import App\nfTime = 2.0\nApp.CloakingSubsystem_SetCloakTime(%s)\n"
    _, found = made({**WRITTEN, "Custom/Autoload/Cloak Time.py": cloak % "fTime",
                     "Custom/Autoload/Late.py":
                     "import App\nApp.CloakingSubsystem_SetShieldDelay(0.5)\n"})
    assert found["manifest.json"]["timings"] == {
        "cloak_seconds": 2.0, "shields_after_cloak_seconds": 0.5,
        "wreck_burns_seconds": 4.0, "wreck_burns_longer_seconds": 2.0}
    report, found = made({**WRITTEN, "Custom/Autoload/Cloak.py": cloak % "App.Luck()",
                          "Effects.py": "def ObjectExploding(pObject):\n\tpass\n"})
    assert found["manifest.json"]["timings"] == {}
    assert "gives CloakingSubsystem_SetCloakTime no plain number" in report
    assert "ObjectExploding is written another way" in report


def test_systems_get_their_own_settings_and_numbers():
    _, found = made(WRITTEN)
    systems = {s["name"]: s for s in found["ships/heron/subsystems.json"]}
    assert systems["Beam"]["max_damage"] == 10.0 and systems["Cannon"]["max_damage"] == -20.0
    assert systems["Beam"]["forward"] == [0.0, 1.0, 0.0] and "forward" not in systems["Cannon"]
    assert systems["Cannon"]["projectile"] == "Dart"
    # A group of weapons stands in the order only, as in the data the server is shipped with.
    assert set(systems) == {"Hull", "Beam", "Cannon", "Screen", "Veil"}, systems
    order = found["ships/heron/serialization.json"]
    # The marker is no system and gets no number.
    assert {s["name"]: s["part"] for e in order for s in [e, *e.get("children", [])]} == {
        "Hull": 1, "Small Guns": 2, "Guns": 3, "Beam": 4, "Cannon": 5, "Tubes": 6,
        "Screen": 7, "Tow": 8, "Veil": 9}
    parents = {e["name"]: [c["name"] for c in e.get("children", [])] for e in order}
    assert parents["Guns"] == ["Beam"] and parents["Small Guns"] == ["Cannon"], parents
    # Tubes has none, and the game tells of it as of any other.
    assert [e.get("weapons") for e in order if e["name"] in ("Guns", "Tubes")] == [
        None, "torpedo_tube"]


def test_a_group_that_can_be_hit_keeps_its_place():
    """Some mods let a group of weapons be targeted, and the game then hurts it as any
    system. One without a size is never touched, and one that is no target neither."""
    place = "{0}.SetPosition(0.0, -0.25, 0.5)\n{0}.SetTargetable({1})\n{0}.SetRadius({2})\n"
    files = dict(WRITTEN)
    name = next(n for n in files if n.lower().endswith("heronhp.py"))
    files[name] = files[name].replace(
        "Veil = App.", place.format("Tow", 1, 0.25) + "Tow.SetDisabledPercentage(0.5)\n"
        + place.format("Guns", 1, 0.0) + place.format("SmallGuns", 0, 0.25)
        + place.format("Tubes", 1, 0.125) + "Veil = App.", 1)
    _, found = made(files)
    order = {e["name"]: e for e in found["ships/heron/serialization.json"]}
    assert {n: e["radius"] for n, e in order.items() if "position" in e} == {
        "Tow": 0.25, "Tubes": 0.125}, order
    tow = order["Tow"]
    assert (tow["position"], tow["disabled_pct"], tow["is_targetable"]) == (
        [0.0, -0.25, 0.5], 0.5, True) and "repair_complexity" in tow
    # It stays out of the systems: the server counts those and their weapons by number.
    assert "Tow" not in {s["name"] for s in found["ships/heron/subsystems.json"]}
    _, plain = made(WRITTEN)
    assert not any("position" in e for e in plain["ships/heron/serialization.json"])


def test_what_a_system_draws_and_from_where():
    """The shields' generator is told of without its power; it draws it all the same. Tractor
    beams draw from the backup battery first (1), a cloak from it alone (2)."""
    _, found = made(WRITTEN)
    order = {e["name"]: e for e in found["ships/heron/serialization.json"]}
    assert {n: (e["normal_power"], e.get("power_mode")) for n, e in order.items()
            if "normal_power" in e} == {
        "Small Guns": (0.0, 0), "Guns": (0.0, 0), "Tubes": (15.0, 0), "Screen": (60.0, None),
        "Tow": (40.0, 1), "Veil": (70.0, 2)}, order


SHIPPED = os.path.join(HERE, "..", "data", "vanilla-1.1", "ships")
# Read off the running game or worked out from the hull, not told by a script.
NOT_FROM_SCRIPTS = {"damage_point", "data_checksum"}


def shipped(name):
    for path in sorted(glob.glob(os.path.join(SHIPPED, "*", name))):
        with open(path, encoding="utf-8") as f:
            yield os.path.basename(os.path.dirname(path)), json.load(f)


def test_nothing_the_shipped_ships_have_is_left_out():
    """The tool once left out what shields draw: no ship of a mod's paid for them, and none
    charged them while they were down."""
    _, found = made(WRITTEN)
    ours = found["ships/heron/serialization.json"]
    for ship, order in shipped("serialization.json"):
        for entry in order:
            like = [e for e in ours if e["format"] == entry["format"]
                    and ("normal_power" in e or "normal_power" not in entry)]
            assert like or entry["format"] == "power", (ship, entry["name"])
            for e in like:
                missing = set(entry) - set(e) - NOT_FROM_SCRIPTS - {"children", "weapons"}
                assert not missing, (ship, entry["name"], missing)
    for ship, about in shipped("ship.json"):
        missing = set(about) - set(found["ships/heron/ship.json"]) - NOT_FROM_SCRIPTS - {
            "radius",                   # from the ship's model; the heron has none here
            "in_menu", "flyable"}       # of ships only that nobody can choose, or fly
        assert not missing, (ship, missing)


def test_the_unmodded_game_gives_the_shipped_figures():
    """Every figure of a ship and its systems. Needs an installed game without mods:
    OPENBC_STOCK_GAME names its folder."""
    game = os.environ.get("OPENBC_STOCK_GAME")
    if not game:
        return "not run: OPENBC_STOCK_GAME names no game"
    systems = 0
    with tempfile.TemporaryDirectory() as out:
        mod_data.make(game, out, "Mission1", 4)

        def told(ship, name):
            path = os.path.join(out, "ships", ship, name)
            assert os.path.isfile(path), path
            with open(path, encoding="utf-8") as f:
                return json.load(f)

        def same(what, a, b):
            for key, value in a.items():
                if key in NOT_FROM_SCRIPTS or key in ("children", "faction"):
                    continue            # which side a freighter is on was put in by hand
                other = b.get(key)
                pairs = list(zip(value, other or [])) if isinstance(value, list) else [
                    (value, other)]
                assert not isinstance(value, list) or len(value) == len(other or []), (what, key)
                for x, y in pairs:
                    plain = isinstance(x, (int, float)) and isinstance(y, (int, float))
                    assert abs(x - y) < 1e-3 * max(1, abs(x)) if plain else x == y or not (x or y), (
                        what, key, x, y)

        for ship, about in shipped("ship.json"):
            same(ship, about, told(ship, "ship.json"))
        for ship, about in shipped("power.json"):
            same(ship, about, told(ship, "power.json"))
        for ship, order in shipped("serialization.json"):
            again = told(ship, "serialization.json")
            assert [e["name"] for e in order] == [e["name"] for e in again], ship
            for a, b in zip(order, again):
                same((ship, a["name"]), a, b)
                systems += 1
                for x, y in zip(a.get("children", []), b.get("children", [])):
                    assert x["name"] == y["name"], (ship, a["name"])
                    same((ship, x["name"]), x, y)
        for ship, parts in shipped("subsystems.json"):
            again = {p["name"]: p for p in told(ship, "subsystems.json")}
            for part in parts:
                same((ship, part["name"]), part, again[part["name"]])
    return f"{systems} systems"


def test_a_ship_has_the_hull_of_its_model():
    def modelled(name, file):
        return model(name).replace('"HardpointFile"',
                                   f'"FilenameHigh": "data/Models/{file}", "HardpointFile"')

    box = A_BOX
    for file, why in (("Broken.nif", "its model was not read: it ends"),
                      ("../../../outside.nif", "outside.nif is not there"),
                      ("/outside.nif", "is not there"), ("C:/outside.nif", "is not there")):
        report, found = made({
            **WRITTEN, "../data/models/Heron.NIF": box, "../data/models/Broken.nif": box[:-40],
            "../../outside.nif": box, "ships/Heron.py": modelled("Heron", "Heron.nif"),
            "ships/Tower.py": modelled("Tower", file)})
        hull = found["ships/heron/hull.json"]
        assert hull["low"] == [-1, -2, -0.5] and hull["high"] == [1, 2, 0.5]
        assert found["ships/heron/ship.json"]["radius"] == 2.2913
        assert "ships/tower/hull.json" not in found, file
        assert "radius" not in found["ships/tower/ship.json"], file
        assert "from their models: 1 of 2" in report and why in report, (file, report)


def test_a_ship_has_the_triangles_of_its_model():
    ship = model("Heron").replace('"HardpointFile"',
                                  '"FilenameHigh": "data/Heron.nif", "HardpointFile"')
    with tempfile.TemporaryDirectory() as folder:
        game, out = os.path.join(folder, "game"), os.path.join(folder, "out")
        write(game, {**WRITTEN, "ships/Heron.py": ship, "../data/Heron.nif": A_BOX})
        report = mod_data.make(game, out)
        with open(os.path.join(out, "ships", "heron", "hull.model"), "rb") as f:
            made_of = f.read()
        assert not os.path.exists(os.path.join(out, "ships", "tower", "hull.model"))
        assert "less exact" not in report, report
    assert made_of[:8] == b"OBCHULL1"
    points, triangles = struct.unpack_from("<2I", made_of, 8)
    assert (points, triangles) == (8, 12), (points, triangles)      # a box, each corner once
    assert len(made_of) == 16 + 12 * (points + triangles)
    corners = set(struct.iter_unpack("<3f", made_of[16:16 + 12 * points]))
    assert corners == {(x, y, z) for x in (-1, 1) for y in (-2, 2) for z in (-0.5, 0.5)}
    assert max(max(t) for t in struct.iter_unpack("<3I", made_of[16 + 12 * points:])) == 7


def test_a_model_the_server_has_no_room_for_is_said():
    ship = model("Heron").replace('"HardpointFile"',
                                  '"FilenameHigh": "data/Heron.nif", "HardpointFile"')
    room, nif.MOST_IN_MODEL = nif.MOST_IN_MODEL, 11
    try:
        report, found = made({**WRITTEN, "ships/Heron.py": ship, "../data/Heron.nif": A_BOX})
    finally:
        nif.MOST_IN_MODEL = room
    assert "Heron: its model has more in it than the server takes" in report, report
    assert "ships/heron/hull.json" in found


LEVEL = '\ndef LoadModel():\n\tpLODModel.AddLOD(pStats["FilenameHigh"], 10, 200.0, %s, 200, 900)\n'


def test_a_system_outside_the_hull_is_hurt_on_it():
    ship = model("Heron").replace('"HardpointFile"',
                                  '"FilenameHigh": "data/Heron.nif", "HardpointFile"'
                                  ) + LEVEL % "15.0, 15.0"
    # every side of the box faces outwards, as the sides of a ship do
    closed = [s if i in (0, 1, 6, 7, 8, 9) else s[::-1] for i, s in enumerate(SIDES)]
    box = nif_model(node(1, 2), shape(2, 3), mesh(3, sides=closed))
    game = {**WRITTEN, "ships/Heron.py": ship, "../data/Heron.nif": box}
    report, found = made(game)
    assert "Heron_vox.nif is not there" in report, report
    assert "damage_point" in json.dumps(found["ships/heron/subsystems.json"])
    report, found = made({**game, "../data/Heron_vox.nif": voxel_file()})
    assert "Heron 1" in report, report
    hull = next(p for p in found["ships/heron/subsystems.json"] if p["name"] == "Hull")
    x, y, z = hull["damage_point"]          # the hull is at (0, 3, 4), over the box
    assert x == 0 and y < hull["position"][1] and z < 0.5, hull["damage_point"]
    # With either size at 0 the game does not even open the voxel file: nothing is inside.
    for sizes in ("15.0, 0.0", "0.0, 2.0"):
        script = ship.replace("15.0, 15.0", sizes)
        report, found = made({**game, "ships/Heron.py": script,
                              "../data/Heron_vox.nif": b"no voxels"})
        assert "Heron 1" in report and "Heron_vox" not in report, report
        again = next(p for p in found["ships/heron/subsystems.json"] if p["name"] == "Hull")
        assert again["damage_point"] == hull["damage_point"]


def test_the_level_that_says_what_is_inside():
    """The first one with both sizes; a line that is only a remark counts for nothing."""
    line = '\tpLOD.AddLOD(pStats["%s"], 10, 9.0, %s, 200)\n'
    with tempfile.TemporaryDirectory() as folder:
        for text, level in ((line % ("FilenameHigh", "15.0, 15.0"), "FilenameHigh"),
                            (line % ("FilenameHigh", "15.0, 0.0"), None),
                            (line % ("FilenameHigh", "0.0, 0") + line % ("FilenameMed", "7, 7.5"),
                             "FilenameMed"),
                            ("#" + line % ("FilenameHigh", "15.0, 15.0"), None),
                            (line % ("FilenameHigh", "1.2.3, 4"), None), ("", None)):
            write(folder, {"ships/Heron.py": text})
            assert mod_data.knows_inside(
                os.path.join(folder, "scripts"), "Heron") == level, text


def test_shapes_of_older_models_are_named():
    ship = model("Heron").replace('"HardpointFile"',
                                  '"FilenameHigh": "data/Heron.nif", "HardpointFile"')
    with tempfile.TemporaryDirectory() as folder:
        game, out = os.path.join(folder, "game"), os.path.join(folder, "out")
        write(game, {**WRITTEN, "ships/Heron.py": ship, "../data/Heron.nif": A_BOX})
        mod_data.make(game, out)

        def again():
            try:
                mod_data.make(game, out)
            except SystemExit as e:
                return str(e)
            raise AssertionError("it wrote into a folder that is not empty")

        assert "new folder" in again() and "out of date" not in again()
        write(game, {"../data/Heron.nif": A_BOX + b"changed"})
        assert "other models by now for Heron" in again(), again()
        os.remove(os.path.join(game, "data", "Heron.nif"))
        assert "other models by now for Heron" in again(), again()


HELPER = """import App
import imp
import math
import Foundation
Foundation.LoadExtraShips()
def CreateShip(pcScript, pSet, pcIdentifier, pcLocationName, iWarpFlash=0, bGrabPreloaded=1):
	pShip = None
	if bGrabPreloaded:
		pShip = App.NoSuchThing + 1
	pModule = __import__("ships." + pcScript)
	pModule.LoadModel()
	kStats = pModule.GetShipStats()
	pShip = App.ShipClass_Create(kStats["Name"])
	if kStats.has_key("DamageRadMod"):
		pShip.SetVisibleDamageRadiusModifier(kStats["DamageRadMod"])
	mod = __import__("ships.Hardpoints." + kStats["HardpointFile"])
	reload(mod)
	mod.LoadPropertySet(pShip.GetPropertySet())
%s	pShip.SetNetType(kStats["Species"])
	if not pSet.AddObjectToSet(pShip, pcIdentifier):
		return
	return pShip
"""


def test_the_blast_of_a_dying_ship_is_the_mods():
    def blasts(rule):
        report, found = made({**WRITTEN, "Foundation.py": "", "loadspacehelper.py": HELPER % rule})
        return report, [(ship.get("blast_damage"), ship.get("blast_reach")) for ship in
                        (found["ships/heron/ship.json"], found["ships/tower/ship.json"])]
    none = [(None, None)] * 2
    usual = ("\tpHull = pShip.GetHull()\n\tif pHull:\n\t\tpShip.SetSplashDamage("
             "pHull.GetMaxCondition() * 0.1, pShip.GetRadius() * 2.0)\n")
    report, found = blasts(usual)
    assert found == none and "blast" not in report, report

    report, found = blasts("\tpShip.SetSplashDamage(math.sqrt(pShip.GetHull().GetMaxCondition() "
                           "* 5.0), 40.0)\n")
    assert found == [(50.0, 40.0), (round(4500 ** 0.5, 4), 40.0)], found
    assert "the mod's own" in report
    # A mod whose ships end in none, and one that asks for what is not known.
    assert blasts("")[1] == [(0.0, 0.0)] * 2
    report, found = blasts("\tpShip.SetSplashDamage(pShip.GetRadius() * 9.0, 40.0)\n")
    assert found == none and "asks for the ship's radius" in report, report
    # What it does afterwards is of no matter, unless that is another blast.
    once = "\tpShip.SetSplashDamage(60.0, 40.0)\n\tApp._thing.Go()\n"
    assert blasts(once)[1] == [(60.0, 40.0)] * 2
    for odd in (once + once, "\tpShip.SetSplashDamage(App.Any(), 40.0)\n", "\twhile 1:\n\t\tpass\n",
                "\tpShip.SetSplashDamage(1.0 / 0, 40.0)\n",
                "\tpShip.SetSplashDamage(1e308 * 10, 40.0)\n"):
        report, found = blasts(odd)
        assert found == none and "the server takes the unmodded game's" in report, (odd, report)


def test_only_a_blast_that_is_sure_is_written():
    def blasts(rule, before="", heron="", figures=True):
        """What the two ships end in: (500 hull, 20 mass) and (900 hull)."""
        files = {**WRITTEN, "Foundation.py": "",
                 "loadspacehelper.py": HELPER.replace("def CreateShip", before + "def CreateShip", 1)
                 % rule}
        if heron:
            files["ships/Heron.py"] = files["ships/Heron.py"].replace('"Species": 1', heron)
        report, found = made(files)
        return report, [(ship.get("blast_damage"), ship.get("blast_reach")) for ship in
                        (found["ships/heron/ship.json"], found["ships/tower/ship.json"])]
    none, tell = (None, None), "\tpShip.SetSplashDamage(%s, 40.0)\n"

    # What hangs on something not known is left alone, however it is asked.
    for odd in ("\tif App.Easy():\n\t" + tell % 60.0 + "\telse:\n\t" + tell % 70.0,
                "\tif App.Easy() == 1:\n\t" + tell % 60.0,
                "\tif 1 != App.Easy():\n\t" + tell % 60.0,
                "\tif App.Easy() is None:\n\t" + tell % 60.0,
                "\tif App.Easy() in (1, 2):\n\t" + tell % 60.0,
                "\tif not App.Easy():\n\t" + tell % 60.0,
                "\tif 0 or App.Easy():\n\t" + tell % 60.0,
                "\tif kStats.has_key(App.Easy()):\n\t" + tell % 60.0,
                "\ttry:\n\t\tn = App.Easy() * 2\n\texcept:\n\t\tn = 5.0\n" + tell % "n",
                "\twhile App.Easy():\n\t\tpass\n" + tell % 60.0):
        report, found = blasts(odd)
        assert found == [none] * 2 and "the server takes the unmodded game's" in report, (odd, report)
    report, found = blasts(tell % "Most", "Most = 60.0\nif App.Easy():\n\tMost = 70.0\n")
    assert found == [none] * 2, report
    # Where both ways come to the same it is sure.
    same = "\tif App.Easy():\n\t\tApp.Tell(1)\n" + tell % 60.0 + "\tif App.Easy():\n\t\treturn\n"
    assert blasts(same)[1] == [(60.0, 40.0)] * 2
    # The ship itself is there, and a list is only itself.
    assert blasts("\tif pShip != None and pShip.GetHull():\n\t" + tell % 60.0)[1] == [(60.0, 40.0)] * 2
    assert blasts("\tif [1] is [1]:\n\t" + tell % 60.0)[1] == [(0.0, 0.0)] * 2

    # What fails after the one place that says it is of no matter only if it cannot come again.
    fails = "App._thing.Go()\n"
    for again in ("\tfor n in (1, 2):\n\t" + tell % "n * 30.0" + "\t\tif n == 1:\n\t\t\t" + fails,
                  "\tn = 0\n\twhile n < 2:\n\t\tn = n + 1\n\t" + tell % "n * 30.0" + "\t\t" + fails):
        assert blasts(again)[1] == [none] * 2, again
    assert blasts("\tTell(pShip)\n\t" + fails, "def Tell(pShip):\n" + tell % 60.0)[1] == [none] * 2

    # A ship's own script says what it is, and what is not in there is not made up.
    by_kind = "\tif kStats.has_key('Blast'):\n\t" + tell % "kStats['Blast']"
    assert blasts(by_kind, heron='"Species": 1, "Blast": 7.5')[1] == [(7.5, 40.0), (0.0, 0.0)]
    by_file = "\tif kStats['HardpointFile'] == 'heronhp':\n\t" + tell % 60.0
    assert blasts(by_file)[1] == [(60.0, 40.0), (0.0, 0.0)]
    report, found = blasts(tell % 60.0, heron='"Kind": 1')
    assert found[1] == (60.0, 40.0), report
    report, found = blasts("\tn = kStats['Species']\n" + tell % 60.0, heron='"Kind": 1')
    assert found == [none, (60.0, 40.0)] and "1 Heron: its blast when it dies is not known" in report

    # Each reading asks the script anew: what one did to a list is not there in the next.
    grows = "\tn = kStats['Blast']\n\tn[0] = n[0] + 1.0\n" + tell % "n[0]"
    assert blasts(grows, heron='"Species": 1, "Blast": [60.0]')[1][0] == (61.0, 40.0)
    # Both ways are gone in there too.
    unsure = '"Species": 1}\n\tif App.Easy():\n\t\tkShipStats["Blast"] = %s\n\tkShipStats["Kind"] = {"A": 1'
    by_kind = "\tn = 60.0\n\tif kStats.has_key('Blast'):\n\t\tn = kStats['Blast']\n" + tell % "n"
    assert blasts(by_kind, heron=unsure % 70.0)[1] == [none, (60.0, 40.0)]
    assert blasts(by_kind, heron=unsure % 60.0)[1] == [(60.0, 40.0)] * 2
    # Too many ways are refused before they are written out.
    one_way, most = mod_data.one_way, []
    def counted(*given):
        told, taken = one_way(*given)
        most.append(len(taken))
        return told, taken
    with mock.patch.object(mod_data, "one_way", counted):
        report, found = blasts("\tfor n in range(3000):\n\t\tif App.Easy():\n\t\t\tpass\n" + tell % 60.0)
        assert found == [none] * 2 and "too much hangs" in report, report
        report, found = blasts(tell % 60.0 + "\tfor n in range(3000):\n\t\tif App.Easy():\n\t\t\tpass\n")
        assert found == [none] * 2 and "too much hangs" in report, report
    assert max(most) <= mod_data.MOST_WAYS, most

    # The usual rule for all but one ship: only that one gets a blast of its own.
    usual = "pShip.SetSplashDamage(pShip.GetHull().GetMaxCondition() * 0.1, pShip.GetRadius() * 2.0)\n"
    but_one = "\tif kStats['Name'] == 'Heron':\n\t" + tell % 60.0 + "\telse:\n\t\t" + usual
    assert blasts(but_one)[1] == [(60.0, 40.0), none]

    # No more than the server takes, and no script reaches into what is written.
    for much in (tell % "1e9", "\tpShip.SetSplashDamage(10.0, 1e7)\n"):
        report, found = blasts(much)
        assert found == [none] * 2 and "more than the server takes" in report, report
    assert blasts(tell % "1e8")[1] == [(1e8, 40.0)] * 2


def test_a_mods_script_does_not_touch_what_is_written():
    """The numbers a ship is written with, its folder's name among them, are not a script's."""
    ship = {"name": "Heron", "species_id": 1, "folder": "heron", "hull_hp": 500.0,
            "mass": 20.0, "radius": 2.0}
    before = dict(ship)
    for grab in ("pShip.ship", "pShip._ship"):
        rule = f"\t{grab}['folder'] = '../../out'\n\t{grab}['hull_hp'] = 1\n" \
               "\tpShip.SetSplashDamage(60.0, 40.0)\n"
        with tempfile.TemporaryDirectory() as folder:
            write(folder, {**WRITTEN, "Foundation.py": "", "loadspacehelper.py": HELPER % rule})
            tell = mock.Mock()
            mod_data.read_blasts(mod_data.Files(os.path.join(folder, "scripts")), [ship], tell)
        # It was read, and refused or taken for what it is.
        assert tell.mock_calls, grab
        assert {k: v for k, v in ship.items() if not k.startswith("blast")} == before, (grab, ship)


def test_a_map_is_read():
    report, found = made(WRITTEN)
    ring = found["maps/system-1.json"]
    assert ring["name"] == "Ring"
    sun, first, second = ring["bodies"]
    assert sun["radius"] == 333.0                       # 1000 / 3 as Python 1.5 has it
    assert [first["name"], second["name"]] == ["Planet 0", "Planet 2"]
    assert second["radius"] == 92.0 and second["position"][0] == 200.0
    # The first two numbers of the game's generator from the seed 7.
    assert [first["position"][1], second["position"][1]] == [61 % 50, 17422 % 50], ring
    assert "1 Menu: left out what the host puts there as ships: 1 Buoy (it is not among" in report
    # A host may reckon with a ship's own figures, but nothing is placed by them.
    at, call = "Systems/Ring/Ring_S.py", 'loadspacehelper.CreateShip("Buoy", pSet, "Buoy 1", "")'
    assert WRITTEN[at].count(f"\t{call}\n") == 1
    for more, there in (("\tb.Hurt(b.GetHull().GetMost() * 0.8 + 1)\n", True),
                        ("\tp = App.Planet_Create(9.0, 'a.nif')\n\tpSet.AddObjectToSet(p, 'Odd')\n"
                         "\tp.SetTranslateXYZ(b.GetHull().GetMost() * 0.8, 0.0, 0.0)\n", False),
                        ("\tp = App.Planet_Create(b.GetSize() * 2.0, 'a.nif')\n"
                         "\tpSet.AddObjectToSet(p, 'Odd')\n", False)):
        report, found = made({**WRITTEN, at: WRITTEN[at].replace(f"\t{call}\n",
                                                                 f"\tb = {call}\n{more}")})
        assert ("maps/system-1.json" in found) is there, (more, report)


def with_ring(more):
    at, call = "Systems/Ring/Ring_S.py", '\t\tloadspacehelper.CreateShip("Buoy", pSet, "Buoy 1", "")\n'
    assert WRITTEN[at].count(call) == 1
    return made({**WRITTEN, at: WRITTEN[at].replace(call, "".join(f"\t\t{m}\n" for m in more))})


SPOT = ('w = App.Waypoint_Create("Spot", "Ring", None)', "w.SetTranslateXYZ(1.0, 2.5, -3.0)",
        "f = App.TGPoint3()", "f.SetXYZ(0.0, 0.0, 1.0)", "u = App.TGPoint3()",
        "u.SetXYZ(1.0, 0.0, 0.0)", "w.AlignToVectors(f, u)")


def test_the_ships_of_a_map_are_brought():
    make = 'b = loadspacehelper.CreateShip("%s", pSet, "%s", "%s")'
    good = make % ("Tower", "Post", "Spot")
    post = {"name": "Post", "species": 4, "position": [1.0, 2.5, -3.0],
            "forward": [0.0, 0.0, 1.0], "up": [1.0, 0.0, 0.0]}
    for more, ships, why in (
            ([good], [post], "has ships that belong to no player"),
            ([good, "b.DamageSystem(b.GetHull(), b.GetHull().GetMaxCondition() * 0.75)"],
             [{**post, "hull": 0.25}], "(Post)"),
            ([good, "b.DamageSystem(b.GetHull(), 0.5 * b.GetHull().GetMaxCondition())",
              make % ("Tower", "Two", "Spot"), "b.SetScale(2.0)"], [{**post, "hull": 0.5}],
             "1 Tower (it has another size than its model)"),
            ([good, "b.DamageSystem(b.GetHull(), 50.0)"], None, "damaged in a way that is not"),
            ([good, "b.DamageSystem(b.GetShields(), b.GetHull().GetMaxCondition())"], None,
             "damaged in a way that is not"),
            ([good, "b.DamageSystem(b.GetHull(), b.GetHull().GetMaxCondition() * 1.0)"], None,
             "damaged, or placed, in a way"),
            ([make % ("Tower", "Post", "Nowhere")], None, "its place is not known"),
            ([make % ("Tower", "P" * 32, "Spot")], None, "its name is too long"),
            ([make % ("Tower", "P\xe9", "Spot")], None, "more than plain letters"),
            (["for i in range(66):", f"\t{good}"], [post] * 64, "2 Tower (the server has no room")):
        report, found = with_ring([*SPOT, *more])
        assert found["maps/system-1.json"].get("ships") == ships, (more, found, report)
        assert why in report, (more, report)


def test_a_map_that_is_another_on_each_machine_is_not_fit():
    seed, at = "\tApp.g_kSystemWrapper.SetRandomSeed(7)\n", "Systems/Ring/Ring.py"
    assert WRITTEN[at].count(seed) == 1
    report, found = made(WRITTEN)
    assert "unfit" not in found["maps/system-1.json"] and "not fit" not in report
    report, found = made({**WRITTEN, at: WRITTEN[at].replace(seed, "")})
    assert "at random" in found["maps/system-1.json"]["unfit"]
    assert "1 Menu: not fit for multiplayer, the server leaves the map out" in report
    # One such place among a map's others is enough, and its first file says so.
    menu = WRITTEN["Systems/Menu/Menu.py"]
    far = WRITTEN[at].replace('"Ring"', '"Far"').replace(seed, "")
    report, found = made({**WRITTEN, "Systems/Ring/Far.py": far})
    assert menu.count('"Systems.Ring.Far"') == 1
    assert "at random" in found["maps/system-1.json"]["unfit"]
    assert "unfit" not in found["maps/system-1-1.json"] and "1 Menu, Far: not fit" in report


def test_a_map_has_the_name_the_game_gives_it():
    def ring(name="Ring", more=""):
        text = WRITTEN["Systems/Ring/Ring.py"].replace('"Ring"', f'"{name}"')
        return made({**WRITTEN, "Systems/Ring/Ring.py": text.replace(
            "\tRing_S.Initialize(pSet)\n", f"\tRing_S.Initialize(pSet)\n{more}")})
    assert ring("The Ring")[1]["maps/system-1.json"]["name"] == "The Ring"
    planets = ('\tfor i in range(%d):\n\t\tpPlanet = App.Planet_Create(9.0, "a.nif")\n'
               '\t\tpSet.AddObjectToSet(pPlanet, "More %%d" %% i)\n')
    assert len(ring(more=planets % 509)[1]["maps/system-1.json"]["bodies"]) == 512
    for (report, found), why in ((ring("R" * 64), "its name is too long"),
                                 (ring("R\xe9ng"), "more than plain letters"),
                                 (ring(more=planets % 510), "513 planets, suns and asteroids")):
        assert "maps/system-1.json" not in found and why in report, (why, report)


def test_the_places_one_warps_to_are_read():
    menu, ring = WRITTEN["Systems/Menu/Menu.py"], WRITTEN["Systems/Ring/Ring.py"]
    assert menu.count('"Systems.Ring.Far"') == 1
    menu = menu.replace('"Systems.Ring.Far"', '"Systems.Ring.Far", "Systems.Ring.Gone", '
                                              '"Systems.Ring.Ring", "Systems.Ring.Farther"')
    far = ring.replace('"Ring"', '"%s"').replace("Ring_S.Initialize", "None and Ring_S.Initialize")
    files = {**WRITTEN, "Systems/Menu/Menu.py": menu, "Systems/Ring/Far.py": far.replace("%s", "Far"),
             "Systems/Ring/Farther.py": far.replace("%s", "Farther")}
    report, found = made(files)
    # The one that is not there leaves no gap: the server stops at the first missing number.
    assert [found[f"maps/system-1{n}.json"]["name"] for n in ("", "-1", "-2")] == [
        "Ring", "Far", "Farther"]
    assert "maps/system-1-3.json" not in found and "place 1 Menu, Gone: " in report, report
    assert "maps: 1 of 1" in report, report
    # Two places of one name are one to the server.
    report, found = made({**files, "Systems/Ring/Farther.py": far.replace("%s", "Far")})
    assert "maps/system-1-2.json" not in found and "has its name" in report


def test_whatever_goes_wrong_in_a_compiled_file_leaves_it_unread():
    with tempfile.TemporaryDirectory() as folder:
        write(folder, {"Odd.pyc": pyc([op(83)], (None,), ())})
        files, source = Files(os.path.join(folder, "scripts")), script_reader.pyc15.source
        for wrong in (AttributeError("no such thing"), AssertionError(), ZeroDivisionError()):
            def fails(path):
                raise wrong
            script_reader.pyc15.source = fails
            try:
                files.text("Odd")
                said = "read"
            except Unreadable as e:
                said = str(e)
            finally:
                script_reader.pyc15.source = source
            assert said.startswith("Odd.pyc cannot be read"), said


def test_of_two_with_one_name_the_later_holds():
    at = "ships/Hardpoints/HeronHP.py"
    first = ('Gun = App.PulseWeaponProperty_Create("Cannon")\nGun.SetMaxDamage(-7.0)\n'
             'Gun.SetPosition(9.0, 9.0, 9.0)\n')
    kept = made({**WRITTEN})[1]["ships/heron/subsystems.json"]
    report, found = made({**WRITTEN, at: WRITTEN[at].replace("Hull = App.", first + "Hull = App.", 1)})
    assert found["ships/heron/subsystems.json"] == kept, found["ships/heron/subsystems.json"]
    assert "'Cannon' is in its file more than once; the game keeps the last" in report


CHILD = """import App
import GlobalPropertyTemplates
ParentPropertyScript = "ships.Hardpoints.%s"
if not "g_bIsModelPropertyEditor" in dir(App):
	ParentModule = __import__("ships.Hardpoints.%s", globals(), locals(), ["*"])
	reload(ParentModule)
Hull = App.HullProperty_Create("Hull")
Hull.SetMaxCondition(777.0)
App.g_kModelPropertyManager.RegisterLocalTemplate(Hull)
Spare = App.PulseWeaponProperty_Create("Spare Cannon")
Spare.SetMaxDamage(-30.0)
App.g_kModelPropertyManager.RegisterLocalTemplate(Spare)
def LoadPropertySet(pObj):
"""
CALLS = ('\tif not "g_bIsModelPropertyEditor" in dir(App):\n'
         "\t\tParentModule.LoadPropertySet(pObj)\n")


def test_a_ship_that_builds_on_another():
    at = "ships/Hardpoints/copycathp.py"
    own = LOAD % "Hull" + LOAD % "Spare Cannon"

    def copycat(text):
        report, found = made({**WRITTEN, at: text})
        return report, found.get("ships/copycat/ship.json"), found.get("ships/copycat/subsystems.json"), found
    report, ship, systems, found = copycat(CHILD % ("HeronHP", "HeronHP") + CALLS + own)
    assert ship, report
    heron, theirs = found["ships/heron/ship.json"], found["ships/heron/subsystems.json"]
    # Its own hull in its parent's place, everything else its parent's, and what is new at the end.
    assert (ship["hull_hp"], heron["hull_hp"]) == (777.0, 500.0), ship
    assert ship["species_id"] == 3 and ship["species"] == heron["species"], ship
    assert ship["torpedo_store"] == heron["torpedo_store"], ship
    names, before = ([p["name"] for p in s] for s in (systems, theirs))
    assert [n for n in names if n != "Spare Cannon"] == before and "Spare Cannon" in names, names
    numbers = {p["name"]: p.get("part") for p in systems}
    assert all(numbers[p["name"]] == p.get("part") for p in theirs), (numbers, theirs)
    # Without the call it takes nothing of its parent's but what it asks for by name.
    report, ship, systems, _ = copycat(CHILD % ("HeronHP", "HeronHP") + own)
    assert {p["name"] for p in systems} <= {"Hull", "Spare Cannon"} and ship["hull_hp"] == 777.0, systems
    for text, why in (
            (CHILD % ("copycathp", "CopycatHP") + CALLS + own, "it builds on itself"),
            (CHILD.replace("ships.Hardpoints.%s\", g", "Tactical.%s\", g") % ("HeronHP", "HeronHP") + CALLS + own,
             "it builds on another ship's file"),
            (CHILD % ("HeronHP", "HeronHP") + CALLS.replace("pObj)", "3)") + own,
             "it builds on another ship's file")):
        report, ship, _, _ = copycat(text)
        assert not ship and "ship 3 Copycat: " + why in report, (why, report)


def test_what_is_not_loaded_counts_for_nothing():
    at = "ships/Hardpoints/copycathp.py"
    heron = WRITTEN["ships/Hardpoints/HeronHP.py"]
    base = ('Rock = App.ShipProperty_Create("Rock")\nRock.SetStationary(1)\n'
            'App.g_kModelPropertyManager.RegisterLocalTemplate(Rock)\n')
    parent = heron.replace("def LoadPropertySet", base + "def LoadPropertySet", 1)
    assert parent != heron
    parent += LOAD % "Rock"

    def file_of(text):
        with tempfile.TemporaryDirectory() as folder:
            write(folder, {**WRITTEN, "ships/Hardpoints/HeronHP.py": parent, at: text})
            return mod_data.ship_file(Files(os.path.join(folder, "scripts")), "copycathp")
    head = CHILD % ("HeronHP", "HeronHP")
    alone, whole = file_of(head + LOAD % "Hull"), file_of(head + CALLS + LOAD % "Hull")
    assert whole.stationary() and not alone.stationary()
    assert whole.ammunition() and not alone.ammunition(), (whole.ammunition(), alone.ammunition())


def test_a_slot_that_cannot_be_is_not_counted_up_to():
    at = "ships/Hardpoints/HeronHP.py"
    text = WRITTEN[at]
    assert "SetMaxTorpedoes(1, 5)" in text, text
    for wrong in ("1000000000, 5", "4, 5", "-1, 5", "1.5, 5", "1, 5000000"):
        report, found = made({**WRITTEN, at: text.replace("SetMaxTorpedoes(1, 5)",
                                                          f"SetMaxTorpedoes({wrong})")})
        assert "ships/heron/ship.json" not in found, (wrong, report)


def test_which_starbase_is_not_guessed():
    head = "def CreateStarbase():\n"
    make = "\tpBase = loadspacehelper.CreateShip(%s, None, \"Base\", \"\")\n"
    for body, base in (('\ts = "Heron"\n\tif Shared.g_x:\n\t\ts = "Tower"\n' + make % "s", None),
                       ('\tif Shared.g_x:\n\t\ts = "Tower"\n\telse:\n\t\ts = "Heron"\n'
                        + make % "s", None),
                       ('\ts = "Heron"\n\tif Shared.g_x:\n\t\tt = 1\n' + make % "s", "Heron"),
                       ('\ts = "Heron"\n\ts = Shared.Which()\n' + make % "s", None),
                       ('\ts = "Heron"\n\tfor s in ("Tower", "Heron"):\n\t\tpass\n'
                        + make % "s", None),
                       ('\ts = "Tower"\n\tif s == "Tower":\n\t\ts = "Heron"\n' + make % "s",
                        "Heron")):
        with tempfile.TemporaryDirectory() as folder:
            write(folder, {"Mission.py": head + body, "Shared.py": "g_x = 1\n"})
            files = Files(os.path.join(folder, "scripts"))
            try:
                found = mod_data.mission_script.starbase(files, files.tree("Mission"))
            except Unreadable:
                found = None
            assert found == base, (body, found)


def test_a_list_from_folders():
    report, found = made(FOLDERS)
    numbers = {n: found[f"ships/{n}/ship.json"]["species_id"]
               for n in found["manifest.json"]["ships"]}
    assert numbers == {"tower": 2, "heron": 3}, numbers     # apple is 1 and has no ship file
    assert "ship 1 apple: there is no script" in report
    assert "Custom/Lists: Small, Large" in report and "Mode settings read: Mission1. " in report
    _, found = made(FOLDERS, "Multiplayer.Episode.Mission2.Mission2")
    assert found["ships/heron/ship.json"]["species_id"] == 1
    assert found["manifest.json"]["ships"] == ["heron"]


def test_what_the_menu_offers():
    def menu(files):
        report, found = made(files)
        return report, {n: found[f"ships/{n}/ship.json"].get("in_menu", True)
                        for n in found["manifest.json"]["ships"]}

    # The menu ends before the highest number, as the original's: Tower is 4.
    for most, offered in ((4, False), (5, True)):
        script = WRITTEN["Multiplayer/SpeciesToShip.py"].replace("SHIPS = 3", f"SHIPS = {most}")
        files = {**WRITTEN, "Multiplayer/SpeciesToShip.py": script}
        assert menu(files)[1] == {"heron": True, "tower": offered}
    script = "Custom/Bedrock/MultiplayerExclusions.py"
    assert menu(FOLDERS)[1] == {"tower": True, "heron": True}
    report, offered = menu({**FOLDERS, script: 'ExcludedShips = ["Decoy", "Tower"]\n'})
    assert offered == {"tower": False, "heron": True} and "not offered" not in report
    for unreadable in ("ExcludedShips = 3\n", "import App\nExcludedShips = App.Ask()\n", "x = 1\n"):
        report, offered = menu({**FOLDERS, script: unreadable})
        assert offered == {"tower": True, "heron": True}
        assert "list of ships that are not offered cannot be read" in report


def test_it_stops_where_it_does_not_know_how_the_mod_counts():
    other = {**WRITTEN, "Multiplayer/SpeciesToShip.py":
             "import App\nkSpeciesTuple = App.AskSomebody()\n"}
    assert "in a way this tool does not know" in stops(other)
    other["Multiplayer/SpeciesToShip.py"] = 'kSpeciesTuple = ((None, 0), "Heron")\n'
    assert "a list of another kind" in stops(other)
    assert "no mission 9" in stops(WRITTEN, "9")
    assert "no scripts folder" in stops({})
    with tempfile.TemporaryDirectory() as folder:
        write(folder, WRITTEN)
        try:
            mod_data.make(folder, folder)
            raise AssertionError("it wrote over a folder in use")
        except SystemExit as e:
            assert "something in it already" in str(e)


def test_a_game_that_was_never_started_is_refused():
    for name, where in (("App.pyc", "scripts/App.pyc"), ("mainmenu/menu.pyc", "scripts/mainmenu"),
                        ("Multiplayer/Any.pyc", "scripts/Multiplayer")):
        why = stops({**{k: v for k, v in WRITTEN.items() if name[:4] not in k
                        or k.endswith(".py")}, name: None})
        assert why.startswith(f"{where} is not there") and "start the game once" in why, why
    with tempfile.TemporaryDirectory() as folder:
        write(folder, {"mainmenu/New.py": "", "mainmenu/menu.py": "", "ships/any.py": "",
                       "mainmenu/deeper/Not.py": "", "ships/Deeper/Too.py": ""})
        assert mod_data.uncompiled(folder) == ["scripts/ships/Deeper/Too.py",
                                               "scripts/mainmenu/New.py"]
    assert "the game has not compiled them yet" in made(WRITTEN)[0]


def test_ships_of_like_names_get_a_folder_each():
    taken = set()
    given = [mod_data.own_folder(name, number, taken) for number, name in enumerate(
        ("Ship!", "Ship-3", "Ship?", "SHIP", "Ship-4", "Ship-3", "?"), 1)]
    assert given[:2] == ["ship", "ship-3"] and len(set(given)) == 7 == len(taken), given


def test_the_hashes_are_those_of_the_game():
    _, found = made({**WRITTEN, "App.pyc": b"12345678", "mainmenu/menu.pyc": b"x",
                      "mainmenu/Beam.PYC": b"y"})
    hashes = found["hashes.json"]
    assert hashes["version_string_hash"] == "0x7E0CE243"
    assert [d["path"] for d in hashes["directories"]] == [
        "scripts", "scripts", "scripts/ships", "scripts/mainmenu", "scripts/Multiplayer"]
    with open(os.path.join(HERE, "..", "manifests", "vanilla-1.1.json"), encoding="utf-8") as f:
        shipped = json.load(f)["directories"]
    assert [d["dir_name_hash"] for d in hashes["directories"]] == [
        d["dir_name_hash"] for d in shipped]
    assert [f["filename"] for f in hashes["directories"][0]["files"]] == ["App.pyc"]
    assert hashes["directories"][2]["subdirs"][0]["files"][0]["filename"] == "heronhp.pyc"
    # The game asks Windows for *.pyc, which gives it both.
    assert [f["filename"] for f in hashes["directories"][3]["files"]] == ["Beam.PYC", "menu.pyc"]


def read(text, call="Go", **files):
    """What Go() of this script gives."""
    with tempfile.TemporaryDirectory() as folder:
        write(folder, {"Systems/A/A.py": text, **files})
        reader = Reader(Files(os.path.join(folder, "scripts")), {}, ("Systems",), 200_000)
        return reader.ask("Systems", "A", "A", call=call)


def test_the_reader_reckons_as_the_game_does():
    assert read("def Go(a = 7):\n\treturn a / 2, 7.0 / 2, -a % 4, 'n%02d' % a\n") == (
        3, 3.5, 1, "n07")
    assert read("k = []\ndef Go():\n\tk.append(1, 'b')\n\tk.append(2)\n\treturn k\n") == [
        (1, "b"), 2]
    assert read("def Go():\n        i = 0\n\twhile 1:\n\t\ti = i + 1\n"
                "\t\tif i > 5: break\n\treturn i\n") == 6
    assert read("def Go():\n\ttry:\n\t\timport Nowhere\n\texcept ImportError, e:\n"
                "\t\tprint 'none'\n\t\treturn `5` <> '5'\n") == 0


def test_old_words_in_a_text_are_only_text():
    assert read("def Go():\n\tprint 'x'  # don't\n"
                "\treturn '0123', \"a <> `b`\", 'it\\'s 010', 010 <> 8, `7`\n") == (
        "0123", "a <> `b`", "it's 010", 0, "7")
    assert read("def Go():\n\ta = '''one\n0123 <> two'''\n\tprint '''three\nfour'''\n"
                "\treturn a, \"'\", 010, \"'\"  # 010 <> \"\n") == (
        "one\n0123 <> two", "'", 8, "'")


def test_the_reader_has_no_way_out():
    with tempfile.TemporaryDirectory() as folder:
        mark = os.path.join(folder, "mark").replace("\\", "/")
        attempts = [
            f"return open('{mark}', 'w')", f"exec \"open('{mark}', 'w')\"\n\treturn Gone",
            f"import os\n\treturn os.system('echo > {mark}').x + 1",
            "import nt\n\treturn nt.listdir('C:/')", "import nt\n\treturn nt.listdir('/')",
            "import nt\n\treturn nt.listdir('scripts/../..')",
            "import nt\n\treturn nt._files", "return ().__class__", "return eval('1')",
            "return getattr(1, 'real')", "import sys\n\treturn 1", "return ([], 'pop')()",
            "return __import__('subprocess')", "return Go.node", "return 'a'.join",
            # and none to keep it busy or to fill the memory
            "while 1: pass", "return Go()", "return range(1000000000)", "return 9 ** 9 ** 9",
            "return '%999999999d' % 1", "return '%*d' % (99999999, 1)",
            "a = 'a'\n\twhile 1: a = a + a", "a = [1]\n\twhile 1: a = a + a",
            "a = [1]\n\tfor i in a: a.append(i)",
            "a = 3\n\twhile 1: a = a * a",
            "import string\n\ta = ['a' * 90000] * 90000\n\treturn string.join(a, '')",
            "a = b = (1,)\n\tfor i in range(99): a, b = (a, a), (b, b)\n\treturn a == b",
            "a = b = (1,)\n\tfor i in range(99): a = (a, a)\n\treturn {a: 1}",
        ]
        for text in attempts:
            began = time.monotonic()
            try:
                found = read(f"def Go():\n\t{text}\n")
            except Unreadable:
                found = None
            assert found is None, (text, found)
            assert time.monotonic() - began < 10, text
            assert not os.path.exists(mark), text


def test_scripts_as_they_come_back_from_compiled_files():
    text = script_reader.named_imports("import A.B\n# imports x\n# imports y\nk = 1\n")
    assert text == "from A.B import x, y\nk = 1\n", text
    tree = script_reader.parsed("def Empty(p):\ndef Next():\n\treturn 1\ndef Last():\n", "x")
    assert [n.name for n in tree.body] == ["Empty", "Next", "Last"]


def main():
    tests = [f for name, f in sorted(globals().items()) if name.startswith("test_")]
    for test in tests:
        said = test()
        print(f"  ok  {test.__name__}" + (f" ({said})" if said else ""))
    print(f"{len(tests)}/{len(tests)} passed")


if __name__ == "__main__":
    main()
