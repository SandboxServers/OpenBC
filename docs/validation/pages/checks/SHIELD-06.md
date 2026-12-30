# SHIELD-06: A newcomer sees the same shield values as everybody else while a facing shot down to a seventh refills. A facing at zero and the values on the wire are not tried.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Late join with one face breached and another charging

**It passes when:** Compare normalized levels, quantization, switch state and full correction

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 9 runs listed here (scene shieldraise) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Somebody joins while a drained facing is charging, shields lowered: the newcomer sees the same facing values and switch state, in two pairs (scene recharge 4, rf1-recharge to rf3-recharge). In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner. Farm 2026-12-30, scene shieldraise 2 (torpedoes and phasers, rear facing to 14 percent with hull damage behind it, lowered, two joins, raised), six pairs: the facing is alike everywhere. Open: in three of our six first bursts the aft torpedo tube fell to 94.1, below the lowest of the six originals (94.9 to 96.5); what is repaired next follows from that, and the original did the same in its one run that fell to 94.9. To do: a facing at zero, the quantization read off the wire, how much leaks through a nearly drained facing

**Test or tool:** tests/test_combat_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m11x1-shieldraise"></a>m11x1-shieldraise<br><a id="run-m11x2-shieldraise"></a>m11x2-shieldraise<br><a id="run-m11x3-shieldraise"></a>m11x3-shieldraise<br><a id="run-m11x5-shieldraise"></a>m11x5-shieldraise<br><a id="run-m11x6-shieldraise"></a>m11x6-shieldraise | 2026-12-30 | a newcomer joins with the rear facing shot down to a seventh | shieldraise 2 3b3fc89c | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Inconclusive | Rear facing alike at every step on every screen. Other readings (damage and repair of the aft tube and tractor) not decided against the six originals. |
| <a id="run-m11x4-shieldraise"></a>m11x4-shieldraise | 2026-12-30 | a newcomer joins with the rear facing shot down to a seventh | shieldraise 2 3b3fc89c | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Matched | Rear facing alike at every step on every screen. All steps matched. |
| <a id="run-rf3-recharge"></a>rf3-recharge | 2026-12-28 | somebody joins while a drained facing is charging, shields lowered | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Inconclusive | In the third pair ours charged a lowered facing about three times faster (78.8 against 70 percent at the join); the original does the same in 2 of its 9 runs of versions 2 to 4, ours in 3 of 9: a shield's charge is worked out by the game of the ship's owner |
| <a id="run-rf1-recharge"></a>rf1-recharge<br><a id="run-rf2-recharge"></a>rf2-recharge | 2026-12-28 | somebody joins while a drained facing is charging, shields lowered | recharge 4 3802d644 | original 1.1 dedicated server 81d884e1922c | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | The newcomer sees the same facing values and switch state |
