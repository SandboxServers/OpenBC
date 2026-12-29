# CONTACT-02: A slow ramming from behind ends alike, and first touch is close for four ship pairs. Head-on and high speed are untried.

[All checks](../README.md) > [Ramming and environments](../categories/ramming-and-environments.md) > CONTACT-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Head-on, glancing, rear-end and unequal masses at low and high relative speed

**It passes when:** Measure each hull, local parts, shields, impulse, rotation and credited cause

## Proof

Rear-end at low speed, unequal masses: where the ships come to rest and what the ram takes, the same, in three pairs (scene ram 1, c1-ram to c3-ram, build 884d789). To do: head-on, glancing, high speed. Where two ships first touch, from 8 sides for four pairs of ships, is within 0.4 units of the original (tools/contact.py)

**Note:** Scene ram, a small known remainder: Alpha ends about 0.02 short of the original's. Counted over recorded runs at 1x: original y 10.064 mean (302 runs), ours 10.046 (121 older builds) and 10.041 (17 with 5ba0f88); sped up 10.064 (233) against 10.020 (189 older). Where it ends goes with the hull reading alone: at 94.12 original 10.055, ours 10.043-10.052; at 94.51 10.117 against 10.103-10.125. Ours reads the lighter hit (94.51 or more) less often, so the client hits a little harder; in the four tapped pairs the force Alpha reported was 73-84 original and 77-87 ours. No server cause found.

**Test or tool:** tests/test_collision_damage.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | rear-end at low speed, unequal masses | ram 1 dce81ae1 | 884d789 (bin27) | Matched | Where the ships come to rest and what the ram takes, the same |
| 2026-12-27 | rear-end at low speed, unequal masses | ram 1 dce81ae1 | 884d789 (bin27) | Matched | Where the ships come to rest and what the ram takes, the same |
| 2026-12-27 | rear-end at low speed, unequal masses | ram 1 dce81ae1 | 884d789 (bin27) | Matched | Where the ships come to rest and what the ram takes, the same |
