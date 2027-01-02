# OPS-02: Wrong, missing or oversized data stops the server with a reason; a short file list is called partial at start.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-02

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By test.

## What is checked

**Do:** Choose explicit stock data and manifest, then ambiguous, absent, oversized or incomplete registry

**It passes when:** Require clear failure or declared fallback, exact loaded counts, no silently reduced simulation

## Proof

Shown by `test`: tests/test_server_start.c; tests/test_registry.c data_that_does_not_fit_is_refused

test_registry: data that does not fit is refused. Absent and incomplete data are not covered 2 January: refusals of ambiguous, absent, incomplete, damaged and oversized data and the exact loaded counts are held by test_server_start and test_registry. A file list naming only some folders is now announced as partial (PR #550), which no test holds yet. 2 January: PR #554 (in main) adds test_server_start a_list_of_two_folders_is_called_partial_in_the_banner, so every case of the action has a test.

**Note:** b143b03 data selection

**Test or tool:** tests/test_config.c
