# OPS-05: Switching our extras off leaves the game rules and the messages as they were.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-05

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By test.

## What is checked

**Do:** Repeat stock timing with legacy friendly-fire flags, custom kill mode, modules and extensions disabled

**It passes when:** No accidental changes to connection profile or base rules. Separate extensions from stock scoring

## Proof

Shown by `test`: tests/test_late_join.c friendly_fire_modes_leave_the_score_as_it_is, a_leavers_torpedo_on_a_team_mate_costs_and_counts_no_kill

2 January: our own options, proven by tests and runs of ours on 7ad74ee3 (ops-checks-20270101): with the old friendly-fire keys, kill limit or score limit the settings and mission messages are byte for byte the plain server's but for the field asked for, and the round ends at the same second; the warning mode changes no kill or score by more than 3.4 percent; the strict mode, our addition, ends a round. Tests: test_late_join friendly_fire_modes_leave_the_score_as_it_is, a_leavers_torpedo_on_a_team_mate_costs_and_counts_no_kill. A misspelled mode now stops the server (PR #546). No modules were loaded in these runs.

**Test or tool:** tests/test_config.c
