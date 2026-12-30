# RX-GAME_INITIALIZE: Sent by our server at the same moments and in the same form as by the original.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-GAME_INITIALIZE

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** game initialize — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: One to each player joining, reliably, after 0x28 and before 0x01, 46 bytes, by both. The bytes that differ are the game's time and the player's number. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: somebody not yet in, (reliable) 642; one of several, (reliable) 2; bytes 46. Ours: own, to: somebody not yet in, (reliable) 583; one of several, (reliable) 1; bytes 46. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out)

One to each player joining, reliably, after 0x28 and before 0x01, 46 bytes, by both. The bytes that differ are the game's time and the player's number. A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: somebody not yet in, (reliable) 642; one of several, (reliable) 2; bytes 46. Ours: own, to: somebody not yet in, (reliable) 583; one of several, (reliable) 1; bytes 46.

**Test or tool:** docs/protocol/protocol-reference.md

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
