"""tools/view_packets.py tells a server that sends what the original sends from one that
does not.
python tests/test_view_packets.py"""
import math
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


def run(late=0.0, off=0.0, shared=False, spoil=False, apart=0.0, speed=10.0):
    """Three players: ship 1 flies, players two and three watch it, each with whole
    positions of its own. late: how late a whole position may come; off: how wrong ours
    are; shared: offsets count from the other viewer's position; spoil: a byte too many;
    apart: how much later than player two player three is sent to."""
    out, last, base = [], {}, {}
    place = lambda t: (speed * t, 0.0, 0.0)
    for i in range(1500):
        t = i * 0.1
        flags = vp.WHOLE | vp.FORWARD | vp.UP | vp.SPEED | vp.SYSTEMS if i % 10 == 0 \
            else vp.OFFSET | vp.SYSTEMS
        at = (place(t)[0], 0.0, 0.0)
        out.append((t, "C>S", ONE, False,
                    update(1, t, flags, whole=at, offset=(at[0] - speed * (i // 10), 0, 0))))
        for viewer, first in ((TWO, 0), (THREE, 5)):
            due = viewer not in last or t - last[viewer] > 1.05 + late
            if i == first:
                due = True
            now = t + (apart if viewer == THREE else 0.0)
            seen = (place(now)[0] + off, 0.0, 0.0)
            if due:
                last[viewer], base[viewer] = t, seen
            if viewer not in base:
                continue
            other = base.get(THREE if viewer == TWO else TWO, base[viewer])
            from_ = other if shared else base[viewer]
            body = update(1, now, vp.WHOLE | vp.FORWARD | vp.UP | vp.SPEED | vp.SYSTEMS
                          if due else vp.OFFSET | vp.SYSTEMS, whole=seen,
                          offset=(seen[0] - from_[0], 0.0, 0.0))
            out.append((now, "S>C", viewer, False, body[:12] if spoil else body))
    return sorted(out, key=lambda x: x[0])


def judged(**how):
    servers = vp.Server(), vp.Server()
    servers[0].add(run())
    servers[1].add(run(**how))
    return {item: verdict for item, verdict, _ in vp.judge(*servers)}


def counted(messages):
    server = vp.Server()
    server.add(messages)
    return server


def mended():
    """What the review of #293 found."""
    # The three bytes are only scaled: a slant is not stretched to the full length.
    body = bytes([update_rates.UPDATE]) + struct.pack("<IfB", 1, 0.0, vp.OFFSET) \
        + struct.pack("<3bH", 10, 10, 0, packed_length(127.0))
    assert math.dist(vp.parse(body)["offset"], (10, 10, 0)) < 0.1, vp.parse(body)
    # An update cut short does not decode; it is not passed over.
    plain = counted(run())
    cut = run() + [(150.0, "S>C", TWO, False, run()[-1][4][:9])]
    assert (plain.bad, counted(cut).bad) == (0, 1)
    # Another player's ship under the same number is judged like the first.
    def later(x):
        t, way, at, lost, body = x
        body = body[:5] + struct.pack("<f", t + 200.0) + body[9:]
        return (t + 200.0, way, {ONE: THREE, THREE: ONE}.get(at, at), lost, body)
    twice = counted(run() + [later(x) for x in run()])
    assert len(twice.errors) > 1.9 * len(plain.errors), (len(twice.errors), len(plain.errors))
    assert twice.untimely == 2 * plain.untimely, (twice.untimely, plain.untimely)
    # A ship met again starts its second afresh, however short the meetings.
    short, life = [], run()[:60]
    for n in range(70):
        short += [(t + 20.0 * n, way, at, lost, body) for t, way, at, lost, body in life]
    assert counted(short).untimely == 70 * counted(life).untimely, counted(short).untimely
    # Two viewers sent to at different moments, of a fast ship: still each its own.
    apart = run(apart=0.04, speed=20.0)
    assert {i: v for i, v, _ in vp.judge(counted(apart), counted(apart))}["baseline"] \
        == "same"


def main():
    mended()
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
