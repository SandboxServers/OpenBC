# VIEW-07: Owner and other screen agree while shields are hit; hull damage is not flown.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Owner predicts health, ammunition and power while host sees simultaneous damage

**It passes when:** Determine writer for each field and what returns to owner versus observers

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2damaged, three pairs: after every step owner and other screen agree in hull, parts, ammunition and power, and in shields within 2.75 points on the original and 1.57 on ours (targets differ, being each screen's own). Hull was never hit, so who writes hull and system health is not determined. The kinds of field in the packets were not re-read.

**Test or tool:** tests/test_state_authority.c
