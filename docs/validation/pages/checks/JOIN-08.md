# JOIN-08: A delayed or repeated ready now looks as on the original, except that after a second one the original sends some notices twice, a fault of its own.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-08

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Delay ready while others join, then send it and repeat once

**It passes when:** Check sync completion order, one membership, one initial world and client modem record

## Proof

Two replayed clients (not game windows: openbc-replay saying what original clients said, tools/stock_ready.py), whole messages and how they came. The first holds back "ready", the second joins and makes a ship, then the first says ready, and again 15 s later. Three pairs on 17b53c6 (fights-m1-ready7/jr1 to jr3) and three with collisions off (col1 to col3): alike before and at the first ready, and at the second ready ours now sends the whole state again as the original does (at most every 5 s, a limit of ours; the original has none). Two things differ at the second ready: the two score messages come in the other order (each is one player's own record; effect on a client not tested), and the original sends the new-player notice (0x17) to the one who said ready twice. Read from its source: its host adds a ready player to the lists NoMe and Forward each time without looking, so after a second ready that player is listed twice (MultiplayerGame.cpp#ReceiveClientReadyMessage, TGNetGroup::AddPlayerToGroup). From the source, not flown: that player alone is affected from then on. What others send is relayed to them twice (shots and events handled twice on their screen), and their own relayed messages come back to them, because a relay takes the sender off the list once; others see nothing of it. Not copied (DIFF-16). The sources say a stock client says ready once. Beside it: with two replayed players the original's browser answer also lists "Dedicated Server", ours does not (HOST-06)

**Finding:** seen

**Test or tool:** tests/test_join_flow.c

**Fixed or seen in:** 17b53c6

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 17b53c6 | Different | alike but at the second ready: score messages in the other order, the original sends the new-player notice twice |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 17b53c6 | Different | alike but at the second ready: score messages in the other order, the original sends the new-player notice twice |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 17b53c6 | Different | alike but at the second ready: score messages in the other order, the original sends the new-player notice twice |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 532724e | Different | alike before and at the first ready; at the second ready ours sends the mission start and player list only |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 532724e | Different | alike before and at the first ready; at the second ready ours sends the mission start and player list only |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 532724e | Different | alike before and at the first ready; at the second ready ours sends the mission start and player list only |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 532724e | Different | alike before and at the first ready; at the second ready ours sends the mission start and player list only |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 532724e | Different | alike before and at the first ready; at the second ready ours sends the mission start and player list only |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 532724e | Different | alike before and at the first ready; at the second ready ours sends the mission start and player list only |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 028740e | Different | at the first ready the other ship's main battery is lower on ours; before it and at the second ready ours sends less |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 028740e | Different | at the first ready the other ship's main battery is lower on ours; before it and at the second ready ours sends less |
| 2026-12-28 | ready held back, then said twice |  | work/m1-host, 028740e | Different | at the first ready the other ship's main battery is lower on ours; before it and at the second ready ours sends less |

## What changed since

- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 9d1766b A newcomer is not started in a seat whose wreck still burns
- 2c001f8 Host removal: the order "boot NAME" on both hosts, and the scene hostboot (HOST-12)
- fd9d7f9 Console: answers go through the log's queue at every level
- no control characters in any log line
