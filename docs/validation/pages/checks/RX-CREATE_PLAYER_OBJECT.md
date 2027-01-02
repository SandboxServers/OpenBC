# RX-CREATE_PLAYER_OBJECT: A newcomer can be told a damaged system's amount one step off on ours. A client's ship creation is passed on alike.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-CREATE_PLAYER_OBJECT

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** create player object — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

A client's is passed on alike. Missing: the replay a joiner gets, field by field (SPAWN checks). 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: clients sent: (reliable) 1281; bytes 92 to 124; passed on: all others (reliable) 970; nobody else in 305; no other 6; own, to: one of several, (reliable) 448; all but one, (reliable) 62; 2, some not in, (reliable) 6; bytes 94 to 116. Ours: clients sent: (reliable) 1370; bytes 93 to 116; passed on: all others (reliable) 1066; nobody else in 281; no other 23; own, to: one of several, (reliable) 348; all but one, (reliable) 30; somebody not yet in, (reliable) 6; bytes 105 to 116. 2 January 2027: as TX-0x03; a system's amount one step apart on a ship in use keeps it open. By rules/message-rows.md a difference outside its list makes the row Different.

**Finding:** seen

**Test or tool:** docs/protocol/protocol-reference.md

**Fixed or seen in:** f6ea25ea
