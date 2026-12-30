# BEAM-04: Phaser banks hand over and start again as on the original.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-04

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Drain first bank to exhaustion while a second is eligible, interrupt as it recharges

**It passes when:** Compare bank handoff, permitted concurrency and restart threshold

## Proof

handoff 1 and 2, two Sovereigns, 3 runs each on both servers, all matched; bank charges read from each copy's own records and the same to two places: one bank of the two that bear fires at a time, about 5.5 s each from full; with both dry and the button held, a bank starts again at a charge of 3.0 and fires about 3.4 s; presses at up to 2.16 are refused. Not covered: other ship types, and banks in different arcs. The flights were handed in with --new-pilot; both records of each pair name pilot fd340aaedc77, whose proof as the reference came afterwards.

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-TS1-handoff"></a>TS1-handoff<br><a id="run-TS2-handoff"></a>TS2-handoff<br><a id="run-TS3-handoff"></a>TS3-handoff | 2026-12-29 |  | handoff 2 ff326654 | original 1.1 dedicated server 81d884e1922c | 26cce1b6 (handoff2) 8b9912698ff4 | Matched | Matched: one bank at a time, the next takes over, a dry bank starts again at a charge of 3.0. |
