# FIRE-04: Firing with no target, out of range, through a cloak or at a moving ship's subsystem behaves alike as far as measured; manual aim is not tried.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Fire without lock, with manual aim, at moving subsystem and out of range

**It passes when:** Match launch eligibility, orientation, fallback target and shots actually created

## Proof

**Undrawn, not proven the same as drawn:** 7 of the 16 runs listed here (scene aimmoving, nolock) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

The three fire buttons with no target and with one 400 units off (scene nolock 3 and 4, three pairs each with the wire recorded). No step differs in what is fired or sent. The one difference in readings, whether the torpedoes from 400 units have landed by the last reading, the original's own runs show too (nolock 4). nolock 1 on 81c5a65 (four ours against four originals, nk): the shields agree; single systems differ by 0.4 to 0.8 either way, unconfirmed. A lock lost to a cloak (29 Dec, scene cloaklock 1, four pairs, fights-combat CK1 to CK4): phasers and torpedoes held on a Warbird through its cloak and decloak; on both the lock drops at the cloak, the phasers stop and do not start again by themselves, and the target is back after the decloak. To do: manual aim, a moving subsystem fights-m0 RA1-3 (aimmoving, d9c16759), undrawn: shields alike within 1, grader inconclusive.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-aimmoving-RA1-FIRE-04"></a>aimmoving-RA1-FIRE-04<br><a id="run-aimmoving-RA2-FIRE-04"></a>aimmoving-RA2-FIRE-04<br><a id="run-aimmoving-RA3-FIRE-04"></a>aimmoving-RA3-FIRE-04 | 2027-01-01 | aim at a subsystem of a moving ship | aimmoving 1 489254da | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | the target's shields alike within 1 point on all three; the grader finds one step unclear (the ship hurt on one side only, as in some games of the original) |
| <a id="run-nk1"></a>nk1<br><a id="run-nk4"></a>nk4 | 2026-12-29 | nolock 1 | nolock 1 bb3a881e | original 1.1 dedicated server 81d884e1922c | work/pr-11 81c5a65 (bin30) | Inconclusive | TO BE CONFIRMED: 15 steps, the first that differs is 'fire primary 0', 4 runs of the original |
| <a id="run-nk3"></a>nk3 | 2026-12-29 | nolock 1 | nolock 1 bb3a881e | original 1.1 dedicated server 81d884e1922c | work/pr-11 81c5a65 (bin30) | Inconclusive | INCONCLUSIVE: 15 steps, 4 runs of the original |
| <a id="run-nk2"></a>nk2 | 2026-12-29 | nolock 1 | nolock 1 bb3a881e | original 1.1 dedicated server 81d884e1922c | work/pr-11 81c5a65 (bin30) | Inconclusive | TO BE CONFIRMED: 15 steps, the first that differs is 'fire primary 1', 4 runs of the original |
| <a id="run-mt1"></a>mt1<br><a id="run-mt2"></a>mt2<br><a id="run-mt3"></a>mt3 | 2026-12-28 | nolock 4 | nolock 4 09fd6cbd | original 1.1 dedicated server 81d884e1922c | work/pr-8 b33f053 (bin19), b33f053 (work/pr-8) 9a79ea287a54 | Inconclusive | INCONCLUSIVE: 22 steps, 3 runs of the original |
| <a id="run-mp3"></a>mp3 | 2026-12-28 | nolock 3 | nolock 3 6172594a | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Inconclusive | INCONCLUSIVE: 21 steps, 3 runs of the original |
| <a id="run-mp1"></a>mp1<br><a id="run-mp2"></a>mp2 | 2026-12-28 | nolock 3 | nolock 3 6172594a | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Different | DIFFERENT: 21 steps, the first that differs is 'wait', 3 runs of the original |
| <a id="run-mj2"></a>mj2<br><a id="run-mj3"></a>mj3 | 2026-12-28 | nolock 1 | nolock 1 bb3a881e | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 15 steps, the first that differs is 'fire secondary 1', 3 runs of the original |
| <a id="run-mj1"></a>mj1 | 2026-12-28 | nolock 1 | nolock 1 bb3a881e | original 1.1 dedicated server 81d884e1922c | work/combat-damage, ab90c7c (bin17) dba53dd813f8 | Different | DIFFERENT: 15 steps, the first that differs is 'fire tertiary 1', 3 runs of the original |
