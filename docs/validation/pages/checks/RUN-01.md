# RUN-01: Older builds differed from the ram on; newer ones show no confirmed difference, and the whole path from a cold start has not been run.

[All checks](../README.md) > [Full match acceptance](../categories/full-match-acceptance.md) > RUN-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cold boot to first kill. Discover with stock UI, join two stock clients, choose ships, move, talk, fire, die and return

**It passes when:** Both can play without assisted clock or manual server action. Compare every visible transition and score

## Proof

**Undrawn, not proven the same as drawn:** 12 of the 24 runs listed here (scene match, matchnoram) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Only the fight in the middle has been flown. Builds 884d789 and 1b76482 (scene match 1) read Different from 'do attack until Beta' on: the ram cost more than on the original, so Beta died later. Scene match 2 on e2d1978: drawn, two runs of ours differed on points beside two originals, and a second drawn set could not be graded (halts); without a drawn screen, 6 runs a side, UNDECIDED: one run of ours had other points, and Beta died in the ram step in 3 of 6 on the original and 1 of 6 on ours, which moves the points by itself. 30 December, scenes match and matchnoram, three pairs each (tag TX): without the ram points are 11184 on ours in the run the judge could not place, 11135 to 11328 on the original. With it, the original has two fights: Beta survives the ram (one of its runs, 10679 points, 1596 to 1627 for each later kill) or dies with Alpha (10495 and 10557, 1457 to 1490 a kill); all three of ours are the second (10469 to 10502, 1444 to 1499 a kill). The first kill, before the ram, is the same (1690 to 1735 original, 1678 to 1705 ours). Every match run on file, over several builds: Beta dies too in 13 of 18 runs of the original (10021 to 11136 points) and 23 of 27 of ours (10469 to 11183), so no lean to fewer points on ours. A score says nothing of collision against weapon damage: not split. Apart from that, at the opening collision while flying in, ours lost about 0.4 of a point more hull in matchnoram (93.73 against 94.12 on the flying ship, 3 pairs); pooled with the match runs, which are alike up to there, the ranges overlap. It does not show in the first kill's points. The flights were handed in with --new-pilot; both records of each pair name pilot fd340aaedc77, whose proof as the reference came afterwards.

**Test or tool:** docs/guides/staged-fights.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-TX3-matchnoram"></a>TX3-matchnoram | 2026-12-30 | the same without the ram | matchnoram 1 e672a844 | original 1.1 dedicated server 81d884e1922c | c19bf354 8b9912698ff4 | Inconclusive | The grader could not place it. |
| <a id="run-TX1-match"></a>TX1-match<br><a id="run-TX2-match"></a>TX2-match<br><a id="run-TX3-match"></a>TX3-match | 2026-12-30 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | c19bf354 8b9912698ff4 | Inconclusive | The grader could not place it. |
| <a id="run-TX1-matchnoram"></a>TX1-matchnoram<br><a id="run-TX2-matchnoram"></a>TX2-matchnoram | 2026-12-30 | the same without the ram | matchnoram 1 e672a844 | original 1.1 dedicated server 81d884e1922c | c19bf354 8b9912698ff4 | Matched | Matched in every step. |
| <a id="run-u1-match"></a>u1-match<br><a id="run-u2-match"></a>u2-match<br><a id="run-u3-match"></a>u3-match<br><a id="run-u4-match"></a>u4-match<br><a id="run-u5-match"></a>u5-match<br><a id="run-u6-match"></a>u6-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Inconclusive | flown without a drawn screen; the scene is not proven the same undrawn, so this closes nothing. Set verdict (6 originals, 6 ours): UNDECIDED. One run of ours had other points (1784 against 1688 to 1738); Beta died in the ram step in 3 of 6 on the original and 1 of 6 on ours. |
| <a id="run-dr6-match"></a>dr6-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Inconclusive | Drawn on the lab PC, speed 1. Longest halts in ms: ours alpha 4333, beta 4257; original alpha 138, beta 339, server 1425 (limit for this scene 1250). No comparison: the halts, on a PC up for over 380 hours, are over what is judged. |
| <a id="run-dr5-match"></a>dr5-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Inconclusive | Drawn on the lab PC, speed 1. Longest halts in ms: ours alpha 1504, beta 4290; original alpha 5036, beta 5624, server 5609 (limit for this scene 1250). No comparison: the halts, on a PC up for over 380 hours, are over what is judged. |
| <a id="run-dr4-match"></a>dr4-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Inconclusive | Drawn on the lab PC, speed 1. Longest halts in ms: ours alpha 124, beta 1344; original alpha 1087, beta 1663, server 1594 (limit for this scene 1250). No comparison: the halts, on a PC up for over 380 hours, are over what is judged. |
| <a id="run-dr3-match"></a>dr3-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Different | Drawn on the lab PC, speed 1. Longest halts in ms: ours alpha 123, beta 617; original alpha 169, beta 215, server 552 (limit for this scene 1250). Judged DIFFERENT on points, beside 2 runs of the original. Beta did not die in the ram step on either of those two, so this is not yet a confirmed difference. |
| <a id="run-dr2-match"></a>dr2-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Inconclusive | Drawn on the lab PC, speed 1. Longest halts in ms: ours alpha 367, beta 1589; original alpha 431, beta 708, server 452 (limit for this scene 1250). No comparison: the halts, on a PC up for over 380 hours, are over what is judged. |
| <a id="run-dr1-match"></a>dr1-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Different | Drawn on the lab PC, speed 1. Longest halts in ms: ours alpha 199, beta 822; original alpha 125, beta 1023, server 959 (limit for this scene 1250). Judged DIFFERENT on points, beside 2 runs of the original. Beta did not die in the ram step on either of those two, so this is not yet a confirmed difference. |
| <a id="run-d1-match"></a>d1-match<br><a id="run-d2-match"></a>d2-match<br><a id="run-d3-match"></a>d3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 1b76482 (bin28) | Different | 26 steps, the first that differs is 'do attack until Beta'. The ram costs more than on the original, so Beta dies later. Flown before contact by the original's method |
| <a id="run-b1-match"></a>b1-match<br><a id="run-b2-match"></a>b2-match<br><a id="run-b3-match"></a>b3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 884d789 (bin27) | Different | 26 steps, the first that differs is 'do attack until Beta'. All events as on the original. The ram is about 10 % harder, so Beta spins further and dies some 45 s later, with more points for the kill |
