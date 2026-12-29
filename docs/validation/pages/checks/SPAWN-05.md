# SPAWN-05: A late joiner now sees holes shot into hulls. They have not been compared hole by hole, nor during a death.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join after repeated hull hits and during death

**It passes when:** Compare object before damage history, geometry, visible state and cleanup without duplicate damage

## Proof

Ours did not tell a late joiner of holes in a hull; it does now. In a game the original tells 36 holes in three runs of the scene holes, ours 32 to 35 in four counting runs; the difference is in how many shots landed before the join, not in what is kept. Not compared hole by hole. To do: that, a third smaller radius the original sent once, and a join during death (fights-life)

**Finding:** fixed

**Test or tool:** tests/test_ship_init_parity.c

**Issue:** 212

**Fixed or seen in:** 4d49f99

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | holes | holes 1 60ac68ff | 25b408d (lifecycle) fa08adda0a88 | Inconclusive | Holes told to the joiner: original 36; ours 33 in h3, none counted in h1 and h2 |
| 2026-12-27 | holes | holes 1 60ac68ff | 25b408d (lifecycle) fa08adda0a88 | Inconclusive | Holes told to the joiner: original 36; ours 33 in h3, none counted in h1 and h2 |
| 2026-12-27 | holes | holes 1 60ac68ff | 25b408d (lifecycle) fa08adda0a88 | Inconclusive | Holes told to the joiner: original 36; ours 33 in h3, none counted in h1 and h2 |
