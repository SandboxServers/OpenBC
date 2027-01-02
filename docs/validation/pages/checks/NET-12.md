# NET-12: The four repair and explosion events match when provoked; in a fight the original sends one more beyond-repair report from a dead ship.

[All checks](../README.md) > [Transport and endurance](../categories/transport-and-endurance.md) > NET-12

> [!WARNING]
> **Different. This is not final.** openbc-server differs here, or a later flight disagreed with the result. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Provoke each of the four events in 0x06 once: system added, repaired, not repairable, ship exploding

**It passes when:** Match class, event number, source, destination, extra fields, receivers and number of copies

## Proof

Build 8856b4d8 against the original 81d884e1922c, farm with --tap, 2 January 2027, rules in rules/net-12.md, each committed before its runs. Scene net12, versions 1 and 2, three pairs each (msg-rows12, msg-rows13): added (0x8000df), not repairable (0x800075), repaired (0x800074) and exploding (0x80004e) all seen on both; in every step the same messages with the same copies to each receiver, but for ours' 0x800015 (DIFF-17) and the burn time in 0x80004e, drawn anew at each death. Burn time, scene teamfrags, twelve pairs (msg-rows14): 72 deaths a side, means 9.87 and 9.77 s, two-sample p 0.96. What still differs, from teamfrags (msg-rows2, three pairs): the original sends one more 0x800075 from a ship 2 to 4 s after it has died (rows TX-0x06 and RX-HOST_EVENT).

**Finding:** seen

**Fixed or seen in:** 8856b4d8
