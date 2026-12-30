# INT-06: A kill that lands just after the round has ended counts on both servers. A winning kill in the same instant as the time limit is untried.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Score the winning kill as the time limit runs out

**It passes when:** The same winner, reason, points and next round

## Proof

Scene lastshot 4, three drawn pairs (ls15): the host ends the round with a torpedo in the air, as a limit does, then the torpedo kills. Both servers: end told, then the score change; the killer has a kill, the dead a death, on both boards. Points 99 or 139 on both, by chance. Before the fix ours dropped such a kill; that the original counts it was first seen in ls13 (one run). Flown by a PC not judged for that many games at once, so read from the logs, not graded. With a limit of one kill, a kill after the end makes the original say the end a second time (scene lastfrag, three runs); ours did not and now does (three runs). A held phaser beam also kills after the end and counts on both (scene lastbeam, three pairs). A collision after the end does nothing on both: the host flies the ship on through one with 1 hull left, and nothing dies or scores (lastram, three pairs). All these runs used a changed pilot (the order end, now in work/pilot-next): measured, not for the tables; to be flown again when the pilot changes.

**Test or tool:** tests/test_late_join.c
