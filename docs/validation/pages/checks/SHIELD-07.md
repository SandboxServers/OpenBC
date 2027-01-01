# SHIELD-07: Lowered shields cost power and refill alike, also with empty batteries. The pace differs only with whether the player's game told the host, which is chance in the original.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Drain two facings, then lower shields for 20 s, and repeat with a 20 s cloak, reading both batteries

**It passes when:** Compare gain of each facing while off, its rate against raised shields, which battery pays, and the level when they come up

## Proof

**Undrawn, not proven the same as drawn:** 12 of the 15 runs listed here (scene shieldbatt, shieldfull) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Before bd6f8d6 lowered shields filled from the backup battery only and cloaked ones not at all. Now as in the reference. To do: paired runs reading both batteries. A drained facing with the shields lowered for 20 s and more: it fills as with the shields raised and comes up at the same level, in two pairs (scene recharge 4, rf1-recharge to rf3-recharge). In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner. To do: two facings, the same under a cloak, both batteries read, which battery pays farm 2026-12-29, scenes shieldbatt and shieldfull, 3 pairs each: screens alike, batteries differ while lowered by the alert level by about the generator's power at its slider; alike with the slider at 0 and under a cloak. Lowering by hand not tried. Undrawn only. Earlier finding, mended in bd6f8d6: #223. Mended (the host pays the draw; drained facings refill on it): farm 2026-12-30, the same scenes, 3 pairs each matched, batteries within one reading step. 31 December, drawn, batteries empty, shields lowered by the alert level for 42 s, scene shieldempty on main 1c337a4a, pairs issd2 to issd4 and isst8 (with the packets): a drained facing keeps filling on both. Where the original's host heard the shields go down (issd2, issd3, isst8; shown by the packets only in isst8) both filled at the same pace, about 0.22 percent a second; where it did not (issd4, and undrawn iss1 and issq9) the original filled at 0.16, as with raised shields. In isst8 the original's host itself also told both players the shields were down at the cloak, as ours always does. No rows in runs.csv: flown with another pilot than the references'. Second reading, flight forensics, 31 December: agreed; the other player's readout of the shield power shows in every run whether the host heard (negative in issd2, issd3, isst8, positive in iss1, issd4, issq9), the same split. Not flown: a damaged generator, and the return of unused charge to the batteries (a unit test only).

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Issue:** #257

**Fixed or seen in:** 1da7f031

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m5x1-shieldfull"></a>m5x1-shieldfull<br><a id="run-m5x2-shieldfull"></a>m5x2-shieldfull<br><a id="run-m5x3-shieldfull"></a>m5x3-shieldfull | 2026-12-30 | every facing full, lowered 30 s, and with the generator at 0 | shieldfull 1 672bfcbc | original 1.1 dedicated server 81d884e1922c | 1da7f031 (lowered shields) 6cfb9a29a228 | Matched | Screens and both batteries alike: lowered by the alert level 784 on the original, 784 to 1176 on ours in 31 s; with the slider at 0 both about 12000. |
| <a id="run-m5x1-shieldbatt"></a>m5x1-shieldbatt<br><a id="run-m5x2-shieldbatt"></a>m5x2-shieldbatt<br><a id="run-m5x3-shieldbatt"></a>m5x3-shieldbatt | 2026-12-30 | two facings drained, lowered 20 s, cloaked 20 s | shieldbatt 1 219f6dea | original 1.1 dedicated server 81d884e1922c | 1da7f031 (lowered shields) 6cfb9a29a228 | Matched | Screens and both batteries alike, lowered by the alert level too: 784 on the original, 392 to 1176 on ours in 20 s, one reading step apart. |
| <a id="run-m3c1-shieldfull"></a>m3c1-shieldfull<br><a id="run-m3c2-shieldfull"></a>m3c2-shieldfull<br><a id="run-m3c3-shieldfull"></a>m3c3-shieldfull | 2026-12-29 | every facing full, lowered 30 s, and with the generator at 0 | shieldfull 1 672bfcbc | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Different | Lowered by the alert level the original gained 1200 to 1600 in 31 s and ours 10600; with the generator slider at 0 both about 12000. |
| <a id="run-m3b1-shieldbatt"></a>m3b1-shieldbatt<br><a id="run-m3b2-shieldbatt"></a>m3b2-shieldbatt<br><a id="run-m3b3-shieldbatt"></a>m3b3-shieldbatt | 2026-12-29 | two facings drained, lowered 20 s, cloaked 20 s | shieldbatt 1 219f6dea | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Different | Screens alike; cloaked the batteries agree; lowered by the alert level the original gained 392 to 784 in 20 s and ours 5900 to 6300. |
| <a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | a drained facing with the shields lowered for 20 s and more | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Inconclusive | In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge | 2026-12-28 | a drained facing with the shields lowered for 20 s and more | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | It fills as with the shields raised and comes up at the same level |
