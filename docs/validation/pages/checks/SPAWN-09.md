# SPAWN-09: A ship appearing on a leftover wreck is thrown off course on both; ours now removes the wreck first, on purpose. Other hulls and delays are untried.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Respawn same and different hulls immediately and after delay

**It passes when:** Compare timer, selection UI, reset resources, new identity, old tracks and queued events

## Proof

A new ship that appears on a wreck a screen still holds is thrown off on that screen for the rest of its life, on both (8 runs each of the recordings with more than 40 units for 20 s or more); per respawn in scenes flown on both, a client's copy flew off 3 times in 2,448 on the original and 10 in 2,714 on ours (old builds among them), too few to call a difference. Identity: after a restart in scene starbase the original gives the new starbase and the first player's new ship one number (5 of 14 runs; ours 0 of 17; original-defects.md). With today's server (35068fb; scenes deaths x8 and match x6 on each, speed 2): a new ship thrown after 1 of 170 respawns on ours and 0 of 168 on the original, and no hull, shield, system or missing-ship disagreement on either. To do: different hulls, delays On unless --keep-wrecks, a wanted difference (decided 2026-12-28): removing the wreck before the new ship is announced: forced by freezing the viewer over a death, thrown 8 of 8 without, 0 of 8 with (fights-world/k*). A newcomer in a seat whose wreck burns now waits for it: with the number given again at once, the stock watcher's game crashed 6 of 10 (ours, --keep-wrecks), 0 of 10 with the wait, 0 of 34 on the original (world-consistency.md)

**Test or tool:** tests/test_ship_init_parity.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | match | match 2 40465b72 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | match | match 2 40465b72 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | ours: one new ship thrown on one screen for 71 s; original: none |
| 2026-12-28 | match | match 2 40465b72 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | match | match 2 40465b72 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | match | match 2 40465b72 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | match | match 2 40465b72 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
| 2026-12-28 | deaths | deaths 3 ada31ee0 | 35068fb world (bin1) 0ee730a219bd | In progress | no new ship thrown on either |
