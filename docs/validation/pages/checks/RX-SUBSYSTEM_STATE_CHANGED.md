# RX-SUBSYSTEM_STATE_CHANGED: A player's system switch is passed to the same players by both servers, and both hosts take it: a later joiner is told the system is off.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-SUBSYSTEM_STATE_CHANGED

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** subsystem state changed — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: A player's system switch is passed to the same players by both servers, and both hosts take it: a later joiner is told the system is off. 31 December, build dc22653c (branch work/first-switch, not on main, its option off) against the original 81d884e1922c, farm machine-c with --tap: scene msgeffects 1 (out-fx) and 2 (out-fx2), three pairs each. Scene 1, six runs: the switches of the shields, beams and cannons reach the other player the same number of times on both. Scene 2, six runs: every switch the sender's game reported (shields, disruptor beams, cannons, torpedoes; which it reports is chance, original-defects.md) reads off in what the joiner is told, every unreported one on, at both joins, on both servers. Delivery over 60 and 55 recordings: message-audit-20261231-rows.txt. Second read by evidence engineering from the recordings.

31 December, build dc22653c against the original 81d884e1922c, farm machine-c with --tap: scene msgeffects 1 (out-fx) and 2 (out-fx2), three pairs each. Scene 1, six runs: the switches of the shields, beams and cannons reach the other player the same number of times on both. Scene 2, six runs: every switch the sender's game reported (shields, disruptor beams, cannons, torpedoes; which it reports is chance, original-defects.md) reads off in what the joiner is told, every unreported one on, at both joins, on both servers. Delivery over 60 and 55 recordings: message-audit-20261231-rows.txt. Earlier: A client's is passed on alike, another player's ship included, as the original does. Ours now sends switches of its own too. Missing: when the server switches a system itself (engineering checks); about 1 in 20 of a client's is passed to nobody on both, not explained. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 575; bytes 18; passed on: all others (reliable) 368; all others, sender too (reliable) 93; nobody else in 88; no other 23; some of the others (reliable) 2; nobody else in, sender too (reliable) 1; own, to: everybody, (reliable) 67; one of several, (reliable) 52; the only one in, (reliable) 5; bytes 18. Ours: clients sent: (reliable) 471; bytes 18; passed on: all others (reliable) 280; nobody else in 104; all others, sender too (reliable) 60; no other 25; nobody else in, sender too (reliable) 2; own, to: everybody, (reliable) 39; one of several, (reliable) 36; the only one in, (reliable) 7; bytes 18.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 9fc4374

## What changed since

- e23d8b2 Relay: a shot must name a weapon of the sender's ship
- 04a8af8 Relay: a state message must name a system of a ship
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 9d1766b A newcomer is not started in a seat whose wreck still burns
