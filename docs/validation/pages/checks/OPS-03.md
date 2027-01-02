# OPS-03: The start banner says whether files are checked; turning it off lasts only for that start.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-03

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By test.

## What is checked

**Do:** Compare verified stock startup with explicitly unchecked private test profile

**It passes when:** Confirm validation status is visible, policy isolation and default restored on restart

## Proof

Shown by `test`: tests/test_server_start.c the_check_is_on_off_when_asked_and_on_again_after; tests/test_bot.c the_listed_files_are_taken_and_a_changed_one_is_refused

2 January: our own options, proven by tests (in main): test_server_start the_check_is_on_off_when_asked_and_on_again_after (the banner says on or off, a wrong answer is refused or let through, and the next start checks again) and test_bot the_listed_files_are_taken_and_a_changed_one_is_refused (PR #550). Flight forensics' runs on 1 January agree, with a copy of a lab client's files and openbc-bot.

**Test or tool:** tests/test_config.c
