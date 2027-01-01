# SPAWN-04: A late joiner is told of torpedoes and pulse shots in flight, as by the original. A held tractor beam is shown to a newcomer by neither. A held phaser beam is not tried.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join during held beam, tractor, torpedo and pulse flight

**It passes when:** Check eligible live objects, firing attempts, mode, remaining life, first contact and no double launch

## Proof

Ours did not tell a late joiner of torpedoes in flight; it does now. In a game, join during torpedo fire: the original sends the joiner 1 to 2 torpedoes (three runs), ours 1 (one run); test torpedo_object_as_the_original.. 31 December, build dc22653c, farm: torpedojoin 3, three pairs: at every one of 12 joins with torpedoes in flight both servers send the newcomer 2. pulsejoin 3, three pairs: both send pulse shots when one is in flight at the join (a short flight; original 2 of 3 runs, ours 1 of 3). heldlate 1, three pairs: Alpha holds the tractor beam and the newcomer's game shows none, on both. To do: a held phaser beam (the holder's had stopped before the join)

**Finding:** fixed

**Test or tool:** tests/test_ship_init_parity.c

**Issue:** 211

**Fixed or seen in:** 4d49f99

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-r1-evening"></a>r1-evening | 2026-12-27 | evening | evening 2 a3d82418 | original 1.1 dedicated server 81d884e1922c | 03af467 (lifecycle) af6c3800aa27 | Inconclusive | Join during torpedo fire: original 1 to 2 torpedoes and 25 to 26 holes to the joiner, ours 1 and 23 |
