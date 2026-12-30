# END-14: Not shown yet: the test run orders each restart itself, so it cannot tell whether rounds restart alone.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-14

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Start a server with a time limit, join after 0, 20 and 70 s, and let the round end and the next one start by itself

**It passes when:** The time a player is shown is right, joining works at each moment, and the next round comes without a request

## Proof

The time scene asks for the restart itself, so it does not show that rounds restart alone

**Note:** Astra's review of 6683ce6
