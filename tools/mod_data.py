#!/usr/bin/env python3
"""Make everything the server needs for a modded game out of the game's own folder.

  python tools/mod_data.py GAMEFOLDER -o OUT [--mode Mission1]
  openbc-server --data OUT --manifest OUT/hashes.json ...

GAMEFOLDER is the installed game with the mod in it, the folder that has scripts/ in it.
OUT is a new folder. It gets the ships and projectiles with the numbers the mod counts
them by, the shape of each ship's hull out of its model, the maps, the game modes, the file hashes players are checked against, and
report.txt: what was read, what was left out and why.

--mode says for which mission: a mod may count its ships differently in each. A name
(Mission21), its number, or the script as the server's -m has it
(Multiplayer.Episode.Mission21.Mission21). The report names the missions one OUT serves.

The mod's scripts are read and never run (see script_reader.py). What cannot be read is
left out by name and never guessed. The mod's files stay where they are: OUT is made from
them, so it is for your own server and not for passing on.
"""
import argparse
import ast
import collections
import concurrent.futures
import contextlib
import io
import json
import math
import os
import re
import sys

import scrape_bc
import scrape_maps
from scrape_maps import Anything
import mission_script
import damage_rule
import nif
from mission_script import dotted
from script_reader import Files, Known, Reader, Share, Ship, Unreadable

MOST_NUMBER = 255           # a ship's number is one byte on the wire
MOST_BODIES = 1000          # in one map
MOST_PARTS = 1000           # in one ship file
MOST_ABOVE = 4              # ship files that build on one another

# In a ship file, but no system of the ship: they get no number.
NO_SYSTEM = {"ShipProperty", "PositionOrientationProperty", "ObjectEmitterProperty",
             "BlinkingLightProperty"}
# Settings a ship file gives once for each of several places.
BY_PLACE = {"SetMaxShields", "SetShieldChargePerSecond", "SetMaxTorpedoes",
            "SetTorpedoScript"}
# Settings whose values are directions, and what scrape_bc.py calls those.
DIRECTIONS = {"SetOrientation": ("Forward", "Up", "Right"), "SetDirection": ("Direction",),
              "SetRight": ("Right",)}
# What stands in the order a ship's systems are told in, and so not among its parts, or is
# no system at all; and what a group of weapons is for.
GROUPS = {"weapon_system", "torpedo_system"}
NO_PART = GROUPS | {"engine", "emitter", "ship"}
WEAPONS = {"PHASER": "phaser", "PULSE": "pulse_weapon", "TRACTOR": "tractor_beam",
           "TORPEDO": "torpedo_tube"}
GETTERS = ("GetDamage", "GetLaunchSpeed", "GetPowerCost", "GetGuidanceLifetime",
           "GetMaxAngularAccel", "GetLifetime")
HASHED = (("scripts", "App.pyc", False), ("scripts", "Autoexec.pyc", False),
          ("scripts/ships", "*.pyc", True), ("scripts/mainmenu", "*.pyc", False),
          ("scripts/Multiplayer", "*.pyc", True))


MOST_CARRIED = 1_000_000        # torpedoes of one kind


def server_room(header, name):
    """How many of something the server of this repository takes, or None."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "include",
                        "openbc", header)
    with contextlib.suppress(OSError):
        with open(path, encoding="utf-8") as f:
            found = re.search(rf"^#define {name}\s+(\d+)", f.read(), re.M)
        return int(found[1]) if found else None
    return None


# --- how the mod counts ---

class Counted:
    """The mod's own tables for one mission: ships, projectiles and maps by number."""
    def __init__(self, files, mission):
        self.files = files
        reader = Reader(files, {"App": Anything()}, ("Custom", "Multiplayer"))
        for *module, name in list_calls(files, mission):
            reader.ask(*module)
            files.listed.clear()                # what it makes unasked is replaced
            reader.ask(*module, call=name)
        self.ships, self.ship_rule, names = self.table(reader, "SpeciesToShip", 0)
        self.types = names              # what the ships' own files call their species
        self.most_flown = names.get("MAX_FLYABLE_SHIPS")
        self.kept_off = self.exclusions(reader)
        self.projectiles, self.projectile_rule, self.kinds = self.table(
            reader, "SpeciesToTorp", 1)
        self.maps, self.map_rule, _ = self.table(reader, "SpeciesToSystem", 1)

    def exclusions(self, reader):
        """The ships the mod's own menu passes over, by name; None if it has a list of them
        that cannot be read."""
        script = ("Custom", "Bedrock", "MultiplayerExclusions")
        if not self.files.script(*script):
            return set()
        try:
            names = reader.ask(*script).names.get("ExcludedShips")
        except Unreadable:
            return None
        if not isinstance(names, (list, tuple)) or not all(isinstance(n, str) for n in names):
            return None
        return {n.lower() for n in names}

    def on_menu(self, number, name):
        """The menu goes up to the number before MAX_FLYABLE_SHIPS, as the original's."""
        most = self.most_flown
        return ((not isinstance(most, int) or number < most)
                and name.lower() not in (self.kept_off or ()))

    def table(self, reader, script, at):
        """kSpeciesTuple as {number: entry}, how it is made, and the script's names. `at`
        is where in an entry the script stands."""
        before = len(self.files.listed)
        tree = self.files.tree("Multiplayer", script)
        names = reader.ask("Multiplayer", script).names
        rows = names.get("kSpeciesTuple")
        written = any(isinstance(n, ast.Assign) and dotted(n.targets[0]) == ["kSpeciesTuple"]
                      and isinstance(n.value, ast.Tuple) for n in tree.body)
        folders = list(dict.fromkeys(self.files.listed if script == "SpeciesToShip"
                                     else self.files.listed[before:]))
        if not written and not folders:
            raise Unreadable(f"{script} neither writes its list out nor makes it from the "
                             "files in a folder")
        if not isinstance(rows, (tuple, list)) or not all(
                isinstance(r, tuple) and len(r) > at and isinstance(r[at], (str, type(None)))
                for r in rows):
            raise Unreadable(f"{script} has a list of another kind")
        top = os.path.commonprefix([f + "/" for f in folders]).rpartition("/")[0]
        rule = "written out in the script" if written else (
            f"counted from the files in {top}" + (
                f": {', '.join(f[len(top) + 1:] for f in folders)}" if folders[1:] else ""))
        return {n: r for n, r in enumerate(rows) if r[at]}, rule, {
            k: v for k, v in names.items() if isinstance(v, int)}


    def plain(self):
        """The tables without what the scripts take from the game itself."""
        return [{n: [None if isinstance(x, Anything) else x for x in row]
                 for n, row in rows.items()}
                for rows in (self.ships, self.projectiles, self.maps)]


def list_calls(files, mission):
    """What a mission's script calls before its first function, to choose its ships."""
    calls = []
    for node in files.tree("Multiplayer", "Episode", mission, mission).body:
        if isinstance(node, ast.FunctionDef):
            break
        if isinstance(node, ast.Expr) and isinstance(node.value, ast.Call):
            name = dotted(node.value.func)
            if len(name) > 2 and name[0] == "Custom" and not node.value.args and (
                    files.script(*name[:-1])):
                calls.append(name)
    return calls


def missions(files):
    """Every mission: which list of ships it calls for and whether it has teams."""
    found = {}
    for entry in sorted(files.entries(files.path("Multiplayer", "Episode") or "").values()):
        with contextlib.suppress(Unreadable):
            tree = files.tree("Multiplayer", "Episode", entry, entry)
            teams = any(isinstance(n, ast.Assign) and dotted(n.targets[0]) ==
                        ["g_kTeamDictionary"] for n in tree.body)
            found[entry] = (list_calls(files, entry), teams)
    return found


def mission_name(asked, known):
    """The mission meant by a name, a number or a script's path."""
    name = re.split(r"[./\\]", re.sub(r"\.pyc?$", "", asked))[-1]
    name = f"mission{name}" if name.isdigit() else name.lower()
    return next((m for m in known if m.lower() == name), None)


def plain_number(node):
    """The number written there, or None."""
    try:
        value = ast.literal_eval(node)
        return value if isinstance(value, (int, float)) and math.isfinite(value) else None
    except (ValueError, TypeError, OverflowError, RecursionError):
        return None


def mode_data(files, mission, teams, ships, tell):
    """What the server needs to know of a mission. `ships` are the mod's by number. With
    "unsupported" in it the server refuses to start the mission and gives that reason."""
    mode = {"id": mission.lower(), "name": mission,
            "script": f"Multiplayer.Episode.{mission}.{mission}"}

    def left_out(why):
        tell.left_out("mission", mission, why)
        return {**mode, "unsupported": why}
    tree = files.tree("Multiplayer", "Episode", mission, mission)
    layout = mission_script.start_message(files, tree)
    makes_ships = bool(mission_script.makers_of_ships(tree))
    if layout not in (mission_script.ORIGINAL, mission_script.SPECTATORS) and not (
            makes_ships and layout in (mission_script.SYSTEMS, mission_script.DEFENDERS)):
        # with ships the computer flies, its own script writes the message
        return left_out("it starts with a message the server does not know yet")
    mode["teams"] = teams
    if layout == mission_script.SPECTATORS:
        mode["spectators"] = True
    try:
        base = mission_script.starbase(files, tree, ("Multiplayer", "Episode", mission))
        if base:
            number = next((n for n, row in ships.items() if row[0].lower() == base.lower()), None)
            if number is None:
                raise Unreadable(f"its starbase {base} is not in the list of ships")
            mode["starbase"] = number
    except Unreadable as e:
        return left_out(str(e))
    if makes_ships:
        mode["by_script"] = True
        tell.odd(mission, "it has ships the computer flies: its own script brings them, so the "
                          "server wants --scripts for it")
    return mode


def timings(files, tell):
    """What the mod changed for every ship; what cannot be read stays the original's."""
    found = {}
    for read in (mission_script.cloak_timings, mission_script.wreck_timings):
        try:
            found.update(read(files))
        except Unreadable as e:
            tell.odd("timings", f"{e}; the original's are used")
    return found


# --- ships ---

class ShipFile:
    """A hardpoint file taken apart: what it makes, how it is set, and what the ship
    takes of it. Anything but plain settings makes it Unreadable. It may build on another
    ship's file: `read(name)` gives that one's ShipFile."""
    def __init__(self, tree, read=None):
        self.made, self.now, self.points, self.loads = [], {}, {}, []
        self.read, self.parent = read, None
        self.elsewhere = {}             # names for what other scripts hold
        self.species = None             # what the game's scripts ask a ship for: a number,
                                        # or its name in SpeciesToShip
        for node in tree.body:
            if isinstance(node, ast.FunctionDef):
                if node.name == "LoadPropertySet":
                    self.load(node)
            elif isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
                self.assign(node.targets[0].id, node.value, node)
            elif isinstance(node, ast.Expr) and isinstance(node.value, ast.Call):
                self.setting(node.value, node)
            elif self.is_for_the_game(node):
                self.build_on(node)
            elif not isinstance(node, ast.Import) and not self.is_remark(node):
                self.unknown(node)
        # Of two of a kind with one name the game keeps the later.
        last = {(thing["kind"], thing["name"]): thing for thing in self.made}
        self.twice = [name for (_, name), many in collections.Counter(
            (t["kind"], t["name"]) for t in self.made).items() if many > 1]
        self.made = [t for t in self.made if last[t["kind"], t["name"]] is t]
        if self.parent:                 # what this one makes takes the place of its parent's
            theirs = [(t["kind"], t["name"]) for t in self.parent.made]
            self.made = [last.get(key, t) for key, t in zip(theirs, self.parent.made)] + [
                t for t in self.made if (t["kind"], t["name"]) not in theirs]
            self.species = self.parent.species if self.species is None else self.species
        if not self.loads:
            raise Unreadable("it loads no systems")
        if len(self.made) + len(self.loads) > 2 * MOST_PARTS:
            raise Unreadable("it has more parts than any ship should")

    @staticmethod
    def is_remark(node):
        return isinstance(node, ast.Expr) and isinstance(node.value, ast.Constant)

    @staticmethod
    def is_for_the_game(node):
        """`if not "g_bIsModelPropertyEditor" in dir(App):`, which holds in a game."""
        return isinstance(node, ast.If) and not node.orelse and ast.unparse(node.test) in (
            "not 'g_bIsModelPropertyEditor' in dir(App)", "'g_bIsModelPropertyEditor' not in dir(App)")

    def build_on(self, node):
        for step in node.body:
            called = step.value if isinstance(step, (ast.Assign, ast.Expr)) else None
            name = dotted(called.func) if isinstance(called, ast.Call) else []
            given = called.args[0] if name and called.args else None
            if name == ["__import__"] and isinstance(step, ast.Assign) and (
                    ast.unparse(step.targets[0]) == "ParentModule" and not self.parent and
                    self.read and not self.made and isinstance(given, ast.Constant)
                    and isinstance(given.value, str)):
                self.parent = self.read(given.value)
            elif name != ["reload"] or ast.unparse(given or node) != "ParentModule":
                self.unknown(node)

    @staticmethod
    def unknown(node):
        if "ParentModule" in ast.unparse(node):
            raise Unreadable("it builds on another ship's file")
        raise Unreadable(f"line {node.lineno} is no plain setting")

    def number(self, node):
        value = plain_number(node)
        return self.unknown(node) if value is None else value

    def assign(self, name, value, node):
        called = dotted(value.func) if isinstance(value, ast.Call) else []
        self.now.pop(name, None)
        self.points.pop(name, None)
        if len(called) == 2 and called[0] == "App" and called[1].endswith("_Create"):
            title = value.args[0].value if value.args and isinstance(
                value.args[0], ast.Constant) else None
            if not isinstance(title, str) or not re.fullmatch(r'[^"\\\n]+', title):
                self.unknown(node)
            self.now[name] = {"kind": called[1][:-len("_Create")], "name": title, "set": {}}
            self.made.append(self.now[name])
        elif len(called) == 2 and called[0] == "App":
            self.points[name] = None            # a direction or a colour, given next
        elif called == ["__import__"] or isinstance(value, ast.Attribute):
            self.elsewhere[name] = value.attr if isinstance(value, ast.Attribute) else None
        elif not isinstance(value, ast.Constant):
            self.unknown(node)

    def setting(self, call, node):
        owner, method = dotted(call.func)[:-1], dotted(call.func)[-1:]
        if owner == ["App", "g_kModelPropertyManager"]:
            return
        if len(owner) != 1 or call.keywords:
            self.unknown(node)
        name, method = owner[0], method[0]
        if name in self.points:
            if method == "SetXYZ" and len(call.args) == 3:
                self.points[name] = [self.number(a) for a in call.args]
            return
        if name not in self.now:
            self.unknown(node)
        if method == "SetSpecies":
            given = call.args[0] if len(call.args) == 1 else None
            self.species = (self.elsewhere.get(given.id) if isinstance(given, ast.Name)
                            else given.attr if isinstance(given, ast.Attribute)
                            else plain_number(given) if given else None)
            return
        values = []
        for a in call.args:
            if isinstance(a, ast.Name) and a.id in self.points:
                values.append(self.points[a.id])
            elif isinstance(a, ast.Attribute) and len(dotted(a)) == 2:
                values.append("." + a.attr)
            elif isinstance(a, ast.Constant) and isinstance(a.value, str):
                values.append(json.dumps(a.value))
            else:
                values.append(self.number(a))
        key = (method, values[0]) if method in BY_PLACE and values else method
        self.now[name]["set"][key] = (method, values)       # the last one holds

    def load(self, node):
        for step in node.body:
            if self.is_remark(step):
                continue
            if isinstance(step, ast.Assign) and isinstance(step.value, ast.Call) and (
                    dotted(step.value.func)[-1:] == ["FindByName"]):
                title = step.value.args[0]
                if not isinstance(title, ast.Constant) or not isinstance(title.value, str):
                    self.unknown(step)
                self.loads.append(title.value)
            elif isinstance(step, ast.If) and isinstance(step.test, ast.Compare) and all(
                    isinstance(s, ast.Expr) and isinstance(s.value, ast.Call) and
                    dotted(s.value.func)[-1:] == ["AddToSet"] for s in step.body):
                pass
            elif self.parent and self.is_for_the_game(step) and [
                    ast.unparse(s) for s in step.body] == [f"ParentModule.LoadPropertySet({node.args.args[0].arg})"]:
                self.loads += self.parent.loads
            else:
                self.unknown(step)
        if self.parent:                 # loaded again it keeps its place, with the later's values
            self.loads = list(dict.fromkeys(self.loads))

    def text(self):
        """The file written plainly, for scrape_bc.read_hardpoint()."""
        out = [""]
        for i, thing in enumerate(self.made):
            var = f"P{i}_"
            out.append(f'{var} = App.{thing["kind"]}_Create("{thing["name"]}")')
            for method, values in thing["set"].values():
                if method in DIRECTIONS:
                    for suffix, point in zip(DIRECTIONS[method], values):
                        if isinstance(point, list):
                            out += [f"{var}{suffix} = App.TGPoint3()", f"{var}{suffix}.SetXYZ("
                                    + ", ".join(map(repr, point)) + ")"]
                elif None not in values:
                    flat = [x for v in values for x in (v if isinstance(v, list) else [v])]
                    out.append(f"{var}.{method}(" + ", ".join(
                        var + v if str(v).startswith(".") else str(v) for v in flat) + ")")
        out.append("def LoadPropertySet(pObj):")
        out += [f'\tprop = App.g_kModelPropertyManager.FindByName("{name}", '
                "App.TGModelPropertyManager.LOCAL_TEMPLATES)" for name in self.loads]
        return "\n".join(out) + "\n"

    def parts(self):
        """The systems' numbers within the ship: in the order they are loaded, without
        what is no system."""
        kinds = {thing["name"]: thing["kind"] for thing in self.made}
        names = [n for n in self.loads if kinds.get(n) and kinds[n] not in NO_SYSTEM]
        return {name: number for number, name in reversed(list(enumerate(names, 1)))}

    def check_counts(self):
        """Lists are made as long as these say, so they are looked at first."""
        slots = server_room("ship_data.h", "BC_MAX_AMMO_TYPES") or 4
        for thing in self.made:
            for method, values in thing["set"].values():
                if method in ("SetTorpedoScript", "SetMaxTorpedoes") and values and not (
                        isinstance(values[0], int) and 0 <= values[0] < slots):
                    raise Unreadable(f"it has torpedoes in slot {values[0]}, and there are slots "
                                     f"0 to {slots - 1}")
                if method in ("SetMaxTorpedoes", "SetMaxReady") and values and not (
                        isinstance(values[-1], int) and 0 <= values[-1] <= MOST_CARRIED):
                    raise Unreadable(f"{thing['name']} holds {values[-1]} torpedoes")

    def stationary(self):
        return any(thing["set"].get("SetStationary", (0, [0]))[1] == [1] for thing in self.made
                   if thing["kind"] == "ShipProperty" and thing["name"] in self.loads)

    def attack(self):
        """The script it attacks with when the computer flies it, by its name there."""
        named = [thing["set"]["SetAIString"][1][0] for thing in self.made
                 if thing["kind"] == "ShipProperty" and thing["name"] in self.loads
                 and thing["set"].get("SetAIString", (0, []))[1]]
        return named[-1].strip("\"'") if named and isinstance(named[-1], str) else ""

    def station(self):
        """Whether it is of the genus of stations, which changes where its systems are
        hurt."""
        return any(thing["set"].get("SetGenus", (0, [0]))[1] in ([2], [".GENUS_STATION"])
                   for thing in self.made
                   if thing["kind"] == "ShipProperty" and thing["name"] in self.loads)

    def ammunition(self):
        """Slot -> projectile script."""
        return {values[0]: json.loads(values[1]).split(".")[-1]
                for thing in self.made if thing["name"] in self.loads
                for method, values in thing["set"].values()
                if method == "SetTorpedoScript" and len(values) == 2
                and str(values[1]).startswith('"')}


def settle_groups(data):
    """Everything in one place, as in the data the server is shipped with. A group that has
    no weapons says what it is for: the game tells of it all the same. A group that can be
    targeted is hit like any system, so it keeps its place and size; no stock ship has one."""
    kinds, hit = {}, {}
    for part in data["subsystems"]:
        if part["type"] in GROUPS and part["is_targetable"] and part["radius"] > 0:
            hit[part["name"]] = {key: part[key] for key in scrape_bc.ENGINE_CHILD_KEYS}
        if part["type"] == "torpedo_system":
            kinds[part["name"]] = "torpedo_tube"
        elif part["type"] == "weapon_system":
            kinds[part["name"]] = next((weapon for word, weapon in WEAPONS.items()
                                        if word in part.get("wst_type", "")), "")
    for entry in data["serialization_list"]:
        if not entry.get("children") and kinds.get(entry["name"]):
            entry["weapons"] = kinds[entry["name"]]
        entry.update(hit.get(entry["name"], {}))
    data["subsystems"] = [p for p in data["subsystems"] if p["type"] not in NO_PART]


def ship_file(files, name, above=()):
    """The hardpoint file of that name, with the one it builds on, if it does."""
    if name.lower() in above or len(above) == MOST_ABOVE:
        raise Unreadable("it builds on itself" if name.lower() in above else
                         "it builds on too many other ships' files")

    def read(module):
        package, _, parent = module.rpartition(".")
        if package.lower() != "ships.hardpoints" or not parent:
            raise Unreadable("it builds on another ship's file")
        return ship_file(files, parent, (*above, name.lower()))
    return ShipFile(files.tree("ships", "Hardpoints", name), read)


def ship_figures(files, script):
    """What a ship's two files say: its data, its ammunition, and what is odd in them."""
    named = set(re.findall(r"""["']HardpointFile["'](?:\s*:|\]\s*=)\s*["']([^"'\n]+)["']""",
                           files.text("ships", script)))
    if len(named) != 1:
        raise Unreadable("its script names no hardpoint file" if not named else
                         "its script names several hardpoint files")
    ship = ship_file(files, named.pop())
    ship.check_counts()
    warned = io.StringIO()
    with contextlib.redirect_stderr(warned):
        data = scrape_bc.read_hardpoint(ship.text())
    data["species"], data["stationary"] = ship.species, ship.stationary()
    data["station"], data["attack"] = ship.station(), ship.attack()
    parts = ship.parts()
    scrape_bc.number_parts(data["subsystems"], parts)
    scrape_bc.number_parts(data["serialization_list"], parts)
    settle_groups(data)
    odd = [f"{name!r} belongs to no system of its kind"
           for name in re.findall(r"no parent for child '(.*)' \(", warned.getvalue())]
    odd += [f"{name!r} is loaded {count} times"
            for name, count in collections.Counter(ship.loads).items() if count > 1]
    odd += [f"{name!r} is in its file more than once; the game keeps the last" for name in ship.twice]
    if not data["hull_hp"]:
        odd.append("no part is called Hull, so the server has no strength for its hull")
    return data, ship.ammunition(), odd


def figures_of(job):
    """One ship, in a process of its own: (data, ammunition, odd) or why not."""
    folder, script = job
    files = Files(folder)
    try:
        found = ship_figures(files, script)
    except Unreadable as e:
        return str(e)
    except Exception as e:          # pylint: disable=broad-except
        return f"{type(e).__name__} {e}"[:200]      # one odd file stops no other
    if files.both:
        try:
            other = ship_figures(Files(folder, "pyc"), script)
        except Exception as e:      # pylint: disable=broad-except
            other = e
        if other != found:
            found[2].append("its source and its compiled file differ; the source was taken")
    return found


def model_of(folder, script, level="FilenameHigh"):
    """The model a ship's script names. Only what is in a listing of the game's folder is
    found, so nothing outside of it."""
    named = set(re.findall(rf"""["']{level}["'](?:\s*:|\]\s*=)\s*["']([^"'\n]+)["']""",
                           Files(folder).text("ships", script)))
    if len(named) != 1:
        raise Unreadable("its script names no model" if not named else
                         "its script names several models")
    name = named.pop()
    path = Files(os.path.dirname(os.path.abspath(folder))).path(*re.split(r"[/\\]+", name))
    if not path or not os.path.isfile(path):
        raise Unreadable(f"{name} is not there")
    return path


def models_of(folder, script):
    """All the models a ship is drawn with, from near to far, as its script adds them."""
    levels = re.findall(r"""^[^#\n]*\.AddLOD\s*\(\s*\w+\s*\[\s*["'](Filename\w{1,20})["']\s*\]""",
                        Files(folder).text("ships", script), re.M)
    return [model_of(folder, script, level) for level in dict.fromkeys(levels or
                                                                      ["FilenameHigh"])]


def knows_inside(folder, script):
    """The level of a ship's model whose voxel file tells the game what is inside the ship;
    None if there is none. Its script gives two sizes with each level, that of the damage
    shown and that of the voxels, and where one of them is 0 the game loads no voxels."""
    number = r"\s*,\s*(-?[\d.]+(?:[eE][-+]?\d+)?)"
    for level, *sizes in re.findall(
            rf"""^[^#\n]*\.AddLOD\s*\(\s*\w+\s*\[\s*["'](Filename\w{{1,20}})["']\s*\]"""
            rf"""{number}{number}{number}{number}""", Files(folder).text("ships", script), re.M):
        try:
            if all(float(size) > 0 for size in sizes[2:]):
                return level
        except ValueError:
            continue
    return None


# --- the blast a ship ends in ---

class Roots(Known):
    """The game's module `math`."""
    def sqrt(self, value):
        return math.sqrt(value)

    def pow(self, value, power):
        return math.pow(value, power)


class Blast(Known):
    """The ship loadspacehelper makes, as far as its blast goes: it has these figures and
    is told what it ends in. No script gets at what is kept here: names with _ are refused."""
    def __init__(self, ship):
        self._ship = {name: ship.get(name) for name in ("hull_hp", "mass", "radius")}
        self._told = None

    def figure(self, name):
        if self._ship.get(name) is None:
            raise Unreadable(f"it asks for the ship's {name}, which is not known")
        return self._ship[name]

    def GetHull(self):
        return self

    def GetShipProperty(self):
        return self

    def GetMaxCondition(self):
        return self.figure("hull_hp")

    def GetMass(self):
        return self.figure("mass")

    def GetRadius(self):
        return self.figure("radius")

    def SetSplashDamage(self, damage, reach):
        self._told = (damage, reach)


class Maker(Known):
    """The game's module `App`, where one ship is made."""
    def __init__(self, blast):
        self._blast = blast

    def ShipClass_Create(self, *_):
        return self._blast


class Model(Known):
    """The script of that ship: what it says of itself is asked of it each time, as in the
    game, so that nothing a reading does to it is there in the next one."""
    def __init__(self, reader, name):
        self._reader, self._name = reader, name

    def GetShipStats(self):
        return self._reader.ask("ships", self._name, call="GetShipStats")


class EveryWay(Reader):
    """A reader that is told how each condition turns out which hangs on something not known.
    `ways` are those answers in turn, False for any after them; it writes down all it gave
    in `taken`, which two of them that read together share."""
    def __init__(self, files, known, within, ways, taken):
        super().__init__(files, known, within)
        self.ways, self.taken = ways, taken

    def unsure(self):
        at = len(self.taken)
        if at >= MOST_WAYS:
            raise Unreadable(TOO_MANY)
        self.taken.append(at < len(self.ways) and self.ways[at])
        return self.taken[at]

    alike = unsure

    def ours(self, e):
        return isinstance(e, (TypeError, AttributeError, ValueError))


MOST_WAYS = 64              # through one reading of loadspacehelper
TOO_MANY = "loadspacehelper: too much hangs on what is not known"


def one_way(files, ship, ways):
    """What one reading tells the ship it ends in, and the answers it was given."""
    name, blast, taken = ship["name"], Blast(ship), []
    its = EveryWay(files, {"App": Anything(), "imp": Anything()}, ["ships"], ways, taken)
    reader = EveryWay(files, {"App": Maker(blast), "math": Roots(), "imp": Anything(),
                              f"ships.{name}": Model(its, name)}, ["loadspacehelper"], ways, taken)
    try:
        make_ship = reader.attribute(reader.module(["loadspacehelper"]), "CreateShip")
        reader.call(make_ship, [name, Anything(), "", "", 0, 0], {})
    except Exception as e:              # pylint: disable=broad-except
        if not blast._told or not said_once(files):         # pylint: disable=protected-access
            raise Unreadable(f"{e}" if isinstance(e, Unreadable) else
                             f"loadspacehelper: {type(e).__name__} {e}"[:200]) from None
    return blast._told or (0, 0), taken     # pylint: disable=protected-access


def said_once(files):
    """Whether no ship can be told a second time what it ends in: one place says it, in
    CreateShip itself and in no loop."""
    if files.text("loadspacehelper").count("SetSplashDamage") != 1:
        return False
    def told(node):
        return any(isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute) and
                   n.func.attr == "SetSplashDamage" for n in ast.walk(node))
    tree = files.tree("loadspacehelper")
    makers = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "CreateShip"]
    return (len(makers) == 1 and told(makers[0]) and
            not any(told(n) for n in ast.walk(makers[0]) if n is not makers[0] and
                    isinstance(n, (ast.For, ast.While, ast.FunctionDef, ast.Lambda))))


def blast_of(files, ship):
    """(damage, reach) of the blast loadspacehelper gives this ship; (0, 0) for none. Where
    it says so in one place only, what comes after that need not be understood. Where a
    condition hangs on what is not known, both ways have to come to the same."""
    found, left, count = set(), [[]], 1
    while left:
        ways = left.pop()
        told, taken = one_way(files, ship, ways)
        count += len(taken) - len(ways)
        if count > MOST_WAYS:           # before they are written out
            raise Unreadable(TOO_MANY)
        if not all(isinstance(v, (int, float)) and math.isfinite(v) for v in told):
            raise Unreadable("loadspacehelper: the blast is no number")
        found.add(tuple(max(float(v), 0.0) for v in told))
        if len(found) > 1:
            raise Unreadable("loadspacehelper: the blast hangs on what is not known")
        left += [taken[:n] + [True] for n in range(len(ways), len(taken))]
    damage, reach = found.pop()
    if damage > MOST_BLAST or reach > MOST_REACH:
        raise Unreadable(f"loadspacehelper: a blast of {damage:g} as far as {reach:g} is more "
                         "than the server takes")
    return damage, reach


# What the server takes: load_blast() in src/shared/game/ship_data.c.
MOST_BLAST, MOST_REACH = 1e8, 1e6
# For figures of a ship that are not known: small, heavy and large ones.
SUCH = [{"hull_hp": h, "mass": m, "radius": r}
        for h, m, r in ((1000.0, 90.0, 7.0), (300.0, 2500.0, 1.5), (90000.0, 40000.0, 80.0))]


def usual_blast(files, ship):
    """Whether this ship ends as in the unmodded game, whatever is not known of it."""
    known = {name: ship[name] for name in SUCH[0] if ship.get(name) is not None}
    for such in SUCH if len(known) < len(SUCH[0]) else [{}]:
        full = {"name": ship["name"], **such, **known}
        if not all(math.isclose(a, b, rel_tol=1e-6) for a, b in zip(
                blast_of(files, full), (0.1 * full["hull_hp"], 2.0 * full["radius"]))):
            return False
    return True


def read_blasts(files, ships, tell):
    """Gives each ship its blast where the mod has another rule for it than the unmodded
    game: a tenth of the hull, as far as twice the ship's size, which the server knows
    itself."""
    if not files.script("loadspacehelper"):
        return
    own, unknown = False, {}
    for ship in ships:
        try:
            if usual_blast(files, ship):
                continue
            damage, reach = blast_of(files, ship)
        except Unreadable as e:
            unknown.setdefault(str(e), []).append(ship)
            continue
        ship["blast_damage"], ship["blast_reach"] = round(damage, 4), round(reach, 4)
        own = True
    for why, those in unknown.items():
        if len(those) == len(ships) > 1:
            tell.odd("the blast of a dying ship", f"{why}; the server takes the unmodded game's")
            continue
        for ship in those:
            tell.odd(f"{ship['species_id']} {ship['name']}",
                     f"its blast when it dies is not known: {why}; the server takes the "
                     "unmodded game's")
    if own:
        tell.say("The blast of a dying ship is the mod's own, from its loadspacehelper.")


def outdated(folder, out):
    """The ships in an earlier OUT whose shape is not that of their model today."""
    found, ships = [], os.path.join(out, "ships")
    for name in sorted(os.listdir(ships)) if os.path.isdir(ships) else []:
        try:
            with open(os.path.join(ships, name, "ship.json"), encoding="utf-8") as f:
                ship = json.load(f)["name"]
            with open(os.path.join(ships, name, "hull.json"), encoding="utf-8") as f:
                was = json.load(f)["model_sha256"]
        except (OSError, ValueError, KeyError, TypeError):
            continue                    # no shape, or none of this tool's
        try:
            now = nif.digest(model_of(folder, ship))
        except (OSError, Unreadable):
            now = None
        if now != was:
            found.append(str(ship))
    return found


def shape_of(job):
    """(hull, size, hull.model) of one ship from its models, in a process of its own. What
    cannot be had is a line that says why."""
    folder, script = job

    def tried(work):
        try:
            return work()
        except (Unreadable, nif.NotAModel) as e:
            return f"its model was not read: {e}"
        except Exception as e:      # pylint: disable=broad-except
            return f"its model was not read: {type(e).__name__} {e}"[:200]
    return (tried(lambda: nif.hull(model_of(folder, script))),
            tried(lambda: nif.size(models_of(folder, script))),
            tried(lambda: nif.model_file(model_of(folder, script))))


def read_shapes(folder, ships, jobs, tell):
    """{a ship's folder: (its hull, its hull.model or None)}. A ship gets its size from its
    models too. Where one for a distance cannot be read it is half the diagonal of the box
    around the hull, which for the stock ships is at most 14 % off what the game says."""
    work = [(folder, ship["name"]) for ship in ships]
    if jobs == 1:
        found = [shape_of(job) for job in work]
    else:
        with concurrent.futures.ProcessPoolExecutor(jobs) as pool:
            found = list(pool.map(shape_of, work))
    shapes = {}
    for ship, (shape, size, model) in zip(ships, found):
        if isinstance(shape, str):
            tell.odd(f"{ship['species_id']} {ship['name']}", f"{shape}; the server takes a box "
                     "around its systems for its hull")
            continue
        if not isinstance(model, bytes):
            tell.odd(f"{ship['species_id']} {ship['name']}", "its model has more in it than the "
                     "server takes: where shots meet its hull is less exact")
            model = None
        shapes[ship["folder"]] = shape, model
        if isinstance(size, str):
            tell.odd(f"{ship['species_id']} {ship['name']}", f"its size is a guess: {size}")
            size = math.dist(shape["low"], shape["high"]) / 2
        ship["radius"] = round(size, 4)
    return shapes


def points_of(job):
    """The points one ship's systems are hurt at, from its model and voxel file, in a
    process of its own, and the name of a voxel file that was not there. What cannot be
    had is a line that says why."""
    folder, script, parts, station = job
    try:
        model, level = model_of(folder, script), knows_inside(folder, script)
        # Without voxels the game takes nothing to be inside, and looks as ever.
        read, missing = damage_rule.NoVoxels(), None
        if level:
            near = model_of(folder, script, level)
            stem, ending = os.path.splitext(os.path.basename(near))
            voxels = Files(os.path.dirname(near)).path(f"{stem}_vox{ending}")
            if voxels and os.path.isfile(voxels):
                with open(voxels, "rb") as f:
                    read = damage_rule.Voxels(f.read(nif.MOST_BYTES + 1))
            else:
                missing = f"{stem}_vox{ending}"
        with open(model, "rb") as f:
            drawn = nif.drawn(f.read(nif.MOST_BYTES + 1))
        points = damage_rule.damage_points(parts, nif.triangles_of(drawn), read, station)
        return points, missing
    except (Unreadable, nif.NotAModel) as e:
        return str(e)
    except Exception as e:      # pylint: disable=broad-except
        return f"{type(e).__name__} {e}"[:200]


def placed(ship):
    """The systems of a ship that have a place, engines among them, which are listed only
    under their group."""
    found, todo = {}, list(ship["serialization_list"]) + ship["subsystems"]
    while todo:
        item = todo.pop()
        todo += item.get("children", [])
        if "position" in item:
            key = item.get("name"), tuple(item["position"])
            found[key] = {**found.get(key, {}), **item}
    return [found[key] for key in sorted(found)]


def read_points(folder, ships, stations, jobs, tell):
    """Give the ships' systems the points they are hurt at, where the game takes them to
    be elsewhere than the hardpoint file says. Says for every ship how many it has."""
    work = [(folder, ship["name"], placed(ship), ship["species_id"] in stations)
            for ship in ships]
    if jobs == 1:
        found = [points_of(job) for job in work]
    else:
        with concurrent.futures.ProcessPoolExecutor(jobs) as pool:
            found = list(pool.map(points_of, work))
    counts, done = [], 0
    for ship, points in zip(ships, found):
        name = f"{ship['species_id']} {ship['name']}"
        if isinstance(points, str):
            tell.odd(name, f"where its systems are hurt is not worked out ({points}); the "
                     "server takes each at its own place, which the game may not")
            continue
        points, missing = points
        if missing:
            tell.odd(name, f"{missing} is not there, and the game would make it itself: its "
                     "systems' damage points are worked out with nothing inside it")
        damage_rule.put(ship["subsystems"], points)
        damage_rule.put(ship["serialization_list"], points)
        done += 1
        counts.append(f"{ship['name']} {len(points)}")
    tell.say(f"Ships whose systems' damage points are worked out from their models: {done} "
             f"of {len(ships)}. Systems of each that are hurt elsewhere than they are: "
             f"{', '.join(counts) or 'none'}.")


def own_folder(name, number, taken):
    """A folder no other ship has, whatever is left of its name on a disk."""
    base = re.sub(r"[^a-z0-9_-]", "", name.lower()) or "ship"
    folder, again = base, 1
    while folder in taken:
        folder = f"{base}-{number}" + (f"-{again}" if again > 1 else "")
        again += 1
    taken.add(folder)
    return folder


def read_ships(folder, counted, projectiles, jobs, tell, stations):
    """Every ship of the list that can be read. The numbers of those that are stations are
    put in `stations`."""
    numbers = {p["script"].lower(): p for p in projectiles}
    wanted = []
    for number, row in counted.ships.items():
        if number > MOST_NUMBER:
            tell.left_out("ship", f"{number} {row[0]}", "a ship's number goes up to 255")
        else:
            wanted.append((number, row))
    work = [(folder, row[0]) for _, row in wanted]
    if jobs == 1:
        found = [figures_of(job) for job in work]
    else:
        with concurrent.futures.ProcessPoolExecutor(jobs) as pool:
            found = list(pool.map(figures_of, work, chunksize=4))
    ships, folders = [], set()
    for (number, row), figures in zip(wanted, found):
        name = row[0]
        if isinstance(figures, str):
            tell.left_out("ship", f"{number} {name}", figures)
            continue
        data, ammunition, odd = figures
        most = counted.most_flown
        ship = scrape_bc.ship_entry(
            name, number, row[2] if len(row) > 2 and isinstance(row[2], str) else "", data,
            flyable=not isinstance(most, int) or number <= most,
            in_menu=counted.on_menu(number, name))
        species = counted.types.get(data["species"], data["species"])
        if isinstance(species, int):
            ship["species"] = species
        else:
            odd.append("its hardpoint file gives no species that could be read: weapons whose "
                       "script asks for it do plain damage only")
        if data["stationary"]:
            ship["stationary"] = True
        if data["attack"]:
            ship["attack_script"] = data["attack"]
        if data["station"]:
            stations.add(number)
        slots = [numbers.get(ammunition.get(slot, "").lower())
                 for slot in range(max(ammunition, default=-1) + 1)]
        ship.pop("torpedo_scripts")
        ship["torpedo_types"] = [kind["net_type_id"] if kind else 0 for kind in slots]
        for slot, kind in enumerate(slots):
            if not kind:
                odd.append(f"torpedo slot {slot} has {ammunition.get(slot, 'nothing')!r}, "
                           "which was not read: the server takes projectile 2 for it")
        for system in data["subsystems"]:
            if "projectile" in system:
                kind = numbers.get(system["projectile"].lower())
                if kind:
                    system["projectile"] = kind["script"]
                else:
                    odd.append(f"{system['name']!r} fires {system['projectile']!r}, which was "
                               "not read: it does no damage")
        ship["folder"] = own_folder(name, number, folders)
        for text in odd:
            tell.odd(f"{number} {name}", text)
        ships.append(ship)
    return ships


# --- projectiles ---

def projectile_figures(files, script, kinds):
    tree = files.tree("Tactical", "Projectiles", script)
    given, there = {}, set(GETTERS) - {"GetLifetime"}       # that one may be left out
    for node in tree.body:
        if isinstance(node, ast.FunctionDef) and node.name in GETTERS:
            there.add(node.name)
            body = [n for n in node.body if not isinstance(n, ast.Expr)]
            if len(body) == 1 and isinstance(body[0], ast.Return):
                value = plain_number(body[0].value) if body[0].value else None
                if value is not None:
                    given[node.name] = value
    # A stated lifetime counts only where the script gives it to the torpedo: the game never asks.
    if not any(isinstance(n, ast.Call) and dotted(n.func)[-1:] == ["SetLifetime"]
               for n in ast.walk(tree)):
        there.discard("GetLifetime")
        given.pop("GetLifetime", None)
    missing = [name for name in GETTERS if name in there and name not in given]
    if missing:
        raise Unreadable(f"{', '.join(missing)} gives no plain number")
    # Written plainly once more, for scrape_bc.
    lines = [f"def {name}():\n\treturn {value!r}\n" for name, value in given.items()]
    for node in ast.walk(tree):
        if isinstance(node, ast.Call) and dotted(node.func)[-1:] == ["SetNetType"] and (
                node.args):
            lines.append(f"\tpTorp.SetNetType({ast.unparse(node.args[0])})\n")
        if isinstance(node, ast.Call) and dotted(node.func)[-1:] == ["SetDamageRadiusFactor"]:
            value = plain_number(node.args[0]) if node.args else None
            if value is None:
                raise Unreadable("SetDamageRadiusFactor is given no plain number")
            lines.append(f"\tpTorp.SetDamageRadiusFactor({value!r})\n")
    return scrape_bc.read_projectile("".join(lines), script, kinds)


def under_another_name(files, number, kinds):
    """The one script of the projectiles' folder that says itself it has this number, or None.
    A mod's list may name a script that is not there: a ship that loads the real one by its own
    name fires it all the same."""
    folder = files.path("Tactical", "Projectiles")
    names = {name.rsplit(".", 1)[0] for name in files.entries(folder).values()
             if name.lower().endswith((".py", ".pyc"))} if folder else set()
    found = []
    for name in sorted(names):
        with contextlib.suppress(Unreadable):
            if projectile_figures(files, name, kinds)["wire_kind"] == number:
                found.append(name)
    return found[0] if len(found) == 1 else None


def read_projectiles(files, counted, tell):
    found, seen = [], {}
    listed = {row[1].lower() for row in counted.projectiles.values()}
    for number, row in counted.projectiles.items():
        script = row[1]
        title = f"{number} {script}"
        if number > MOST_NUMBER or script.lower() in seen:
            tell.left_out("projectile", title, "a number goes up to 255" if number >
                          MOST_NUMBER else f"the same script as {seen[script.lower()]}")
            continue
        seen[script.lower()] = number
        if not files.script("Tactical", "Projectiles", script):
            other = under_another_name(files, number, counted.kinds)
            if other and other.lower() not in listed:
                tell.odd(title, f"there is no such script; {other} says it has this number and was "
                         "taken. Another player's game may not find it, and show nothing")
                script = other
        try:
            data = projectile_figures(files, script, counted.kinds)
        except Unreadable as e:
            tell.left_out("projectile", title, str(e))
            continue
        with contextlib.suppress(Unreadable):
            other = Files(files.folder, "pyc")
            if projectile_figures(other, script, counted.kinds) != data and other.both:
                tell.odd(title, "its source and its compiled file differ; the source was taken")
        if not data["wire_kind"]:
            tell.odd(title, "it names no kind of its own for the network")
        found.append({**data, "net_type_id": number, "script": script})
    return found


# --- maps ---

class Numbers(scrape_maps.Generator, Anything):
    """The game's random numbers; notes when they are used before a start was set."""
    seeded, chance = False, False

    def SetRandomSeed(self, seed):
        self.seeded = True
        super().SetRandomSeed(int(seed) & 0xFFFFFFFF)

    def GetRandomNumber(self, limit):
        self.chance = self.chance or not self.seeded
        return super().GetRandomNumber(limit)

    def skip(self, count):
        super().skip(min(count, scrape_maps.SUN_NUMBERS))


class Map(scrape_maps.Map):
    def AddObjectToSet(self, thing, name):
        if len(self.objects) >= MOST_BODIES:
            raise Unreadable("it places more than any map should")
        super().AddObjectToSet(thing, name)

    def IsLocationEmptyTG(self, point, radius, ignore_nebulae=1):
        self._reader.work(len(self.objects))
        return super().IsLocationEmptyTG(point, radius, ignore_nebulae)


class Spot(scrape_maps.Placed):
    """A place in the map with the way it points."""
    forward, up = None, None

    def AlignToVectors(self, forward, up):
        self.forward, self.up = list(forward.at), list(up.at)


class Hull(Ship):
    """A ship's hull, of which only its full strength is a figure to go by."""
    def __init__(self, ship):
        self.ship = ship

    def GetMaxCondition(self):
        return Share(self.ship)


class MapShip(Ship):
    """A ship the map's script makes, and what of it the server can bring."""
    def __init__(self, kind, name, spot):
        self.kind, self.name, self.spot = kind, name, spot
        self.hull, self.whole, self.odd = Hull(self), 1.0, None

    def GetHull(self):
        return self.hull

    def DamageSystem(self, system, damage, *_):
        if system is self.hull and isinstance(damage, Share) and damage.of is self:
            self.whole -= damage.share
        else:
            self.odd = "it is damaged in a way that is not known"

    def SetScale(self, scale):
        if scale != 1:
            self.odd = "it has another size than its model"

    def data(self, species):
        """The ship as a map file has it (docs/reference/ship-data.md)."""
        turned = {"forward": self.spot.forward, "up": self.spot.up} if self.spot.forward else {}
        return {"name": self.name, "species": species, "position": self.spot.at, **turned,
                **({"hull": round(self.whole, 4)} if self.whole != 1.0 else {})}


class Hosting(Anything):
    """The game asks who it is: a host in a multiplayer game."""
    def IsMultiplayer(self):
        return 1

    def IsHost(self):
        return 1


class Game(scrape_maps.Game):
    """The module App of a map script, and what else it asks for."""
    PI, TWO_PI, HALF_PI = math.pi, 2 * math.pi, math.pi / 2

    def __init__(self, asteroid):
        super().__init__(asteroid)
        self.generator = self.g_kSystemWrapper = Numbers()
        self.g_kUtopiaModule = Hosting()
        self.ships, self._reader = [], None

    def SetClass_Create(self):
        new = Map()
        new.__dict__["_reader"] = self._reader
        return new

    def placement(self, name, map_name):
        spot = self.maps[map_name].placements[name] = Spot(self, "placement")
        return spot

    def CreateShip(self, kind="?", where=None, name="", place="", *_):
        if len(self.ships) >= MOST_BODIES:
            raise Unreadable("it makes more ships than any map should")
        spots = where.placements if isinstance(where, Map) else {}
        ship = MapShip(str(kind), name, spots.get(place) if isinstance(place, str) else None)
        self.ships.append(ship)
        return ship

    def CreateSystemMenu(self, name, *regions):
        return regions


def sound(value):
    """Only texts and numbers a JSON file can hold."""
    if isinstance(value, dict):
        return all(isinstance(k, str) and sound(v) for k, v in value.items())
    if isinstance(value, list):
        return all(sound(v) for v in value)
    return isinstance(value, str) or isinstance(value, (int, float)) and math.isfinite(value)


def reader_of(files, asteroid):
    game = Game(asteroid)
    game._reader = Reader(files, {"App": game, "loadspacehelper": game, "Systems.Utils": game},
                          ("Systems",))
    return game, game._reader


def regions_of(files, script):
    """The scripts of a map's places: the one players start in, then those one warps to."""
    regions = reader_of(files, None)[1].ask("Systems", script, script, call="CreateMenus")
    if not isinstance(regions, tuple) or not regions or not isinstance(regions[0], str):
        raise Unreadable("its menu names no region to start in")
    return [r for r in dict.fromkeys(regions) if isinstance(r, str)]


def read_map(files, region, asteroid):
    """(name, map, what the game would add) for one place of a map."""
    game, reader = reader_of(files, asteroid)
    region = region.split(".")
    reader.ask(*region, call="Initialize")
    name = reader.ask(*region, call="GetSetName")
    found = game.maps.get(name) if isinstance(name, str) else None
    if found is None:
        raise Unreadable("it makes no map of the name it gives")
    # Every player's game is sent the name as it is.
    if not re.fullmatch(f"[ -~]{{1,{(server_room('world.h', 'BC_MAP_NAME') or 64) - 1}}}", name):
        raise Unreadable("its name is too long, or has more than plain letters in it")
    # The numbers a map file holds may come from anywhere in the script.
    if not all(sound(o.data()) for o in found.objects):
        raise Unreadable("it places something at no number")
    return name, found, game.ships, list(game.fields), game.generator.chance


def ships_of(made, known, room):
    """What the server can bring of the ships of a place, and [why not] for the rest.
    `known` are the numbers of the ships the data has, by their scripts' names."""
    can, cannot = [], []
    for ship in made:
        why = ship.odd
        species = known.get(ship.kind.lower())
        if species is None:
            why = "it is not among the ships of the data"
        elif ship.spot is None:
            why = "its place is not known"
        elif not isinstance(ship.name, str) or not re.fullmatch("[ -~]{1,31}", ship.name):
            why = "its name is too long, or has more than plain letters in it"
        elif not why and not (0 < ship.whole <= 1 and sound(ship.data(species))):
            why = "it is damaged, or placed, in a way that is not known"
        elif not why and len(can) >= room:
            why = "the server has no room for more"
        if why:
            cannot.append((ship.kind, why))
        else:
            can.append(ship.data(species))
    return can, [f"{count} {kind} ({why})" for (kind, why), count in
                 collections.Counter(cannot).items()]


def contents(found):
    return [o.data() for o in found.objects]


def fits(maps):
    """Whether the server has room for these places of one map together."""
    if len(maps) > (server_room("world.h", "BC_MAX_PLACES") or len(maps)):
        raise Unreadable(f"it is place {len(maps)} of its map, more than the server takes")
    things = [o for found in maps for o in found.objects]
    nebulae = [o.data() for o in things if o.kind == "nebula"]
    for what, count, most in (
            ("planets, suns and asteroids", len(things) - len(nebulae), "BC_MAX_BODIES"),
            ("nebulae", len(nebulae), "BC_MAX_NEBULAE"),
            ("parts in a nebula", max((len(n["spheres"]) for n in nebulae), default=0),
             "BC_MAX_NEBULA_SPHERES")):
        room = server_room("world.h", most)
        if room and count > room:
            raise Unreadable(f"it has {count} {what}, and the server takes {room}")


def read_places(files, title, regions, asteroid, known, tell):
    """[(name, map, ships)] of a map's places that can be read, and why players cannot share the
    map, if so. Without the first place there are none."""
    found, others, unfit = [], None, None
    room = server_room("world.h", "BC_MAX_MAP_SHIPS") or 0
    for region in regions:
        place = title if region == regions[0] else f"{title}, {region.split('.')[-1]}"
        try:
            name, made, ships, fields, chance = read_map(files, region, asteroid)
            if name in [n for n, *_ in found]:
                raise Unreadable("another place of the map has its name")
            fits([m for _, m, _ in found] + [made])
        except Exception as e:      # pylint: disable=broad-except
            tell.left_out("map" if place == title else "place", place, str(e) if isinstance(
                e, Unreadable) else f"{type(e).__name__} {e}"[:200])
            if place == title:
                return [], None
            continue
        with contextlib.suppress(Exception):
            others = others or Files(files.folder, "pyc")
            if contents(read_map(others, region, asteroid)[1]) != contents(made):
                tell.odd(place, "its source and its compiled file differ; the source was taken")
        ships, without = ships_of(ships, known, room - sum(len(s) for *_, s in found))
        if without:
            tell.odd(place, f"left out what the host puts there as ships: {', '.join(without)}")
        if ships:
            tell.odd(place, "has ships that belong to no player: the server lets them stand "
                     f"still ({', '.join(s['name'] for s in ships)})")
        for field in fields:
            tell.odd(place, f"left out {field}: the game fills it, not the script")
        if chance:
            unfit = "it places things at random, so it is another on each player's machine"
            tell.odd(place, f"not fit for multiplayer, the server leaves the map out: {unfit}")
        found.append((name, made, ships))
    return found, unfit


def read_maps(files, counted, ships, game_dir, out, tell):
    known = {row[0].lower(): n for n, row in reversed(counted.ships.items())
             if n in {s["species_id"] for s in ships}}
    try:
        asteroid = scrape_maps.asteroid_size(game_dir)
    except (OSError, ValueError, IndexError, scrape_maps.struct.error):
        asteroid = None             # a map with one is then left out
    done = []
    os.makedirs(os.path.join(out, "maps"), exist_ok=True)
    for number, row in counted.maps.items():
        title = f"{number} {row[1]}"
        try:
            regions = regions_of(files, row[1])
        except Unreadable as e:
            tell.left_out("map", title, str(e))
            continue
        except Exception as e:      # pylint: disable=broad-except
            tell.left_out("map", title, f"{type(e).__name__} {e}"[:200])
            continue
        places, unfit = read_places(files, title, regions, asteroid, known, tell)
        for at, (name, found, more) in enumerate(places):
            scrape_maps.write_map(os.path.join(out, "maps", f"system-{number}-{at}.json" if at
                                               else f"system-{number}.json"), name, found,
                                  None if at else unfit, more)
        if places:
            done.append(number)
    return done


# --- hashes ---

def hashes(game_dir):
    """The file hashes as `openbc-hash generate` writes them, scripts/Multiplayer too."""
    files = Files(game_dir)

    def folder(path, wanted, deeper):
        names = sorted(files.entries(path).values(), key=str.upper)
        found = {"files": [], "subdirs": []}
        for name in names:
            full = os.path.join(path, name)
            if os.path.isdir(full):
                if deeper and name[0] != ".":
                    found["subdirs"].append({"name": name, "name_hash": shown(name),
                                             **folder(full, wanted, True)})
            elif name.lower() == wanted.lower() or wanted[0] == "*" and name.lower(
                    ).endswith(wanted[1:]):
                with open(full, "rb") as f:
                    content = scrape_bc.file_hash(f.read())
                found["files"].append({"filename": name, "name_hash": shown(name),
                                       "content_hash": f"0x{content:08X}"})
        return found

    def shown(text):
        return f"0x{scrape_bc.string_hash(text):08X}"

    return {"meta": {"name": "A modded game", "generator": "tools/mod_data.py"},
            "version_string": "60", "version_string_hash": shown("60"),
            "directories": [
                {"index": i, "path": path, "filter": wanted, "recursive": deeper,
                 # The game asks for this one with a capital, and its hash minds that.
                 "dir_name_hash": shown(path.replace("scripts/M", "Scripts/M")),
                 **folder(files.path(*path.split("/")) or "", wanted, deeper)}
                for i, (path, wanted, deeper) in enumerate(HASHED)]}


def never_started(checked):
    """The folder or file of the game's list that has nothing compiled in it, or None.
    The game compiles its scripts as it starts, and nothing else can be checked."""
    def anything(folder):
        return bool(folder["files"]) or any(map(anything, folder["subdirs"]))
    for d in checked["directories"]:
        if not anything(d):
            return d["path"] + ("" if d["filter"][0] == "*" else f"/{d['filter']}")
    return None


def uncompiled(game_dir):
    """The scripts in those folders that are there only as source."""
    files, found = Files(game_dir), []
    for path, wanted, deeper in HASHED:
        top = files.path(*path.split("/")) if wanted[0] == "*" else None
        for folder, below, names in os.walk(top or ""):
            if not deeper:
                below.clear()
            there = {name.lower() for name in names}
            found += [os.path.relpath(os.path.join(folder, name), game_dir).replace(os.sep, "/")
                      for name in sorted(names)
                      if name.lower().endswith(".py") and f"{name.lower()}c" not in there]
    return found


def most_files(checked):
    """The most files in one folder that is asked for, and in one inside such a folder."""
    def inside(folder):
        return max([max(len(s["files"]), inside(s)) for s in folder["subdirs"]], default=0)
    return (max(len(d["files"]) for d in checked["directories"]),
            max(inside(d) for d in checked["directories"]))


# --- all of it ---

class Report:
    """Collects what is to be told, and tells it once at the end."""
    def __init__(self):
        self.out, self.oddities, self.lines = [], [], []

    def left_out(self, what, name, why):
        self.out.append((what, name, why))

    def odd(self, name, text):
        self.oddities.append((name, text))

    def say(self, line=""):
        self.lines.append(line)

    def finish(self):
        self.say()
        self.say(f"Left out: {len(self.out) or 'nothing'}")
        self.lines += [f"  {what} {name}: {why}" for what, name, why in self.out]
        self.say()
        self.say(f"Read, but look at: {len(self.oddities) or 'nothing'}")
        self.lines += [f"  {name}: {text}" for name, text in self.oddities]
        text = "\n".join(self.lines) + "\n"
        return "".join(c if c.isprintable() or c == "\n" else "?" for c in text)


def make(game_dir, out, mode="Mission1", jobs=1):
    """Read the game and write OUT. Gives the report as text."""
    folder = Files(game_dir).path("scripts")
    if not folder:
        sys.exit(f"{game_dir} has no scripts folder: give the folder the game is in")
    if os.path.isdir(out) and os.listdir(out):
        old = outdated(folder, out)
        sys.exit(f"{out} has something in it already: give a new folder" + (
            f". It is out of date: the mod has other models by now for {', '.join(old)}"
            if old else ""))
    checked = hashes(game_dir)
    empty = never_started(checked)
    if empty:
        sys.exit(f"{empty} is not there as the game compiles it, so nobody's files could be "
                 "checked: start the game once with the mod, up to its main menu, then try "
                 "again")
    files, tell = Files(folder), Report()
    known = missions(files)
    mission = mission_name(mode, known)
    if not mission:
        sys.exit(f"This game has no mission {mode}. It has: {', '.join(known) or 'none'}")
    try:
        counted = Counted(files, mission)
    except Unreadable as e:
        sys.exit("This mod counts its ships, projectiles or maps in a way this tool does not "
                 f"know, so nothing was written: {e}")
    with contextlib.suppress(Unreadable):
        other = Files(folder, "pyc")
        again = Counted(other, mission)
        if again.plain() != counted.plain():
            tell.odd("the lists", "source and compiled files differ; the source was taken")

    if counted.kept_off is None:
        tell.odd("the menu", "its list of ships that are not offered cannot be read: the "
                 "computer's captains may take one of them")
    projectiles = read_projectiles(files, counted, tell)
    stations = set()
    ships = read_ships(folder, counted, projectiles, jobs, tell, stations)
    modes = {m.lower(): mode_data(files, m, teams, counted.ships, tell)
             if calls == known[mission][0] else
             {"id": m.lower(), "name": m, "script": f"Multiplayer.Episode.{m}.{m}",
              "unsupported": f"it has other ships than {mission}; it needs data of its own, made "
                             f"with --mode {m}"}
             for m, (calls, teams) in known.items()}
    good = [m["name"] for m in modes.values() if "unsupported" not in m]
    seconds = timings(files, tell)
    os.makedirs(out, exist_ok=True)
    maps = read_maps(files, counted, ships, game_dir, out, tell)
    shapes = read_shapes(folder, ships, jobs, tell)
    read_points(folder, ships, stations, jobs, tell)
    read_blasts(files, ships, tell)
    scrape_bc.write_registry_dir(ships, projectiles, out, "modded", modes)
    for name, (shape, model) in shapes.items():
        scrape_bc.write_json(os.path.join(out, "ships", name, "hull.json"), shape)
        if model:
            with open(os.path.join(out, "ships", name, "hull.model"), "wb") as f:
                f.write(model)
    listing = os.path.join(out, "manifest.json")
    with open(listing, encoding="utf-8") as f:
        scrape_bc.write_json(listing, {**json.load(f), "timings": seconds,
                                       **scrape_bc.listed_maps(out)})
    scrape_bc.write_json(os.path.join(out, "hashes.json"), checked)

    tell.say(f"Ships: {len(ships)} of {len(counted.ships)}, projectiles: {len(projectiles)} "
             f"of {len(counted.projectiles)}, maps: {len(maps)} of {len(counted.maps)}.")
    tell.say(f"Mode settings read: {', '.join(good) or 'of no mission'}. That is no promise "
             "that they play as they should.")
    tell.say(f"Ship numbers: {counted.ship_rule}.")
    tell.say(f"Projectile numbers: {counted.projectile_rule}.")
    tell.say(f"Map numbers: {counted.map_rule}.")
    room = server_room("config.h", "OBC_SYSTEM_MAX")
    if room and max(maps, default=0) > room:
        tell.say(f"The server takes only maps 1 to {room} today: "
                 f"{sum(n > room for n in maps)} of these cannot be played yet.")
    source = uncompiled(game_dir)
    if source:
        tell.say(f"Not in hashes.json, as the game has not compiled them yet: {len(source)} "
                 f"scripts, {', '.join(source[:3])}{' and others' if source[3:] else ''}. A "
                 "player who has others is let in.")
    most, inside = most_files(checked)
    if most > (server_room("manifest.h", "BC_MANIFEST_MAX_FILES") or most) or (
            inside > (server_room("manifest.h", "BC_MANIFEST_MAX_SUB_FILES") or inside)):
        tell.say(f"The server refuses hashes.json today: it has {max(most, inside)} files in "
                 "one folder. Without --manifest it starts, and checks nobody's files.")
    tell.say(f"Ships with the shape of their hull, from their models: {len(shapes)} of "
             f"{len(ships)}. Their size is worked out as the game does it. Where that is a "
             "guess it says so below.")
    tell.say("The shapes belong to the models they were read from. After an update of the mod "
             "make all of this again, in a new folder.")
    text = tell.finish()
    with open(os.path.join(out, "report.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", metavar="GAMEFOLDER")
    parser.add_argument("-o", "--output", required=True, metavar="OUT")
    parser.add_argument("--mode", default="Mission1")
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1),
                        help="ships read at the same time")
    args = parser.parse_args()
    print(make(args.game, args.output, args.mode, args.jobs), end="")


if __name__ == "__main__":
    main()
