# HOST-11: A missing or wrong password is refused and the right one accepted, as on the original; through the server list a right and a wrong word were tried, not a missing one.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-11

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Try blank, incorrect and correct password on each exposed route

**It passes when:** Compare listing, result text, slot cleanup and subsequent successful join

## Proof

Paired games, three pairs (p5 to p7): no password and a wrong one give Disconnected: Incorrect Password and no slot is used; the right one in other letters then joins; the browser shows *name and password 1. The refusal's first datagram is byte for byte; the original sends the boot once more. Limits: the clients connected directly with -Password; the password box of the server list was not typed into (the lab filled it from options.cfg). 2027-01-01 (pw1 to pw3, build adfe6be2, drawn): from the LAN list into a server with a password, missions 1, 2, 3 and 5 with the right word: listed, joined and seen by a second player on both, three pairs each; mission 1 with a wrong word: refused with "Disconnected: Incorrect Password" on both, three pairs. No join through the list without a password was flown.

**Test or tool:** tests/test_gamespy.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-p5-password"></a>p5-password<br><a id="run-p6-password"></a>p6-password<br><a id="run-p7-password"></a>p7-password | 2026-12-28 | server with a password, direct connect |  | original 1.1 dedicated server 81d884e1922c | 31c0e1b | Matched | as expected on both |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
