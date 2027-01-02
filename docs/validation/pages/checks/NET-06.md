# NET-06: Duels over a slow, losing line with a short cut play like the original: nobody drops, no death goes unseen, and both games are back as quickly.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-06

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: counted over many runs.

## What is checked

**Do:** Repeat duel and respawn with 80 and 180 ms RTT, jitter, 1 and 3 percent loss, then short outage

**It passes when:** Quantify stock spread, duplicate events, observer lag, timeout and resync separately

## Proof

Shown by `statistics`: Build d93e8ea4 against the original, undrawn, 1 January 2027, scene netduel, five runs a server in each cell (80 and 180 ms, 1 and 3 percent loss, one outage of 5 s) with controls and repeats, net06 and net06r; rule written before flying (net06-rule.md), figures in net06-result.md: drops, scores, unseen deaths and ships, observer lag and resync all within the rule.

1 January, build d93e8ea4, undrawn, scene netduel, rule written before flying (net06-rule.md, net06-result.md; headless testing, net06 and net06r): no difference from the original that repeats in drops, scores, unseen deaths or ships, or lag. Not closed: the rule's fifth measure, resync after the outage, is not in the result. Resync reported the same night from the same runs: every cell passes the rule (median within 0.5 s and worst within 2 s of the original, ten values a cell and server). Closed on the rule as written, read by evidence engineering. Not covered: anything drawn, longer or repeated outages.

**Test or tool:** tests/test_client_transport.c
