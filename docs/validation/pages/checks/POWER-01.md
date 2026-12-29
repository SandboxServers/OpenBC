# POWER-01: With every system at full demand, power drains and recovers alike. Single systems and damaged generators are untried.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Idle, load each consumer alone then all together, damage generator and conduits in steps

**It passes when:** Compare output, demand, allocation order, main and backup throughput, reserve drain and refill curves

## Proof

Every consumer at 125 percent together: drawn, delivered and recovered at the same rates, in three pairs (scene drain 1, q1-drain to q3-drain, build 32e87e7). To do: each consumer alone, damaged generator and conduits

**Test or tool:** tests/test_power_replication.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | every consumer at 125 percent together | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Drawn, delivered and recovered at the same rates |
| 2026-12-27 | every consumer at 125 percent together | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Drawn, delivered and recovered at the same rates |
| 2026-12-27 | every consumer at 125 percent together | drain 1 50baf8e0 | 32e87e7 (m0) 2c663d9d3279 | Matched | Drawn, delivered and recovered at the same rates |
