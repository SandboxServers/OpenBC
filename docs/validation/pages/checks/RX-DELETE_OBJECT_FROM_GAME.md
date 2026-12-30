# RX-DELETE_OBJECT_FROM_GAME: Both remove the starbase alike on restart; ours also removes wrecks in a freed seat, on purpose.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-DELETE_OBJECT_FROM_GAME

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** delete object from game — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

After a restart both send it for the starbase to everybody (76 and 76). Ours also sends some when it clears a wreck of a seat (a trial switch, in some runs). Missing: that decision. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: own, to: everybody, (reliable) 76; bytes 5. Ours: own, to: everybody, (reliable) 76; one of several, (reliable) 56; the only one in, (reliable) 6; bytes 5.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 6117ebe
