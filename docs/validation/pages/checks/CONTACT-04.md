# CONTACT-04: Three ships piled up: over twenty undrawn pairs, damage and ships lost do not differ beyond chance; drawn runs still owed.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Remain touching, separate, reconnect and pile up three ships

**It passes when:** Compare contact cadence, repeated damage, simultaneous deaths and separation

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene pileup) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 SB1-3 (pileup, ebd431b4) and KA1-3 (d9c16759), undrawn. Rule for 20 further undrawn pairs (scene pileup, ebd431b4), set 2 January 02:25 before flying: for each run, the hull lost by each of the three ships and the number of ships destroyed; the 20 runs of ours against the 20 of the original by rank (Mann-Whitney, two-sided), on the total hull lost, each ship's hull lost and the number destroyed; any p below 0.01 is a difference. fights-m0 SD1-20 (40 runs, ebd431b4) under the rule: hull lost in total 248 original, 247 ours (p 0.78); per ship p 0.53, 0.35, 0.030 (the third lost less on ours: 96 against 84); ships destroyed 2.2 against 1.9 (p 0.15). None below 0.01.

**Test or tool:** tests/test_collision_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-pileup-SB1-CONTACT-04"></a>pileup-SB1-CONTACT-04<br><a id="run-pileup-SB2-CONTACT-04"></a>pileup-SB2-CONTACT-04<br><a id="run-pileup-SB3-CONTACT-04"></a>pileup-SB3-CONTACT-04 | 2027-01-01 | three ships piled up | pileup 1 974363cd | original 1.1 dedicated server 81d884e1922c | ebd431b4 | Inconclusive | hull damage varies widely on the original itself; ours lost more in one pair, less in one; one graded different, two inconclusive |
