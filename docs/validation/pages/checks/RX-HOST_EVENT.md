# RX-HOST_EVENT: Repair and death events look alike; ours sent a few to only one player, which is not explained.

[All checks](../README.md) > [Reference dispatcher](../categories/reference-dispatcher.md) > RX-HOST_EVENT

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** host event — trigger through a legitimate stock action and identify the matching wire row

**It passes when:** Match sender, recipient list including echo, delivery class, order, decoded fields, local handling and exactly one intended effect. Record any host-only or client-only path

## Proof

All four kinds of event go reliably to everybody, in the same layout; the bytes that differ are object numbers. Missing: ours sent 16 repair-queue events to one player only, not explained; when and how often each is posted belongs to the repair and death checks. 273 recordings of the original and 270 of ours (message_audit.py, 2026-12-28; full-server runs left out). Original: 01010000df008000 own, to: everybody, (reliable) 14521; the only one in, (reliable) 766; 2, some not in, (reliable) 58; somebody not yet in, (reliable) 24; bytes 17; 0c01000074008000 own, to: everybody, (reliable) 1139; the only one in, (reliable) 71; 2, some not in, (reliable) 44; bytes 21; 0c01000075008000 own, to: everybody, (reliable) 1833; the only one in, (reliable) 22; 2, some not in, (reliable) 5; bytes 21; 298100004e008000 own, to: everybody, (reliable) 580; the only one in, (reliable) 98; somebody not yet in, (reliable) 4; 2, some not in, (reliable) 2; bytes 25. Ours: 01010000df008000 own, to: everybody, (reliable) 8683; the only one in, (reliable) 271; one of several, (reliable) 16; 2, some not in, (reliable) 1; bytes 17; 0c01000074008000 own, to: everybody, (reliable) 591; the only one in, (reliable) 37; 2, some not in, (reliable) 3; one of several, (reliable) 1; bytes 21; 0c01000075008000 own, to: everybody, (reliable) 2089; the only one in, (reliable) 12; 2, some not in, (reliable) 2; bytes 21; 298100004e008000 own, to: everybody, (reliable) 729; the only one in, (reliable) 57; one of several, (reliable) 2; bytes 25.

**Test or tool:** docs/protocol/protocol-reference.md
