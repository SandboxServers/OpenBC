# RUN-01: Older builds differed from the ram on; newer ones show no confirmed difference, and the whole path from a cold start has not been run.

[All checks](../README.md) > [Full match acceptance](../categories/full-match-acceptance.md) > RUN-01

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cold boot to first kill. Discover with stock UI, join two stock clients, choose ships, move, talk, fire, die and return

**It passes when:** Both can play without assisted clock or manual server action. Compare every visible transition and score

## Proof

Only the fight in the middle has been flown. Builds 884d789 and 1b76482 (scene match 1) read Different from 'do attack until Beta' on: the ram cost more than on the original, so Beta died later. Scene match 2 on e2d1978: drawn, two runs of ours differed on points beside two originals, and a second drawn set could not be graded (halts); without a drawn screen, 6 runs a side, UNDECIDED: one run of ours had other points, and Beta died in the ram step in 3 of 6 on the original and 1 of 6 on ours, which moves the points by itself.

**Test or tool:** docs/guides/staged-fights.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-u1-match"></a>u1-match<br><a id="run-u2-match"></a>u2-match<br><a id="run-u3-match"></a>u3-match<br><a id="run-u4-match"></a>u4-match<br><a id="run-u5-match"></a>u5-match<br><a id="run-u6-match"></a>u6-match | 2026-12-29 | match | match 2 40465b72 | original 1.1 dedicated server 81d884e1922c | main e2d1978 83731002c962 | Inconclusive | flown without a drawn screen; the scene is not proven the same undrawn, so this closes nothing. Set verdict (6 originals, 6 ours): UNDECIDED. One run of ours had other points (1784 against 1688 to 1738); Beta died in the ram step in 3 of 6 on the original and 1 of 6 on ours. |
| <a id="run-d1-match"></a>d1-match<br><a id="run-d2-match"></a>d2-match<br><a id="run-d3-match"></a>d3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 1b76482 (bin28) | Different | 26 steps, the first that differs is 'do attack until Beta'. The ram costs more than on the original, so Beta dies later. Flown before contact by the original's method |
| <a id="run-b1-match"></a>b1-match<br><a id="run-b2-match"></a>b2-match<br><a id="run-b3-match"></a>b3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 884d789 (bin27) | Different | 26 steps, the first that differs is 'do attack until Beta'. All events as on the original. The ram is about 10 % harder, so Beta spins further and dies some 45 s later, with more points for the kill |
