# SHIELD-03: A drained shield side refills at the same pace, also under fire for the rear side and after the generator is repaired. Measured against stock tracks only as far as the scenes go.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Drain one then all faces, vary generator condition, power and continued fire

**It passes when:** Measure delay, step size, individual recharge rate and cap against stock tracks

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 9 runs listed here (scene shieldgen) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

One facing drained, watched filling at 100, 0 and 75 percent generator power: facing values the same while it fills, in two pairs (scene recharge 4, rf1-recharge to rf3-recharge). In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner. Farm 2026-12-30, scene shieldgen, three pairs: after a generator failure all six facings fill from zero on both; two pairs matched in every step, the third is inconclusive (one refill reading 99.59 where the originals read 98.43 and 100). To do: continued fire on sides other than the rear

**Test or tool:** tests/test_combat_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m12x8-shieldraise"></a>m12x8-shieldraise | 2026-12-30 | refill after the generator is repaired | shieldgen 1 ae23cfd5 | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Inconclusive | The generator fails below 75 percent, every facing goes to zero, and fills from zero once it is repaired past 75, on both. One refill reading 99.59 where the originals read 98.43 and 100. |
| <a id="run-m12x6-shieldraise"></a>m12x6-shieldraise<br><a id="run-m12x7-shieldraise"></a>m12x7-shieldraise | 2026-12-30 | refill after the generator is repaired | shieldgen 1 ae23cfd5 | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Matched | The generator fails below 75 percent, every facing goes to zero, and fills from zero once it is repaired past 75, on both. All 16 steps matched. |
| <a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | one facing drained, watched filling at 100, 0 and 75 percent generator power | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Inconclusive | In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge | 2026-12-28 | one facing drained, watched filling at 100, 0 and 75 percent generator power | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | Facing values the same while it fills |
| <a id="run-en31-underfire"></a>en31-underfire<br><a id="run-en33-underfire"></a>en33-underfire<br><a id="run-en35-underfire"></a>en35-underfire | 2026-12-28 | underfire | underfire 1 add2ce9d | original 1.1 dedicated server 81d884e1922c | 5ce8f37 (eng) d91c43c60f5c | Matched | Rear facing under phaser bursts from astern and between them, and after a cloak: fills as fast and is left as low |
