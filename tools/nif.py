"""The hull of a ship as the game draws it, out of its model file (NetImmerse 3.1).

  hull(path) -> what a ship's hull.json holds
  size(paths) -> how large the game takes a ship to be, from the models it is drawn with

A model file comes with a mod, so nothing in it is believed: every count is held against
what is left of the file before anything is read by it. A file that is not in order
raises NotAModel, which says in one line what is wrong, and gives nothing at all.

The shape is a grid of cells over the box around the hull, in the ship's own frame (right,
forward, up), and which of them a triangle of the hull passes through; hull_shapes.py
writes the same from measurements on the running original.

The game does not draw a file as it stands. It takes the first thing in it and goes down
to the node called "Scene Root", or the first with several parts, and what the nodes above
say of place and size is lost. A part without a picture is left out.
"""
import base64
import collections
import functools
import hashlib
import math
import os
import re
import struct

UNIT = 0.01                     # of the game, to one of the model
CELLS = (96, 160, 192)          # as the stock ships' (hull_shapes.py)
MOST_BYTES = 64 * 1024 * 1024   # far more than any ship needs
MOST_BLOCKS = 100_000
MOST_NAME = 4096
MOST_DEEP = 64                  # nodes in nodes
MOST_TRIANGLES = 1_000_000      # of the whole ship
MOST_POINTS = 3_000_000         # likewise, each part's own
MOST = 1e12                     # of any number: a part may be drawn large and shrunk
MOST_FAR = 10_000.0             # from the middle, of the game: a starbase has 250
MOST_FILLED = 1 << 17           # cells the server has room for (BC_HULL_MAX_POINTS)
MOST_IN_MODEL = 1 << 18         # points and triangles it has room for (hull_model.h)
HEADER = b"NetImmerse File Format, Version 3.1\n"
MOST_LINKS = 1_000_000          # from one block to another, in the whole file
MOST_WORK = 10_000_000          # pieces of triangles looked at, to fill the cells
KIND = re.compile(rb"Ni[A-Za-z]{1,60}")
MARK = re.compile(rb"Ni|End Of File|Top Level Object")      # what a block can begin with

Part = collections.namedtuple("Part", "name place turn scale properties inside mesh")
Model = collections.namedtuple("Model", "parts meshes tops pictures")
Drawn = collections.namedtuple("Drawn", "picture points corners")


class NotAModel(Exception):
    """The file is no model this can read; the text says why."""


class _File:
    def __init__(self, data):
        self.data, self.at = data, 0
        self.linked = self.pointed = self.drawn = 0     # links, points, triangles so far

    def take(self, count, size=1):
        """Where so many things of that size start, once it is known that they are there."""
        start = self.at
        if count * size > len(self.data) - start:
            raise NotAModel(f"it ends in the middle of something, at byte {start}")
        self.at += count * size
        return start

    def number(self, form="<I"):
        return struct.unpack_from(form, self.data, self.take(struct.calcsize(form)))[0]

    def reals(self, count):
        found = struct.unpack_from(f"<{count}f", self.data, self.take(count, 4))
        if not all(abs(x) <= MOST for x in found):              # nor what is no number
            raise NotAModel(f"what is near byte {self.at} is no number a model can have")
        return found

    def text(self):
        size = self.number()
        if size > MOST_NAME:
            raise NotAModel(f"a name of {size} letters at byte {self.at - 4}")
        start = self.take(size)
        return self.data[start:self.at]

    def links(self):
        count = self.number()
        start = self.take(count, 4)
        self.linked += count
        if self.linked > MOST_LINKS:
            raise NotAModel(f"its blocks have more than {MOST_LINKS} links")
        return struct.unpack_from(f"<{count}I", self.data, start)

    def next_block(self):
        """To the next block, over one whose contents are of no use here. A block begins
        with the length of its kind's name and the name."""
        at = self.at
        while True:
            mark = MARK.search(self.data, at)
            if not mark:
                raise NotAModel("it has no end")
            at = mark.start()
            if at - 4 >= self.at:
                size = struct.unpack_from("<I", self.data, at - 4)[0]
                word = self.data[at:at + size] if size <= 64 else b""
                if word in (b"End Of File", b"Top Level Object") or KIND.fullmatch(word):
                    self.at = at - 4
                    return
            at += 2


def _placed(f):
    """What nodes and meshes have in common, as the first fields of a Part."""
    name = f.text()
    f.take(2, 4)                                    # its extra data and controller
    f.number("<H")
    place, turn, scale = f.reals(3), f.reals(9), f.reals(1)[0]
    f.reals(3)                                      # a speed
    properties = f.links()
    if f.number():                                  # a box of its own
        f.take(16, 4)
    return name, place, turn, scale, properties


def _mesh(f):
    """(points, triangles) of a NiTriShapeData."""
    count = f.number("<H")
    points = []
    if f.number():
        f.pointed += count
        if f.pointed > MOST_POINTS:
            raise NotAModel(f"it has more than {MOST_POINTS} points")
        flat = f.reals(3 * count)
        points = list(zip(flat[::3], flat[1::3], flat[2::3]))
    if f.number():
        f.take(count, 12)                           # how the light falls
    f.take(4, 4)                                    # a ball around it
    if f.number():
        f.take(count, 16)                           # colours
    layers = f.number("<H")
    if f.number():
        f.take(count * layers, 8)                   # where the pictures go
    triangles = f.number("<H")
    f.number()
    start = f.take(triangles, 6)
    f.drawn += triangles
    if f.drawn > MOST_TRIANGLES:
        raise NotAModel(f"it has more than {MOST_TRIANGLES} triangles")
    corners = struct.unpack_from(f"<{3 * triangles}H", f.data, start)
    if corners and max(corners) >= len(points):
        raise NotAModel("a triangle has a corner that is not there")
    for _ in range(f.number("<H")):                 # points that share their light
        f.take(f.number("<H"), 2)
    return points, list(zip(corners[::3], corners[1::3], corners[2::3]))


def _picture(f):
    """What a NiImage draws: the name of a file, in small letters, or nothing."""
    return f.text().lower() if f.data[f.take(1)] else None


def _blocks(f):
    """The blocks of a file that are of use here, each kind by number. Two pictures of one
    name are one to the game; one that is in the file itself is its own."""
    parts, meshes, tops, top = {}, {}, [], False
    images, pictures = {}, {}
    for _ in range(MOST_BLOCKS):
        kind = f.text()
        if kind == b"End Of File":
            return Model(parts, meshes, tops,
                         {n: images.get(image, image) for n, image in pictures.items()})
        if kind == b"Top Level Object":
            top = True
            continue
        if not KIND.fullmatch(kind):
            raise NotAModel(f"no block begins at byte {f.at - len(kind)}")
        number = f.number()
        if number in parts or number in meshes:
            raise NotAModel("two blocks have one number")
        if top:
            tops.append(number)
        top = False
        if kind == b"NiNode":
            placed = _placed(f)
            parts[number] = Part(*placed, f.links(), None)
            f.links()                               # its lights
        elif kind == b"NiTriShape":
            parts[number] = Part(*_placed(f), (), f.number())
        elif kind == b"NiTriShapeData":
            meshes[number] = _mesh(f)
        elif kind == b"NiTextureProperty":
            f.text()
            f.take(2, 4)
            f.take(2)
            pictures[number] = f.number()
        elif kind == b"NiImage":
            images[number] = _picture(f) or number
            f.next_block()
        else:
            f.next_block()
    raise NotAModel(f"it has more than {MOST_BLOCKS} blocks")


def _scene(model):
    """The part of a model the game takes for the whole of it, or None."""
    number = model.tops[0] if model.tops else None
    for _ in range(MOST_DEEP):
        part = model.parts.get(number)
        if (part is None or part.name == b"Scene Root" or part.mesh is not None
                or len(part.inside) > 1):
            return number
        number = part.inside[0] if part.inside else None
    raise NotAModel("its parts hold each other")


def drawn(data):
    """The meshes of a model the game draws, with their points in the ship's own frame."""
    if not data.startswith(HEADER):
        raise NotAModel("it is no NetImmerse 3.1 file")
    f = _File(data)
    for _ in range(4):                              # who made the format
        f.at = data.find(b"\n", f.at) + 1
        if not f.at:
            raise NotAModel("it ends in its first lines")
    model = _blocks(f)
    parts, meshes = model.parts, model.meshes
    found, visits, placed, count = [], 0, 0, 0
    todo = [(_scene(model), (0, 0, 0), (1, 0, 0, 0, 1, 0, 0, 0, 1), 1.0, 0)]
    while todo:
        number, place, turn, scale, deep = todo.pop()
        visits += 1
        part = parts.get(number)
        if not part:                                # a light, or a thing not drawn as a mesh
            if visits > MOST_BLOCKS:
                raise NotAModel("its parts hold each other")
            continue
        # Those still to come count before they are written down: parts that hold each
        # other a hundred times over would fill the memory first.
        if deep > MOST_DEEP or visits + len(todo) + len(part.inside) > MOST_BLOCKS:
            raise NotAModel("its parts hold each other")
        place = tuple(place[a] + scale * sum(turn[3 * a + b] * part.place[b] for b in range(3))
                      for a in range(3))
        turn = tuple(sum(turn[3 * a + c] * part.turn[3 * c + b] for c in range(3))
                     for a in range(3) for b in range(3))
        scale *= part.scale
        todo += [(n, place, turn, scale, deep + 1) for n in reversed(part.inside)]
        picture = next((n for n in part.properties if n in model.pictures), None)
        if part.mesh is None or picture is None:
            continue
        if part.mesh not in meshes:
            raise NotAModel("a part has no mesh")
        points, corners = meshes[part.mesh]
        placed += len(points)                       # one mesh can be in it many times
        count += len(corners)
        if count > MOST_TRIANGLES:
            raise NotAModel(f"it has more than {MOST_TRIANGLES} triangles")
        if placed > MOST_POINTS:
            raise NotAModel(f"it has more than {MOST_POINTS} points")
        there = [tuple(UNIT * (place[a] + scale * sum(turn[3 * a + b] * p[b]
                                                      for b in range(3)))
                       for a in range(3)) for p in points]
        if not all(abs(x) <= MOST_FAR for p in there for x in p):
            raise NotAModel("it is larger than any ship")
        found.append(Drawn(model.pictures[picture], there, corners))
    return found


def triangles_of(meshes):
    """The triangles of the meshes drawn() gives, each as three points."""
    return [(m.points[i], m.points[j], m.points[k]) for m in meshes for i, j, k in m.corners]


def _ball(points):
    """(middle, radius) of the ball the game puts around points: about the middle of the
    box around them, as large as the farthest needs."""
    middle = [(min(p[a] for p in points) + max(p[a] for p in points)) / 2 for a in range(3)]
    return middle, max(math.dist(middle, p) for p in points)


def _both(one, other):
    """The smallest ball around two."""
    apart = math.dist(one[0], other[0])
    if apart <= abs(one[1] - other[1]):
        return max(one, other, key=lambda ball: ball[1])
    radius = (one[1] + other[1] + apart) / 2
    part = (radius - other[1]) / apart
    return [b + part * (a - b) for a, b in zip(one[0], other[0])], radius


def size(paths):
    """How large the game takes a ship to be that is drawn with these models, one for each
    distance. All of a model that has one picture gets a ball around it. These are joined
    one by one to the model's, and then the models', so the order counts."""
    models = []
    for path in paths:
        groups = {}
        for mesh in drawn(_read(path)):
            groups.setdefault(mesh.picture, []).extend(mesh.points)
        balls = [_ball(points) for points in groups.values() if points]
        if balls:
            models.append(functools.reduce(_both, balls))
    if not models:
        raise NotAModel("there is nothing to see in it")
    return functools.reduce(_both, models)[1]


def _cut(shape, axis, low, high):
    """What of a flat shape lies between two planes across an axis."""
    for limit, sign in ((low, 1.0), (high, -1.0)):
        out = []
        for i, p in enumerate(shape):
            q = shape[i - 1]
            a, b = sign * (q[axis] - limit), sign * (p[axis] - limit)
            if (a < 0.0) != (b < 0.0):
                t = a / (a - b)
                out.append(tuple(q[n] + t * (p[n] - q[n]) for n in range(3)))
            if b >= 0.0:
                out.append(p)
        shape = out
        if not shape:
            break
    return shape


def _span(shape, axis, cells):
    """The cells along an axis that a shape reaches into."""
    values = [p[axis] for p in shape]
    last = cells[axis] - 1
    return range(max(0, min(last, math.floor(min(values)))),
                 max(0, min(last, math.floor(max(values)))) + 1)


def filled(triangles, low, high, cells=CELLS):
    """{cell: a point of the hull in it, from 0 to 1 along each side}"""
    side = [(high[a] - low[a]) / cells[a] for a in range(3)]
    found, work = {}, 0
    for corners in triangles:
        whole = [tuple((p[a] - low[a]) / side[a] for a in range(3)) for p in corners]
        for z in _span(whole, 2, cells):
            slab = _cut(whole, 2, z, z + 1)
            rows = _span(slab, 1, cells) if slab else ()
            work += 1 + len(rows)
            if work > MOST_WORK:
                raise NotAModel("its triangles are too many and too large")
            for y in rows:
                row = _cut(slab, 1, y, y + 1)
                columns = _span(row, 0, cells) if row else ()
                work += len(columns)
                for x in columns:
                    if (x, y, z) in found:
                        continue
                    bit = _cut(row, 0, x, x + 1)
                    if bit:
                        found[x, y, z] = tuple(
                            min(max(sum(p[a] for p in bit) / len(bit) - at, 0.0), 1.0)
                            for a, at in enumerate((x, y, z)))
    return found


def packed(layer, cells):
    """The numbers of a layer's filled cells as hull.json has them: base64 of the lengths
    of its runs, empty and filled in turn from an empty one, seven bits to a byte."""
    runs, at = [], 0
    for cell in layer:
        if runs and cell == at:
            runs[-1] += 1
        else:
            runs += [cell - at, 1]
        at = cell + 1
    if at < cells:
        runs.append(cells - at)
    out = bytearray()
    for run in runs:
        while run >= 128:
            out.append(run & 127 | 128)
            run >>= 7
        out.append(run)
    return base64.b64encode(bytes(out)).decode().rstrip("=")


def digest(path):
    """What hull() writes down of the model it read."""
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()     # older Pythons have no file_digest


def _read(path):
    if os.path.getsize(path) > MOST_BYTES:
        raise NotAModel("it is larger than any model")
    with open(path, "rb") as f:
        return f.read(MOST_BYTES + 1)


def model_file(path):
    """hull.model of the ship whose model this is: its triangles, as the server reads them
    (include/openbc/hull_model.h). None if it has more than the server takes."""
    numbers, corners = {}, []
    for triangle in triangles_of(drawn(_read(path))):
        corners.append([numbers.setdefault(struct.pack("<3f", *p), len(numbers))
                        for p in triangle])
    if not corners or max(len(numbers), len(corners)) > MOST_IN_MODEL:
        return None
    return b"".join((b"OBCHULL1", struct.pack("<2I", len(numbers), len(corners)), *numbers,
                     *(struct.pack("<3I", *c) for c in corners)))


def hull(path, cells=CELLS):
    """hull.json of the ship whose model this is."""
    data = _read(path)
    triangles = triangles_of(drawn(data))
    if not triangles:
        raise NotAModel("there is nothing to see in it")
    points = [p for t in triangles for p in t]
    low = [min(p[a] for p in points) for a in range(3)]
    high = [max(p[a] for p in points) for a in range(3)]
    if min(h - l for l, h in zip(low, high)) < 0.001:
        raise NotAModel("it is flat")
    found = filled(triangles, low, high, cells)
    while len(found) > MOST_FILLED:                 # a ship of many parts gets larger cells
        cells = tuple(c * 3 // 4 for c in cells)
        found = filled(triangles, low, high, cells)
    layers = [{} for _ in range(cells[2])]
    for (x, y, z), point in found.items():
        layers[z][y * cells[0] + x] = point
    low, high = ([round(x, 4) for x in end] for end in (low, high))
    return {"low": low, "high": high, "cells": list(cells),
            "surface": ["".join("%x%x%x" % tuple(min(15, int(16 * x)) for x in layer[cell])
                                for cell in sorted(layer)) for layer in layers],
            "runs": [packed(sorted(layer), cells[0] * cells[1]) for layer in layers],
            "shield_low": low, "shield_high": high,
            "model_sha256": hashlib.sha256(data).hexdigest()}
