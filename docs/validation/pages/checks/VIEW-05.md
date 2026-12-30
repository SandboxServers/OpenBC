# VIEW-05: A late joiner sees a damaged, cloaked ship as its owner does. Joining from far away or in the middle of a fight is not tried.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Damage many parts and cloak while near and distant observers join

**It passes when:** Measure each recipient's health cursor, full cycle age, cloak before health, missing or duplicate parts

## Proof

Scene latehealth, flown as version 1 and judged by version 2: a player who leaves and rejoins while a damaged ship is cloaked sees its cloak, hull and the health of every system as its owner does, 3 of 3 on ours, graded MATCHED against 3 runs of the original (docs/validation/world-consistency.md). Not flown: an observer far away, joining while the damage is still being done, the age of a full update cycle

**Test or tool:** tests/test_state_authority.c
