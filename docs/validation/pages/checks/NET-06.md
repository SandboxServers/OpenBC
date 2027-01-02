# NET-06: On a bad line no lasting difference showed in flights without graphics. Still to be flown with graphics.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Repeat duel and respawn with 80 and 180 ms RTT, jitter, 1 and 3 percent loss, then short outage

**It passes when:** Quantify stock spread, duplicate events, observer lag, timeout and resync separately

## Proof

1 January, build d93e8ea4, undrawn, scene netduel, rule written before flying (net06-rule.md, net06-result.md; headless testing, net06 and net06r): no difference from the original that repeats in drops, scores, unseen deaths or ships, or lag. Not closed: the rule's fifth measure, resync after the outage, is not in the result. Resync reported the same night from the same runs: every cell passes the rule (median within 0.5 s and worst within 2 s of the original, ten values a cell and server). Closed on the rule as written, read by evidence engineering. Not covered: anything drawn, longer or repeated outages. 2 January, own re-reading of closures: reopened. Closed on undrawn flights of netduel, which is not in proven-undrawn.txt; drawn runs of the cells, or the scene proven undrawn, are needed.

**Test or tool:** tests/test_client_transport.c
