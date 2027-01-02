# NET-05: Two deaths and a join while one player stands still end alike on both. Flown undrawn only, and the queue's peak was not measured.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** At maximum humans cause two deaths during join while one peer lags

**It passes when:** Measure queue peak, retry loss, simultaneous object creations, each score and eventual convergence

## Proof

1 January, world consistency (net05-rule.md, version 2, three pairs, net05-v2, f18ad5a3, undrawn): passes its rule; version 1 stands as failed. Not closed: the scene is not shown to be the same undrawn, and the grade also asks for the queue's peak, which no run measured. To close: three drawn pairs with the queue measured, or an owner's word.

**Test or tool:** tests/test_client_transport.c
