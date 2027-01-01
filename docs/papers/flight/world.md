# World placement and hazards

The server knows the planets, suns, rocks and nebulae of the chosen map and applies the ones no player's game reports.

*For a player: flying into a planet or sun destroys your ship and scores nobody. Some suns and nebulae burn you.*

## Claim and scope

The map's effects in the server, OpenBC at `3d4c0b7f`; what has changed since was read at `c64fb007`. Numbers and order checked against ed287389. Ramming rocks and ships is in
[collisions](../combat/collisions.md). The defended starbase is in [station](../matches/station.md).

## Vocabulary and state

| Object | Fields used |
|---|---|
| Body: planet, sun or asteroid | Position, radius, extent (a wider glow; radius if not given), atmosphere depth, shield and hull damage |
| Nebula | A set of spheres, shield and hull damage, and what a way through it counts to sensors |

## Control

| Decision | Who |
|---|---|
| Load | [`bc_world_load`](../../../src/shared/game/world.c) from `maps/system-<n>.json`, `<n>` from `--system`, with `system-<n>-1.json` and on for further places; `--all-maps`, `--all-systems` and `--stations` add more |
| Touch and burn | [`bc_world_step`](../../../src/server/server_dispatch.c), each tick for each living player ship |
| Block shots and lines | [`bc_world_stops`, `bc_world_hides`](../../../src/shared/game/world.c) |
| Report a rock hit | The player's game |

A body or nebula acts only on ships and shots in its own place of the map. A missing map file leaves an empty world; a
damaged one stops the server. The starbase isn't subject to the step.

## Order and mechanism

1. If the ship's centre is within a planet's or sun's radius plus the ship's radius, it's destroyed. Nobody is credited,
   and the collision setting doesn't matter. Asteroids are skipped. A ship just out of a warp is spared for a short while,
   longer with `--all-maps`, when bodies burn its shields only.
2. Otherwise each burning source applies: an atmosphere, or a nebula the ship is in. Shields burn before the hull.
3. Damage is announced as system events.

For shots:

- a torpedo ends on a planet's or sun's extent, or on a rock
- a held beam is stopped by a rock between shooter and hit point
- a server bank is held back if the line to the aim crosses a planet's or sun's extent
- a tractor line is broken by any of these

The server doesn't test where a ship is created. One created inside a planet dies at the next tick (inferred from the
order above). The starbase's starting place is a random walk out until it's more than 381 units from the middle, as the
original's script does.

## Quantitative contract

An atmosphere burns a ship moving faster than 0.5 units a second. The share is (1 - height / depth), times
speed / 7.5 below 7.5.

Derived: halfway down (0.5) at speed 3.75 (0.5) gives a quarter of the source's damage rate.

## Why

| Behaviour | Kind of reason |
|---|---|
| Rocks left to the game | Compatibility: a stock game reports what it does to a rock |
| Nobody scores a planet death | Compatibility |
| Starbase place | Copies the original's drawing, including its bias |

## Evidence

| Claim | Evidence |
|---|---|
| Per map: two players join, chat and die alike | [MAP-Multi1](../../validation/pages/checks/MAP-Multi1.md) and the other `MAP-` checks, In progress |
| Asteroid field, spawn at the edge, join midway | [CONTACT-07](../../validation/pages/checks/CONTACT-07.md), Open |
| Map hazards with shields down, cloaked, damaged | [CONTACT-08](../../validation/pages/checks/CONTACT-08.md), Open |
| Ramming the starbase | [CONTACT-09](../../validation/pages/checks/CONTACT-09.md), Open |
| Shots blocked by fixed asteroids | [CONTACT-11](../../validation/pages/checks/CONTACT-11.md), Open |
| Nebula sight | [SENSE-03](../../validation/pages/checks/SENSE-03.md), In progress |
| Ours | [`tests/test_world.c`](../../../tests/test_world.c): burning, touching, blocking, "no ship dies where it starts". Read, not run for this paper. |

Where the atmosphere and nebula figures came from, and whether they match the original's damage, isn't shown by a
paired run read here.

## Interactions

- A planet burn and weapon damage both count against the same shields.
- A nebula bends the distance sensors measure through it, for stock games and for the server's own tests ([sensors](sensors.md)).
- A server without ship data runs none of this.

## Reproduction and limits

Start with `--system <n>` and read the "Map" line, which gives the numbers of bodies and nebulae. Fly into a sun with a
second player watching. Next experiment: time a burn at a known height and speed on both servers. Safe placement of
players' ships isn't something the server does.

## Maintenance

Reopen on a change to `world.c`, the map data or the world step. Affected pages:
[game modes and scoring](../../reference/game-modes-and-scoring.md#star-systems).
