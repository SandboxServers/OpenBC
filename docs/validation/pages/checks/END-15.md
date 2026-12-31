# END-15: The first round's clock starts when the server starts on the original and when the first player connects on ours. With captains and several maps, ours lets rounds run with nobody there (DIFF-34).

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-15

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but we can't confirm it on the current build.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Compare when the clock of the first round starts

**It passes when:** Known and wanted: our clock waits for the first player

## Proof

From the first flight to the end of a 60 s round: 50 to 52 s on the original, whose clock runs from the start of the server, and 59 s on ours (runs k-time). Since main 48482009 (#271), by the owner's wish of 2026-12-30, rounds and maps run on with nobody there where the server has captains and a list of maps or every map; DIFF-34 records both ways, held by tests in test_captain_secret.c and test_late_join.c.

**Finding:** seen

**Note:** Astra's review of 6683ce6; build 101c421 inferred from when its programs were built

**Fixed or seen in:** 101c421
