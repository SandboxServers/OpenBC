# SHIELD-03: A drained shield side refills at the same pace, also under fire for the rear side. Other sides and a damaged generator are untried.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Drain one then all faces, vary generator condition, power and continued fire

**It passes when:** Measure delay, step size, individual recharge rate and cap against stock tracks

## Proof

One facing drained, watched filling at 100, 0 and 75 percent generator power: facing values the same while it fills, in two pairs (scene recharge 4, rf1-recharge to rf3-recharge). In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner. To do: all faces, a damaged generator, continued fire, the rate of each facing. Under fire (scene underfire, en31 to en36, tools/shield_rates.py, build 5ce8f37): a Vor'cha's rear facing, hit in bursts from astern, fills between them and after a cloak at 0.124 to 0.139 percent a second on the original and 0.121 to 0.133 on ours (the rule: 0.128), and each burst leaves it as low, in three pairs. Only the rear facing was hit

**Test or tool:** tests/test_combat_damage.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | one facing drained, watched filling at 100, 0 and 75 percent generator power | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Inconclusive | In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge | 2026-12-28 | one facing drained, watched filling at 100, 0 and 75 percent generator power | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | Facing values the same while it fills |
| <a id="run-en31-underfire"></a>en31-underfire<br><a id="run-en33-underfire"></a>en33-underfire<br><a id="run-en35-underfire"></a>en35-underfire | 2026-12-28 | underfire | underfire 1 add2ce9d | original 1.1 dedicated server 81d884e1922c | 5ce8f37 (eng) d91c43c60f5c | Matched | Rear facing under phaser bursts from astern and between them, and after a cloak: fills as fast and is left as low |
