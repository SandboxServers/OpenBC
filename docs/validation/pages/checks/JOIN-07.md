# JOIN-07: Join settings match, with collisions on or off and renamed players. The modem bit is unset on both hosts that are not on a dial-up line; only an original host on one sets it.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-07

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Cross collision on/off with broadband/modem and renamed/unmodified

**It passes when:** Parse time, collision, host modem, slot, mission and optional replacement name independently

## Proof

The settings message (0x00) byte for byte but for the game time: collisions on (fights-m1-ready7, jr1 to jr3) and off (col1 to col3, original's host with the option set to 0, ours with --no-collision), and renamed players (fights-m1-names, m1 to m3 and s1 to s3). Modem bit: a stand-in dial-up connection for the original host (scene modem and OPENBC_GAME_MODEM, on work/pilot-next until the helper changes; runs md11 and md21, md22): its settings have the bit set (0x63 where ours sends 0x61, read in both clients' packet logs), the rest as ours but for the game time. Ours always sends it unset. A real modem was not used. What the client then shows in its menus was not looked at. Ours is a server and is never on a dial-up line, so the unset bit is all it can be

**Note:** Compare modem and name flags against receiver

**Test or tool:** tests/test_join_flow.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | renamed players |  | work/m1-host, 532724e | Matched | the settings message is the same but for the game time |
| 2026-12-28 | renamed players |  | work/m1-host, 532724e | Matched | the settings message is the same but for the game time |
| 2026-12-28 | renamed players |  | work/m1-host, 532724e | Matched | the settings message is the same but for the game time |
| 2026-12-28 | collisions on |  | work/m1-host, 17b53c6 | Matched | the settings message is the same but for the game time |
| 2026-12-28 | collisions on |  | work/m1-host, 17b53c6 | Matched | the settings message is the same but for the game time |
| 2026-12-28 | collisions on |  | work/m1-host, 17b53c6 | Matched | the settings message is the same but for the game time |
| 2026-12-28 | collisions off |  | work/m1-host, 17b53c6 | Matched | the settings message is the same but for the game time |
| 2026-12-28 | collisions off |  | work/m1-host, 17b53c6 | Matched | the settings message is the same but for the game time |
| 2026-12-28 | collisions off |  | work/m1-host, 17b53c6 | Matched | the settings message is the same but for the game time |

## What changed since

- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 9d1766b A newcomer is not started in a seat whose wreck still burns
- 2c001f8 Host removal: the order "boot NAME" on both hosts, and the scene hostboot (HOST-12)
- fd9d7f9 Console: answers go through the log's queue at every level
- no control characters in any log line
