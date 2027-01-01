# MOTION-03: Top speeds alike; still misses its rule as written.

[All checks](../README.md) > [Helm and host simulation](../categories/helm-and-host-simulation.md) > MOTION-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Run damaged, disabled, starved and boosted engines with tractor load

**It passes when:** Measure attainable speed, acceleration and angular response as separate quantities

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2engines, five of each: top speeds alike for whole, 125 percent, damaged and disabled (7.16, 7.86, 4.5 to 4.9, 0). World consistency judged it missed by the rules written before the flights (docs/validation/m2-open-checks.md). Read here: the other player's screen against the owner's own runs 0.98 to 1.06 on both for those parts; on the 25 percent part the original's own top speed ran from 0.54 to 1.90, so that part measured a ramp. A new rule is proposed on that page and judges new flights only. 1 January, version 2 of the scene, three drawn flights of each server, all steps done (m2-drawn-world, world consistency's; read again by evidence engineering with its own code). By the rule written beforehand: speed 3 s after fly 100 misses for the tractor part (ours 1.53 against 2.6 to 3.9) and the damaged part (2.38 against 1.58), the 25 percent part's top speed still runs from 0.34 to 4.0 on the original, and the other screen is over 5 percent off once at 125 percent on ours. The rule proposed on 1 January is not adopted.

**Test or tool:** tests/test_world_convergence.c
