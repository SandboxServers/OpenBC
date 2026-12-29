# HOST-13: Unusual server browser questions get the same answers as from the original. Very long answers are only covered by our own test.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-13

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Send a query with several keys, one with echo, one with secure and a key together, one unknown, and one whose answer passes 1350 bytes

**It passes when:** Each key answered once in order, long answers in numbered parts, final only at the end, own rising queryid

## Proof

Several keys, echo, secure alone and with keys, unknown, a key without its closing backslash and packets (four numbered parts): the same answers as the original in three pairs (q8 to q10). An answer past 1350 bytes takes a fuller lobby than was flown; ours splits it in tests/test_gamespy.c

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 2b93227
