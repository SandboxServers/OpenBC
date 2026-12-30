# SHIELD-05: Lowered shields let shots through on both. A shield generator shot below 75 percent empties every facing on both, and they fill from zero once it is repaired. Both can miss a player's shield switch.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Lower and raise manually during attack, alerts and generator loss

**It passes when:** Compare transition, retained charge, damage route and restoration

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 9 runs listed here (scene shieldgen) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Lowered shields let shots through, as on the original, in three pairs (sh4 to sh6): lowered with the alert level, shot at, raised, shot at again, the same at every step. A client may keep the switch to itself, by a flag the original never sets: then the host does not know, on both servers. Packets (scene alertburst, six alert changes each way, enc and end): the player's game itself sends none for that system, the whole flight through, so no server could know; which systems stay silent differs from one game start to the next Farm 2026-12-30, scene shieldgen (a Bird of Prey's generator shot through lowered shields, then raised, repaired), three pairs: the failure, the empty facings and the refill alike. To do: the shield switch used apart from the alert level

**Finding:** checked

**Note:** Open difference (scene shields, step 'fire secondary 0'): the original hurts Beta's Star Warp (system 31) in 68 of 71 runs, ours never. Our hull trace answers y -1.843 where the original has -1.886, at a sharp edge, and the leak's reach ends between them; flight, radius and hull data agree. Of 4,392 lines measured on the original the trace is within 0.02 on 88.6 % and 0.05 on 96.7 %; four changes that cure this spot all made it worse. The judge names just this reading (docs/validation/known-differences.json).

**Test or tool:** tests/test_combat_damage.c

**Issue:** 217

**Fixed or seen in:** cb6be0f

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m12x8-shieldraise"></a>m12x8-shieldraise | 2026-12-30 | the generator shot until it fails, then repaired | shieldgen 1 ae23cfd5 | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Inconclusive | The generator fails below 75 percent, every facing goes to zero, and fills from zero once it is repaired past 75, on both. One refill reading 99.59 where the originals read 98.43 and 100. |
| <a id="run-m12x6-shieldraise"></a>m12x6-shieldraise<br><a id="run-m12x7-shieldraise"></a>m12x7-shieldraise | 2026-12-30 | the generator shot until it fails, then repaired | shieldgen 1 ae23cfd5 | original 1.1 dedicated server 81d884e1922c | 90347311 b7ada94630d5 | Matched | The generator fails below 75 percent, every facing goes to zero, and fills from zero once it is repaired past 75, on both. All 16 steps matched. |
| <a id="run-z3-shields"></a>z3-shields | 2026-12-27 |  | shields 1 aed2a82e | original 1.1 dedicated server | 3b2e4b5 (bin25) | Inconclusive | the original's client did the other thing in every run. Here the client told of its switch, in none of the original's three runs |
| <a id="run-z1-shields"></a>z1-shields<br><a id="run-z2-shields"></a>z2-shields | 2026-12-27 |  | shields 1 aed2a82e | original 1.1 dedicated server | 3b2e4b5 (bin25) | Inconclusive | 10 steps. The client kept the switch to itself, on both servers; two steps in the original's own spread |
| <a id="run-sh4-shields"></a>sh4-shields<br><a id="run-sh5-shields"></a>sh5-shields<br><a id="run-sh6-shields"></a>sh6-shields | 2026-12-27 | lowered and raised with the alert level | shields 1 aed2a82e | original 1.1 dedicated server | cb6be0f with the shield fix (bin21) | Matched | 10 of 10 steps the same |
