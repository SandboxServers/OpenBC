# CLOAK-04: Running out of power drops the cloak at the same moment. A destroyed cloaking device is not tried.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Exhaust power or destroy device while hidden, repair and re-engage

**It passes when:** Compare forced reveal, host and observer recovery including lost owner transition

## Proof

Power exhausted while cloaked: both batteries empty at the same rates and the cloak drops after 166 s, in three pairs (scene drain 1, q1-drain to q3-drain, build 32e87e7). To do: a destroyed device, repair and engaging again, what others and a late joiner see

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | power exhausted while cloaked | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
| 2026-12-27 | power exhausted while cloaked | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
| 2026-12-27 | power exhausted while cloaked | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
