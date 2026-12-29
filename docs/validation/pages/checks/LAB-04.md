# LAB-04: The lab's helper is needed on a PC that has been on for days; a comparison with a person at the controls has not been done.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Compare pilot with manual play and clock assistance off

**It passes when:** Show timing and outcomes remain representative, isolate any harness effect

## Proof

Clock: after 13.6 days up the original without the helper runs in steps of 1/8 s and gives other results (run own1, own2). Ready: scene manual and stock_controls.py --manual, see README. To do: a person at the controls (the owner), and the same within hours of a restart

**Test or tool:** tools/stock_controls.py

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-own1-own2"></a>own1, own2 | 2026-12-27 | clock helper off, controls and deaths, twice each |  | original 1.1 dedicated server | none: the original on both sides | Inconclusive | PC up 13.6 days. Without the helper the original counts time in steps of 1/8 s (readings every 1.25 s instead of 1.00). Shields after 5 s of phasers 46 and 75 percent against 86; of the four runs one never finished a ram, Beta died 7 times instead of 4. The points for the kill, 1602 and 1571, are as with the helper |
