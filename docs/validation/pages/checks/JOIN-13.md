# JOIN-13: The ban list behaves as the original's, and ours also bans by the address the packets come from, a decided difference. Not tried from outside a router.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-13

> [!WARNING]
> **To renew, not final.** This check differs on purpose, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Put an address, a part with 255 and a host name in banlist.txt, change the file while the server runs, then join from inside and outside a router

**It passes when:** Refused before any file check with the text You Are Banned; the file is read again at each connect; note which address counts (the one the client reports) and whether we offer a ban at all

## Proof

HOST-12 only asks whether bans exist. The Ban button writes the packet address, the test reads the address the client reports, so the two can differ behind a router. Original, three pairs (b8 to b10): the list is read at every connect (rewritten while it ran); the address the client states counts, exactly and as a.b.255.255, and the address the packets come from does not; text You have been banned, refused before any file check. Ours does the same and also bans by the packets' address: decided by the owner on 2026-12-28: the address the packets come from counts as well as the stated one. Host names: the original looks them up (read from its source), ours now does too (tests/test_access.c), not measured. Not done: from outside a router. Different on purpose: the original looks every name up at every connect (read from its source). Ours looks names up at the start and after the list has changed while nobody is in, because a slow lookup would stop the one thread for every player and anybody can send a connect; addresses apply at the next connect (tests/test_access.c). Wanted difference, from reading the rebuilt source and not measured: when banlist.txt cannot be opened the original bans nobody, ours keeps the list as it last read it; an empty file bans nobody on both

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 31c0e1b

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | banlist: exact and 255 pattern of the stated address, and the source address |  | 31c0e1b | Deviation | stated address and pattern refused by both; source address refused by ours only |
| 2026-12-28 | banlist: exact and 255 pattern of the stated address, and the source address |  | 31c0e1b | Deviation | stated address and pattern refused by both; source address refused by ours only |
| 2026-12-28 | banlist: exact and 255 pattern of the stated address, and the source address |  | 31c0e1b | Deviation | stated address and pattern refused by both; source address refused by ours only |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
- e3deb50 Ban names are looked up out of the way of the game
- tests take their servers with them
