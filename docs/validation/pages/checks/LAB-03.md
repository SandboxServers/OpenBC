# LAB-03: Automated tests show that broken or incomplete test runs cannot pass.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-03

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By test.

## What is checked

**Do:** Inject empty log, wrong scene, missing player, pilot error, skipped action, zero kills and 95 vs 1 percent hull

**It passes when:** Each must fail the relevant assertion or be explicitly inconclusive

## Proof

Shown by `test`: tests/test_stock_controls.py: a log that was empty, a run cut off, another scene, a player missing, a pilot that failed, a step skipped, nobody killed, and 95 percent of hull left against 1 each fail or are inconclusive

tests/test_stock_controls.py fails or calls inconclusive: empty, cut or unfinished runs, a missing player, a pilot error, skipped actions, no kills, other maps, a log that stops, a field or ship that is missing or old, a ship in the wrong place and another original server or client

**Note:** b143b03 comparator

**Test or tool:** tools/stock_controls.py
