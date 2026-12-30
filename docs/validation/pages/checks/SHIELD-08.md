# SHIELD-08: A newcomer sees lowered shields the same before and after they are raised. Raising them without power cannot be done with the alert level: it gives the generator its power back, on both.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join while a ship has its shields lowered, then raise them with no power given to them

**It passes when:** The newcomer sees the same shields as everybody else, before and after

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here (scene shieldraise) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Somebody joins while the shields are lowered, then they are raised: the newcomer sees the same facing before and after, in two pairs (scene recharge 4, rf1-recharge to rf3-recharge). In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner. Farm 2026-12-30, scene shieldraise 1, three pairs matched: generator set to 0 while lowered, a newcomer, the raise (generator back to 100 by itself on both), another newcomer. Undrawn only; a raise with a dead reactor or damaged generator is not tried.

**Note:** Astra's review of 6683ce6

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m10x1-shieldraise"></a>m10x1-shieldraise<br><a id="run-m10x2-shieldraise"></a>m10x2-shieldraise<br><a id="run-m10x3-shieldraise"></a>m10x3-shieldraise | 2026-12-30 | lowered by the alert level, somebody joins, raised, somebody joins | shieldraise 1 193e469b | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Matched | The newcomer sees the same facings before and after the raise; the grader matched all 13 steps. |
| <a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | somebody joins while the shields are lowered, then they are raised | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Inconclusive | In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge | 2026-12-28 | somebody joins while the shields are lowered, then they are raised | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | The newcomer sees the same facing before and after |
