# DAMAGE-01: Hull damage falls as on the original, except that one hit after a ram goes a little deeper on ours, so the first kill then comes late more often.

[All checks](../README.md) > [Hit resolution and destructive geometry](../categories/hit-resolution-and-destructive-geometry.md) > DAMAGE-01

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Shoot center, limb, gaps and nacelles on rotated hulls before and after local damage

**It passes when:** Compare first solid location, shield crossing, penetration and misses

## Proof

Hull falls as on the original. In the match, 29 s into the second attack, the warp core is at 30 to 34 percent on both (u1 to u6 of ours, m1 to m3) and the first kill takes 33 s on ours, 33 to 83 s on the original; it was 79 to 82 s on 1b76482 (hull shapes resurveyed with a point of the hull in every cell, 78a3b6d). Still different in ram then attack, 13 pairs (t1 to t13 against q1 to q10 and r1 to r3): 30 s after the ram the core is at 10 to 18 percent on ours and 2 to 12 on the original, and the kill is slow (60 to 77 s against 31 to 34) 6 times of 13 against 2 of 13, which may be chance. One pulse of the pair catches a thin part aft every time on ours, only sometimes on the original. Hull shapes four times finer (8391fcc, 96x160x192 cells): matched on lines asked of the original on ships held back from the choosing, 94.9 to 97.5 percent; on the original's own shield-to-hull shot paths at the Sovereign, 90.6 to 97.0 percent. Ram then attack after it: at 29 s the core is as on the original and the nacelle stops 27 percent of the bolts that reach the hull (23 on the original, 46 before), but the first kill is still late more often (ours, all builds of 2026-12-28, about half of the runs or more; the original about a fifth). Cause, shown by asking the original about our own shot lines: at about 33 s after the ram one disruptor bolt of the pair meets our starboard nacelle where the original passes (27 of 69 of our nacelle hits, all 14 at local 0.83 -2.71 0.25), the hull there reaching about one cell (0.024) further inward; the core sits within one bolt of zero just then. A stricter trace rule does not reproduce the gap without losing real hits. Over all 15 ships (7533 lines between random points of the ball each ship reaches to, asked of the original): ours stops 1.12 percent of them that the original passes (1.98 before), and never the other way round; of the 1446 the original hits, ours meets the hull at the same place (within 0.1) on 95.9 percent, earlier on 3.4 (6.4 before). So ours is a little larger than the original on every ship, most on the Vor'cha, CardHybrid and Kessok Heavy (2 percent). In hits that is 87 extra on 1446: for a random line our ships are about 6 percent bigger targets than the original's (aimed shots are off by less: of 425 recorded hull hits of disruptor bolts from astern on a Sovereign, the original asked along the middle-ward line meets 97 percent where ours did and lets 12, 3 percent, go more than 0.3 units further; no other ships or angles measured). Left for now; dividing only the partly filled cells is the cure to try, at the end of the M4 list. Our bolts also run about 0.02 off the original's where they meet the shield; not looked into. 2026-12-29, cause of the late kill in ram then attack (scene rammed, 81c5a65: long 10 of 16 ours, 3 of 12 original): two early torpedo pulses get 70 through a weak shield and hit the hull beside the warp core, the original at (0.00,-0.118,0.01), ours at (0.00,-0.103,0.00); reach of core and hit is 0.353, the original's point is 0.350 off, ours 0.361. The fine hull grid had no measured point per cell; all 15 hulls were surveyed again with a point in each cell (in work/pr-11 926d10e: recorded lines within 0.02 88.6 to 93.5 percent); rammed is not cured by it (long 11 of 16), the pulse now lands at (0.003,-0.108,0.005), 0.003 out of reach of the core. Finer storage of the points does not cure it: points measured at 256ths move this shot by less than 0.001 (the step is 0.0015 across, 0.0027 along, 0.0003 up). On the server's own logged path (undrawn, b875f00) the left pulse ends 0.011 further in than the original's point, on the same line to the recording's precision: our rebuilt surface or trace there, not the bolt's path. The Vor'cha bolts of decloaks (0.024 short) are the trace's step along the hull: without it they end within 0.002, but this pulse ends 0.016 further in. Also ruled out for it: the point a beam starts from (no phaser bank of the attacker has an arc). So the pulse stays open with the storage step, the path, the walk along the hull and the beam start ruled out 31 December, a survey without flights (15 playable ships and Starbase 12, 4,000 lines each from all sides through a system, our hull trace against the game's drawn model, on which the points measured on the original lie): in 3.2 percent of hull hits ours damages another set of systems (2.5 spares one, 1.0 adds one; hull and shields are not affected); 1.5, 2 and 3 times finer cells would leave 2.2, 1.6 and 1.2. Starbase 12, on 40 x 48 x 96 cells, had 6.2. Measured again on the original on the ships' 96 x 160 x 192 (31 December, not yet in that count): of 400 lines the original was asked, ours misses none of the 394 it meets, meets all 6 it passes, and lands within 1 unit of its place on 307 (198 on the coarse grid). The damage points of the station had not been measured since it was added on 27 December: ours hurt each phaser bank at its place on its firing arc, which is where the original hurts the four dorsal ones; it hurts the four ventral ones 6 to 7 units further out (a bank reaches 10). One torpedo volley at a ventral bank (31 December, one flight each) cost it the same on the original, on ours before and on ours after, and the station stopped firing and started again alike. No closed check used these banks. The points of the Cardassian freighter, read the same day, are its listed places.

**Finding:** seen

**Note:** Issue #214 (shots from behind miss the core) is closed (31 December): the deaths scene matched in three pairs on d751882 (a1 to a3). What remains is the late first kill after a ram, held here.

**Test or tool:** tests/test_combat_damage.c

**Issue:** 214

**Fixed or seen in:** 8391fcc

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-k-teams-k-mates"></a>k-teams, k-mates | 2026-12-27 | Sovereign killed from behind, teams and mates |  | original 1.1 dedicated server | 62465f8 with the port helper (bin18) | Different | Points on the original 1461, 1698, 1428, 1459, 1692, 1701 and on ours 1431, 1429, 1429, 1427, 1430, 1429. Two heavy torpedoes end the fight: ours dies of the first every time, the original of the second in three of six, which is about 240 points more |
| <a id="run-g2-teams"></a>g2-teams | 2026-12-27 | Sovereign killed from behind, enemies |  | original 1.1 dedicated server | e4d2dc3 (bin16) | Different | 1700 points on the original, 2050 on ours |
| <a id="run-g-mates"></a>g-mates | 2026-12-27 | Sovereign killed from behind, same team |  | original 1.1 dedicated server | 9270a89 or earlier (bin15) | Different | Killed after 81 s and 1522 points on the original, 140 s and 2050 points on ours |
| <a id="run-fine-test"></a>fine-test | 2026-12-27 | g-mates replayed with old and finer hull shapes |  | original 1.1 dedicated server | e4d2dc3 (bin16), hull grid 48 x 80 x 48 | Inconclusive | Target dead at 147.4 s and 2050 points with the old shapes, at 88.1 s and 1403 points with the finer ones; in the fight on the original 81 s after its ship appeared, and 1522 points |
| <a id="run-f-frags"></a>f-frags | 2026-12-27 | Sovereign from behind, next round |  | original 1.1 dedicated server | before b143b03 | Inconclusive | 2071 points against 1790 for the kill in the next round |
| <a id="run-f-deaths"></a>f-deaths | 2026-12-27 | Sovereign from behind |  | original 1.1 dedicated server | before b143b03 | Inconclusive | 4 of 6 steps the same; 2071 points against 1749 for the torpedo kill |

## What changed since

- 3cd2dc4 Team games: nobody gets a kill for a self-destruct
- fe7caec Finer hull shapes, so that shots reach the systems inside
- 3b2e4b5 Hit ships where the original hits them
- 03100bf WIP: shields from the measured box, contact by the original's solid (not yet built)
