# JOIN-01: With two seats both servers take two players and turn away a third with the same text. Larger servers are not compared.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Join first, middle and last seats then attempt one extra

**It passes when:** Match effective human seats, refusal point before checks, UI reason and absence of roster residue

## Proof

Staged fight empty_then_full: a server for 3 takes 2 of 4 bots. Not compared with the original. With two seats the original and ours both take two clients and turn the third away (d2 to d4) (d2 to d4: the text is 'Disconnected: Too many players.' on both) 31 December, flight forensics, main 7d944151, drawn, scene serverfull (serverfull, sf1 to sf3): all three pairs MATCHED; the ninth reads 'Disconnected: Too many players.' on both. Not closed: where the refusal falls relative to the file checks has not been read from the traffic, and the last seat was filled by a bot.

**Note:** b143b03 seats

**Test or tool:** tests/test_join_flow.c
