# SENSE-06: Alert levels behave the same, but for one known fault of the original after uncloaking that our server does not copy. Manual overrides are not yet tried.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cycle every alert level idle, firing and cloaked, compare manual overrides

**It passes when:** Observe shields, weapon readiness, power allocation and what actually crosses the network

## Proof

Alert levels 0 and 2: the level is reported the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: every level while firing and cloaked, manual overrides Scenes alerts 1 and 2, three pairs each (build 9d74301): levels while idle, firing and cloaked read the same, except after a decloak and alert green. In this scene (Warbird) the original host sent no shield switch in 6 of 6 and others see the shields on for at least 65 s; ours always sends it, as the original does in other recordings (CLOAK-03, original-defects.md); deliberate, no code change. To do: manual overrides

**Test or tool:** tools/stock_controls.py

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-29 | levels firing and cloaked | alerts 2 07ab5af5 | 9d74301 (sweeps-bin-11) 4542429dfd9e | Deviation | After decloak and alert green the other client is shown the shields on for 71 s on the original, off on ours |
| 2026-12-29 | levels firing and cloaked | alerts 2 07ab5af5 | 9d74301 (sweeps-bin-11) 4542429dfd9e | Deviation | After decloak and alert green the other client is shown the shields on for 71 s on the original, off on ours |
| 2026-12-29 | levels firing and cloaked | alerts 2 07ab5af5 | 9d74301 (sweeps-bin-11) 4542429dfd9e | Deviation | After decloak and alert green the other client is shown the shields on for 71 s on the original, off on ours |
| 2026-12-29 | levels firing and cloaked | alerts 1 4bc5c2ca | 9d74301 (sweeps-bin-7) 4542429dfd9e | Deviation | Same at 30 of 32 steps in all three; after decloak then alert green the other client has the Warbird's shields on in the original, off on ours |
| 2026-12-29 | levels firing and cloaked | alerts 1 4bc5c2ca | 9d74301 (sweeps-bin-7) 4542429dfd9e | Deviation | Same at 30 of 32 steps in all three; after decloak then alert green the other client has the Warbird's shields on in the original, off on ours |
| 2026-12-29 | levels firing and cloaked | alerts 1 4bc5c2ca | 9d74301 (sweeps-bin-7) 4542429dfd9e | Deviation | Same at 30 of 32 steps in all three; after decloak then alert green the other client has the Warbird's shields on in the original, off on ours |
| 2026-12-27 | alert levels 0 and 2 | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | The level is reported the same |
| 2026-12-27 | alert levels 0 and 2 | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | The level is reported the same |
| 2026-12-27 | alert levels 0 and 2 | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | The level is reported the same |
