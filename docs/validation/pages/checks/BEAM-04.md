# BEAM-04: Phaser banks take over from each other as on the original, with graphics. Renewal incomplete, to be flown again.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-04

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Drain first bank to exhaustion while a second is eligible, interrupt as it recharges

**It passes when:** Compare bank handoff, permitted concurrency and restart threshold

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 14 runs listed here (scene handoff) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

handoff 1 and 2, two Sovereigns, 3 runs each on both servers, all matched; bank charges read from each copy's own records and the same to two places: one bank of the two that bear fires at a time, about 5.5 s each from full; with both dry and the button held, a bank starts again at a charge of 3.0 and fires about 3.4 s; presses at up to 2.16 are refused. Not covered: other ship types, and banks in different arcs. Both sides of the threshold, from every bank record on file, the game's own answer whether an idle bank can fire: no at 2.50 to 2.99 (19928 readings of the original, 7092 of ours, never yes), yes from 3.00 up (lowest 3.00 on the original, 3.01 on ours); held, a bank starts between a reading of 2.98 and one of 3.01. Reopened 30 December: all pairs (scene handoff, versions 1 and 2) flew undrawn and handoff is not proven the same undrawn; 3 drawn pairs are missing. The flights were handed in with --new-pilot; both records of each pair name pilot fd340aaedc77, whose proof as the reference came afterwards. 30 December: five drawn handoff pairs on 32c00b3e (laptop-drawn); the bank records agree in all ten runs, three pairs match and two are inconclusive on a single instant. 2 January: the pilots c27bac03724a and 08a52318d478 are proven (pilot-proofs.md), so its runs on them count. 2 January, lost lines: the three pairs flown again on #401 all lost lines of Alpha's record in the judged step and do not count; what stands are the three clean drawn pairs of 30 December on 32c00b3e, from before #401. Renewal incomplete: lines of the record were lost; to be flown again (three drawn pairs, once the reader is mended). Its first proof holds.

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-j401-11-handoff"></a>j401-11-handoff<br><a id="run-j401-21-handoff"></a>j401-21-handoff<br><a id="run-j401-31-handoff"></a>j401-31-handoff | 2027-01-02 |  | handoff 2 ff326654 | original 1.1 dedicated server 81d884e1922c | af0b9d44 00fc2be6aaf3 | Inconclusive | same on both (tools/stock_controls.py --compare --scatter, three runs of the original), re-flown with the beam stepping of #401 |
| <a id="run-dl-ho3"></a>dl-ho3<br><a id="run-dl-ho5"></a>dl-ho5 | 2026-12-30 |  | handoff 2 ff326654 | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Inconclusive | Over the whole hold never two banks at once, firing 24% of the time, lowest charge at a start 2.98, the same on both. At the one instant the step is sampled ours had its phasers firing, which one original run of five also had |
| <a id="run-dl-ho1"></a>dl-ho1<br><a id="run-dl-ho2"></a>dl-ho2<br><a id="run-dl-ho4"></a>dl-ho4 | 2026-12-30 |  | handoff 2 ff326654 | original 1.1 dedicated server 81d884e1922c | 32c00b3e | Matched | Over the whole hold never two banks at once, firing 24% of the time, lowest charge at a start 2.98, the same on both |
| <a id="run-TS1-handoff"></a>TS1-handoff<br><a id="run-TS2-handoff"></a>TS2-handoff<br><a id="run-TS3-handoff"></a>TS3-handoff | 2026-12-29 |  | handoff 2 ff326654 | original 1.1 dedicated server 81d884e1922c | 26cce1b6 (handoff2) 8b9912698ff4 | Matched | Matched: one bank at a time, the next takes over, a dry bank starts again at a charge of 3.0. |
| <a id="run-TR1-handoff"></a>TR1-handoff<br><a id="run-TR2-handoff"></a>TR2-handoff<br><a id="run-TR3-handoff"></a>TR3-handoff | 2026-12-29 |  | handoff 1 e5ba22ab | original 1.1 dedicated server 81d884e1922c | 26cce1b6 (handoff2) 8b9912698ff4 | Matched | Matched: stock_controls.py --compare over the three pairs, 12 steps, graded again 30 December. Flown without a drawn screen. |
