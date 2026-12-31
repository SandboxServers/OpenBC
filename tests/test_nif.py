#!/usr/bin/env python3
"""tools/nif.py on models made here by hand: no game file is needed."""
import os
import re
import struct
import sys
import tempfile
import time
import tracemalloc

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import nif                                                      # noqa: E402

START = nif.HEADER + b"Somebody\nSome year\nAll of it\n"
AS_IT_IS = (1, 0, 0, 0, 1, 0, 0, 0, 1)
# A box of 2 by 4 by 1 around the middle, its corners and the two triangles of each side
CORNERS = [(x, y, z) for x in (-100, 100) for y in (-200, 200) for z in (-50, 50)]
SIDES = [(0, 1, 3), (0, 3, 2), (4, 5, 7), (4, 7, 6), (0, 1, 5), (0, 5, 4),
         (2, 3, 7), (2, 7, 6), (0, 2, 6), (0, 6, 4), (1, 3, 7), (1, 7, 5)]


def word(text):
    return struct.pack("<I", len(text)) + text


def links(*numbers):
    return struct.pack(f"<{len(numbers) + 1}I", len(numbers), *numbers)


PICTURE, IMAGE = 1000, 1001


def placed(place=(0, 0, 0), turn=AS_IT_IS, scale=1.0, properties=(), name=b"Scene Root"):
    return (word(name) + struct.pack("<2IH", 0, 0, 0) + struct.pack("<3f", *place)
            + struct.pack("<9f", *turn) + struct.pack("<f", scale) + struct.pack("<3f", 0, 0, 0)
            + links(*properties) + struct.pack("<I", 0))


def block(kind, number, body):
    return word(kind) + struct.pack("<I", number) + body


def node(number, *inside, **how):
    return block(b"NiNode", number, placed(**how) + links(*inside) + links())


def shape(number, mesh, properties=(PICTURE,), **how):
    return block(b"NiTriShape", number,
                 placed(properties=properties, **how) + struct.pack("<I", mesh))


def picture(number, name):
    """A picture and the property that has it."""
    return (block(b"NiTextureProperty", number, word(b"") + struct.pack("<2IHI", 0, 0, 0, number + 1))
            + block(b"NiImage", number + 1, b"\1" + word(name) + struct.pack("<If", 7, 128.5)))


def mesh(number, corners=CORNERS, sides=SIDES):
    body = struct.pack("<HI", len(corners), 1)
    body += b"".join(struct.pack("<3f", *p) for p in corners)
    body += struct.pack("<I", 0) + struct.pack("<4f", 0, 0, 0, 1) + struct.pack("<IHI", 0, 0, 0)
    body += struct.pack("<HI", len(sides), 3 * len(sides))
    body += b"".join(struct.pack("<3H", *s) for s in sides) + struct.pack("<H", 0)
    return block(b"NiTriShapeData", number, body)


def model(*blocks):
    return (START + word(b"Top Level Object") + b"".join(blocks) + picture(PICTURE, b"Hull.tga")
            + word(b"End Of File"))


def refused(data):
    try:
        nif.triangles_of(nif.drawn(data))
    except nif.NotAModel as e:
        assert "\n" not in str(e) and str(e)
        return str(e)
    raise AssertionError("it was taken")


def hull(data, cells=(8, 16, 4)):
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "made.nif")
        with open(path, "wb") as f:
            f.write(data)
        return nif.hull(path, cells)


GOOD = model(node(1, 2), block(b"NiSomethingElse", 9, b"\5\0\0\0Ni\0\1\2" * 3),
             shape(2, 3), mesh(3))


def test_a_box_is_a_box():
    found = hull(GOOD)
    assert found["low"] == [-1, -2, -0.5] and found["high"] == [1, 2, 0.5], found
    assert found["shield_low"] == found["low"]
    # Its lowest layer is full, its next has the rim only: 2 * 8 + 14 * 2 cells
    assert len(found["surface"][0]) == 3 * 8 * 16 and len(found["surface"][1]) == 3 * 44
    assert found["runs"][0] == nif.packed(range(128), 128)
    assert len(found["model_sha256"]) == 64


def test_parts_are_put_where_their_nodes_say():
    turned = (0, -1, 0, 1, 0, 0, 0, 0, 1)           # a quarter to the left

    def ends(**how):
        points = {p for t in nif.triangles_of(nif.drawn(model(
            node(1, 2, place=(1000, 0, 0), turn=turned, scale=2.0, **how),
            node(2, 4, place=(0, 300, 0)), shape(4, 3, place=(0, 0, 10)), mesh(3)))) for p in t}
        return [(round(min(p[a] for p in points), 4), round(max(p[a] for p in points), 4))
                for a in range(3)]
    assert ends() == [(0.0, 8.0), (-2.0, 2.0), (-0.8, 1.2)], ends()
    # The game goes down to the "Scene Root", and what a node above it says is lost.
    assert ends(name=b"") == [(-1.0, 1.0), (1.0, 5.0), (-0.4, 0.6)], ends(name=b"")


def test_a_part_without_a_picture_is_not_there():
    far = [(x + 900, y, z) for x, y, z in CORNERS]
    for properties, high in (((PICTURE,), 10.0), ((), 1.0), ((9,), 1.0)):
        found = hull(model(node(1, 2, 4), shape(2, 3), mesh(3),
                           shape(4, 5, properties=properties), mesh(5, far)))
        assert found["high"][0] == high, (properties, found["high"])
    assert "nothing to see" in refused_hull(model(node(1, 2), shape(2, 3, properties=()), mesh(3)))


def refused_hull(data):
    try:
        hull(data)
    except nif.NotAModel as e:
        return str(e)
    raise AssertionError("it was taken")


def size(*models):
    with tempfile.TemporaryDirectory() as folder:
        paths = [os.path.join(folder, f"{n}.nif") for n in range(len(models))]
        for path, data in zip(paths, models):
            with open(path, "wb") as f:
                f.write(data)
        return round(nif.size(paths), 4)


def test_a_ship_is_as_large_as_the_game_takes_it_to_be():
    box = 2.2913                                    # half of its diagonal
    right = [(x + 600, y, z) for x, y, z in CORNERS]
    assert size(GOOD) == box
    # Two pictures, two balls: the one around both reaches from the end of one to the other's
    two = model(node(1, 2, 4), shape(2, 3), mesh(3), shape(4, 5, properties=(6,)), mesh(5, right),
                picture(6, b"Other.tga"))
    assert size(two) == round(box + 3, 4)
    # One picture, however it is written: one ball around the box of all, which is smaller
    one = model(node(1, 2, 4), shape(2, 3), mesh(3), shape(4, 5, properties=(6,)), mesh(5, right),
                picture(6, b"HULL.TGA"))
    assert size(one) == 4.5
    # A model for far away counts too, and one ball in another adds nothing
    assert size(GOOD, model(node(1, 2), shape(2, 3), mesh(3, right))) == round(box + 3, 4)
    assert size(two, GOOD) == size(two)
    # Each model gets its own ball before they are joined, which is not the same as all in turn
    up = [(x, y, z + 800) for x, y, z in CORNERS]
    other = model(node(1, 2, 4), shape(2, 3), mesh(3, up), shape(4, 5, properties=(6,)),
                  mesh(5, [(x - 900, y, z) for x, y, z in CORNERS]), picture(6, b"Other.tga"))
    assert (size(two, other), size(other, two)) == (11.0517, 11.0517)
    small = model(node(1, 2), shape(2, 3, scale=0.25), mesh(3))
    assert size(small, GOOD) == size(GOOD, small) == box


def test_every_cell_a_triangle_touches_is_filled():
    # One long thin triangle across the grid: a line through it steps from cell to cell.
    found = nif.filled([((0, 0, 0), (8, 16, 4), (8, 15.9, 4))], (0, 0, 0), (8, 16, 4), (8, 16, 4))
    for n in range(1, 400):
        spot = tuple(int(n / 400 * c) for c in (8, 16, 4))
        assert spot in found, spot
    assert all(0 <= x <= 1 for p in found.values() for x in p)


def test_a_broken_model_gives_a_line_and_no_shape():
    assert "no NetImmerse" in refused(b"something else entirely")
    assert "corner" in refused(model(node(1, 2), shape(2, 3), mesh(3, sides=[(0, 1, 8)])))
    assert "no mesh" in refused(model(node(1, 2), shape(2, 7), mesh(3)))
    assert "each other" in refused(model(node(1, 2), node(2, 1)))
    assert "each other" in refused(model(node(1, 2, name=b""), node(2, 1, name=b"")))
    assert nif.drawn(model(node(1, name=b""))) == [] == nif.drawn(model(node(1, 7, name=b"")))
    assert "one number" in refused(model(node(1), node(1)))
    assert "no number" in refused(model(node(1, 2), shape(2, 3),
                                        mesh(3, [(float("nan"), 0, 0)] * 8)))
    assert "larger" in refused(model(node(1, 2, scale=1e5), shape(2, 3), mesh(3)))
    huge = struct.pack("<I", 0xFFFFFFFF)            # so many things inside
    assert "ends" in refused(model(block(b"NiNode", 1, placed() + huge)))
    for nothing in (model(node(1)), model(node(1, 2), shape(2, 3),
                                          mesh(3, [(1, 2, 3)] * 8))):
        try:
            hull(nothing)
        except nif.NotAModel:
            continue
        raise AssertionError("a shape of nothing")


def test_a_cut_or_changed_file_never_does_harm():
    for end in range(len(START), len(GOOD) - 1):
        refused(GOOD[:end])
    taken = 0
    for at in range(len(START), len(GOOD)):
        for value in (0, 0x7F, 0xFF):
            data = GOOD[:at] + bytes([value]) + GOOD[at + 1:]
            try:
                nif.triangles_of(nif.drawn(data))
                taken += 1
            except nif.NotAModel:
                pass
    assert taken


def with_limit(name, value, data):
    was = getattr(nif, name)
    setattr(nif, name, value)
    try:
        hull(data)
    except nif.NotAModel as e:
        return str(e)
    finally:
        setattr(nif, name, was)
    raise AssertionError(f"it was taken with {name} at {value}")


def test_a_small_file_cannot_ask_for_much():
    # Parts that hold themselves thousands of times: known before they are written down
    tracemalloc.start()
    refused(model(node(1, *[1] * 10000)))
    most = tracemalloc.get_traced_memory()[1]
    tracemalloc.stop()
    assert most < 30_000_000, most
    # Nor can one that holds what is not there, thousands of times
    refused(model(node(1, *[2] * 2000), node(2, *[99] * 2000), shape(3, 4), mesh(4)))
    # Beginnings of blocks that are none: gone through once, not once for each
    start = time.process_time()
    refused(model(block(b"NiSomethingElse", 1, b"Ni" * 500_000))[:-15])
    assert time.process_time() - start < 5
    assert "links" in with_limit("MOST_LINKS", 1, model(node(1, 2, 2), shape(2, 3), mesh(3)))
    assert "points" in with_limit("MOST_POINTS", 20, model(
        node(1, 2, 4, 5), shape(2, 3), shape(4, 3), shape(5, 3), mesh(3)))
    assert "triangles" in with_limit("MOST_TRIANGLES", 11, GOOD)
    assert "too large" in with_limit("MOST_WORK", 100, GOOD)


def test_the_server_has_room_for_it():
    with open(os.path.join(ROOT, "include", "openbc", "ship_data.h"), encoding="utf-8") as f:
        text = f.read()
    room = re.search(r"#define BC_HULL_MAX_POINTS \(1 << (\d+)\)", text)
    cells = re.search(r"#define BC_HULL_MAX_CELLS \((\d+) \* (\d+) \* (\d+)\)", text)
    assert nif.MOST_FILLED == 1 << int(room[1])
    assert nif.CELLS == tuple(map(int, cells.groups()))
    most, nif.MOST_FILLED = nif.MOST_FILLED, 200
    try:
        assert hull(GOOD)["cells"] == [6, 12, 3]
    finally:
        nif.MOST_FILLED = most


def main():
    tests = [f for name, f in sorted(globals().items()) if name.startswith("test_")]
    for test in tests:
        test()
    print(f"{len(tests)}/{len(tests)} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
