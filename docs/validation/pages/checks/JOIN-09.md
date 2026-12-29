# JOIN-09: Joining during the results works alike, but after a restart the original keeps newcomers out and ours lets them in, which is deliberate.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-09

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Connect during loading, debrief and reset then cancel or wait

**It passes when:** Compare pending joins, retry interval, timeout and first successful admission

## Proof

Stock clients on a round of two minutes (tools/stock_wait.py, fights-m1-wait). One who joins while the results are shown waits and is timed out after 45 s on both, same text, three pairs; ours listed the waiting player in the server browser and the original did not (fixed, 6bab3c2, pairs ws4 to ws6 flown after). With a restart, three pairs: the original dedicated host times the waiting player out all the same, and also one who joins afresh from another address after the restart; ours lets both in. The source agrees: the end of a round closes the door to new players and only StartMission opens it, which a dedicated host runs once. The restart was called by the lab's pilot on the host; a dedicated server has no button for it. Deliberate, the same decision as END-17 (2026-12-28; docs/validation/original-defects.md): ours lets newcomers wait only while the results are shown and takes them with the next round. Not tried: joining while the host loads, cancelling the wait, a playing host

**Finding:** seen

**Test or tool:** tests/test_join_flow.c

**Fixed or seen in:** 6bab3c2

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | joins at the results screen and waits |  | work/m1-host, 6bab3c2 | Matched | Connecting, then Disconnected: Timed Out after 45 s; not told to the browser |
| 2026-12-28 | joins at the results screen and waits |  | work/m1-host, 6bab3c2 | Matched | Connecting, then Disconnected: Timed Out after 45 s; not told to the browser |
| 2026-12-28 | joins at the results screen and waits |  | work/m1-host, 6bab3c2 | Matched | Connecting, then Disconnected: Timed Out after 45 s; not told to the browser |
| 2026-12-28 | waits, the host restarts; another joins later |  | work/m1-host, 6bab3c2 | Deviation | ours lets both in; the original times both out |
| 2026-12-28 | waits, the host restarts; another joins later |  | work/m1-host, 6bab3c2 | Deviation | ours lets both in; the original times both out |
| 2026-12-28 | waits, the host restarts; another joins later |  | work/m1-host, 6bab3c2 | Deviation | ours lets both in; the original times both out |

## What changed since

- e0e4c86 Who did damage and then left is still credited when the ship dies
- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 9d1766b A newcomer is not started in a seat whose wreck still burns
- 2c001f8 Host removal: the order "boot NAME" on both hosts, and the scene hostboot (HOST-12)
