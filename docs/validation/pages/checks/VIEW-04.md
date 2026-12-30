# VIEW-04: A distant ship's path looks the same on both. What is sent on the network for it is not checked.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hold still then turn one axis, alter speed and move far enough to renew base

**It passes when:** Decode flags, payload order, compression error, idle refresh and per-recipient baselines

## Proof

Scene farflight, 3 flights each (fights-world/r7d*, bin10): still, turning one axis, then out to 615 units from the watcher at full ahead, a turn and a stop there. The watcher's picture against the owner's path, ours and original alike: within 0.1 units up to 343 units (median at most 0.12 beyond, most 3.4 and 3.5), nose 99th percentile 38 and 39 degrees beyond 343 (the turn made there) and at most 2 closer. Not checked in the packets: when each side renewed the position's base

**Test or tool:** tests/test_state_authority.c
