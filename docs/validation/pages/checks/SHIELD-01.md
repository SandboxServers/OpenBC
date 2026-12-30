# SHIELD-01: Near the seams of a Warbird the same shield takes a phaser hit on both, at six places. Tall hulls, the lower and rear seams, and turned or banked ships are not flown.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hit each facing, seams and corners on flat and tall hulls, rotate and bank

**It passes when:** Compare ellipsoid intersection, selected face and impacted part for beam, pulse and torpedo

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene seamw1, seamw2, seamw3, 3 more) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

30 December, scenes seamw1 to seamw6 (tags VF, one pair each, flown undrawn, pilot fd340aaedc77 handed in with --new-pilot): a Sovereign at about 40 from a Warbird, from the front above (two heights), front right, right above, front left above and right. The shield that fell was the same on both at all six, by 11 to 13 percent, within one reading step. By the source the rule is alike: the facing is taken from the point met on the shield bubble, and under a tenth the hit goes to the hull. Flying the shooter from place to place in one run does not work on the original: its server flies its own copy of the ship, which a jump leaves elsewhere (scenes seamswarbird and seamsgalaxy, void). To do: a Galaxy, seams below and behind, a banked target, torpedoes.

**Test or tool:** tests/test_combat_damage.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-VF1-seamw6"></a>VF1-seamw6 | 2026-12-30 | seam place 6 | seamw6 1 04dcb23c | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Inconclusive | The same shield fell on both, as deep within one point. |
| <a id="run-VF1-seamw5"></a>VF1-seamw5 | 2026-12-30 | seam place 5 | seamw5 1 51b72cb4 | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Inconclusive | The same shield fell on both, as deep within one point. |
| <a id="run-VF1-seamw4"></a>VF1-seamw4 | 2026-12-30 | seam place 4 | seamw4 1 ae638204 | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Inconclusive | The same shield fell on both, as deep within one point. |
| <a id="run-VF1-seamw3"></a>VF1-seamw3 | 2026-12-30 | seam place 3 | seamw3 1 3edc6d55 | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Inconclusive | The same shield fell on both, as deep within one point. |
| <a id="run-VF1-seamw2"></a>VF1-seamw2 | 2026-12-30 | seam place 2 | seamw2 1 a7eb31db | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Inconclusive | The same shield fell on both, as deep within one point. |
| <a id="run-VF1-seamw1"></a>VF1-seamw1 | 2026-12-30 | seam place 1 | seamw1 1 2c28e94e | original 1.1 dedicated server 81d884e1922c | 7ebc4e0c (bin69) 8fee56154887 | Inconclusive | The same shield fell on both, as deep within one point. |
