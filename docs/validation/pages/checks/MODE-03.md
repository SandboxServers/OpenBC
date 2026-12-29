# MODE-03: Team deathmatch with two players matches the original. Three players, changing sides and a winner are still to be tried.

[All checks](../README.md) > [Rules, social play and mission scripts](../categories/rules-social-play-and-mission-scripts.md) > MODE-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Mission2 team deathmatch with two allies and one enemy

**It passes when:** Join each side, unbalanced teams, friendly hits, chat, switch after death, team totals and winner

## Proof

The kill given for a self-destruct and the team choice not sent back are fixed: two players, one on each side and both on one, in three pairs each (z-teams and z-mates), the same but for the points of a kill, on which the original itself gives 1429 to 1698. Three players, changing sides and the winner are to do. Three pairs each of teams and mates on build 96867fb: all events as on the original, the points of the kill within the original's own range, which is wider than the limit (END-13). The points of a team mate's kill come at two values, near -1440 and -1700, by the same rule on both servers: the ship dies of its warp core, and where the second torpedo of the last volley does it rather than a phaser just before, what the core had no health for hits the hull once more and counts. The original takes the higher in about half its runs, ours in about 2 of 17 (read on 30 original and 17 recordings of ours, 2026-12-29). Why the share differs is not found: volley launches, phaser interval, warp core repair and its health through the fight are alike; an earlier guess that ours varies less in time is not borne out over all recordings, and the torpedo's flight, 0.05 s shorter on ours, is within what the recordings can tell

**Finding:** checked

**Test or tool:** docs/planning/gamemode-system.md

**Issue:** 200

**Fixed or seen in:** 3b2e4b5

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 |  | teams 1 6eb272e4 | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives 1696, 1429 or 1449, ours 1453, 1450 and 1432 |
| 2026-12-27 |  | mates 1 cf9b782d | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives -1660, -1377 or -1442, ours -1437, -1447 and -1443 |
| 2026-12-27 |  | teams 1 6eb272e4 | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives 1696, 1429 or 1449, ours 1453, 1450 and 1432 |
| 2026-12-27 |  | mates 1 cf9b782d | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives -1660, -1377 or -1442, ours -1437, -1447 and -1443 |
| 2026-12-27 |  | teams 1 6eb272e4 | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives 1696, 1429 or 1449, ours 1453, 1450 and 1432 |
| 2026-12-27 |  | mates 1 cf9b782d | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives -1660, -1377 or -1442, ours -1437, -1447 and -1443 |
| 2026-12-27 | one bot joins Mission2 and Mission3 |  | bot of 9270a89 or earlier | Inconclusive | Joined, got a ship on team 1 and was seen by the host in both |
| 2026-12-27 | teams | teams 1 6eb272e4 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill 1427 to 1473, the original's 1455 to 1702 |
| 2026-12-27 | mates | mates 1 cf9b782d | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill of a mate -1440 to -1447, the original's -1431 to -1705 |
| 2026-12-27 | teams | teams 1 6eb272e4 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill 1427 to 1473, the original's 1455 to 1702 |
| 2026-12-27 | mates | mates 1 cf9b782d | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill of a mate -1440 to -1447, the original's -1431 to -1705 |
| 2026-12-27 | teams | teams 1 6eb272e4 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill 1427 to 1473, the original's 1455 to 1702 |
| 2026-12-27 | mates | mates 1 cf9b782d | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill of a mate -1440 to -1447, the original's -1431 to -1705 |
| 2026-12-27 | teams scene | teams 1 6eb272e4 | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives 1428, 1461 or 1698 |
| 2026-12-27 | mates scene | mates 1 cf9b782d | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives -1459, -1692 or -1701 |
| 2026-12-27 | teams scene | teams 1 6eb272e4 | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives 1428, 1461 or 1698 |
| 2026-12-27 | mates scene | mates 1 cf9b782d | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives -1459, -1692 or -1701 |
| 2026-12-27 | teams scene | teams 1 6eb272e4 | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives 1428, 1461 or 1698 |
| 2026-12-27 | mates scene | mates 1 cf9b782d | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives -1459, -1692 or -1701 |
| 2026-12-27 | teams | teams 2 b4effd66 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points in the original's groups, ours 4 low and 2 high; the original's high group came once in 9 runs, which settles nothing (END-13) |
| 2026-12-27 | mates | mates 2 58883d57 | 96867fb (m0) 620b82e57ba1 | Matched | All as on the original. Points of the kill of a mate in the original's two groups (-1698 to -1666 in 4 of 6 runs, -1440 to -1439 in 2); ours 5 low, 1 high |
| 2026-12-27 | teams | teams 2 b4effd66 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points in the original's groups, ours 4 low and 2 high; the original's high group came once in 9 runs, which settles nothing (END-13) |
| 2026-12-27 | mates | mates 2 58883d57 | 96867fb (m0) 620b82e57ba1 | Matched | All as on the original. Points of the kill of a mate in the original's two groups (-1698 to -1666 in 4 of 6 runs, -1440 to -1439 in 2); ours 5 low, 1 high |
| 2026-12-27 | teams | teams 2 b4effd66 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points in the original's groups, ours 4 low and 2 high; the original's high group came once in 9 runs, which settles nothing (END-13) |
| 2026-12-27 | mates | mates 2 58883d57 | 96867fb (m0) 620b82e57ba1 | Matched | All as on the original. Points of the kill of a mate in the original's two groups (-1698 to -1666 in 4 of 6 runs, -1440 to -1439 in 2); ours 5 low, 1 high |
| 2026-12-27 | teams | teams 2 b4effd66 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points in the original's groups, ours 4 low and 2 high; the original's high group came once in 9 runs, which settles nothing (END-13) |
| 2026-12-27 | mates | mates 2 58883d57 | 96867fb (m0) 620b82e57ba1 | Matched | All as on the original. Points of the kill of a mate in the original's two groups (-1698 to -1666 in 4 of 6 runs, -1440 to -1439 in 2); ours 5 low, 1 high |
| 2026-12-27 | teams scene |  | e4d2dc3 (bin16) | Different | 5 of 7 steps the same. The same two differences as in g-mates: a kill given for a self-destruct, and the team choice not sent back |
| 2026-12-27 | teams | teams 2 b4effd66 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points in the original's groups, ours 4 low and 2 high; the original's high group came once in 9 runs, which settles nothing (END-13) |
| 2026-12-27 | mates | mates 2 58883d57 | 96867fb (m0) 620b82e57ba1 | Matched | All as on the original. Points of the kill of a mate in the original's two groups (-1698 to -1666 in 4 of 6 runs, -1440 to -1439 in 2); ours 5 low, 1 high |
| 2026-12-27 | teams | teams 2 b4effd66 | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points in the original's groups, ours 4 low and 2 high; the original's high group came once in 9 runs, which settles nothing (END-13) |
| 2026-12-27 | mates | mates 2 58883d57 | 96867fb (m0) 620b82e57ba1 | Matched | All as on the original. Points of the kill of a mate in the original's two groups (-1698 to -1666 in 4 of 6 runs, -1440 to -1439 in 2); ours 5 low, 1 high |
| 2026-12-27 | mates scene on the original only |  | not applicable | Inconclusive | Both joined, fought, died and got new ships; the host logged its script error once and went on |
| 2026-12-27 | mates scene |  | 9270a89 or earlier (bin15) | Different | 5 of 7 steps the same. After a self-destruct ours gave the other team a kill, the original nobody; the original sends the team choice back to its sender, ours did not |
| 2026-12-27 | two clients |  | before b143b03 | Inconclusive | No client got a ship on the original |
