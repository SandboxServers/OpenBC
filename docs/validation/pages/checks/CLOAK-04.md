# CLOAK-04: Running out of power drops the cloak at the same moment. A destroyed cloaking device is not tried.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Exhaust power or destroy device while hidden, repair and re-engage

**It passes when:** Compare forced reveal, host and observer recovery including lost owner transition

## Proof

Power exhausted while cloaked: both batteries empty at the same rates and the cloak drops after 166 s, in three pairs (scene drain 1, q1-drain to q3-drain, build 32e87e7). To do: a destroyed device, repair and engaging again, what others and a late joiner see

**Test or tool:** tests/test_cloak_shield_delay.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-q1-drain"></a>q1-drain<br><a id="run-q2-drain"></a>q2-drain<br><a id="run-q3-drain"></a>q3-drain | 2026-12-27 | power exhausted while cloaked | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
