# HOST-11: A missing or wrong password is refused and the right one accepted, as on the original. The server list's password box is untried.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-11

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Try blank, incorrect and correct password on each exposed route

**It passes when:** Compare listing, result text, slot cleanup and subsequent successful join

## Proof

Paired games, three pairs (p5 to p7): no password and a wrong one give Disconnected: Incorrect Password and no slot is used; the right one in other letters then joins; the browser shows *name and password 1. The refusal's first datagram is byte for byte; the original sends the boot once more. Limits: the clients connected directly with -Password; the password box of the server list was not typed into

**Test or tool:** tests/test_gamespy.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-p5-password"></a>p5-password<br><a id="run-p6-password"></a>p6-password<br><a id="run-p7-password"></a>p7-password | 2026-12-28 | server with a password, direct connect |  | original 1.1 dedicated server 81d884e1922c | 31c0e1b | Matched | as expected on both |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- fd123d7 A ban list of any length is read whole
- LAB-10 is proven on Windows and Linux
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
