# ORD-07: Launch near hull, through gaps, past intercepting friend, near planet and at fast crossing ship

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-07

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Not looked at.

## What is checked

**Do:** Launch near hull, through gaps, past intercepting friend, near planet and at fast crossing ship

**It passes when:** Compare swept first contact, tunneling, proximity, damage radius and explosion

## Proof

None yet.

**Note:** A torpedo through a weak shield (fix f1558ae): the original takes the shield's share, keeps the rest on the torpedo with its blast smaller by the same share, and hurts the hull when the torpedo gets there. Ground: the rebuilt source (Torpedo::DetectCollision), and recorded: roster4 r4t, 6 runs, the Sovereign's hull fell about 1 s after the shield (0.5 once) behind a Kessok's positron torpedo. The hit tests of one step number two at most, so a torpedo that goes shield and hull in one step has no further hit for what a lost system could not absorb; one that reaches the hull in a later step has. The case of the same step is from the source alone, not recorded, and changes damage only there. A torpedo that meets the hull with the facing down has its further hit as before, on the original too: teamshits h2, h5, h6 and h7 logged the killing 1400 torpedo twice at one instant, the second with 781 to 1349 and the radius shrunk, and the points came to 1628-1691 against 1439-1448 without. Homing at a target flying straight (scene torpstraight 2, tv1-tv5 in fights-combat, one antimatter torpedo a shot, 20 a side): the hits spread the same, 3.22-4.20 behind the middle on the original and 3.22-4.26 on ours, median distance from the middle 4.16 on both; ours lies about 0.1 farther out to the side. No extra scatter.

**Test or tool:** tests/test_held_weapons.c
