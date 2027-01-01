# Warp intent, relay and outcome

The server passes a warp notice on to the other players and keeps track of which place of the map the ship is in.

*For a player: others see your warp on our server. While you are on the way nothing can reach you there.*

## Claim and scope

The start-warp message (`0x10`) in OpenBC at `b1a00877`; what has changed since was read at `c64fb007`, and how a ship's star system is read at `c24bc48a`. Numbers and
order checked against ed287389. Very little is known; this paper says what the code does and what to try.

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
| Movement | The owner's position reports ([movement](movement.md)); just after arrival the server flies the ship in |
| Visible completion | Each game |

## Order and mechanism

The message is relayed, and the drive's condition isn't consulted. The server's copy is in no place for the warp time
and about 3.5 s more: no shot, beam, tractor or collision reaches it, and others get no updates about it. On arrival it is
in the named place, every game is told (`0x1F`), and for 2 s the ship can't be destroyed. A player who joins meanwhile
is given the ship once it is out. A new round waits until nobody is in warp. A game that stops reporting a usable
position is told, and its ship replaced 20 s later ([`server_dispatch.c`](../../../src/server/server_dispatch.c)).

A warp doesn't rewrite the message that created the ship, so updates, bounces, wrecks and the torpedoes told to a late
joiner read the star system from the place the server now has the ship in. Without data for the map the server tracks no
warp, and the creating message's name still stands. Inference from the code, not tried: there, a ship created in one
region and another that warped there might not be told of each other ([replication](replication.md)).

## Quantitative contract

The way lasts the message's warp time plus 3.55 s, a figure the code gives as measured on a stock server.

## Why

The code comment says the original's host passes it on without looking at the drive. The times and the fly-in follow what
the code records of the original.

## Evidence

| Claim | Evidence |
|---|---|
| After a warp, a ship made in the destination and the one that arrived get updates about each other | A test ([`test_late_join.c`](../../../tests/test_late_join.c)); flown as the scenes `captainback` and `warpedstay` ([`scenes.json`](../../validation/scenes.json)) on our server only, nothing graded |
| In none of the recordings audited on 2026-12-28, of stock missions | [TX-0x10](../../validation/pages/checks/TX-0x10.md), [RX-START_WARP](../../validation/pages/checks/RX-START_WARP.md), In progress |
| Arrival report after warp | [RX-VERIFY_EXITED_WARP](../../validation/pages/checks/RX-VERIFY_EXITED_WARP.md), In progress, never recorded |
| In-system warp ends where the original's does; damage or tow untried | [MOTION-08](../../validation/pages/checks/MOTION-08.md), In progress |
| Warp within the map, a late join during it, fire on the warping ship | [MOTION-09](../../validation/pages/checks/MOTION-09.md), In progress: paired games, not complete |

MOTION-09 records warps set up through Set Course in multiplayer games: others saw them on both servers, and a player
joining during one saw the ship out of place on the original and not on ours. Whether message `0x10` was sent in those
runs isn't recorded there. It also records where ours differs from the original on purpose.

## Interactions

A tractor hold and a beam end when their target warps away. A torpedo records the shooter's star system and place at
launch. MOTION-09 covers fire, late joins and torpedoes; cloak, and damage during the trip, aren't tried there.

## Reproduction and limits

Next experiment: record the messages of a warp set through Set Course on both servers, so that notice, movement and
completion can be told apart.

## Maintenance

Reopen when a warp message is first recorded on these check pages, or on a change to the warp or place handling.
