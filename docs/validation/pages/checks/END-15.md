# END-15: The first round's clock starts when the server starts on the original and at the first flight on ours, so ours runs longer.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-15

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Compare when the clock of the first round starts

**It passes when:** Known and wanted: our clock waits for the first player

## Proof

From the first flight to the end of a 60 s round: 50 to 52 s on the original, whose clock runs from the start of the server, and 59 s on ours (runs k-time)

**Note:** Astra's review of 6683ce6
