# Warp intent, relay and outcome

The server passes a warp notice on to the other players and keeps track of which place of the map the ship is in.

*For a player: others see your warp on our server. While you are on the way your ship can't be destroyed.*

## Claim and scope

The start-warp message (`0x10`) and the server's warp state in OpenBC at `b1a00877`; what has changed since was read at
`51ad2cdd`. Numbers and order checked against ed287389.

## Vocabulary and state

| Item | Meaning |
|---|---|
| Notice | Message `0x10`, with a destination name and four numbers ([event format](../../wire-formats/event-forward-wire-format.md)) |
| Star system of a ship | Named by the ship's place ([`bc_star_system_of`](../../../src/server/server_updates.c)); by the message that created it where the server has no such place |
| Server warp state | The ship's place, where it is bound and the time left ([`bc_ship_warp`](../../../src/shared/game/ship_state.c)); needs a loaded map |

## Control

| Stage | Who |
|---|---|
| Intent | The owner's game. Whether the drive works is for that game's helm. |
| Check | The message must be shaped as a stock game's and name the sender's own number |
| Relay | Reliably to the other players in game ([`do_game_message`](../../../src/server/server_dispatch.c)) |
| Fire orders | Not passed on from or at a ship in warp, unless the host turns the guard off ([DIFF-47](../../validation/deliberate-differences.md)) |
| Movement | The owner's position reports ([movement](movement.md)); just after arrival the server flies the ship in |
| Visible completion | Each game |

## Order and mechanism

The message is relayed, and the drive's condition isn't consulted. The server's copy is in no place for the warp time
and about 3.5 s more: no beam, tractor or collision of the server's reaches it, torpedoes and pulse shots only in the
first 1.2 s (below), and others get no updates about it. What is firing from or at it is told to stop, which protects stock games from a fault of the original. On arrival it
is in the named place and every game is told (`0x1F`). A player who joins meanwhile is given the ship once it is out. A
new round waits until nobody has been in warp for a while ([DIFF-28](../../validation/deliberate-differences.md)). A game
that stops reporting a usable position is told, and its ship replaced 20 s later
([`server_dispatch.c`](../../../src/server/server_dispatch.c)).

From about 1 s into the warp until the arrival is over, the ship can't be destroyed, as on the original: whatever damage
still counts stops at a hundredth of the hull and of each critical system
([`bc_combat_check_lost`](../../../src/shared/game/combat.c)).

A ship that starts a warp to another place can still be hit by torpedoes and pulse shots for 1.2 s, where it stood: as
on the original, which has not yet carried it off. We don't fly the path it then takes, so a shot that chases it longer
may hit on the original and not on ours; in paired flights the original's latest hit came at 2.0 s
([the flights](../../validation/warp-reachable.md), [DIFF-49](../../validation/deliberate-differences.md)). Beams don't
reach it ([DIFF-47](../../validation/deliberate-differences.md)).

A warp doesn't rewrite the message that created the ship, so updates, bounces, wrecks and the torpedoes told to a late
joiner read the star system from the place the server now has the ship in. Without data for the map the server tracks no
warp, and the creating message's name still stands. Inference from the code, not tried: there, a ship created in one
region and another that warped there might not be told of each other ([replication](replication.md)).

## Quantitative contract

The way lasts the message's warp time plus 3.55 s, a figure the code gives as measured on a stock server. The arrival takes
2 s more. The 1 s before the ship can't be destroyed is read from the original's warp script and timings, not measured.

## Why

The code comment says the original's host passes it on without looking at the drive. The times and the fly-in follow what
the code records of the original.

## Evidence

| Claim | Evidence |
|---|---|
| After a warp, a ship made in the destination and the one that arrived get updates about each other | A test ([`test_late_join.c`](../../../tests/test_late_join.c)); flown as the scenes `captainback` and `warpedstay` ([`scenes.json`](../../validation/scenes.json)) on our server only, nothing graded |
| A player's warp reaches the other player alike, and the ship arrives in the other place | [TX-0x10](../../validation/pages/checks/TX-0x10.md), [RX-START_WARP](../../validation/pages/checks/RX-START_WARP.md): messages of both servers compared on 31 December 2026; to be shown again on the current build |
| A ship in warp is not destroyed | The original's code and recordings of it; ours by tests ([`test_late_join.c`](../../../tests/test_late_join.c)). No paired games |
| Arrival report after warp | [RX-VERIFY_EXITED_WARP](../../validation/pages/checks/RX-VERIFY_EXITED_WARP.md), In progress, never recorded |
| In-system warp ends where the original's does; damage or tow untried | [MOTION-08](../../validation/pages/checks/MOTION-08.md), In progress |
| Warp within the map, a late join during it, fire on the warping ship | [MOTION-09](../../validation/pages/checks/MOTION-09.md), In progress: paired games, not complete |

MOTION-09 records warps set up through Set Course in multiplayer games: others saw them on both servers, and a player
joining during one saw the ship out of place on the original and not on ours. It also records where ours differs from the
original on purpose.

## Interactions

A tractor hold and a beam end when their target warps away. A torpedo records the shooter's star system and place at
launch. MOTION-09 covers fire, late joins and torpedoes; cloak isn't tried there.

## Reproduction and limits

Next experiment: fly the departure path, and compare the shots that chase a ship longer than 1.2 s.

## Maintenance

Reopen on a change to the warp or place handling, or when these checks are shown again.
