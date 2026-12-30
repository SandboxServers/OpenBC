# REPAIR-01: Systems hit again while they wait or are worked on, and then the hull, are repaired in the same order and to the same health on both. Child systems and what the player sees are not tried.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Damage one system repeatedly, multiple children, parent and hull

**It passes when:** Compare queue membership, auto-add, duplicates, eligibility and UI

## Proof

30 December, scene repairagain (tags VN, 3 pairs, flown undrawn, reference pilot): six systems of a Sovereign damaged, then one waiting tube hit twice more and one being repaired once more, then the hull, and 90 s without fire. The same parts began to be repaired at the same seconds (within one) and stood at the same health at the end (within one reading step). To do: damage to a group and its children by fire, the repair list on the player's screen.

**Test or tool:** tests/test_repair_completion_events.c
