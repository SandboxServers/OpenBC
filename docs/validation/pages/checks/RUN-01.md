# RUN-01: Cold boot to first kill. Discover with stock UI, join two stock clients, choose ships, move, talk, fire, die and return

[All checks](../README.md) > [Full match acceptance](../categories/full-match-acceptance.md) > RUN-01

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cold boot to first kill. Discover with stock UI, join two stock clients, choose ships, move, talk, fire, die and return

**It passes when:** Both can play without assisted clock or manual server action. Compare every visible transition and score

## Proof

30 December, scenes match and matchnoram, three pairs each (tag TX): without the ram points are 11184 on ours in the run the judge could not place, 11135 to 11328 on the original. With it, the original has two fights: Beta survives the ram (one of its runs, 10679 points, 1596 to 1627 for each later kill) or dies with Alpha (10495 and 10557, 1457 to 1490 a kill); all three of ours are the second (10469 to 10502, 1444 to 1499 a kill). The first kill, before the ram, is the same (1690 to 1735 original, 1678 to 1705 ours). Every match run on file, over several builds: Beta dies too in 13 of 18 runs of the original (10021 to 11136 points) and 23 of 27 of ours (10469 to 11183), so no lean to fewer points on ours. A score says nothing of collision against weapon damage: not split. Apart from that, at the opening collision while flying in, ours lost about 0.4 of a point more hull in matchnoram (93.73 against 94.12 on the flying ship, 3 pairs); pooled with the match runs, which are alike up to there, the ranges overlap. It does not show in the first kill's points. The flights were handed in with --new-pilot; both records of each pair name pilot fd340aaedc77, whose proof as the reference came afterwards.

**Test or tool:** docs/guides/staged-fights.md

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-d1-match"></a>d1-match<br><a id="run-d2-match"></a>d2-match<br><a id="run-d3-match"></a>d3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 1b76482 (bin28) | Different | 26 steps, the first that differs is 'do attack until Beta'. The ram costs more than on the original, so Beta dies later. Flown before contact by the original's method |
| <a id="run-b1-match"></a>b1-match<br><a id="run-b2-match"></a>b2-match<br><a id="run-b3-match"></a>b3-match | 2026-12-27 |  | match 1 62818460 | original 1.1 dedicated server | 884d789 (bin27) | Different | 26 steps, the first that differs is 'do attack until Beta'. All events as on the original. The ram is about 10 % harder, so Beta spins further and dies some 45 s later, with more points for the kill |
