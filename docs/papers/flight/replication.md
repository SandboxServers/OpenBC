# Who sees which update

Each viewer gets its own stream about each ship, slower for ships further away.

*For a player: a ship far off is updated once a second, a near one about ten times. Losing a packet is put right by the
next full one.*

## Claim and scope

The server's state updates (`0x1C`) in OpenBC at `b1a00877`; what has changed since was read at `c64fb007`. Numbers and order checked against ed287389. Events such as fire and death are sent separately and
reliably, and aren't covered here.

## Vocabulary and state

| Term | Meaning |
|---|---|
| Viewer record | What this viewer was last told about this ship, per field ([`viewer_update.c`](../../../src/shared/game/viewer_update.c)) |
| Base interval | 0.1 s, or 0.125 s for a viewer on a modem when more than 4 play |
| Distance | Between the viewer's ship and the server's copy of the other |
| Health window | A rotating slice of the ship's systems in one update |

## Control

| Decision | Component |
|---|---|
| Who gets anything | [`bc_updates_tick`](../../../src/server/server_updates.c): only viewers with a ship in space |
| Whether it's due | [`bc_viewer_due`](../../../src/shared/game/viewer_update.c) |
| What it holds | [`bc_viewer_build_update`](../../../src/shared/game/viewer_update.c), [`bc_ship_write_health`](../../../src/shared/game/ship_power.c) |

## Order and mechanism

A viewer is told about ships in the same star system and the same place of the map only; a ship on the way in a warp
is in no place, and after two ships have been apart all is said afresh. About its own ship it gets health alone, at the base
interval. About others it gets:

- position offset, heading, up and speed, each only if its packed value changed
- the cloak bit, for classes that can cloak, when it changed
- a health window

Everything is said again after more than a second, and a whole position is sent after more than a second. Updates are
unreliable and never resent. The others' power settings come with health; the owner's don't, since the owner's game has
them.

A wreck of a player who has left is still sent to those who had the ship.

## Quantitative contract

| Distance in units | Interval | Updates a second (0.1 s base) |
|---|---|---|
| Under 170 | base | 10 |
| 170 to under 228 | 2 x base | 5 |
| 228 to under 343 | 5 x base | 2 |
| 343 and beyond | 1 s | 1 |

The health window starts where the last one stopped and writes whole systems until it has used at least 10 bytes, or
has gone once around.

Derived: a ship 300 units away with a base of 0.125 s is due every 0.625 s.

The measured medians between updates, over games of both servers, were 99, 200, 499 and 996 ms on the original and 94,
201, 498 and 990 ms on ours for the four bands ([VIEW-01](../../validation/pages/checks/VIEW-01.md)). The exact edges
weren't tested.

## Why

| Behaviour | Kind of reason |
|---|---|
| Distances and rates | Compatibility with the original's host |
| No full rate for the viewer's target | Compatibility: the original's host never learns it, and in a recorded battle such ships came as rarely as others |
| Repeating instead of resending | Tradeoff in the original's protocol; a stale value is replaced, not queued |
| Original's rates for a host on a modem | Not implemented; ours has no such setting |

## Evidence

| Claim | Evidence |
|---|---|
| Rates by distance | [VIEW-01](../../validation/pages/checks/VIEW-01.md), In progress |
| Own and other ships alike; no ship and chosen target uncompared | [VIEW-02](../../validation/pages/checks/VIEW-02.md), In progress |
| Modem rate | [VIEW-03](../../validation/pages/checks/VIEW-03.md), In progress, not measured against the original |
| Distant path looks the same | [VIEW-04](../../validation/pages/checks/VIEW-04.md), In progress. Wire content unchecked. |
| Late joiner sees damage and cloak | [VIEW-05](../../validation/pages/checks/VIEW-05.md), In progress |
| Burst loss recovers | [VIEW-06](../../validation/pages/checks/VIEW-06.md), In progress |
| Owner's own prediction against simultaneous damage | [VIEW-07](../../validation/pages/checks/VIEW-07.md), Open |
| Ours | [`tests/test_viewer_rates.c`](../../../tests/test_viewer_rates.c). Read, not run for this paper. |

In one close fight the original sent offsets and speed with more of its updates than ours does; watchers' copies were
no worse ([world consistency](../../validation/world-consistency.md)).

## Interactions

- A viewer without a ship is told nothing. A joiner gets a one-time copy of each ship ([spawn](../session/spawn.md)).
- A dropped cloak or health value returns within the cycle, so two screens can disagree briefly.
- Late server ticks delay updates but don't postpone later ones.

## Reproduction and limits

Record with the server's `--record` or the lab's tap and take the median gap per distance band. Three observers at
different distances haven't been compared together. How old the oldest part of the health cycle gets is unmeasured.

## Maintenance

Reopen on a change to `viewer_update.c`, `server_updates.c` or the health encoding. Affected pages:
[who decides what](../../how-it-works/who-decides-what.md),
[state update format](../../wire-formats/README.md).
