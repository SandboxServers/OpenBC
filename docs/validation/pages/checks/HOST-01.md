# HOST-01: With nothing to do both servers advertise the same and stay up; ours uses far less processor. The original's own default system is not measured.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Boot stock dedicated and OpenBC with defaults, no clients and no operator input

**It passes when:** Compare advertised mission, system, clock, capacity, no phantom human, CPU and continuing service

## Proof

No clients, no operator (tools/stock_host.py --scene defaults, fights-m1-host, one pair of 11 min and two of 90 s): mission, capacity 8, no players but the host, no time or score limit, open playing, the same at start and end on both. Names differ (the lab's option 'My Game', ours 'OpenBC Server'), a setting. Processor: the original 9 to 26 percent of one core, ours under 1. Not measured: the original's own default system (the lab's pilot picks one)

**Test or tool:** tests/test_gamespy.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-defaults1"></a>defaults1<br><a id="run-defaults2"></a>defaults2<br><a id="run-defaults3"></a>defaults3 | 2026-12-28 | nothing set, no clients |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 880e766 | Matched | the same advertised state at start and end |
