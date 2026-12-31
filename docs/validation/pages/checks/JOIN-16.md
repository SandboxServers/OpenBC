# JOIN-16: Quitting or crashing players are reported to the others as by the original. Removal by the host works on ours too and looks alike, not graded yet.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-16

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Quit, kill and boot one of three clients. Save transport messages 5 and 4 to the two others

**It passes when:** Match type, ID, receivers and order; both remaining clients drop the name from their lists

## Proof

Three pairs: after a quit the two others get message 5 for the one who left; after a killed program the host's client gets the boot (reason 1) for it; names, numbers and receivers are the same. Not done: a boot by the host (ours has no operator), and reading the names off the clients' lists. fights-m1-roster: r3 to r5 the original, o1 to o3 ours (tools/stock_roster.py: three clients, the third under the first's name, the second quits, the third's program is ended, the second comes again) Since then: The owner can now type kick NAME into the server (--console), which does what the original host's Boot button does. Scene hostboot, three pairs (fights-m1-hostboot, hb1 to hb3, on 2c001f8): the removed game is told reason 4 and shows round over, the others get the same list and messages and the removed ship counts a death, alike in all six; on coming back ours restores the score (JOIN-22). Not graded: the PC flew six to seven fights beside them. Drawn, 2026-12-31, scene hostboot, three pairs (build-win/fights-life hk1 to hk3, ours 846a6f8e, not graded, nothing closed by it. Flown on pilot 2c7f5ce82c46, not the reference c27bac03724a; c27 adds only a ping word, a charge order and tractor logging, none used by this scene (evidence engineering, 31 December)): removal by the host: the booted game gets reason 4 and shows round over, the other player is told the same message types in the same order and drops the name, the booted ship counts a death, coming again works, no crash.

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-roster-o1"></a>roster-o1<br><a id="run-roster-o2"></a>roster-o2<br><a id="run-roster-o3"></a>roster-o3 | 2026-12-28 | three clients, one name twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host name fix (likely f54abe2) | Matched | 5 after the quit, boot reason 1 after the kill, same receivers and numbers |
