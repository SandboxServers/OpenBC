# BEAM-04: Phaser banks hand over and start again as on the original.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-04

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Drain first bank to exhaustion while a second is eligible, interrupt as it recharges

**It passes when:** Compare bank handoff, permitted concurrency and restart threshold

## Proof

handoff 1 and 2, two Sovereigns, 3 runs each on both servers, all matched; bank charges read from each copy's own records and the same to two places: one bank of the two that bear fires at a time, about 5.5 s each from full; with both dry and the button held, a bank starts again at a charge of 3.0 and fires about 3.4 s; presses at up to 2.16 are refused. Not covered: other ship types, and banks in different arcs.

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-handoff-20261229"></a>handoff-20261229 | 2026-12-29 |  | handoff 2 ff326654 | original 1.1 dedicated server | 26cce1b6 | Matched | Three runs each, all matched. One bank fires at a time, the next takes over when it runs dry, and a dry bank starts again by itself at a charge of 3.0 while the button is held. |
