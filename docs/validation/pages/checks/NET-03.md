# NET-03: No ship in play goes missing over a bad line. A player who joins is not sent the dead ships of earlier lives that the original still sends.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-03

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Exercise large valid join and death bursts with fragment loss and reorder

**It passes when:** Compare reassembly, retransmission, completion and absence of partial world

## Proof

1 January, build d93e8ea4, undrawn, scene netburst with six computer captains, 5 runs a server in each of three lines; rule written before flying (net03-rule.md), result net03-result.md, runs net03c (headless testing). No real ship was ever missing on ours and no join failed, dropped, hung or crashed (original: a current ship missing 1, 8 and 6 times). By the rule as written ours fails every line: the two games' lists differ in 25 of 35 checks against 9, 18 and 13, because a newcomer is sent about a third of the left-over ships of earlier lives where the original sends nearly all (1.3 against 3.6 listed). DIFF-62. 2 January, world consistency's count from the same runs (not recounted here): at the moment of joining the original sends a newcomer the left-over ships of earlier lives its host still holds (201 in 48 of 64 joins), ours sends none (0 in 64; ours keeps only each seat's latest ship). Left-overs that arise later, at a new round, are the same on both (147 and 155), which is all of the 1.3 above. Read in the source, not flown: a left-over is on the target list, drawn and can be collided with.

**Finding:** seen

**Test or tool:** tests/test_client_transport.c

**Fixed or seen in:** d93e8ea4
