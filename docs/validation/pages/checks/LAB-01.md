# LAB-01: The original has been run against itself, so we know how much its own results vary from run to run.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-01

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By test.

## What is checked

**Do:** Run identical stock hosts twice then change only the host to OpenBC

**It passes when:** Record builds, client files, locale, map, pilots, timings, seed and stock variance before setting tolerances

## Proof

Shown by `test`: Each run records the builds and data by digest, the game's own scripts, the locale, map, pilot, helper and the time of every step, and the seed as unknown (the original draws its own); tests/test_stock_controls.py holds the run to it. Stock variance: stock-scatter.md, and scenes.json says where each tolerance is from. Runs before 2026-12-28 lack scripts, locale and seed

The original against itself: controls 28 of 34 steps the same at first, 1749 to 1790 points for a kill. In the recorded scenes ships at rest are in the same place in every run of the original, flying ones up to 9 units apart. How much each scene's numbers vary is in stock-scatter.md. To do: the record of client files, locale and seed, and a rule for points, which vary by hundreds

**Test or tool:** tools/stock_controls.py

## Runs of the original alone

openbc-server was not in these. They show what the original does, not that ours does the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-e-f-stock-scatter"></a>e-f-stock-scatter | 2026-12-27 | controls and deaths, original twice |  | original 1.1 dedicated server | not applicable | Inconclusive | 28 of 34 control steps the same; a kill scored 1767 and 1749 |
