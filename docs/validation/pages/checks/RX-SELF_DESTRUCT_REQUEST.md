# RX-SELF_DESTRUCT_REQUEST: A self-destruct request is kept by both servers, and the sender's ship dies once: one death, no kill for anybody, on every screen.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-SELF_DESTRUCT_REQUEST

> [!WARNING]
> **To renew, not final.** This check is shown another way, but we can't confirm it on the current build.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** self destruct request — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Shown by `packets`: A self-destruct request is kept by both servers, and the sender's ship dies once: one death, no kill for anybody, on every screen. 31 December, build dc22653c (branch work/first-switch, not on main, its option off) against the original 81d884e1922c, farm machine-c with --tap: scene msgeffects 1 (out-fx) and 2 (out-fx2), three pairs each. Each of 12 runs: one request sent, none passed on; every screen's final score gives the sender 1 death and nobody a kill. Delivery over 60 and 55 recordings: message-audit-20261231-rows.txt. Second read by evidence engineering from the recordings.

31 December, build dc22653c against the original 81d884e1922c, farm machine-c with --tap: scene msgeffects 1 (out-fx) and 2 (out-fx2), three pairs each. Each of 12 runs: one request sent, none passed on; every screen's final score gives the sender 1 death and nobody a kill. Earlier: Kept by the server on both. Missing: its effect (self-destruct checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 184; unreliable 5; bytes 1; passed on: no other 178; nobody else in 11. Ours: clients sent: (reliable) 251; bytes 1; passed on: no other 242; nobody else in 9.

**Test or tool:** docs/protocol/protocol-reference.md
