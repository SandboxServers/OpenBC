# FIRE-01: Tapping, holding, releasing and switching targets with the fire button behaves like the original.

[All checks](../README.md) > [Shared weapon controls](../categories/shared-weapon-controls.md) > FIRE-01

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Tap, hold, release, repeat start and release after switching targets

**It passes when:** Compare first and last fire, selected weapon, one stop and no lingering beam

## Proof

Tap, hold, release, a second press while held and release after changes of target (scene refire 5, three pairs, next2 322a169): all matched, and in the banks' own log the same banks start and stop within about 0.2 s. Which weapon is selected and the other two groups held across a change of target: scene stopone. The taps are not read on the screen, only in the banks' log. A lit strip at 3 of 5 charge or more fired on every press inside the arc, and one under 3 gave no beam until it reached 3, on both (same scenes). Renewed on 53602b3 (scene controls, speed 4): 3 of 3 pairs matched. The originals were flown new with the built clock helper: the earlier originals' helper cannot fly on the farm's seats. 2 January: some runs flew a pilot with no proof: 69d7cc (its other runs are on 2b1781). 2 January: the pilots c27bac03724a and 08a52318d478 are proven (pilot-proofs.md), so its runs on them count. 2 January, lost lines: one of the three drawn refire pairs on af0b9d44 (j401d-31) does not count.

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-j401u-11-controls"></a>j401u-11-controls<br><a id="run-j401u-21-controls"></a>j401u-21-controls<br><a id="run-j401u-31-controls"></a>j401u-31-controls | 2027-01-02 | primary start and release on one target | controls 2 d438f5d5 | original 1.1 dedicated server | af0b9d44 00fc2be6aaf3 | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the beam stepping of #401 |
| <a id="run-j401d-31-refire"></a>j401d-31-refire | 2027-01-02 | refire 5 | refire 5 e11ffbdd | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Inconclusive | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the beam stepping of #401 |
| <a id="run-j401d-11-refire"></a>j401d-11-refire<br><a id="run-j401d-21-refire"></a>j401d-21-refire | 2027-01-02 | refire 5 | refire 5 e11ffbdd | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Matched | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the beam stepping of #401 |
| <a id="run-mp1"></a>mp1<br><a id="run-mp2"></a>mp2<br><a id="run-mp3"></a>mp3 | 2026-12-28 | refire 5 | refire 5 e11ffbdd | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 18 steps, 3 runs of the original |
| <a id="run-mh1"></a>mh1<br><a id="run-mh3"></a>mh3 | 2026-12-28 | refire 3 | refire 3 af684611 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 19 steps, 3 runs of the original |
| <a id="run-mh2"></a>mh2 | 2026-12-28 | refire 3 | refire 3 af684611 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 19 steps, the first that differs is 'fire primary 1', 3 runs of the original |
| <a id="run-mg2"></a>mg2<br><a id="run-mg3"></a>mg3 | 2026-12-28 | refire 2 | refire 2 48c4d995 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 18 steps, the first that differs is 'fire primary 1', 3 runs of the original |
| <a id="run-mg1"></a>mg1 | 2026-12-28 | refire 2 | refire 2 48c4d995 | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 18 steps, 3 runs of the original |
| <a id="run-mf1"></a>mf1<br><a id="run-mf2"></a>mf2<br><a id="run-mf3"></a>mf3<br><a id="run-mf5"></a>mf5<br><a id="run-mf6"></a>mf6 | 2026-12-28 | refire 1 | refire 1 b0d99bdd | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Inconclusive | INCONCLUSIVE: 15 steps, 6 runs of the original |
| <a id="run-mf4"></a>mf4 | 2026-12-28 | refire 1 | refire 1 b0d99bdd | original 1.1 dedicated server 81d884e1922c | work/combat-damage, 33fbb87 (bin16) e3e55c1670f7 | Different | DIFFERENT: 15 steps, the first that differs is 'fire primary 1', 6 runs of the original |
| <a id="run-z1-controls"></a>z1-controls<br><a id="run-z2-controls"></a>z2-controls<br><a id="run-z3-controls"></a>z3-controls | 2026-12-27 | primary start and release on one target | controls 2 d438f5d5 | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | Phasers on and off and the Sovereign shield falling, the same |

## What changed since

- 3e2b799 Late joiners are sent each projectile's kind as its script names it
- e33fe30 Review: modules of the older interface refused, 96 banks past the shields, settings' lines, farm limits, pyc15
- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 96cd0e3 Mission5: the starbase's death scores and ends the round
