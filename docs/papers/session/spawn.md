# Selecting and initializing a ship

The player's game creates the ship; the server decides whether to accept it, and fills its own copy from its data.

*For a player: you can see your ship before the server has accepted it. It counts once others can see it.*

## Claim and scope

Ship creation, identity, starting health and who is told, in OpenBC at `b1a00877`, with the ship data loaded. Without
data the server relays the message and keeps no ship.
Numbers and order checked against ed287389; what has changed since was read at `7fba138b`.

## Vocabulary and state

| Term | Meaning |
|---|---|
| Object number | Identifies a ship. Each seat has its own range. |
| System numbers | Each system of the ship, numbered as the player's game numbers them (the data gives them) |
| Species | The ship type number in the message |
| Server copy | Hull, shields, systems, power and position that hits are settled against |
| Cached create message | What the server sends to later joiners, patched with the ship's present state |

## Control

| Step | Who |
|---|---|
| Choose and create | The player's game, message `0x03` |
| Accept or drop | [`do_game_message`](../../../src/server/server_dispatch.c), create case |
| Fill the copy | [`bc_ship_init`, `bc_ship_place`](../../../src/shared/game/ship_state.c) |
| Forward | Others in game; one still loading gets the ship after its mission settings |
| Name to all | A verify message (`0x1D`) to every player in game, the owner included |

## Order and mechanism

A create message is dropped, and logged, if any of these holds:

- it isn't a ship message with a readable header, or isn't shaped as a stock game shapes it
- it names a number outside the sender's range, or the server's own ship's
- its position isn't a number, or lies absurdly far out
- the sender already has a ship with that number
- the species isn't in the data, or is one no player flies
- its list of systems doesn't fit that class
- it names another seat as owner
- it is a game's own copy of a station of the map (that game is told to delete it)

Then:

1. A player byte naming somebody else is rewritten to the sender's own. A ship in the host's name hangs a stock game.
2. The message is cached.
3. The server copy starts from the class in the data: full hull, shields, systems and batteries, power at 100 percent,
   phaser level medium. Only the place comes from the message. Hull and systems in the message aren't taken over.
4. Unless `--keep-wrecks`: if the seat's last wreck still burns and the new ship appears closer to it than 1.25 times
   the sum of the two radii, the wreck is removed from the other screens first. A wreck whose number a newcomer would
   take is removed earlier, once the newcomer has passed the file checks.
5. The message is forwarded and the ship's number is named to everybody.

A game that lacks a ship asks for it by number (`0x1E`). The server answers only for the number of a ship that exists
now, so a lost ship's number brings nothing back.

The next ship after a death is also created by the player's game. A countdown in
[`main.c`](../../../src/server/main.c) that would respawn from the server is never started by any code at this commit.

### What a later joiner is sent

The cached message with present position, attitude, heading, speed and health
([`bc_send_ship_as_it_is`](../../../src/server/server_send.c)), then torpedoes in flight and holes in hulls
([join](../join.md)). A ship that is warping is sent when it arrives.

## Quantitative contract

- Species with no data loaded: 1 to 45 are passed.
- The cached message is at most 512 bytes. A longer one is forwarded but not kept, so later joiners miss the ship, and
  the log says so.
- Derived example: two ships of radius 3 and 4 units. A wreck is removed if the new ship appears closer than
  (3 + 4) x 1.25 = 8.75 units to it.

## Why

| Behaviour | Kind of reason |
|---|---|
| Server health from data, not the message | Ours: the server settles damage on figures it knows |
| Player byte rewritten | Ours, against a hang seen on stock games and the original |
| Wreck removal | Decision (DIFF-13) |
| Once a ship, no second create | Compatibility: the original doesn't build it again |

## Evidence

| Claim | Evidence |
|---|---|
| Choose, cancel, reselect, spawn nearby | [SPAWN-01](../../validation/pages/checks/SPAWN-01.md), Open |
| Creation seen by owner, server and observer | [SPAWN-02](../../validation/pages/checks/SPAWN-02.md), Open |
| Late joiner: scores, torpedoes, holes | [SPAWN-03](../../validation/pages/checks/SPAWN-03.md), [SPAWN-04](../../validation/pages/checks/SPAWN-04.md), [SPAWN-05](../../validation/pages/checks/SPAWN-05.md), In progress. Held beams, tractors and pulse shots untried. |
| A lost ship's number brings no other ship | [SPAWN-06](../../validation/pages/checks/SPAWN-06.md), In progress, our test only |
| Newcomer in a just-left seat | [SPAWN-08](../../validation/pages/checks/SPAWN-08.md), In progress |
| Ship on a leftover wreck | [SPAWN-09](../../validation/pages/checks/SPAWN-09.md), In progress. Other hulls and delays untried. |
| Per ship type | The `HULL-` checks, for example [HULL-sovereign](../../validation/pages/checks/HULL-sovereign.md) |
| Ours | [`tests/test_ship_init_parity.c`](../../../tests/test_ship_init_parity.c), [`tests/test_late_join.c`](../../../tests/test_late_join.c). Read, not run for this paper. |

## Interactions

- **Invisible newcomer.** A screen that still holds the old wreck ignores a new ship with its number. In SPAWN-08, ours
  kept such a ship and it could hurt others; the original never took it. The seat rest and wreck removal avoid the
  case while seats are free and messages get through.
- **One case remains.** A viewer within 16 messages of 4,096, or 4 KB of 512 KB, unacknowledged can't be told to remove the
  wreck, and then never sees the new ship ([world consistency](../../validation/world-consistency.md)).
- **Changed figures** are caught after spawn, at the first whole position ([files](files.md)).

## Reproduction and limits

Spawn on two games and read both screens and the server's "ship initialized" line. A second computer's view is the
proof of acceptance; your own screen isn't.

## Maintenance

Affected pages: [a friend can't see my ship](../../play/friend-cant-see-my-ship.md). Reopen on a change to the create
case, `bc_ship_init`, the health encoding or the wreck code.
