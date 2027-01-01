# Tractor capture and release

A tractor beam first takes the target's speed off it, and only then draws it in.

*For a player: a beam needs range, arc, battery and a clear line. It slows a moving ship before it drags it.*

## Claim and scope

The server's tractor model in OpenBC at `b1a00877`; what has changed since was read at `c64fb007`, with ship data. Numbers and order checked against ed287389. Each game also simulates the beam for itself; this
paper is about the server's copy.

## Vocabulary and state

| State | Meaning | Reset |
|---|---|---|
| Held target and aim point | What the owner's fire message named | Stop message, loss of the system, target gone, cloaked or in another place (a warp), holder gone |
| Active projector | Which emitter is on it now, or none | Each step |

A hold can last while no projector reaches: the beam is off, the hold isn't ended.

## Control

| Step | Who |
|---|---|
| Ask | The owner's game, a fire message naming the tractor system |
| Relay | The server, to the other players, whatever it decides itself |
| Hold, pull | [`bc_tractor_hold_step`](../../../src/server/server_dispatch.c), [`bc_tractor_tick`](../../../src/shared/game/tractor.c) |
| End for everybody | The server, only when the holder's system stops working |

## Order and mechanism

The system works if it's switched on, its own condition is at or above the disabled level and at least one projector's
is. Each tick, if the holder isn't cloaked and its sensors see, the projectors are tried in turn from the last one. A
projector bears if:

- its own condition times the system's is at or above its disabled level
- the main battery holds at least 5 percent to start, 1 percent to keep
- the aim point is within the smaller of 500 x its charge maximum and its range figure
- the point lies in front and inside its arcs
- no other ship, planet or rock is in the way

The first that bears does the pull.

## Quantitative contract

Strength is the projector's figure x its condition x the system's condition x the average condition of the impulse
engines.

Each tick the force times the tick length is an impulse. If the target's momentum (speed x mass) is larger, speed and
spin shrink in proportion. Otherwise the rest moves the target towards a point 10 units out from the projector, at most
3 units a second.

Derived with the data's figures: a Sovereign's projector has figure 80 and range 114, and a Sovereign's mass is 100. At
full condition a resting Sovereign target gets about 80 / 100 = 0.8 units a second. A target moving at 3 units a second
has momentum 300, so it takes about 300 / 80 = 3.75 s to stop, ignoring its own engines.

The mass and range are in
[`ship.json`](../../../data/vanilla-1.1/ships/sovereign/ship.json) and
[`subsystems.json`](../../../data/vanilla-1.1/ships/sovereign/subsystems.json).

## Why

| Behaviour | Kind of reason |
|---|---|
| Momentum first, step stored as velocity | Compatibility: the code says it's done as the original does |
| Only the main battery counts for the limits, though the beam draws on both | Compatibility, stated in the code |
| Engine average in strength | Code comment: the engines' own system can't be hit |

## Evidence

| Claim | Evidence |
|---|---|
| No target, arc edges, range, blocked line | [TRACT-01](../../validation/pages/checks/TRACT-01.md), In progress |
| Same pull on a resting and a fleeing ship | [TRACT-02](../../validation/pages/checks/TRACT-02.md), In progress. The client tells of the beam only by chance, on both servers. |
| Towing while turning, shortest and longest range, pushing against thrust | [TRACT-03](../../validation/pages/checks/TRACT-03.md), [TRACT-04](../../validation/pages/checks/TRACT-04.md), In progress; [TRACT-05](../../validation/pages/checks/TRACT-05.md), Prefinal: out of reach for a stock player |
| Docking; third ship and two tractors; switch off, cloak or kill while attached | [TRACT-06](../../validation/pages/checks/TRACT-06.md), Prefinal; [TRACT-07](../../validation/pages/checks/TRACT-07.md), [TRACT-08](../../validation/pages/checks/TRACT-08.md), In progress |
| Battery limits decided by each game | [TRACT-09](../../validation/pages/checks/TRACT-09.md), In progress |
| Ours | [`tests/test_tractor.c`](../../../tests/test_tractor.c): drawn in, slowed first, arcs, battery, cloak, ship in between. Read, not run for this paper. |

## Interactions

- The target's own movement reports and follower work against the pull ([movement](movement.md)).
- The beam draws power ([power](../engineering/power.md)) and repairs act on the same projectors
  ([repair](../engineering/repair.md)).
- A target that cloaks or warps away is forgotten: the hold doesn't come back.
- Two beams on one target: each is applied in turn. Not tried.

## Reproduction and limits

Next experiment: two stock games, tractor a resting and then a moving ship of another class on both servers, and compare
the pull. Where a client's copy and the server's copy of a towed ship differ isn't measured.

## Maintenance

Reopen on a change to `tractor.c`, the hold step or the projector data. Affected pages:
[tractor beam system](../../game-systems/tractor-beam-system.md).
