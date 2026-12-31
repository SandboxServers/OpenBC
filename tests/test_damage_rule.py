#!/usr/bin/env python3
"""tools/damage_rule.py on voxel files made here by hand: no game file is needed."""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "tools")]
import damage_rule                                              # noqa: E402
import nif                                                      # noqa: E402


def voxel_file(size=(4, 4, 1), rows=(), surface=(), nodes=(), planes=()):
    """Cells 10 wide from (0, 0, 0). rows: {y: [(x from, x to)]} of the inside cells of
    the lowest slice; surface: {y: [(x from, x to, first node)]} of those on the skin."""
    rows, surface = dict(rows), dict(surface)

    def ranges(ys, first):
        return b"".join(struct.pack("<3I", y, y + 1, first + i) for i, y in enumerate(ys))

    inside, skin, entries = b"", b"", []
    for y in sorted(rows):
        entries.append(len(inside))
        inside += struct.pack("<I", len(rows[y])) + b"".join(
            struct.pack("<2H", a, b) for a, b in rows[y])
    for y in sorted(surface):
        entries.append(len(skin))
        skin += struct.pack("<I", len(surface[y])) + b"".join(
            struct.pack("<2HI", a, b, n) for a, b, n in surface[y])
    cut = struct.pack("<2H", len(rows), len(surface))
    cut += ranges(sorted(rows), 0) + ranges(sorted(surface), 0)
    cut += b"".join(struct.pack("<I", e) for e in entries)
    refs = struct.pack("<i", 0 if rows or surface else -1) + struct.pack("<i", -1) * (size[2] - 1)
    tree = b"".join(struct.pack("<3H", *n) for n in nodes)
    block, offsets = b"", []
    for part in (tree, inside, skin, cut, refs):
        offsets.append(len(block))
        block += part
    cells = (size[0] - 1) * (size[1] - 1) * (size[2] - 1)
    return (nif.HEADER + b"NiBinaryVoxelData" + struct.pack("<I3Hf", 1, *size, 10.0)
            + struct.pack("<6f", 0, 0, 0, 0, 0, 0) + bytes(7 * (cells // 8 + 1))
            + struct.pack("<I", len(planes)) + b"".join(struct.pack("<4f", *p) for p in planes)
            + struct.pack("<I", len(block)) + block + struct.pack("<5I", *offsets))


def test_cells_inside_and_on_the_skin():
    # one inside cell, and beside it one whose skin is the plane x = 15
    voxels = damage_rule.Voxels(voxel_file(rows={0: [(0, 1)]}, surface={0: [(1, 2, 0)]},
                                           nodes=[(0, 0, 0)], planes=[(1, 0, 0, 15)]))
    assert voxels.inside((5, 5, 0))
    assert voxels.inside((12, 5, 0)) and not voxels.inside((18, 5, 0))
    assert not voxels.inside((25, 5, 0)) and not voxels.inside((5, 15, 0))
    assert not voxels.inside((-5, 5, 0)) and not voxels.inside((5, 5, 15))


def test_the_root_of_a_tree_is_kept_in_16_bits():
    # node 65536 would say inside; the game starts at node 0, which says outside
    nodes = [(0, 0, 0)] * 65536 + [(0, 0, 1)]
    voxels = damage_rule.Voxels(voxel_file(surface={0: [(0, 1, 65536)]}, nodes=nodes,
                                           planes=[(1, 0, 0, 0), (1, 0, 0, 100)]))
    assert not voxels.inside((5, 5, 0))


def test_a_voxel_file_that_is_broken_says_so():
    good = voxel_file(rows={0: [(0, 1)]})
    for data in (b"nothing", good[:len(nif.HEADER) + 30], good[:-4],
                 good.replace(b"NiBinaryVoxelData", b"NiSomethingElsexx"),
                 voxel_file(size=(0, 4, 1)), voxel_file(surface={0: [(0, 1, 9)]})):
        try:
            damage_rule.Voxels(data).inside((5, 5, 0))
        except nif.NotAModel:
            continue
        raise AssertionError(data[:80])


def square(y, half=10.0):
    """A wall at y that faces the direction of +y."""
    a, b, c, d = (-half, y, -half), (-half, y, half), (half, y, half), (half, y, -half)
    return [(a, b, c), (a, c, d)]


class Outside:
    def inside(self, point):
        return point[1] < 100           # model units: inside below y = 1


def part(name, y, kind="hull"):
    return {"name": name, "type": kind, "position": [0.0, y, 0.0]}


def test_a_part_outside_is_hurt_just_under_the_skin():
    parts = [part("Out", 3.0), part("In", 0.5), part("Gun", 4.0, "torpedo_tube")]
    moved = damage_rule.damage_points(parts, square(2.0), Outside(), False)
    assert moved == {("Out", (0.0, 3.0, 0.0)): [0.0, 1.95, 0.0],
                     ("Gun", (0.0, 4.0, 0.0)): [0.0, 1.95, 0.0]}, moved
    # a station's systems stay, but for its weapons
    moved = damage_rule.damage_points(parts, square(2.0), Outside(), True)
    assert list(moved) == [("Gun", (0.0, 4.0, 0.0))], moved


def test_beyond_ten_units_the_line_points_outwards():
    # the same wall as above, and a part so far out that the game looks away from it
    assert damage_rule.damage_points([part("Out", 11.0)], square(2.0), Outside(), False) == {}
    # a wall seen from there when looking outwards is found, on its far side of the part
    beyond = [(a, c, b) for a, b, c in square(12.0)]
    moved = damage_rule.damage_points([part("Out", 11.0)], beyond, Outside(), False)
    assert moved == {("Out", (0.0, 11.0, 0.0)): [0.0, 12.05, 0.0]}, moved


def test_without_skin_in_the_way_a_part_stays():
    assert damage_rule.damage_points([part("Out", 3.0)], [], Outside(), False) == {}
    # nor where the skin is only seen from behind
    behind = [(a, c, b) for a, b, c in square(2.0)]
    assert damage_rule.damage_points([part("Out", 3.0)], behind, Outside(), False) == {}


def test_a_phaser_bank_is_where_the_middle_of_its_emitter_is():
    bank = {"type": "phaser", "position": [0.0, 1.0, 0.0], "forward": [0, -1, 0],
            "up": [0, 0, 1], "arc_width": [-0.5, 0.5], "length": 0.25, "width": 9}
    assert damage_rule.centre(bank) == (0.0, 0.75, 0.0)


def main():
    tests = [f for name, f in sorted(globals().items()) if name.startswith("test_")]
    for test in tests:
        test()
        print(f"  ok  {test.__name__}")
    print(f"{len(tests)}/{len(tests)} passed")


if __name__ == "__main__":
    main()
