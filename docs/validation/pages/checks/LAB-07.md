# LAB-07: Each test scene grades its own evidence, and a deliberately broken server was caught by the scene that exercises the break.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-07

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By test.

## What is checked

**Do:** Give every scene its own required steps, players, hits and outcome, and grade in three parts: valid, right event, right number

**It passes when:** Each of these fails: both runs cut short, no damage on either side, our hull damage removed, one kill too many, a player number used again. Kills, seats and teams have no tolerance; measured numbers have one below the effect that is tested

## Proof

Shown by `test`: tests/test_stock_controls.py: both cut short, no damage on either side, our hull damage removed, one kill too many and a player number used again each fail; kills, seats and teams have no tolerance. A server built to halve hull damage was found in three of three paired runs of scene hull, and the right server matched in three

Each scene's verdict holds the run, the events, the numbers, the paths of the ships and the evidence each by itself; Astra's alterations of copies no longer match. A server built wrong on purpose (hits do half their damage to the hull, branch scratch/m0-negative-control) comes out DIFFERENT in three runs of three on scene hull, where the right server matches in three of three. The scene shields did not catch it: in its runs the client kept the shield switch back, so the hull was never hit. A scene proves only what it makes happen

**Note:** Astra's review of 6683ce6

**Test or tool:** tools/stock_controls.py

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-m0-neg2-shields"></a>m0-neg2-shields | 2026-12-27 | negative control, scene shields | shields 1 aed2a82e | original 1.1 dedicated server 81d884e1922c | 537899a NEGATIVE CONTROL aad9ea434eb8 | Inconclusive | MATCHED although built wrong: the hull was never hit |
| <a id="run-m0-hneg1-hull"></a>m0-hneg1-hull<br><a id="run-m0-hneg2-hull"></a>m0-hneg2-hull<br><a id="run-m0-hneg3-hull"></a>m0-hneg3-hull | 2026-12-27 | negative control, built wrong | hull 1 54171094 | original 1.1 dedicated server 81d884e1922c | 537899a NEGATIVE CONTROL aad9ea434eb8 | Different | Beta's hull at 88 percent, on the original at 75 to 76 |
| <a id="run-m0-h1-hull"></a>m0-h1-hull<br><a id="run-m0-h2-hull"></a>m0-h2-hull<br><a id="run-m0-h3-hull"></a>m0-h3-hull | 2026-12-27 | negative control, the right server | hull 1 54171094 | original 1.1 dedicated server 81d884e1922c | 0880846 (m0) 9fa9a59629da | Matched | 3 of 3 steps the same |
