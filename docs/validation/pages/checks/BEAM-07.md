# BEAM-07: Each phaser now hits with its own size, so rear torpedo tubes stay whole. No paired run compares the systems yet.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hold the beam of each ship on a Sovereign from behind and from the side

**It passes when:** The same systems lose health on both hosts, among them the aft tubes and those next to the warp core

## Proof

Before 6e85cbf every beam hit had a radius of 0.25 and the Sovereign's aft tubes fell to 17 to 24 percent, where the original keeps them whole (k runs). Each bank now has its script's radius. To do: paired runs that look at the systems, which no scene's verdict does yet

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Issue:** 219

**Fixed or seen in:** 6e85cbf
