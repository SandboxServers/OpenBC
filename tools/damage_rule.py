"""Where the game takes a system to be when it hands out damage.

The game keeps a second point per system, which damage is measured from. It is the
system's own place when that is inside the ship, and otherwise a point just under the
skin towards the middle of the ship (ShipSubsystem::UpdateDamagePoint, seen in the
game's behaviour). Stock ships have these points measured in a running game
(damage_points.py). A mod's ships have none, so they are worked out here from the
ship's model and the voxel file beside it, the way the game does it.

The line is aimed by a point 10 units from the system towards the middle, taken as a
direction. For a system farther out than 10 units, as on a station, that points away
from the ship, and the system mostly stays where it is. Where the line meets nothing,
the system stays.
"""
import math
import struct

import nif

WEAPONS = ("phaser", "pulse_weapon", "torpedo_tube", "tractor_beam")
AIM = 10.0                      # of the game's units, see above
UNDER_THE_SKIN = 0.05           # of the game's units, further along the line
SAME = 0.001                    # of the game's units: no other point than the one had
MOST_GRID = 1024                # grid lines along one side
MOST_PLANES = 1_000_000
MOST_STEPS = 10_000             # down one cell's tree

_BLOCK = b"NiBinaryVoxelData"


class NoVoxels:
    """A model whose voxels the game does not load: it finds nothing inside it."""

    def inside(self, _point):
        return False


class Voxels:
    """The voxel data of one model: which cells are inside, and how the skin runs
    through the cells on the surface. Points are in the model's own units."""

    def __init__(self, data):
        if not data.startswith(nif.HEADER) or len(data) > nif.MOST_BYTES:
            raise nif.NotAModel("its voxel file is no NetImmerse 3.1 file")
        at = data.find(_BLOCK)
        if at < 0:
            raise nif.NotAModel("its voxel file has no voxels")
        self.data, self.at = data, at + len(_BLOCK) + 4         # its number in the file
        try:
            self._load()
        except (struct.error, IndexError) as e:
            raise nif.NotAModel("its voxel file ends too soon") from e

    def _take(self, form):
        values = struct.unpack_from("<" + form, self.data, self.at)
        self.at += struct.calcsize("<" + form)
        return values

    def _load(self):
        self.size = self._take("3H")
        (self.cell,) = self._take("f")
        self.low = self._take("3f")
        self._take("3f")
        if not all(0 < n <= MOST_GRID for n in self.size) or not self.cell > 0:
            raise nif.NotAModel("its voxel file has no grid")
        cells = math.prod(n - 1 for n in self.size)
        self.at += 7 * (cells // 8 + 1)                         # seven bit arrays
        (count,) = self._take("I")
        if count > MOST_PLANES:
            raise nif.NotAModel("its voxel file has too many planes")
        self.planes = [self._take("4f") for _ in range(count)]
        (size,) = self._take("I")
        self.block = self.data[self.at:self.at + size]
        if len(self.block) != size:
            raise nif.NotAModel("its voxel file ends too soon")
        self.at += size
        self.nodes, self.rows, self.surface_rows, self.slices, self.refs = self._take("5I")

    def _read(self, form, at):
        if at < 0:
            raise struct.error("before the block")
        return struct.unpack_from("<" + form, self.block, at)

    def inside(self, point):
        """Whether the point is inside the model."""
        try:
            return self._inside(point)
        except (struct.error, IndexError) as e:
            raise nif.NotAModel("its voxel file points outside itself") from e

    def _inside(self, point):
        x, y, z = (math.floor((point[a] - self.low[a]) / self.cell) for a in range(3))
        if not all(0 <= n < most for n, most in zip((x, y, z), self.size)):
            return False
        (start,) = self._read("i", self.refs + 4 * z)
        if start == -1:
            return False
        at = self.slices + start
        solid, surface = self._read("2H", at)
        runs = [self._read("3I", at + 4 + 12 * i) for i in range(solid + surface)]
        entries = at + 4 + 12 * len(runs)
        solid_rows = runs[solid - 1][2] + runs[solid - 1][1] - runs[solid - 1][0] if solid else 0

        def row(wanted):
            return next((first + y - a for a, b, first in wanted if a <= y < b), None)

        found = row(runs[:solid])
        if found is not None:
            there = self.rows + self._read("I", entries + 4 * found)[0]
            for i in range(self._read("I", there)[0]):
                a, b = self._read("2H", there + 4 + 4 * i)
                if a <= x < b:
                    return True
        found = row(runs[solid:])
        if found is None:
            return False
        there = self.surface_rows + self._read("I", entries + 4 * (solid_rows + found))[0]
        for i in range(self._read("I", there)[0]):
            a, b, node = self._read("2HI", there + 4 + 8 * i)
            if a <= x < b:
                # The game keeps the root's number in 16 bits, and a detailed model has
                # more nodes than that: it then starts where the low bits say.
                return self._tree((node + x - a) & 0xFFFF, point)
        return False

    def _tree(self, node, point):
        for _ in range(MOST_STEPS):
            front, back, plane = self._read("3H", self.nodes + 6 * node)
            nx, ny, nz, out = self.planes[plane]
            far = nx * point[0] + ny * point[1] + nz * point[2] - out
            if front and back:
                node = front if far > 0 else back
            elif front:
                if far < 0:
                    return True
                node = front
            elif far >= 0:
                return False
            elif back:
                node = back
            else:
                return True
        raise nif.NotAModel("its voxel file has a tree without an end")


def _sub(a, b):
    return a[0] - b[0], a[1] - b[1], a[2] - b[2]


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _cross(a, b):
    return a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]


def _unit(a):
    length = math.sqrt(_dot(a, a))
    return tuple(x / length for x in a) if length else (0.0, 0.0, 0.0)


def edges(triangles):
    """The triangles as cast() takes them: a corner and the two sides from it."""
    return [(a, _sub(b, a), _sub(c, a)) for a, b, c in triangles]


def cast(sides, start, way):
    """The first point where the line from start along way (of length 1) meets the
    skin from outside, or None."""
    nearest = None
    for corner, one, two in sides:
        p = _cross(way, two)
        det = _dot(one, p)
        if det <= 1e-12:                    # seen from behind, or along it
            continue
        t = _sub(start, corner)
        u = _dot(t, p)
        if not 0 <= u <= det:
            continue
        q = _cross(t, one)
        v = _dot(way, q)
        if v < 0 or u + v > det:
            continue
        along = _dot(two, q) / det
        if along >= 0 and (nearest is None or along < nearest):
            nearest = along
    if nearest is None:
        return None
    return tuple(start[a] + (nearest + UNDER_THE_SKIN) * way[a] for a in range(3))


def centre(part):
    """Where a system is. A phaser bank's place is the middle of its emitter, which its
    hardpoint gives by a point, two directions and the arc (as ship_data.c does it)."""
    place = tuple(part["position"])
    if part.get("type") != "phaser" or not all(k in part for k in ("forward", "up", "arc_width")):
        return place
    forward, right = part["forward"], _cross(part["forward"], part["up"])
    middle = (part["arc_width"][0] + part["arc_width"][1]) / 2
    return tuple(place[a] + math.cos(middle) * part.get("length", 0) * forward[a]
                 + math.sin(middle) * part.get("width", 0) * right[a] for a in range(3))


def damage_points(parts, triangles, voxels, station):
    """{(name, place): point} of the systems the game takes to be elsewhere than their
    hardpoint file says."""
    sides = edges(triangles)
    moved = {}
    for part in parts:
        if "position" not in part or station and part.get("type") not in WEAPONS:
            continue
        place = centre(part)
        if voxels.inside(tuple(x / nif.UNIT for x in place)):
            continue
        far = math.sqrt(_dot(place, place))
        if far == AIM:
            continue
        way = tuple(x if far > AIM else -x for x in _unit(place))
        point = cast(sides, place, way)
        if point and math.dist(point, place) > SAME:
            moved[part.get("name"), tuple(part["position"])] = [round(x, 6) for x in point]
    return moved


def put(items, moved):
    """Write the points into the systems and their children."""
    for item in items:
        if "position" in item:
            point = moved.get((item.get("name"), tuple(item["position"])))
            if point:
                item["damage_point"] = point
        put(item.get("children", []), moved)
