# RX-STOP_FIRING_AT_TARGET: Docking, one cause of this message, is not possible in multiplayer. A second cause, a tractor beam that cannot move its target, is not tried.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-STOP_FIRING_AT_TARGET

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** stop firing at target — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Rule: rules/message-rows.md, Excluded. Sender: only the docking tractor's stop sends it (read from the source, 28 December). No stock action reaches it in a multiplayer game: in Mission5, the one mission with a starbase, the helm's Dock button is greyed out for the defending player at 230, 185 and 120 units, at green alert too, on both servers (2 January 2027, build 8856b4d8 against 81d884e1922c, scene docking, msg-rows17 and msg-rows18). Count: none in the 273 recordings of the original and 270 of ours read by message_audit.py on 28 December, none in three pairs of stopat1 (msg-rows16, quitting under fire and tractor) or the docking pairs. 2 January, after a review remark on PR #563: reopened. audit-02 names a second sender, a tractor beam that cannot move its target while it has another target left, which the docking runs do not try.

**Test or tool:** docs/protocol/protocol-reference.md
