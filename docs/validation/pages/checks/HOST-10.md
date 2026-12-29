# HOST-10: Player and server names show the same on both servers, spaces and accents included, also at their longest.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-10

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Enumerate allowed server and player names including spaces, accents and longest UI input

**It passes when:** Match displayed text, truncation, query parsing, identity and reconnect

## Proof

The name boxes take 15 letters for a player and 30 for a server (game scripts); a game says up to 32 of a player name from an edited config. Packets (tools/stock_roster.py --names, three pairs each of 15 letters with a duplicate and of 46 letters, fights-m1-names2 and names3): what every player is told of every name is the same. Browser (tools/stock_queries.py): all 102 answers the same with a long player name (q11 to q13 against q8 to q10's original), all 17 with a 30-letter server name (name1 to name3). Before 3e06e8f ours cut a player name at 27 letters to others and 30 to the browser. Letters outside Latin-1 are not tried: ours turns them into a question mark where it reads the name

**Test or tool:** tests/test_gamespy.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | player names of 15 letters, one twice |  | work/m1-host, 3e06e8f | Matched | every player told the same names |
| 2026-12-28 | player names of 15 letters, one twice |  | work/m1-host, 3e06e8f | Matched | every player told the same names |
| 2026-12-28 | player names of 15 letters, one twice |  | work/m1-host, 3e06e8f | Matched | every player told the same names |
| 2026-12-28 | server name of 30 letters in the browser |  | work/m1-host, 3e06e8f | Matched | all 17 answers the same |
| 2026-12-28 | server name of 30 letters in the browser |  | work/m1-host, 3e06e8f | Matched | all 17 answers the same |
| 2026-12-28 | server name of 30 letters in the browser |  | work/m1-host, 3e06e8f | Matched | all 17 answers the same |
| 2026-12-28 | long player name in the browser |  | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| 2026-12-28 | long player name in the browser |  | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| 2026-12-28 | long player name in the browser |  | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| 2026-12-28 | player names of 46 letters, one twice |  | work/m1-host, 3e06e8f | Matched | 32 letters, 33 for the second; the same on both |
| 2026-12-28 | player names of 46 letters, one twice |  | work/m1-host, 3e06e8f | Matched | 32 letters, 33 for the second; the same on both |
| 2026-12-28 | player names of 46 letters, one twice |  | work/m1-host, 3e06e8f | Matched | 32 letters, 33 for the second; the same on both |

## What changed since

- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 2c001f8 Host removal: the order "boot NAME" on both hosts, and the scene hostboot (HOST-12)
- fd9d7f9 Console: answers go through the log's queue at every level
- no control characters in any log line
- 4e4a12f Server: a player who is put out holds no beams any more
- flown seconds count to the log's end
