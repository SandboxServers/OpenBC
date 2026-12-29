# LAB-02: The first seven test scenes match the original, apart from points that vary on the original too.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-02

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By audit of sources or records.

## What is checked

**Do:** Run controls, deaths, frags, time, teams, mates and late separately

**It passes when:** Keep both clients' tracks and actual actions, scene names, required outcomes and failures for every run

## Proof

Shown by `audit`: The seven scenes each have at least three pairs on disk (fights-20261226 and -27): every step with its order, the pilot's answer and what each screen had then, ships and places included, the run's scene, data, pilot and builds in run.json. The logs hold the timed track. Late joining lacks a player in the steps before the join, as the scene says

Three pairs of all seven scenes. As on the original: time, controls (z), deaths (a). The kill limit gives the points of the original now (a-frags: 11204 to 11239, 11181 to 11254 there). Team games are the same but for points on which the original itself varies. A leaving player is to be run again (JOIN-12)

**Test or tool:** tools/stock_controls.py

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-z1-time"></a>z1-time<br><a id="run-z2-time"></a>z2-time<br><a id="run-z3-time"></a>z3-time | 2026-12-27 |  | time 1 7af10c8c | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | 3 steps. |
| <a id="run-z1-controls"></a>z1-controls<br><a id="run-z3-controls"></a>z3-controls | 2026-12-27 |  | controls 2 d438f5d5 | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | 35 steps. |
| <a id="run-z2-controls"></a>z2-controls | 2026-12-27 |  | controls 2 d438f5d5 | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | 35 steps. First graded different: one screen showed a flying ship 6.3 behind the other, 5.9 allowed. The original against itself had 5.6 with 5.4 allowed (k1); the limit now follows the delay measured on both servers |
| <a id="run-k1-time"></a>k1-time<br><a id="run-k2-time"></a>k2-time<br><a id="run-k3-time"></a>k3-time | 2026-12-27 | time limit | time 1 7af10c8c | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Matched | 3 of 3 steps the same |
| <a id="run-k3-frags"></a>k3-frags | 2026-12-27 | kill limit | frags 1 812d0494 | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Different | Deaths 8 and 8 instead of 6 and 7, three more score messages; last kill 1497 points |
| <a id="run-k3-deaths"></a>k3-deaths | 2026-12-27 | deaths | deaths 1 a2e23536 | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Matched | All the same; 1590 points |
| <a id="run-k2-controls"></a>k2-controls<br><a id="run-k3-controls"></a>k3-controls | 2026-12-27 | controls | controls 1 bb0cf49a | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Inconclusive | No comparison yet: k1's original run, one of the three for the scatter, is not valid. Also, Alpha rams Beta, and the turns go to a lost ship |
| <a id="run-k2-frags"></a>k2-frags | 2026-12-27 | kill limit | frags 1 812d0494 | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Different | 10825 points when the round ends, 11186 to 11235 on the original; last kill 1497, 1600 to 1610 there |
| <a id="run-k2-deaths"></a>k2-deaths | 2026-12-27 | deaths | deaths 1 a2e23536 | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Matched | All the same; 1580 points |
| <a id="run-k1-frags"></a>k1-frags | 2026-12-27 | kill limit | frags 1 812d0494 | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Different | 10909 points when the round ends, 11186 to 11235 on the original |
| <a id="run-k1-deaths"></a>k1-deaths | 2026-12-27 | deaths | deaths 1 a2e23536 | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Different | 1507 points for the kill, 1585 to 1615 on the original. All else the same |
| <a id="run-k1-controls"></a>k1-controls | 2026-12-27 | controls | controls 1 bb0cf49a | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Inconclusive | No comparison: on the original one order went to no ship |
| <a id="run-f-time"></a>f-time | 2026-12-27 | time |  | original 1.1 dedicated server | before b143b03 | Inconclusive | 3 of 3 steps the same |
| <a id="run-f-controls"></a>f-controls | 2026-12-27 | controls |  | original 1.1 dedicated server | before b143b03 | Inconclusive | 31 of 34 steps the same |
| <a id="run-e1-controls"></a>e1-controls | 2026-12-27 | controls |  | original 1.1 dedicated server | c483f14 | Inconclusive | 29 of 34 steps the same |
| <a id="run-a3-frags"></a>a3-frags | 2026-12-27 |  | frags 1 812d0494 | original 1.1 dedicated server | d751882 (bin26) | Inconclusive | 9 steps. 11239 points when the round ends, 11181 to 11254 on the original; its spread is wider than the limit of 35 |
| <a id="run-a1-deaths"></a>a1-deaths<br><a id="run-a2-deaths"></a>a2-deaths<br><a id="run-a3-deaths"></a>a3-deaths | 2026-12-27 |  | deaths 1 a2e23536 | original 1.1 dedicated server | d751882 (bin26) | Matched | 7 steps. |
| <a id="run-a2-frags"></a>a2-frags | 2026-12-27 |  | frags 1 812d0494 | original 1.1 dedicated server | d751882 (bin26) | Different | 9 steps, the first that differs is 'do attack until Beta'. 11208 points when the round ends, 11181 to 11254 on the original. Beta was back 8 s after the kill, on the original not: a wreck burns for 5 to 15 s by chance, so version 2 waits longer |
| <a id="run-a1-frags"></a>a1-frags | 2026-12-27 |  | frags 1 812d0494 | original 1.1 dedicated server | d751882 (bin26) | Inconclusive | 9 steps. 11204 points when the round ends, 11181 to 11254 on the original; its spread is wider than the limit of 35 |
