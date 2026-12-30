# VIEW-01: How often ships are reported at each distance now matches the original. The exact distance edges are not tested.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Cross 170, 228 and 343 in both directions at just below, equal and above

**It passes when:** For ordinary broadband compare nominal 100, 200, 500 and 1000 ms intervals and actual jitter

## Proof

Ours sent ten updates a second at every distance until 6b8203d. Now held against the original over 175 games recorded with --tap (tools/update_rates.py): median time between updates about a ship under 170, 170 to 228, 228 to 343 and over 343 units, original 99, 200, 499, 996 ms; ours 94, 201, 498, 990 ms. The exact edges are not tested (samples within 5 units of one are left out). To do: flights just below, at and above 170, 228 and 343, both ways across

**Finding:** fixed

**Note:** Prior c483f14 flat rate

**Test or tool:** tests/test_state_authority.c

**Issue:** 210

**Fixed or seen in:** 6b8203d
