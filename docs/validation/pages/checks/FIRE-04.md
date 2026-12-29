# FIRE-04: Firing with no target, out of range, or through a cloak behaves alike. Manual aim and subsystem aim are not tried.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Fire without lock, with manual aim, at moving subsystem and out of range

**It passes when:** Match launch eligibility, orientation, fallback target and shots actually created

## Proof

The three fire buttons with no target and with one 400 units off (scene nolock 3 and 4, three pairs each with the wire recorded). No step differs in what is fired or sent. The one difference in readings, whether the torpedoes from 400 units have landed by the last reading, the original's own runs show too (nolock 4). nolock 1 on 81c5a65 (four ours against four originals, nk): the shields agree; single systems differ by 0.4 to 0.8 either way, unconfirmed. A lock lost to a cloak (29 Dec, scene cloaklock 1, four pairs, fights-combat CK1 to CK4): phasers and torpedoes held on a Warbird through its cloak and decloak; on both the lock drops at the cloak, the phasers stop and do not start again by themselves, and the target is back after the decloak. To do: manual aim, a moving subsystem

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-29 | nolock 1 | nolock 1 bb3a881e | work/pr-11 81c5a65 (bin30) | Inconclusive | TO BE CONFIRMED: 15 steps, the first that differs is 'fire primary 0', 4 runs of the original |
| 2026-12-29 | nolock 1 | nolock 1 bb3a881e | work/pr-11 81c5a65 (bin30) | Inconclusive | INCONCLUSIVE: 15 steps, 4 runs of the original |
| 2026-12-29 | nolock 1 | nolock 1 bb3a881e | work/pr-11 81c5a65 (bin30) | Inconclusive | TO BE CONFIRMED: 15 steps, the first that differs is 'fire primary 1', 4 runs of the original |
| 2026-12-29 | nolock 1 | nolock 1 bb3a881e | work/pr-11 81c5a65 (bin30) | Inconclusive | TO BE CONFIRMED: 15 steps, the first that differs is 'fire primary 0', 4 runs of the original |
| 2026-12-28 | nolock 4 | nolock 4 09fd6cbd | work/pr-8 b33f053 (bin19), b33f053 (work/pr-8) 9a79ea287a54 | Inconclusive | INCONCLUSIVE: 22 steps, 3 runs of the original |
| 2026-12-28 | nolock 4 | nolock 4 09fd6cbd | work/pr-8 b33f053 (bin19), b33f053 (work/pr-8) 9a79ea287a54 | Inconclusive | INCONCLUSIVE: 22 steps, 3 runs of the original |
| 2026-12-28 | nolock 4 | nolock 4 09fd6cbd | work/pr-8 b33f053 (bin19), b33f053 (work/pr-8) 9a79ea287a54 | Inconclusive | INCONCLUSIVE: 22 steps, 3 runs of the original |
| 2026-12-28 | nolock 3 | nolock 3 6172594a | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Inconclusive | INCONCLUSIVE: 21 steps, 3 runs of the original |
| 2026-12-28 | nolock 3 | nolock 3 6172594a | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Different | DIFFERENT: 21 steps, the first that differs is 'wait', 3 runs of the original |
| 2026-12-28 | nolock 3 | nolock 3 6172594a | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Different | DIFFERENT: 21 steps, the first that differs is 'wait', 3 runs of the original |
| 2026-12-28 | nolock 1 | nolock 1 bb3a881e | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 15 steps, the first that differs is 'fire secondary 1', 3 runs of the original |
| 2026-12-28 | nolock 1 | nolock 1 bb3a881e | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 15 steps, the first that differs is 'fire secondary 1', 3 runs of the original |
| 2026-12-28 | nolock 1 | nolock 1 bb3a881e | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 15 steps, the first that differs is 'fire tertiary 1', 3 runs of the original |
