# NET-03: No ship in play goes missing over a bad line. A player who joins is told of fewer dead left-over ships than on the original.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-03

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Exercise large valid join and death bursts with fragment loss and reorder

**It passes when:** Compare reassembly, retransmission, completion and absence of partial world

## Proof

1 January, build d93e8ea4, undrawn, scene netburst with six computer captains, 5 runs a server in each of three lines; rule written before flying (net03-rule.md), result net03-result.md, runs net03c (headless testing). No real ship was ever missing on ours and no join failed, dropped, hung or crashed (original: a current ship missing 1, 8 and 6 times). By the rule as written ours fails every line: the two games' lists differ in 25 of 35 checks against 9, 18 and 13, because a newcomer is sent about a third of the left-over ships of earlier lives where the original sends nearly all (1.3 against 3.6 listed). DIFF-62.

**Finding:** seen

**Test or tool:** tests/test_client_transport.c

**Fixed or seen in:** d93e8ea4
