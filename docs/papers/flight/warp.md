# Warp intent, relay and outcome

The server passes a warp notice on to the other players and does nothing else with it.

*For a player: others see your warp on our server. The server still keeps no warp state of its own.*

## Claim and scope

The start-warp message (`0x10`) in OpenBC at `b1a00877`. Numbers and order checked against ed287389. Very little is known; this paper says what the code does and
what to try.

## Vocabulary and state

| Item | Meaning |
|---|---|
| Notice | Message `0x10`, with a destination name and four numbers ([event format](../../wire-formats/event-forward-wire-format.md)) |
| Star system of a ship | Read from the message that created it |
| Server warp state | None |

## Control

| Stage | Who |
|---|---|
| Intent | The owner's game. Whether the drive works is for that game's helm. |
| Check | The message must be shaped as a stock game's and name the sender's own number |
| Relay | Reliably to the other players in game ([`do_game_message`](../../../src/server/server_dispatch.c)) |
| Movement | The owner's position reports, as for any flight ([movement](movement.md)) |
| Visible completion | Each game |

## Order and mechanism

The message is relayed. The server's copy of the ship isn't changed, and the drive's condition isn't consulted.

Inference from the code, not tried: the server reads a ship's star system from the cached create message and nothing
updates it. A ship that changed system would still be counted in the old one for updates, contact and torpedo reports
([replication](replication.md)). A large jump in the owner's reports would be followed by the copy over about a second.

## Quantitative contract

None.

## Why

The code comment says the original's host passes it on without looking at the drive. No reason for the lack of a server
model is recorded.

## Evidence

| Claim | Evidence |
|---|---|
| Never appeared in any recording of either server | [TX-0x10](../../validation/pages/checks/TX-0x10.md), [RX-START_WARP](../../validation/pages/checks/RX-START_WARP.md), In progress |
| Arrival report after warp | [RX-VERIFY_EXITED_WARP](../../validation/pages/checks/RX-VERIFY_EXITED_WARP.md), In progress, never recorded |
| Whether in-system warp is reachable, cancelled by damage or tow | [MOTION-08](../../validation/pages/checks/MOTION-08.md), Open |
| Warp within the map, a late join during it, fire on the warping ship | [MOTION-09](../../validation/pages/checks/MOTION-09.md), In progress: lab runs, not yet judged pairs |

MOTION-09 records warps set up through Set Course in multiplayer games: others saw them on both servers, and a player
joining during one saw the ship out of place on the original and not on ours. Whether message `0x10` was sent in those
runs isn't recorded there.

## Interactions

Untried with a tractor hold, cloak, damage, a late join and a held torpedo target. A torpedo records the shooter's star
system at launch.

## Reproduction and limits

Next experiment: run a mission that gives the warp button a destination, on the original with stock games, record the
messages, then repeat on ours. Only then can notice, movement and completion be told apart.

## Maintenance

Reopen when a warp message is first recorded, or the server starts to track a ship's star system from anything but its
create message.
