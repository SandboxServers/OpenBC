#!/usr/bin/env python3
"""Put the planets, suns, asteroids and nebulae of the multiplayer maps in the data.

  python3 tools/scrape_maps.py <scripts_dir> <game_dir> -o data/vanilla-1.1/

The game builds a map by running its script, on every machine for itself: what looks
random comes from a generator started with a fixed number, so all get the same map.
This tool runs the map scripts too, with a stand-in for the game underneath that notes
what they place. It does run them: only point it at scripts you trust.

<scripts_dir> has the game's scripts as .py files (Systems/, Multiplayer/).
<game_dir> is the game's folder. The size of an asteroid comes from its model there.

Writes maps/system-N.json, N being the number of the map in SpeciesToSystem.py. A map
of several places (Albirea, Poseidon) has the one players start in there, and each other
in maps/system-N-K.json, K counting them from 1 in the order of the map's menu.

The single-player systems that the server can add to the maps have no number in the
game; they are in maps/single-<Name>.json and maps/single-<Name>-K.json. The two whose
stations the server owns (STATIONS) are in maps/stations-<Name>.json likewise.
"""
import argparse
import json
import math
import os
import struct

ASTEROID_MODEL = "data/Models/Misc/Asteroids/asteroid.NIF"
MODEL_SCALE = 0.01          # game units to a unit of the model
ATMOSPHERE = 125.0          # of a planet or sun that is not given one

# A sun is a ball with a glow of two shells around it, the outer one as large as its
# atmosphere. The game counts all of it as the sun's size, and a bit more: the shell is
# made of 16 by 8 points, and the ball drawn around those is this much larger.
SUN_SHELL = 1.0101633
# Numbers the generator gives while a sun is made (each of its balls is turned at
# random and spins), and to turn a planet or an asteroid.
SUN_NUMBERS = 21
TURN_NUMBERS = 4


def single(x):
    """As the game keeps it."""
    return struct.unpack("<f", struct.pack("<f", x))[0]


class Generator:
    """The random numbers of the game: those of the C library it was built with."""
    state = 1

    def SetRandomSeed(self, seed):
        self.state = seed

    def number(self):
        self.state = (self.state * 214013 + 2531011) & 0xFFFFFFFF
        return (self.state >> 16) & 0x7FFF

    def GetRandomNumber(self, limit):
        return self.number() % limit

    def skip(self, count):
        for _ in range(count):
            self.number()


class Anything:
    """Stands for all that has no part in what this tool looks for."""
    def __getattr__(self, name):
        if name.startswith("__"):
            raise AttributeError(name)
        return Anything()

    def __call__(self, *args):
        return Anything()

    def __mul__(self, other):
        return self

    def __mod__(self, other):
        return self


class Point(Anything):
    def __init__(self):
        self.at = [0.0, 0.0, 0.0]

    def SetXYZ(self, *at):
        self.at = [single(v) for v in at]

    def Add(self, other):
        self.at = [single(a + b) for a, b in zip(self.at, other.at)]

    def Length(self):
        return math.hypot(*self.at)


class Placed(Anything):
    """Something with a place in the map."""
    def __init__(self, game, kind):
        self.game, self.kind = game, kind
        self.name, self.where = "", None
        self.at = [0.0, 0.0, 0.0]
        self.turned = None

    def AlignToVectors(self, forward, up):
        self.turned = (list(forward.at), list(up.at))

    def SetTranslate(self, point):
        self.at = list(point.at)

    def SetTranslateXYZ(self, *at):
        self.at = [single(v) for v in at]

    def PlaceObjectByName(self, name):
        self.at = list(self.where.placements[name].at)

    def RandomOrientation(self):
        self.game.generator.skip(TURN_NUMBERS)


class Ball(Placed):
    """A planet or a sun."""
    def __init__(self, game, kind, radius, atmosphere=ATMOSPHERE):
        super().__init__(game, kind)
        self.radius, self.atmosphere = float(radius), float(atmosphere)
        self.shield_damage = self.hull_damage = 0.0
        self.extent = self.radius
        if kind == "sun":
            self.extent = (self.radius + (self.atmosphere or ATMOSPHERE)) * SUN_SHELL
            game.generator.skip(SUN_NUMBERS)

    def GetRadius(self):
        return self.extent

    def SetAtmosphereRadius(self, radius):
        self.atmosphere = float(radius)

    def SetEnvironmentalShieldDamage(self, damage):
        self.shield_damage = float(damage)

    def SetEnvironmentalHullDamage(self, damage):
        self.hull_damage = float(damage)

    def data(self):
        d = {"kind": self.kind, "name": self.name, "position": self.at,
             "radius": self.radius, "extent": round(self.extent, 4),
             "atmosphere": self.atmosphere}
        if self.shield_damage or self.hull_damage:
            d["shield_damage"], d["hull_damage"] = self.shield_damage, self.hull_damage
        return d


class Asteroid(Placed):
    def __init__(self, game):
        super().__init__(game, "asteroid")
        self.surface, self.bound = game.asteroid_size
        self.scale, self.extent = 1.0, self.bound

    def SetScale(self, scale):
        self.scale = single(scale)

    def UpdateNodeOnly(self):
        """Only now does the game work out the new size. The scripts look for a free
        place before this, so they look for one that fits an asteroid of scale 1."""
        self.extent = self.scale * self.bound

    def GetRadius(self):
        return single(self.extent)

    def data(self):
        return {"kind": self.kind, "name": self.name, "position": self.at,
                "radius": round(self.scale * self.surface, 4),
                "extent": round(self.extent, 4)}


class Nebula(Anything):
    kind = "nebula"

    def __init__(self):
        self.name, self.spheres, self.shield, self.hull = "", [], 0.0, 0.0
        self.sensors = 1.0

    def AddNebulaSphere(self, x, y, z, radius):
        self.spheres.append([x, y, z, radius])

    def SetupDamage(self, damage, other=-1.0):
        # The second number is what the shields lose.
        self.hull = damage
        self.shield = damage if other == -1.0 else other

    def data(self):
        d = {"name": self.name, "spheres": self.spheres}
        if self.sensors != 1.0:
            d["sensors"] = self.sensors
        if self.shield or self.hull:
            d["shield_damage"], d["hull_damage"] = self.shield, self.hull
        return d


class Map(Anything):
    def __init__(self):
        self.name, self.objects, self.placements = "", [], {}

    def GetName(self):
        return self.name

    def AddObjectToSet(self, thing, name):
        if isinstance(thing, (Ball, Asteroid, Nebula)):
            thing.name, thing.where = name, self
            self.objects.append(thing)

    def IsLocationEmptyTG(self, point, radius, ignore_nebulae=1):
        """The game's test: near in all three directions, and near as a ball."""
        for o in self.objects:
            if o.kind == "nebula":
                continue
            gaps = [max(abs(a - b) - o.extent, 0.0) for a, b in zip(point.at, o.at)]
            if max(gaps) < radius and math.dist(point.at, o.at) - o.extent <= radius:
                return 0
        return 1


class Game(Anything):
    """What the scripts know as the module App."""
    def __init__(self, asteroid_size):
        self.asteroid_size = asteroid_size
        self.generator = self.g_kSystemWrapper = Generator()
        self.g_kSetManager = self
        self.maps, self.fields = {}, []

    def SetClass_Create(self):
        return Map()

    def AddSet(self, new, name):
        new.name = name
        self.maps[name] = new

    def GetSet(self, name):
        return self.maps[name]

    def TGPoint3(self):
        return Point()

    def placement(self, name, map_name):
        spot = Placed(self, "placement")
        self.maps[map_name].placements[name] = spot
        return spot

    def Waypoint_Create(self, name, map_name, _):
        return self.placement(name, map_name)

    def AsteroidFieldPlacement_Create(self, name, map_name, _):
        self.fields.append(name)
        return self.placement(name, map_name)

    def Planet_Create(self, radius, *_):
        return Ball(self, "planet", radius)

    def Sun_Create(self, radius, atmosphere=ATMOSPHERE, *_):
        return Ball(self, "sun", radius, atmosphere)

    def MetaNebula_Create(self, red, green, blue, visibility, sensors, *_):
        nebula = Nebula()
        nebula.sensors = sensors        # the part of their range sensors keep in it
        return nebula

    def DamageableObject_Create(self, model):
        if model != "Asteroid":
            raise ValueError(f"no size known for the model {model}")
        return Asteroid(self)


class Scripts:
    """Runs scripts the way the game's Python did, with the stand-in as App."""
    def __init__(self, folder, game):
        self.folder, self.game, self.loaded = folder, game, {}

    def find(self, *parts):
        """The file, whatever the case of its name."""
        path = self.folder
        for part in parts:
            names = os.listdir(path) if os.path.isdir(path) else []
            match = [n for n in names if n.lower() == part.lower()]
            if not match:
                return None
            path = os.path.join(path, match[0])
        return path

    def load(self, *parts):
        path = self.find(*parts[:-1], parts[-1] + ".py")
        if not path:
            raise ImportError(".".join(parts))
        if path not in self.loaded:
            module = self.loaded[path] = Anything()
            names = module.__dict__
            names["__name__"] = ".".join(parts)
            names["__builtins__"] = dict(vars(__import__("builtins")),
                                         __import__=self.importer(parts[:-1]))
            with open(path, encoding="latin-1") as f:
                exec(compile(f.read(), path, "exec"), names)    # pylint: disable=exec-used
        return self.loaded[path]

    def importer(self, here):
        def run_import(name, *_):
            parts = name.split(".")
            if name == "App":
                return self.game
            if name == "Systems.Utils":
                return self.system_menu()
            if parts[0] == "Systems":
                top = Anything()
                node = top
                for part in parts[1:-1]:
                    node.__dict__[part] = Anything()
                    node = node.__dict__[part]
                node.__dict__[parts[-1]] = self.load(*parts)
                return top
            if len(parts) == 1 and self.find(*here, name + ".py"):
                return self.load(*here, name)
            if self.find(parts[0] + ".py") or self.find(parts[0]):
                return Anything()
            raise ImportError(name)
        return run_import

    def system_menu(self):
        """The menu a map makes says which of its regions the players start in, then
        all there are."""
        top = Anything()
        top.__dict__["Utils"] = Anything()
        top.Utils.__dict__["CreateSystemMenu"] = lambda name, *regions: regions
        return top


def asteroid_size(game_dir):
    """How far the surface of the model is from its middle on average, and the size
    the game gives it: the radius of the ball in the file that holds all of it."""
    with open(os.path.join(game_dir, ASTEROID_MODEL), "rb") as f:
        model = f.read()
    at = model.index(b"NiTriShapeData") + len("NiTriShapeData") + 4
    count, has_points = struct.unpack_from("<HI", model, at)
    if not has_points:
        raise ValueError(f"{ASTEROID_MODEL}: no points")
    points = [struct.unpack_from("<3f", model, at + 6 + 12 * i) for i in range(count)]
    at += 6 + 12 * count
    has_normals, = struct.unpack_from("<I", model, at)
    at += 4 + (12 * count if has_normals else 0)
    *_, radius = struct.unpack_from("<4f", model, at)
    low = [min(p[i] for p in points) for i in range(3)]
    high = [max(p[i] for p in points) for i in range(3)]
    if not max(b - a for a, b in zip(low, high)) / 2 <= radius <= math.dist(low, high):
        raise ValueError(f"{ASTEROID_MODEL}: cannot read its size")
    surface = sum(math.hypot(*p) for p in points) / count
    return surface * MODEL_SCALE, radius * MODEL_SCALE


# The single-player systems that hold the same for every player's game. Left out:
# those that make ships or stations on the player's own machine, or need the story
# (Vesuvi, Starbase12, Belaruz, Cebalrai, QuickBattle), and DeepSpace.
SINGLE = ("Alioth", "Artrus", "Ascella", "Beol", "Biranu", "Chambana", "DryDock",
          "Geble", "Itari", "Nepenthe", "OmegaDraconis", "Ona", "Prendel", "Riha",
          "Savoy", "Serris", "Tevron", "Tezle", "Voltair", "XiEntrades", "Yiles")
MENU_SCRIPT = {"DryDock": "DryDockSystem",     # where it is not the system's name
               "Starbase12": "Starbase"}
# The stations that stand in a system in multiplayer, the server's own ships: by place,
# (name in the game, species, the script's waypoint, the part of its hull it has). The
# names and places are the scripts' (Vesuvi5_S, Vesuvi6_S; Starbase 12 is put there by
# the story's missions). Geki station comes damaged.
STATIONS = {
    "Starbase12": {"Starbase12": ("Starbase 12", 30, "Starbase12 Location", 1.0)},
    "Vesuvi": {"Vesuvi5": ("GekiStation", 29, "Station Location", 0.2),
               "Vesuvi6": ("Facility", 29, "Station Location", 1.0)},
}


def regions_of(folder, script):
    """The places of a map as its menu has them: the one players start in, then all."""
    menu = MENU_SCRIPT.get(script, script)
    return Scripts(folder, Anything()).load("Systems", script, menu).CreateMenus()


def scrape_region(folder, game_dir, region_script):
    game = Game(asteroid_size(game_dir))
    region = Scripts(folder, game).load(*region_script.split("."))
    region.Initialize()
    return region_script.split(".")[-1], game.maps[region.GetSetName()], game.fields


def station(found, what):
    """A station as a map's ship, where its waypoint is."""
    name, species, waypoint, hull = what
    spot = found.placements[waypoint]
    ship = {"name": name, "species": species, "position": spot.at}
    if spot.turned:
        ship["forward"], ship["up"] = ([single(v) for v in axis] for axis in spot.turned)
    if hull < 1.0:
        ship["hull"] = hull
    ship["fires"] = "when shot at"
    ship["new_round"] = True      # it stands again in every round
    return ship


def scrape_map(folder, game_dir, script):
    """The place the players start in."""
    return scrape_region(folder, game_dir, regions_of(folder, script)[0])


def other_places(folder, game_dir, script):
    """[(name, map, fields)] of the places a player can only warp to."""
    start, *regions = regions_of(folder, script)
    return [scrape_region(folder, game_dir, r) for r in regions if r != start]


def write_map(path, name, found, unfit=None, ships=()):
    bodies = [json.dumps(o.data()) for o in found.objects if o.kind != "nebula"]
    nebulae = [json.dumps(o.data()) for o in found.objects if o.kind == "nebula"]

    def listed(items):
        return "[\n    " + ",\n    ".join(items) + "\n  ]" if items else "[]"
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write('{\n  "name": %s,\n%s  "bodies": %s,\n  "nebulae": %s%s\n}\n' %
                (json.dumps(name), f'  "unfit": {json.dumps(unfit)},\n' if unfit else "",
                 listed(bodies), listed(nebulae),
                 ',\n  "ships": ' + listed(map(json.dumps, ships)) if ships else ""))


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("scripts_dir")
    parser.add_argument("game_dir")
    parser.add_argument("-o", "--output", required=True)
    args = parser.parse_args()

    species = Scripts(args.scripts_dir, Anything()).load("Multiplayer", "SpeciesToSystem")
    out = os.path.join(args.output, "maps")
    os.makedirs(out, exist_ok=True)
    maps = [(f"system-{n}", s) for n, s in species.kSpeciesTuple if s]
    for stem, script in (maps + [(f"single-{s}", s) for s in SINGLE]
                         + [(f"stations-{s}", s) for s in STATIONS]):
        places = [scrape_map(args.scripts_dir, args.game_dir, script),
                  *other_places(args.scripts_dir, args.game_dir, script)]
        for place, (name, found, fields) in enumerate(places):
            file = f"{stem}-{place}.json" if place else f"{stem}.json"
            what = STATIONS.get(script, {}).get(name) if stem.startswith("stations-") else None
            write_map(os.path.join(out, file), name, found,
                      ships=[station(found, what)] if what else ())
            kinds = [o.kind for o in found.objects]
            print(f"{file} {name}: " + (", ".join(
                f"{kinds.count(k)} {k}" for k in sorted(set(kinds))) or "nothing"))
            for field in fields:
                print(f"  left out: {field} (the game fills it, not the script)")
    listing = os.path.join(args.output, "manifest.json")
    if os.path.exists(listing):
        with open(listing, encoding="utf-8") as f:
            data = json.load(f)
        data["maps"] = sorted(n[:-5] for n in os.listdir(out) if n.endswith(".json"))
        with open(listing, "w", encoding="utf-8", newline="\n") as f:
            json.dump(data, f, indent=2)
            f.write("\n")


if __name__ == "__main__":
    main()
