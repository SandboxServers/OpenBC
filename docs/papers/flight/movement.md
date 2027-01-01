# Owner reports and server motion

Your game says where your ship is, and the server flies its own copy towards that report; shots and other players use
the copy.

*For a player: you fly your ship on your own screen. What others see and what gets hit can trail it a little, most in
a turn.*

## Claim and scope

Position, heading and speed from owner report to server copy, in OpenBC at `b1a00877`; what has changed since was read at `c64fb007`, with ship data loaded. Numbers and order checked against ed287389. What
each viewer is then sent is in [replication](replication.md). Contacts are in [collisions](../combat/collisions.md).

## Vocabulary and state

| Field | Unit and frame | Written by |
|---|---|---|
| Told position, heading, up, speed | World coordinates in game units; speed in units per second | Owner's updates (`0x1C`), then carried forward between them |
| Copy position, velocity, spin, axes | Same | [`bc_ship_follow_tick`](../../../src/shared/game/movement.c) |
| Position reference | Last whole position, from which offsets count | Whole updates |
| Field times | The update's own game time, one per field | Each accepted field |

## Control

| Decision | Who |
|---|---|
| Steer and throttle | The player's game |
| Accept a report | [`handle_state_update_input`](../../../src/server/server_dispatch.c) |
| Move the copy | The server tick, every 33 ms |
| Limit it | Class figures and engine power ([`bc_ship_engine_power`](../../../src/shared/game/ship_power.c)) |

## Order and mechanism

A report is dropped whole if it names another object number than the sender's ship, or holds a value that isn't a
number. A wrong ship figure checksum throws the player out ([files](../session/files.md)). Just out of a warp the server flies the ship in
itself for a while, and a game that has lost its ship's position is told and in the end given a new ship
([warp](warp.md)). Each field is taken only if
it's newer than the last one taken, so a late packet can't undo a newer one. If a whole position hasn't come for over
about a second, the offsets that follow start from where the ship was last told to be.

Each step of at most 0.05 s then:

1. carries the told position along the told heading at the told speed
2. accelerates the copy towards the told speed, limited by the class's acceleration and top speed, both scaled by engine
   power. A living ship with no engine power slows at 0.1 units per second squared.
3. pulls the copy by the whole remaining gap times the step, so a second's worth of steps closes most of it. A gap under
   0.5 units isn't pulled unless the ship has stopped.
4. above a speed of 0.5, turns the copy towards the point five seconds ahead of the told position, limited by angular
   acceleration. Slower, it takes the told attitude at once.

A burning wreck follows the same way with no engines.

The server doesn't test a report for plausibility. A jump in the told position is followed.

## Quantitative contract

Derived, for a copy at rest 10 units from a told position that is at rest, at 30 ticks a second: each tick leaves 29/30
of the gap, so after one second about 10 x (29/30)^30 = 3.6 units remain. Not a measured figure.

Class figures come from the data, for example the Sovereign's top speed 7.5 and acceleration 1.6 in
[`ship.json`](../../../data/vanilla-1.1/ships/sovereign/ship.json).

## Why

| Behaviour | Kind of reason |
|---|---|
| The follow steps | Compatibility: written to do what the original's follower does ([world consistency](../../validation/world-consistency.md)) |
| Offsets from the last whole position | Compatibility: adding them up would run the ship ahead |
| Newer-field rule | Tradeoff for reordered packets |
| No plausibility test | Unknown whether intended. It means a follower isn't proof the movement was legal. |

## Evidence

| Claim | Evidence |
|---|---|
| Speeding up, stopping, reversing alike | [MOTION-01](../../validation/pages/checks/MOTION-01.md), In progress. Emergency stop untried. |
| Turning alike; roll and bank not measured | [MOTION-02](../../validation/pages/checks/MOTION-02.md), In progress |
| Damaged, starved or boosted engines | [MOTION-03](../../validation/pages/checks/MOTION-03.md), Open |
| Distance between owner and others' view alike | [MOTION-04](../../validation/pages/checks/MOTION-04.md), Matched, to renew |
| Reordered samples | [MOTION-05](../../validation/pages/checks/MOTION-05.md), [MOTION-06](../../validation/pages/checks/MOTION-06.md), In progress, our tests only |
| Thrust, collision and tractor together | [MOTION-07](../../validation/pages/checks/MOTION-07.md), In progress |
| Ours | [`tests/test_world_convergence.c`](../../../tests/test_world_convergence.c). Read, not run for this paper. |

The MOTION-04 medians, in units, were 1.40 (original) and 1.25 (ours) for the told position in a turn. They hold for
those runs, not as a bound.

## Interactions

- A tractor beam changes the copy's velocity ([tractors](tractors.md)).
- With collisions on, the server pushes overlapping copies apart.
- A silent owner's ship flies on at its last speed until removed ([disconnect](../session/disconnect.md)).
- Hits are settled against the copy, so a lagging line moves where shots land.

## Reproduction and limits

The lab's `motion_gap.py` and `turn_hits.py` read recordings of the owner and observer. Without the lab, fly a circle
while a second player watches and note the offset; it's an impression, not a measurement. Untried: teleporting reports,
very high latency. Warp is in [warp](warp.md).

## Maintenance

Affected pages: [flight, weapons and damage](../../how-it-works/flight-weapons-and-damage.md). Reopen on a change to
`movement.c`, the input handler, the tick length or the class figures.
