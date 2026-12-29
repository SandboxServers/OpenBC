# HOST-10: Player and server names show the same on both servers, spaces and accents included, also at their longest.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-10

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Enumerate allowed server and player names including spaces, accents and longest UI input

**It passes when:** Match displayed text, truncation, query parsing, identity and reconnect

## Proof

The name boxes take 15 letters for a player and 30 for a server (game scripts); a game says up to 32 of a player name from an edited config. Packets (tools/stock_roster.py --names, three pairs each of 15 letters with a duplicate and of 46 letters, fights-m1-names2 and names3): what every player is told of every name is the same. Browser (tools/stock_queries.py): all 102 answers the same with a long player name (q11 to q13 against q8 to q10's original), all 17 with a 30-letter server name (name1 to name3). Before 3e06e8f ours cut a player name at 27 letters to others and 30 to the browser. Letters outside Latin-1 are not tried: ours turns them into a question mark where it reads the name

**Test or tool:** tests/test_gamespy.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-typed1"></a>typed1<br><a id="run-typed2"></a>typed2<br><a id="run-typed3"></a>typed3 | 2026-12-28 | player names of 15 letters, one twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 3e06e8f | Matched | every player told the same names |
| <a id="run-query-name1"></a>query-name1<br><a id="run-query-name2"></a>query-name2<br><a id="run-query-name3"></a>query-name3 | 2026-12-28 | server name of 30 letters in the browser |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 3e06e8f | Matched | all 17 answers the same |
| <a id="run-query-long1"></a>query-long1<br><a id="run-query-long2"></a>query-long2<br><a id="run-query-long3"></a>query-long3 | 2026-12-28 | long player name in the browser |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 3e06e8f | Matched | all 102 answers the same |
| <a id="run-long1"></a>long1<br><a id="run-long2"></a>long2<br><a id="run-long3"></a>long3 | 2026-12-28 | player names of 46 letters, one twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 3e06e8f | Matched | 32 letters, 33 for the second; the same on both |

## What changed since

- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
- e33fe30 Review: modules of the older interface refused, 96 banks past the shields, settings' lines, farm limits, pyc15
- 995634e The review's 22 points: settings files that can't be opened, beams of a player put out, and tools
