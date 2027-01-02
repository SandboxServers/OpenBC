# RX-STOP_FIRING_AT_TARGET: Only docking sends this message, and a multiplayer game does not let anybody dock.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-STOP_FIRING_AT_TARGET

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** stop firing at target — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

Rule: rules/message-rows.md, Excluded. Sender: only the docking tractor's stop sends it (read from the source, 28 December). No stock action reaches it in a multiplayer game: in Mission5, the one mission with a starbase, the helm's Dock button is greyed out for the defending player at 230, 185 and 120 units, at green alert too, on both servers (2 January 2027, build 8856b4d8 against 81d884e1922c, scene docking, msg-rows17 and msg-rows18). Count: none in the 273 recordings of the original and 270 of ours read by message_audit.py on 28 December, none in three pairs of stopat1 (msg-rows16, quitting under fire and tractor) or the docking pairs. The second sender audit-02 names is the same one: TractorBeamProjector::DockTarget, run only in the tractor's second docking stage, where the beam has brought its target in (a fixed target returns before that). Of the stock game's compiled scripts only AI/Compound/TractorDockTargets sets a docking mode; it is reached through AI/Compound/DockWithStarbase, whose callers are the helm's Dock button, the campaign's scripts, Systems/Starbase12 and a fleet order. None under Multiplayer refers to any of them, the multiplayer systems do not load Starbase 12, and the Mission5 starbase's AI sets no docking mode. Second read by evidence engineering: DockTarget runs only in the second docking stage, which only the first stage leads to, and only AI/Compound/TractorDockTargets and campaign scripts set the first; no script under Multiplayer refers to either. Agreed.

**Finding:** checked

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** 8856b4d8
