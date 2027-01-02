# NET-06: Duels over a slow, losing line play like the original: nobody drops and no death goes unseen. Recovery after a cut is still to be reported.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Repeat duel and respawn with 80 and 180 ms RTT, jitter, 1 and 3 percent loss, then short outage

**It passes when:** Quantify stock spread, duplicate events, observer lag, timeout and resync separately

## Proof

1 January, build d93e8ea4, undrawn, scene netduel, rule written before flying (net06-rule.md, net06-result.md; headless testing, net06 and net06r): no difference from the original that repeats in drops, scores, unseen deaths or ships, or lag. Not closed: the rule's fifth measure, resync after the outage, is not in the result.

**Test or tool:** tests/test_client_transport.c
