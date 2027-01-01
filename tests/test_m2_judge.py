"""tools/m2_judge.py tells engines and update fields that match the original's from ones
that do not.
python tests/test_m2_judge.py"""
import json
import math
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import m2_judge as mj                                       # noqa: E402
import update_rates                                         # noqa: E402
import view_packets as vp                                   # noqa: E402

TOPS = (3.0, 6.0, 7.5, 1.5, 3.6, 0.0)       # the six parts' top speeds


def flight(tops=TOPS, turn=20.0, seen=1.0, lost=()):
    """A run of m2engines: steps, the owner's rows and the other's. Each part: 15 s
    ahead, 8 s of turning at `turn` degrees a second, 4 s, 8 s stopping."""
    steps, own, t = [], [], 0.0
    place, heading = [0.0, 0.0, 0.0], 0.0
    for top in tops:
        for what, seconds in (("fly 100", 15), ("turn 0 0 100", 8), ("turn 0 0 0", 4),
                              ("fly 0", 8)):
            steps.append({"what": what, "began": t, "ended": t + seconds})
            for s in range(seconds):
                speed = top * min(1.0, (s + 1) / 5) if what == "fly 100" else \
                    top * max(0.0, 1 - (s + 1) / 5) if what == "fly 0" else top
                if what == "turn 0 0 100":
                    heading += math.radians(turn)
                place[0] += speed * math.cos(heading)
                place[1] += speed * math.sin(heading)
                own.append((t + s + 1.0, speed, tuple(place)))
            t += seconds
    other = [(when, speed * seen, at) for when, speed, at in own]
    # rows lost around 3 s after each 'fly 100'
    own = [r for r in own if not any(
        s["what"] == "fly 100" and abs(r[0] - s["began"] - 3.0) <= 1.0 for s in steps
        if "accel" in lost)]
    return mj.motion_of(steps, own, other)


def verdicts(results):
    return {(part, reading): verdict for part, reading, verdict, _ in results}


def test_the_readings_of_a_part():
    whole = flight()[1]
    assert whole["top"] == 6.0 and whole["other"] == 6.0
    assert abs(whole["accel"] - 3.6) < 0.01 and abs(whole["brake"] - 2.4) < 0.01
    assert abs(whole["turn"] - 20.0) < 0.5
    assert flight()[5]["turn"] == mj.STILL      # seen not to move


def test_like_the_original_is_the_same():
    found = verdicts(mj.judge_motion([flight()] * 3, [flight()] * 3))
    assert set(found.values()) == {"same"}


def test_a_faster_ship_differs_and_a_slow_start_asks_for_more():
    faster = (3.0, 7.0, 7.5, 1.5, 3.6, 0.0)
    found = verdicts(mj.judge_motion([flight()] * 3, [flight(faster)] * 3))
    assert found["whole", "top"] == "different"
    assert found["whole", "accel"] == "more flights"
    assert found["tractor on it", "top"] == "same"


def test_a_slower_turn_and_another_screen_that_sees_less():
    found = verdicts(mj.judge_motion([flight()] * 3, [flight(turn=17.0, seen=0.9)] * 3))
    assert found["whole", "turn"] == "different"
    assert found["whole", "other"] == "different"


def test_a_part_the_original_does_not_tell_apart():
    alike = (3.0, 6.0, 6.0, 1.5, 3.6, 0.0)
    found = verdicts(mj.judge_motion([flight(alike)] * 3, [flight(alike)] * 3))
    assert found["asked 125%", "cause"] == "shows nothing"
    assert ("asked 25%", "cause") not in found


def test_a_reading_nobody_has_is_not_the_same():
    found = verdicts(mj.judge_motion([flight(lost=("accel",))] * 3,
                                     [flight(lost=("accel",))] * 3))
    assert found["whole", "accel"] == "not told"
    assert found["disabled at 10%", "accel"] == "not told"
    assert found["disabled at 10%", "turn"] == "same"      # a ship seen not to move


def test_a_flight_that_missed_a_step_does_not_count():
    scene = {"s": [{"version": 1, "steps": [{"do": "fly 100", "answer": "done"},
                                            {"do": "cloak 1", "answer": "done"}]}]}
    good = [{"what": "fly 100", "answer": "done"}, {"what": "cloak 1", "answer": "done"}]
    with tempfile.TemporaryDirectory() as folder:
        def why(steps, crashed=0):
            for name, what in (("run.json", {"scene": "s 1 abc", "games crashed": crashed}),
                               ("steps.json", steps)):
                with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                    json.dump(what, f)
            return mj.why_invalid(folder, scene)

        assert why(good) is None
        assert "not 'done'" in why([good[0], {"what": "cloak 1", "answer": "no answer"}])
        assert "1 steps flown of 2" in why(good[:1])
        assert "crashed" in why(good, crashed=1)
        assert mj.main(["motion", "--stock", folder, "--ours", folder]) == 2


def test_the_rule_for_new_flights():
    whole = flight()[1]
    assert abs(whole["accel_rate"] - 1.2) < 0.01 and abs(whole["brake_rate"] - 1.2) < 0.01
    assert whole["ratio"] == 1.0 and flight()[5]["ratio"] == mj.STILL
    same = verdicts(mj.judge_motion([flight()] * 3, [flight()] * 3, new=True))
    assert set(same.values()) == {"same"} and ("whole", "accel") not in same
    # the original's other screen lags too: ours like it is the same
    low = verdicts(mj.judge_motion([flight(seen=0.8)] * 3, [flight(seen=0.8)] * 3, new=True))
    assert low["whole", "other"] == "same"
    # one run of ours off does not move the median; two do
    slow = (3.0, 4.0, 7.5, 1.5, 3.6, 0.0)
    one = mj.judge_motion([flight()] * 3, [flight(), flight(), flight(slow)], new=True)
    two = mj.judge_motion([flight()] * 3, [flight(), flight(slow), flight(slow)], new=True)
    assert verdicts(one)["whole", "accel_rate"] == "same"
    assert verdicts(two)["whole", "accel_rate"] == "different"


def test_a_ramp_the_watch_cuts_is_followed():
    rows = [(float(t), min(6.0, 1.0 * t), (0.0, 0.0, 0.0)) for t in range(12)]
    rows[5] = (5.0, 4.0, rows[5][2])            # slower after the watch has ended
    step = {"began": 0.0, "ended": 3.0}
    assert abs(mj.rate(rows, step, 6.0) - 0.75) < 0.01
    # the next 'fly' order ends the ramp
    assert abs(mj.rate(rows, step, 6.0, [{"what": "fly 0", "began": 4.0}]) - 1.0) < 0.01


def update(ship, flags, extra=b""):
    body = bytes([update_rates.UPDATE]) + struct.pack("<IfB", ship, 1.0, flags)
    if flags & vp.WHOLE:
        body += struct.pack("<3fB", 1.0, 2.0, 3.0, 0x20)
    body += bytes(3 * bool(flags & vp.FORWARD) + 2 * bool(flags & vp.SPEED))
    return body + bytes(2 * bool(flags & (vp.SYSTEMS | vp.WEAPONS))) + extra


def message(way, viewer, body):
    return (1.0, way, viewer, False, body)


def run(told_other=vp.FORWARD | vp.SPEED):
    one, two = "127.0.0.1", "127.0.0.2"
    return mj.field_kinds([
        message("C>S", one, update(7, vp.WHOLE | vp.FORWARD | vp.WEAPONS)),
        message("C>S", two, update(9, vp.SPEED)),
        message("S>C", one, update(7, vp.SYSTEMS)),
        message("S>C", two, update(7, told_other))])


def test_field_kinds_go_by_direction():
    kinds, bad = run()
    assert bad == 0
    assert kinds["owner to server"] == {"place", "forward", "speed", "weapons"}
    assert kinds["server to owner"] == {"systems"}
    assert kinds["server to other"] == {"forward", "speed"}


def test_a_kind_only_one_server_sends_differs():
    same = {d: v for d, v, _ in mj.judge_kinds([run()] * 3, [run()] * 3)}
    assert set(same.values()) == {"same"}
    other = {d: v for d, v, _ in mj.judge_kinds([run()] * 3, [run(vp.FORWARD)] * 3)}
    assert other["server to other"] == "different"
    assert other["server to owner"] == "same"


if __name__ == "__main__":
    tests = [(n, f) for n, f in list(globals().items()) if n.startswith("test_")]
    for name, test in tests:
        test()
        print(f"  {name}... ok")
    print(f"{len(tests)}/{len(tests)} passed")
