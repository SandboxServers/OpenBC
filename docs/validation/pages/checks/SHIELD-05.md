# SHIELD-05: Lowered shields let shots through on both, and both can miss a player's shield switch. A damaged generator is untried.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Lower and raise manually during attack, alerts and generator loss

**It passes when:** Compare transition, retained charge, damage route and restoration

## Proof

Lowered shields let shots through, as on the original, in three pairs (sh4 to sh6): lowered with the alert level, shot at, raised, shot at again, the same at every step. A client may keep the switch to itself, by a flag the original never sets: then the host does not know, on both servers. Packets (scene alertburst, six alert changes each way, enc and end): the player's game itself sends none for that system, the whole flight through, so no server could know; which systems stay silent differs from one game start to the next To do: generator disabled and repaired, and the switch used apart from the alert level

**Finding:** checked

**Note:** Open difference (scene shields, step 'fire secondary 0'): the original hurts Beta's Star Warp (system 31) in 68 of 71 runs, ours never. Our hull trace answers y -1.843 where the original has -1.886, at a sharp edge, and the leak's reach ends between them; flight, radius and hull data agree. Of 4,392 lines measured on the original the trace is within 0.02 on 88.6 % and 0.05 on 96.7 %; four changes that cure this spot all made it worse. The judge names just this reading (docs/validation/known-differences.json).

**Test or tool:** tests/test_combat_damage.c

**Issue:** 217

**Fixed or seen in:** cb6be0f

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-z3-shields"></a>z3-shields | 2026-12-27 |  | shields 1 aed2a82e | original 1.1 dedicated server | 3b2e4b5 (bin25) | Inconclusive | the original's client did the other thing in every run. Here the client told of its switch, in none of the original's three runs |
| <a id="run-z1-shields"></a>z1-shields<br><a id="run-z2-shields"></a>z2-shields | 2026-12-27 |  | shields 1 aed2a82e | original 1.1 dedicated server | 3b2e4b5 (bin25) | Inconclusive | 10 steps. The client kept the switch to itself, on both servers; two steps in the original's own spread |
| <a id="run-sh4-shields"></a>sh4-shields<br><a id="run-sh5-shields"></a>sh5-shields<br><a id="run-sh6-shields"></a>sh6-shields | 2026-12-27 | lowered and raised with the alert level | shields 1 aed2a82e | original 1.1 dedicated server | cb6be0f with the shield fix (bin21) | Matched | 10 of 10 steps the same |
