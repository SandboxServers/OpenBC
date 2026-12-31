# REPAIR-04: A repair system switched to disabled, damaged and whole again behaved as on the original in three pairs. Not yet compared with drawn games, and it cannot be unpowered.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Disable, damage, depower and restore repair facilities during work

**It passes when:** Check progress pause, reduced crews, self repair eligibility and resumption

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene repairdown) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Before bd6f8d6 ours went on repairing while the repair system was switched off. No control of the stock client switches it off, so this comes from the reference. To do: paired runs of damage, depowering and restoring farm 2026-12-29, scene repairdown, 3 pairs matched, every part to 1/255 at each step; undrawn only, the scene has no drawn comparison. The repair system has no power slider or switch a player reaches in the lab. 30 December, read from the rebuilt source and the stock scripts, not flown (combat damage): no stock player can depower or switch off a repair facility. The update stops only when it is switched off and never reads the power it gets or whether it is disabled; no key, menu or multiplayer script switches it off (the engineering bars are weapons, engines, sensors and shields only). A modified client could send the message that switches it off. It repairs itself as any other part while it has condition left; at nothing it never comes back. Only a whole check can be Excluded, so this one stays open.

**Finding:** fixed

**Test or tool:** tests/test_repair_completion_events.c

**Issue:** 222

**Fixed or seen in:** bd6f8d6

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m3b1-repairdown"></a>m3b1-repairdown<br><a id="run-m3b2-repairdown"></a>m3b2-repairdown<br><a id="run-m3b3-repairdown"></a>m3b3-repairdown | 2026-12-29 | repair system disabled, damaged and whole again | repairdown 1 796b3b5f | original 1.1 dedicated server 81d884e1922c | e283e1d (main) 6f4edf45db97 | Matched | Hull and every part alike to one step of 1/255; progress stands while the repair system is disabled. |
