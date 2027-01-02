# OPS-02: Our own test shows unfitting data is refused. Missing or incomplete data is not tried.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Choose explicit stock data and manifest, then ambiguous, absent, oversized or incomplete registry

**It passes when:** Require clear failure or declared fallback, exact loaded counts, no silently reduced simulation

## Proof

test_registry: data that does not fit is refused. Absent and incomplete data are not covered 2 January: refusals of ambiguous, absent, incomplete, damaged and oversized data and the exact loaded counts are held by test_server_start and test_registry. A file list naming only some folders is now announced as partial (PR #550), which no test holds yet.

**Note:** b143b03 data selection

**Test or tool:** tests/test_config.c
