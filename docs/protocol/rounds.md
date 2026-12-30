# Chat, scoring and match control

The server sends the match's rules and scores, passes chat on, and decides when a round ends and starts again.

Code: [`server_dispatch.c`](../../src/server/server_dispatch.c),
[builders](../../src/shared/protocol/game_builders.c).

## Chat

```text
[2C or 2D][sender's player number:i32][length:u16][text]
```

For example `2C 02 00 00 00 05 00 68 65 6C 6C 6F` is "hello" from player 2. A client sends chat to the server only.
The message must be exactly that long. A wrong sender number is corrected. Chat (`0x2C`) goes to everyone in game,
the sender included. Team chat (`0x2D`) goes to players who have a ship on the sender's side, the sender included;
without teams, or when the sender has no ship, to everyone who has one. The server also sends chat itself, as player
number 1, for the friendly-fire warning.

## Teams

```text
[41][player number:i32][team:u8, 0 or 1]
```

A client may choose only for itself. The server sends it on to everyone, the sender included.

## Match settings

The answer to "ready":

```text
[35][player limit:u8][system:u8][minutes:u8, 255 none]
  if minutes is not 255: [end time:i32, game seconds]
[limit:u8, 255 none]
```

The player limit byte is 8, or the number of player seats where the server takes more than 8. The limit counts kills, or tens of thousands of
points when the score limit is on.

## Scores

| Message | Layout |
|---|---|
| `0x37` score | `[37][player:i32][kills:i32][deaths:i32][score:i32]` |
| `0x3F` score, team games | the same, then `[team:u8]`, 255 none |
| `0x40` team totals | `[40][team:u8][kills:i32][score:i32]` |
| `0x36` change | `[36][killer:i32]`, if not 0: `[kills:i32][score:i32]`, `[victim:i32][deaths:i32][count:u8]` then `count` x `[player:i32][score:i32]` |

Player fields are player numbers, not object IDs. A score change holds at most 29 extra entries; further players get a
`0x37` or `0x3F` each. A player's score for a death is the damage that player did to the ship, divided by 10, rounded
toward zero. Team-mates' damage counts against you. In team games the totals follow a change.

Scores of players who left are kept: by name for their return, and by number for what their shots do afterwards.

Tests: [`test_late_join.c`](../../tests/test_late_join.c), [`test_game_builders.c`](../../tests/test_game_builders.c).

## End of the round

```text
[38][reason:i32]
```

| Reason | Meaning |
|---|---|
| 0 | Over (friendly-fire tolerance, strict mode) |
| 1 | Time up |
| 2 | Kill limit (Mission5's starbase mission only) |
| 3 | Score or kill limit reached |
| 4 | Starbase destroyed |

Other maps report a kill limit as reason 3. A limit found reached again after the end sends `0x38` again.

## Restart

`[39]`, one byte. From a client it works only for the player in the lowest occupied seat. The server also starts the next
round by itself if it was set to. Restart sends `0x39`, then `0x14` for its starbase and old ship numbers, and
clients clear their own ships. A server that empties after a round has ended starts over without sending anything.

## Checks

[JOIN-22](../validation/pages/checks/JOIN-22.md), [END-04](../validation/pages/checks/END-04.md),
[END-07](../validation/pages/checks/END-07.md), [END-11](../validation/pages/checks/END-11.md),
[END-14](../validation/pages/checks/END-14.md), [END-17](../validation/pages/checks/END-17.md).

## Applies to

openbc-server at `b1a00877`.
