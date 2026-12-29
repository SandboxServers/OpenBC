# POWER-01: With every system at full demand, power drains and recovers alike. Single systems and damaged generators are untried.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Idle, load each consumer alone then all together, damage generator and conduits in steps

**It passes when:** Compare output, demand, allocation order, main and backup throughput, reserve drain and refill curves

## Proof

Every consumer at 125 percent together: drawn, delivered and recovered at the same rates, in three pairs (scene drain 1, q1-drain to q3-drain, build 32e87e7). To do: each consumer alone, damaged generator and conduits

**Test or tool:** tests/test_power_replication.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-q1-drain"></a>q1-drain<br><a id="run-q2-drain"></a>q2-drain<br><a id="run-q3-drain"></a>q3-drain | 2026-12-27 | every consumer at 125 percent together | drain 1 50baf8e0 | original 1.1 dedicated server 81d884e1922c | 32e87e7 (m0) 2c663d9d3279 | Matched | Drawn, delivered and recovered at the same rates |
