# FIRE-05: Holding fire through a turn, a power cut, a lost lock and death sends the same shots. A destroyed bank's firing flag differs, by damage only the lab can do; real damage is untried.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hold all groups during turn, power cut, damaged bank, lost lock, death and respawn

**It passes when:** Compare interruption, automatic resumption, retargeting and late observer state

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 9 runs listed here (scene holdhurt) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Phasers and cannons of a Vor'cha held while it turns away and back, and while their power is cut and given back (scene holdthrough 1, three pairs with the wire recorded, build ab90c7c): on both the phaser start is sent once, cannon bolts stop out of arc and without power and come back with no new press, and the bolts passed on agree in every step but for one shot's timing. The grader's differences are step-end hull and shield readings during fire. To do: damaged bank, lost lock (cloak), death and respawn, a late observer fights-m0 QC1-3 (holdhurt, d9c16759): shields alike; the firing flag stays on ours after the host destroys the bank; no stop for phasers is sent by either server.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-holdhurt-QC1-FIRE-05"></a>holdhurt-QC1-FIRE-05<br><a id="run-holdhurt-QC2-FIRE-05"></a>holdhurt-QC2-FIRE-05<br><a id="run-holdhurt-QC3-FIRE-05"></a>holdhurt-QC3-FIRE-05 | 2027-01-01 | bank destroyed and repaired, lock lost, death, held fire | holdhurt 2 960de2dd | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | the target's shields alike after every step; after the host destroys the only beam bank, some screens on ours still show the phaser system as firing, none on the original |
| <a id="run-mp1"></a>mp1<br><a id="run-mp2"></a>mp2<br><a id="run-mp3"></a>mp3 | 2026-12-28 | holdthrough 3 | holdthrough 3 46eb5cea | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 14 steps, 3 runs of the original |
| <a id="run-mk3"></a>mk3 | 2026-12-28 | holdthrough 1 | holdthrough 1 f4786d79 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 13 steps, the first that differs is 'fire tertiary 1', 3 runs of the original |
| <a id="run-mk2"></a>mk2 | 2026-12-28 | holdthrough 1 | holdthrough 1 f4786d79 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Inconclusive | INCONCLUSIVE: 13 steps, 3 runs of the original |
| <a id="run-mk1"></a>mk1 | 2026-12-28 | holdthrough 1 | holdthrough 1 f4786d79 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 13 steps, the first that differs is 'wait', 3 runs of the original |
