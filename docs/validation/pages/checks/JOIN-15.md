# JOIN-15: A full server, a wrong password, a ban and removal by the host are refused or told as by the original; removal is not graded. Other reasons for refusal are still to be tried.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-15

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Fill the server, end a round and fail the file check, then join with a stock client. Save the refusal on the wire. Then trigger every other reason 0 to 5

**It passes when:** Match message type, reason, player ID, the text shown and the time until the client is back in its menu

## Proof

A full server is refused as on the original in three pairs: same text, same time. The other reasons for a refusal are still to do. Wrong password (2) and ban (5): text, time and first datagram as the original (p5 to p7, b8 to b10); the original sends the boot twice, ours once. Booted by the host (4) has no way to be ordered on ours Since then: The owner can now type kick NAME into the server (--console), which does what the original host's Boot button does. Scene hostboot, three pairs (fights-m1-hostboot, hb1 to hb3, on 2c001f8): the removed game is told reason 4 and shows round over, the others get the same list and messages and the removed ship counts a death, alike in all six; on coming back ours restores the score (JOIN-22). Not graded: the PC flew six to seven fights beside them. Drawn, 2026-12-31, scene hostboot, three pairs (build-win/fights-life hk1 to hk3, ours 846a6f8e, not graded, nothing closed by it. Flown on pilot 2c7f5ce82c46, not the reference c27bac03724a; c27 adds only a ping word, a charge order and tractor logging, none used by this scene (evidence engineering, 31 December)): reason 4 (removal by the host) as on the original; the text on the screen was not read.

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Test or tool:** tools/stock_door.py

**Issue:** 220

**Fixed or seen in:** 91d3d1c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-d2-door-JOIN-15"></a>d2-door-JOIN-15<br><a id="run-d3-door-JOIN-15"></a>d3-door-JOIN-15<br><a id="run-d4-door-JOIN-15"></a>d4-door-JOIN-15 | 2026-12-27 | a third player on a server with two seats |  | original 1.1 dedicated server | 91d3d1c (bin22) | Matched | Disconnected: Too many players. 1.3 s after its start on both |
