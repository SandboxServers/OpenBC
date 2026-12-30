# TX-0x2D: Team chat reaches the team, the sender included, as on the original.

[All checks](../README.md) > [OpenBC wire inventory](../categories/openbc-wire-inventory.md) > TX-0x2D

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** TEAM_CHAT_MESSAGE — correlate 0x2D with stock captures and the dispatcher or mission script

**It passes when:** Verify actual direction, framing, routing, values, timing and resulting state. Document absent cases without emitting synthetic events into stock clients

## Proof

Shown by `packets`: A team's chat goes reliably to the team including the sender, by both (also alone in a team). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 34; bytes 15 to 27; passed on: no other, sender too (reliable) 17; all others, sender too (reliable) 15; all others (reliable) 2. Ours: clients sent: (reliable) 33; bytes 15 to 27; passed on: no other, sender too (reliable) 18; all others, sender too (reliable) 15. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out)

A team's chat goes reliably to the team including the sender, by both (also alone in a team). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 34; bytes 15 to 27; passed on: no other, sender too (reliable) 17; all others, sender too (reliable) 15; all others (reliable) 2. Ours: clients sent: (reliable) 33; bytes 15 to 27; passed on: no other, sender too (reliable) 18; all others, sender too (reliable) 15.

**Test or tool:** docs/protocol/protocol-reference.md

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
