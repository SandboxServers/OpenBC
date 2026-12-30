# RX-DELETE_PLAYER_FROM_GAME: Players leaving are announced as by the original, after a fix to how ours wrote the name.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-DELETE_PLAYER_FROM_GAME

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** delete player from game — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: Sent by the server reliably to those in the game when a player leaves; ours gave the name's length in two bytes until 6117ebe, and since then the layout is the original's (the lengths left differ by the names; shorter ones of ours are from branch builds without the fix). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: the only one in, (reliable) 67; everybody, (reliable) 45; somebody not yet in, (reliable) 4; 2, some not in, (reliable) 2; bytes 9 to 11. Ours: own, to: the only one in, (reliable) 48; everybody, (reliable) 6; bytes 7 to 10. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out)

Sent by the server reliably to those in the game when a player leaves; ours gave the name's length in two bytes until 6117ebe, and since then the layout is the original's (the lengths left differ by the names; shorter ones of ours are from branch builds without the fix). A stock client on each side gets the same message the same way, so what it does with it is the same stock code. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: the only one in, (reliable) 67; everybody, (reliable) 45; somebody not yet in, (reliable) 4; 2, some not in, (reliable) 2; bytes 9 to 11. Ours: own, to: the only one in, (reliable) 48; everybody, (reliable) 6; bytes 7 to 10.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 6117ebe

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 2b93227 Server browser queries are answered as by the original: the keys asked, rising numbers, parts
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
