# VIEW-02: A player's own and other ships are reported at matching rates. A player without a ship, and a chosen target, are not compared.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Compare self, target, uninvolved distant third party, shipless and separate system

**It passes when:** Measure each stream independently, base rate for self and target, slower shipless, correct exclusions

## Proof

Over the same recordings the own ship is told of at the full rate on both (original 99 ms, ours 94 ms median), and others by distance as in VIEW-01. A viewer without a ship is told nothing on ours until the next spawn, and a player's target is left out on purpose: neither is measured against the original yet. To do: paired runs with a third player, a shipless one and a target chosen but not shot at

**Finding:** fixed

**Test or tool:** tests/test_state_authority.c

**Issue:** 210

**Fixed or seen in:** 6b8203d
