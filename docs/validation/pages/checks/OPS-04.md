# OPS-04: One new round starts on time, or none when switched off; the original never starts one by itself.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-04

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By test.

## What is checked

**Do:** Run auto restart default 30 seconds, custom delay, disabled zero, early restart and everyone leaving

**It passes when:** One next round at intended time, no double reset. Record deviation from stock dedicated behavior

## Proof

Shown by `test`: tests/test_late_join.c the_next_round_comes_after_the_set_time, no_second_round_after_an_early_one

Staged fight next_round, with a delay of 3 s. The default, 0, early restart and everybody leaving are not covered 2 January: our own addition (the original starts no next round by itself: DIFF-04), so proven by tests and runs of ours. Tests: test_late_join the_next_round_comes_after_the_set_time, no_second_round_after_an_early_one. Runs on 7ad74ee3 (ops-checks-20270101): next round 30.0 s by default, 5.0 s when set to 5, none when 0; an early restart gives one round; when everybody leaves, the new round is readied at once and once only (32 ms), by design.

**Note:** 9270a89 auto restart

**Test or tool:** tests/test_config.c
