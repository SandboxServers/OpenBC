# ORD-10: Not tested: the original accepts every shot it is told of, while ours drops damage from destroyed cannons and from shots that come too fast.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-10

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Send a shot from a tube or cannon that is destroyed or disabled or empty on the host, and one at a target that has just gone

**It passes when:** Compare whether the others see it, whether it flies on without a target and whether it does damage

## Proof

The host makes every shot it is told of without testing the weapon and flies it untargeted if the target is unknown. Ours drops the damage of a pulse from a destroyed cannon and of shots that come too fast

**Note:** Found by the source audit of 2026-12-27
