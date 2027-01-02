# OPS-01: The command line beats the settings file, which beats the default; a wrong value stops the server instead of being guessed at.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-01

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** By test.

## What is checked

**Do:** Cross CLI, configuration and defaults for name, port, mission, system, capacity, limits, collision and master settings

**It passes when:** Confirm precedence and effective settings in listing, client and actual match

## Proof

Shown by `test`: tests/test_server_door.c the_command_line_beats_the_file; tests/test_gamespy.c the_command_line_beats_the_file_for_map_collision_and_master; tests/test_config.c; tests/test_late_join.c

2 January: our own settings, so proven by tests and runs of ours, not against the original. Tests (PR #546, in main): test_server_door the_command_line_beats_the_file, test_gamespy the_command_line_beats_the_file_for_map_collision_and_master, test_config, test_late_join the_time_limit_ends_the_round_on_time and collision_damage_off_hurts_nobody. Runs by operations on 7ad74ee3 with bots, rule written first (ops-checks-20270101): default, file and command line agree in the server list answer, the messages to a joining player and the behaviour; values out of range are refused. No original game's screen was read.

**Test or tool:** tests/test_config.c
