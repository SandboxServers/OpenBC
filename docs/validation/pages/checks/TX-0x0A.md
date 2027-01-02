# TX-0x0A: System switches are passed on alike. Switches the server makes itself are checked separately.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x0A

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** SubsysStatus — correlate 0x0A with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

A client's is passed on alike, another player's ship included, as the original does. Ours now sends switches of its own too. Missing: when the server switches a system itself (engineering checks); about 1 in 20 of a client's is passed to nobody on both, not explained. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 575; bytes 18; passed on: all others (reliable) 368; all others, sender too (reliable) 93; nobody else in 88; no other 23; some of the others (reliable) 2; nobody else in, sender too (reliable) 1; own, to: everybody, (reliable) 67; one of several, (reliable) 52; the only one in, (reliable) 5; bytes 18. Ours: clients sent: (reliable) 471; bytes 18; passed on: all others (reliable) 280; nobody else in 104; all others, sender too (reliable) 60; no other 25; nobody else in, sender too (reliable) 2; own, to: everybody, (reliable) 39; one of several, (reliable) 36; the only one in, (reliable) 7; bytes 18. 2 January 2027, the taps of this night's flights (msg-rows*, net10-clean*): with another player in the game, every switch a client sent reached all of them, 79 of 79 on ours and 77 of 77 on the original; the rest (40 and 46) were sent with nobody else there, which is what 'passed to nobody' was. A switch of the server's own: 3 on ours (scene late), none on the original; engineering checks of the server's own were not provoked, and that keeps the row open.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 9fc4374
