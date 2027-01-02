# OPS-06: Every logging and recording mode wrote what it should and ended cleanly on Linux and Windows; two measures that vary by chance missed the rule written beforehand.

[All checks](../README.md) > [Dedicated policies and deployment](../categories/dedicated-policies-and-deployment.md) > OPS-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Run quiet, verbose, file logging, tracking, replay recording and no disk logging on supported platforms

**It passes when:** Compare behavior and timing, usable records, clean exit and no orphan processes

## Proof

2027-01-01: one recorded four-bot fight played 32 times each into the server on a Linux and a Windows test machine, in ten modes. By the rule written beforehand NOT a pass: 14 marks. 11 are the count of one timing-driven event (0x06 repair list; 37 to 105 across modes, 43 to 97 among the plain runs alone), 2 are one ship's end hull (about 57 or 62 %, both seen within one mode), 1 is a median delay 5 ms off. Read as chance: no mode is high or low throughout; that reading is not the rule's. Files, clean exit, no process left and port freed passed in all 64. Quiet still makes a log file with only its header line. The macOS cloud build never runs --record. To close: a new rule judging those two against the spread of the plain runs, written before a fresh set of runs. Runs: ops06-telemetry.

**Note:** d93e8ea4

**Test or tool:** tests/test_config.c
