# FIRE-05: Holding fire through a turn and a power cut behaves alike. Damaged weapons, lost lock and death are not tried.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Hold all groups during turn, power cut, damaged bank, lost lock, death and respawn

**It passes when:** Compare interruption, automatic resumption, retargeting and late observer state

## Proof

Phasers and cannons of a Vor'cha held while it turns away and back, and while their power is cut and given back (scene holdthrough 1, three pairs with the wire recorded, build ab90c7c): on both the phaser start is sent once, cannon bolts stop out of arc and without power and come back with no new press, and the bolts passed on agree in every step but for one shot's timing. The grader's differences are step-end hull and shield readings during fire. To do: damaged bank, lost lock (cloak), death and respawn, a late observer

**Test or tool:** tests/test_held_weapons.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-mp1"></a>mp1<br><a id="run-mp2"></a>mp2<br><a id="run-mp3"></a>mp3 | 2026-12-28 | holdthrough 3 | holdthrough 3 46eb5cea | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 14 steps, 3 runs of the original |
| <a id="run-mk3"></a>mk3 | 2026-12-28 | holdthrough 1 | holdthrough 1 f4786d79 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 13 steps, the first that differs is 'fire tertiary 1', 3 runs of the original |
| <a id="run-mk2"></a>mk2 | 2026-12-28 | holdthrough 1 | holdthrough 1 f4786d79 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Inconclusive | INCONCLUSIVE: 13 steps, 3 runs of the original |
| <a id="run-mk1"></a>mk1 | 2026-12-28 | holdthrough 1 | holdthrough 1 f4786d79 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 13 steps, the first that differs is 'wait', 3 runs of the original |
