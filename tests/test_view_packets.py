"""tools/view_packets.py tells a server that sends what the original sends from one that
does not.
python tests/test_view_packets.py"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import update_rates                                         # noqa: E402
import view_packets as vp                                   # noqa: E402

ONE, TWO, THREE = "127.0.0.1", "127.0.0.2", "127.0.0.3"


def packed_length(value):
    """The game's 16 bits for a length, the nearest not above."""
    low, high = 0.0, 0.001
    for exponent in range(8):
        if value < high:
            return exponent << 12 | int((value - low) / (high - low) * 4095)
        low, high = high, high * 10.0
    return 0x7FFF


def update(ship, now, flags, whole=None, offset=None):
    """A state update with the parts its flags name, and two bytes of systems."""
    body = bytes([update_rates.UPDATE]) + struct.pack("<IfB", ship, now, flags)
    if flags & vp.WHOLE:
        body += struct.pack("<3fB", *whole, 0x20)
    if flags & vp.OFFSET:
        length = sum(c * c for c in offset) ** 0.5
        direction = [int(c / length * 127) if length else 0 for c in offset]
        body += struct.pack("<3bH", *direction, packed_length(length))
    body += bytes(3 * bool(flags & vp.FORWARD) + 3 * bool(flags & vp.UP)
                  + 2 * bool(flags & vp.SPEED))
    return body + bytes(2 * bool(flags & vp.SYSTEMS))


def run(late=0.0, off=0.0, shared=False, spoil=False):
    """Three players: ship 1 flies, players two and three watch it, each with whole
    positions of its own. late: how late a whole position may come; off: how wrong ours
    are; shared: offsets count from the other viewer's position; spoil: a byte too many."""
    out, last, base = [], {}, {}
    place = lambda t: (10.0 * t, 0.0, 0.0)
    for i in range(1500):
        t = i * 0.1
        flags = vp.WHOLE | vp.FORWARD | vp.UP | vp.SPEED | vp.SYSTEMS if i % 10 == 0 \
            else vp.OFFSET | vp.SYSTEMS
        at = (place(t)[0], 0.0, 0.0)
        out.append((t, "C>S", ONE, False,
                    update(1, t, flags, whole=at, offset=(at[0] - 10.0 * (i // 10), 0, 0))))
        for viewer, first in ((TWO, 0), (THREE, 5)):
            due = viewer not in last or t - last[viewer] > 1.05 + late
            if i == first:
                due = True
            seen = (at[0] + off, 0.0, 0.0)
            if due:
                last[viewer], base[viewer] = t, seen
            if viewer not in base:
                continue
            other = base.get(THREE if viewer == TWO else TWO, base[viewer])
            from_ = other if shared else base[viewer]
            body = update(1, t, vp.WHOLE | vp.FORWARD | vp.UP | vp.SPEED | vp.SYSTEMS
                          if due else vp.OFFSET | vp.SYSTEMS, whole=seen,
                          offset=(seen[0] - from_[0], 0.0, 0.0))
            out.append((t, "S>C", viewer, False, body[:12] if spoil else body))
    return out


def judged(**how):
    servers = vp.Server(), vp.Server()
    servers[0].add(run())
    servers[1].add(run(**how))
    return {item: verdict for item, verdict, _ in vp.judge(*servers)}


def main():
    assert abs(vp.cf16(packed_length(42.0)) - 42.0) < 0.1
    assert vp.parse(update(1, 0.0, vp.SYSTEMS)) is not None
    assert vp.parse(update(1, 0.0, vp.SYSTEMS)[:-2]) is None, "systems flagged, none there"
    assert vp.parse(update(1, 0.0, vp.FORWARD) + b"\0") is None, "a byte left over"
    assert vp.parse(update(1, 0.0, vp.WEAPONS)) is not None, "a client may name no weapon"
    same = judged()
    assert set(same.values()) == {"same"}, same
    assert judged(late=0.5)["whole"] == "different"
    assert judged(off=1.0)["error"] == "different"
    assert judged(shared=True)["baseline"] == "different"
    assert judged(spoil=True)["layout"] == "different"
    empty = {v for _, v, _ in vp.judge(vp.Server(), vp.Server())}
    assert empty == {"inconclusive"}, empty
    print("1/1 passed")


if __name__ == "__main__":
    main()
