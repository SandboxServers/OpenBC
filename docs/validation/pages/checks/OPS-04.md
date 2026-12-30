# OPS-04: Automatic restart works with a short delay. The default delay, switched off and early restart are untried.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Run auto restart default 30 seconds, custom delay, disabled zero, early restart and everyone leaving

**It passes when:** One next round at intended time, no double reset. Record deviation from stock dedicated behavior

## Proof

Staged fight next_round, with a delay of 3 s. The default, 0, early restart and everybody leaving are not covered

**Note:** 9270a89 auto restart

**Test or tool:** tests/test_config.c
