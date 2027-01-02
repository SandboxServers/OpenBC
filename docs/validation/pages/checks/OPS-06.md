# OPS-06: Every logging and recording mode wrote what it should and ended cleanly on Linux and Windows; in two sets of runs the rule written beforehand was missed, the second time on Windows only.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Run quiet, verbose, file logging, tracking, replay recording and no disk logging on supported platforms

**It passes when:** Compare behavior and timing, usable records, clean exit and no orphan processes

## Proof

2027-01-01: one recorded four-bot fight played 32 times each into the server on a Linux and a Windows test machine, in ten modes. By the rule written beforehand NOT a pass: 14 marks. 11 are the count of one timing-driven event (0x06 repair list; 37 to 105 across modes, 43 to 97 among the plain runs alone), 2 are one ship's end hull (about 57 or 62 %, both seen within one mode), 1 is a median delay 5 ms off. Read as chance: no mode is high or low throughout; that reading is not the rule's. Files, clean exit, no process left and port freed passed in all 64. Quiet still makes a log file with only its header line. The macOS cloud build ran no --record then; it does since the same evening, in the server's loop test. Runs: ops06-telemetry. Second set the same day, 46 runs on each system, under a rule written before it that judges the 0x06 count and the end hull by the spread of the plain runs: Linux no mark; files and exits passed in all 92. Windows NOT a pass: 7 runs, one of them a plain run, had a median delay of 23 to 24 ms against 18 (limit 5), and the trace runs' median 0x06 count was 91 against a plain 43 to 85; that is one event, counted once for each of four clients. The test machine was busy with other work for part of that evening; only 2 of the 7 slow runs began in that time, so the result stands. Across both sets neither mark follows a mode; that is a reading, not a pass. Stays in progress.

**Note:** d93e8ea4

**Test or tool:** tests/test_config.c
