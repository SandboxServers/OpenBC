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

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-z1-teams"></a>z1-teams<br><a id="run-z2-teams"></a>z2-teams<br><a id="run-z3-teams"></a>z3-teams | 2026-12-27 |  | teams 1 6eb272e4 | original 1.1 dedicated server | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives 1696, 1429 or 1449, ours 1453, 1450 and 1432 |
| <a id="run-z1-mates"></a>z1-mates<br><a id="run-z2-mates"></a>z2-mates<br><a id="run-z3-mates"></a>z3-mates | 2026-12-27 |  | mates 1 cf9b782d | original 1.1 dedicated server | 3b2e4b5 (bin25) | Inconclusive | 7 steps. The events are the same; for the points the original itself gives -1660, -1377 or -1442, ours -1437, -1447 and -1443 |
| <a id="run-team-bots"></a>team-bots | 2026-12-27 | one bot joins Mission2 and Mission3 |  | original 1.1 dedicated server | bot of 9270a89 or earlier | Inconclusive | Joined, got a ship on team 1 and was seen by the host in both |
| <a id="run-s1-teams"></a>s1-teams<br><a id="run-s2-teams"></a>s2-teams<br><a id="run-s3-teams"></a>s3-teams | 2026-12-27 | teams | teams 1 6eb272e4 | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill 1427 to 1473, the original's 1455 to 1702 |
| <a id="run-s1-mates"></a>s1-mates<br><a id="run-s2-mates"></a>s2-mates<br><a id="run-s3-mates"></a>s3-mates | 2026-12-27 | mates | mates 1 cf9b782d | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points of the kill of a mate -1440 to -1447, the original's -1431 to -1705 |
| <a id="run-k1-teams"></a>k1-teams<br><a id="run-k2-teams"></a>k2-teams<br><a id="run-k3-teams"></a>k3-teams | 2026-12-27 | teams scene | teams 1 6eb272e4 | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives 1428, 1461 or 1698 |
| <a id="run-k1-mates"></a>k1-mates<br><a id="run-k2-mates"></a>k2-mates<br><a id="run-k3-mates"></a>k3-mates | 2026-12-27 | mates scene | mates 1 cf9b782d | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Inconclusive | All the same but the points, on which the original itself gives -1459, -1692 or -1701 |
| <a id="run-g1-teams"></a>g1-teams<br><a id="run-g2-teams"></a>g2-teams<br><a id="run-g3-teams"></a>g3-teams<br><a id="run-g4-teams"></a>g4-teams<br><a id="run-g5-teams"></a>g5-teams<br><a id="run-g6-teams"></a>g6-teams | 2026-12-27 | teams | teams 2 b4effd66 | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Inconclusive | Events and lists as on the original. Points in the original's groups, ours 4 low and 2 high; the original's high group came once in 9 runs, which settles nothing (END-13) |
| <a id="run-g1-mates"></a>g1-mates<br><a id="run-g2-mates"></a>g2-mates<br><a id="run-g3-mates"></a>g3-mates<br><a id="run-g4-mates"></a>g4-mates<br><a id="run-g5-mates"></a>g5-mates<br><a id="run-g6-mates"></a>g6-mates | 2026-12-27 | mates | mates 2 58883d57 | original 1.1 dedicated server 81d884e1922c | 96867fb (m0) 620b82e57ba1 | Matched | All as on the original. Points of the kill of a mate in the original's two groups (-1698 to -1666 in 4 of 6 runs, -1440 to -1439 in 2); ours 5 low, 1 high |
| <a id="run-g2-teams-2"></a>g2-teams | 2026-12-27 | teams scene |  | original 1.1 dedicated server | e4d2dc3 (bin16) | Different | 5 of 7 steps the same. The same two differences as in g-mates: a kill given for a self-destruct, and the team choice not sent back |
| <a id="run-g-mates"></a>g-mates | 2026-12-27 | mates scene |  | original 1.1 dedicated server | 9270a89 or earlier (bin15) | Different | 5 of 7 steps the same. After a self-destruct ours gave the other team a kill, the original nobody; the original sends the team choice back to its sender, ours did not |
| <a id="run-f-teams"></a>f-teams | 2026-12-27 | two clients |  | original 1.1 dedicated server | before b143b03 | Inconclusive | No client got a ship on the original |

## Runs of the original alone

openbc-server was not in these. They show what the original does, not that ours does the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-g-mates-stock"></a>g-mates-stock | 2026-12-27 | mates scene on the original only |  | original 1.1 dedicated server | not applicable | Inconclusive | Both joined, fought, died and got new ships; the host logged its script error once and went on |
