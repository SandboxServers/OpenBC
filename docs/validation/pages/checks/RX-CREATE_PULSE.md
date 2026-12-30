# RX-CREATE_PULSE: Passed on to the other players exactly as by the original.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CREATE_PULSE

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** create pulse — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: Passed on byte for byte to everybody else in the game, reliably, never back to the sender, and in the sender's order, by both. The few not delivered are as frequent on both, or ours came from lossy-link and late-join runs (without those: 9 of 89074 0x07, no 0x19 or 0x1A). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 3911; bytes 14; passed on: all others (reliable) 3851; no other 60; own, to: one of several, (reliable) 60; bytes 14. Ours: clients sent: (reliable) 6654; bytes 14; passed on: all others (reliable) 6528; no other 89; nobody else in 32; nobody else in (reliable) 4; some of the others (reliable) 1; own, to: one of several, (reliable) 85; bytes 14. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out)

Passed on byte for byte to everybody else in the game, reliably, never back to the sender, and in the sender's order, by both. The few not delivered are as frequent on both, or ours came from lossy-link and late-join runs (without those: 9 of 89074 0x07, no 0x19 or 0x1A). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 3911; bytes 14; passed on: all others (reliable) 3851; no other 60; own, to: one of several, (reliable) 60; bytes 14. Ours: clients sent: (reliable) 6654; bytes 14; passed on: all others (reliable) 6528; no other 89; nobody else in 32; nobody else in (reliable) 4; some of the others (reliable) 1; own, to: one of several, (reliable) 85; bytes 14.

**Test or tool:** docs/protocol/protocol-reference.md

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
