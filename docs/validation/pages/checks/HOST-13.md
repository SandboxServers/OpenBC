# HOST-13: Unusual server browser questions get the same answers as from the original; answers too long for one packet are split the same way.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-13

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: the messages of both servers compared.

## What is checked

**Do:** Send a query with several keys, one with echo, one with secure and a key together, one unknown, and one whose answer passes 1350 bytes

**It passes when:** Each key answered once in order, long answers in numbered parts, final only at the end, own rising queryid

## Proof

Shown by `packets`: fights-m1 q8 to q10 (three pairs, the same answers, four numbered parts); the over-1350 case is not reachable in the original (limits read in MultiplayerMenus.py and GameSpy.cpp) and ours is held by tests/test_gamespy.c a_long_answer_is_split_before_1350

Several keys, echo, secure alone and with keys, unknown, a key without its closing backslash and packets (four numbered parts): the same answers as the original in three pairs (q8 to q10). An answer past 1350 bytes takes a fuller lobby than was flown; ours splits it in tests/test_gamespy.c 2 January (flight forensics, by reading and one try): the original cannot send an answer over 1350 bytes through its own menus (game name 30 and player name 15 characters, 16 seats, 256 bytes of a query read; about 1100 at worst), and it formats each value into 200 bytes, so a much longer name would overrun it. The split rule read in its source (a new part at 1350) is ours, held by test_gamespy a_long_answer_is_split_before_1350.

**Finding:** checked

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 2b93227

## What changed since

- e138b9e The FedStarbase's data, as a ship no player may choose
- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
