# JOIN-09: Joining during the results works alike, but after a restart the original keeps newcomers out and ours lets them in, which is deliberate.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-09

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Connect during loading, debrief and reset then cancel or wait

**It passes when:** Compare pending joins, retry interval, timeout and first successful admission

## Proof

Stock clients on a round of two minutes (tools/stock_wait.py, fights-m1-wait). One who joins while the results are shown waits and is timed out after 45 s on both, same text, three pairs; ours listed the waiting player in the server browser and the original did not (fixed, 6bab3c2, pairs ws4 to ws6 flown after). With a restart, three pairs: the original dedicated host times the waiting player out all the same, and also one who joins afresh from another address after the restart; ours lets both in. The source agrees: the end of a round closes the door to new players and only StartMission opens it, which a dedicated host runs once. The restart was called by the lab's pilot on the host; a dedicated server has no button for it. Deliberate, the same decision as END-17 (2026-12-28; docs/validation/original-defects.md): ours lets newcomers wait only while the results are shown and takes them with the next round. Not tried: joining while the host loads, cancelling the wait, a playing host

**Finding:** seen

**Test or tool:** tests/test_join_flow.c

**Fixed or seen in:** 6bab3c2

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-wait-ws4"></a>wait-ws4<br><a id="run-wait-ws5"></a>wait-ws5<br><a id="run-wait-ws6"></a>wait-ws6 | 2026-12-28 | joins at the results screen and waits |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 6bab3c2 | Matched | Connecting, then Disconnected: Timed Out after 45 s; not told to the browser |
| <a id="run-wait-wr7"></a>wait-wr7<br><a id="run-wait-wr8"></a>wait-wr8<br><a id="run-wait-wr9"></a>wait-wr9 | 2026-12-28 | waits, the host restarts; another joins later |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, 6bab3c2 | Deviation | ours lets both in; the original times both out |

## What changed since

- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 1f03eb8 Finer hulls for every ship, odd ships put out, wrong settings refused
- 9d1766b A newcomer is not started in a seat whose wreck still burns
