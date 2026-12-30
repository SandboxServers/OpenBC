# SHIELD-01: Near the seams of a Warbird the same shield takes a phaser hit on both, at six places. Tall hulls, the lower and rear seams, and turned or banked ships are not flown.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hit each facing, seams and corners on flat and tall hulls, rotate and bank

**It passes when:** Compare ellipsoid intersection, selected face and impacted part for beam, pulse and torpedo

## Proof

30 December, scenes seamw1 to seamw6 (tags VF, one pair each, flown undrawn, pilot fd340aaedc77 handed in with --new-pilot): a Sovereign at about 40 from a Warbird, from the front above (two heights), front right, right above, front left above and right. The shield that fell was the same on both at all six, by 11 to 13 percent, within one reading step. By the source the rule is alike: the facing is taken from the point met on the shield bubble, and under a tenth the hit goes to the hull. Flying the shooter from place to place in one run does not work on the original: its server flies its own copy of the ship, which a jump leaves elsewhere (scenes seamswarbird and seamsgalaxy, void). To do: a Galaxy, seams below and behind, a banked target, torpedoes.

**Test or tool:** tests/test_combat_damage.c
