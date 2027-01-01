# VIEW-07: One step of the scene misses its rule on both servers; stays open.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Owner predicts health, ammunition and power while host sees simultaneous damage

**It passes when:** Determine writer for each field and what returns to owner versus observers

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2damaged, three pairs: after every step owner and other screen agree in hull, parts, ammunition and power, and in shields within 2.75 points on the original and 1.57 on ours (targets differ, being each screen's own). Hull was never hit, so who writes hull and system health is not determined. The kinds of field in the packets were not re-read. 1 January, version 2 of the scene, three drawn flights of each server, all steps done (m2-drawn-world, world consistency's; read again by evidence engineering with its own code). After every step owner and other agree in hull and shields within 8 points, ammunition and power, except 1 s after the host set the hull to half (step 9), where the other screen still shows it whole: one of three on the original, two of three on ours. Needs a longer watch at that step. The kinds of field in the packets were not re-read.

**Test or tool:** tests/test_state_authority.c
