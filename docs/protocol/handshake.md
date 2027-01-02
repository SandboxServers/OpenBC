# File handshake and settings

The server asks for hashes of five sets of game files, then sends the game's settings; the player answers "ready" and
gets the match and everything already in it.

Code: [`handshake.c`](../../src/shared/protocol/handshake.c),
[`bc_handle_checksum_response`, `fix_answer`, `send_settings_and_gameinit`,
`bc_send_late_join_state`](../../src/server/server_handshake.c).

## File check requests

```text
[20][round:u8][length:u16][folder][length:u16][filter][recursive:bit]
```

| Round | Folder | Filter | Recursive |
|---|---|---|---|
| 0 | `scripts/` | `App.pyc` | no |
| 1 | `scripts/` | `Autoexec.pyc` | no |
| 2 | `scripts/ships` | `*.pyc` | yes |
| 3 | `scripts/mainmenu` | `*.pyc` | no |
| `0xFF` | `Scripts/Multiplayer` | `*.pyc` | yes |

Rounds run one at a time: the next request goes out when the answer is accepted. A client that gets them all at once
may get the order wrong. The folder names are as recorded from the original, including the slash after `scripts/` and
the capital S. The recursive bit alone in its byte is `0x20` (no) or `0x21` (yes).

A join has time limits: the first round's answer within 30 seconds (60 where a mod is played), and all rounds within 3
minutes. Past either, the player is booted as [timed out](departure.md#four-ways-out).

## Answers

```text
[21][round:u8][version hash:u32, round 0 only][folder hash:u32][folder]
folder: [files:u16] { [name hash:u32][content hash:u32] }
        [folders:u8] { [name hash:u32] } { folder }
```

All folder name hashes come first, then each folder's contents in the same order. A repeated answer after the round
moved on is ignored. The answers for `scripts/ships` and `Scripts/Multiplayer` are long and arrive in
[parts](reliability.md#parts). Name hashes come from [`string_hash.c`](../../src/shared/checksum/string_hash.c) and
content hashes from [`file_hash.c`](../../src/shared/checksum/file_hash.c), which leaves out the compile time in a
`.pyc` file; the version hash is that of the string `60`, `0x7E0CE243`. In a recording of the original on one machine,
the five rounds took about 1.3 seconds, most of it the ship folder.

## Judging

With a manifest and without `--no-checksum`:

- Round 0's version hash must match the manifest, or the player gets `0x23` (version mismatch).
- Every file the manifest lists must be there with the same content hash. Extra files and folders pass.
- Round `0xFF` is checked the same way, folder by folder. The original sends its own copy of a differing script; we
  have no game files, so we refuse.

Without a manifest, or with `--no-checksum`, rounds 0 to 3 are accepted as they are and the contents of round `0xFF`
aren't compared. A round `0xFF` answer that can't be parsed is refused either way.

A refusal is `[22 or 23][length:u16][text]`: `0x22` names the file or folder, `0x23` gives our version. The client
shows it and leaves by itself; the seat stays taken until its goodbye, or 45 seconds.

Tests: [`test_stock_checksums.c`](../../tests/test_stock_checksums.c).

## The server's own file

Where the owner turns it on (`--torpedo-fix` or `--clock-fix`; off by default), the server can give a game one script
of ours before the first check.

```text
S  [20][04][length:u16][scripts/Multiplayer][0:u16][recursive:bit, no]
C  [21][04]...                          the files in that folder
S  [25][length:u16][Scripts/Multiplayer/OpenBCTorpedoFix.py][the file]
C  [27]                                 one byte: the file was dealt with
S  [28]
S  [20][04]...                          asked again, to see whether it was kept
```

A game that already has what is offered goes straight to round 0. A game that lacks it asks its player before it keeps
the file; after 120 seconds without an answer the player is booted as timed out. A player who was offered it before in
this run of the server, or whose game could not keep it, goes on without. Where the server needs a part of the file
(`--all-systems`, `--stations`), such a player is booted instead, with reason 0. Where maps change and rounds are timed,
the server may send the first of these requests only to see who has the file,
and offers nothing.

## Settings

After the last round, the server sends three messages, in this order:

1. `[28]`, one byte: the file transfer's "no files are left to send". The original sends it here too.
2. Settings:

```text
[00][game time:f32][collision damage:bit][slow host:bit][seat - 1:u8]
[length:u16][map name][renamed:bit]
if renamed: [length:i32][name: UTF-16LE, no terminator]
```

The three bits share one byte, the first one after the game time. `0x61` there means three bits with only the first
set. Read the bits through a bit reader, not by position. The server always sends "slow host" as 0.

3. `[01]`, game initialize, one byte.

The server doesn't send `0x16` (collision setting) during the join; the settings carry it.

If the seat's last wreck is still burning, these wait until it has gone.

## Ready

The client answers with `[2A][bit]`. A third byte is OpenBC's own: the original sends none. `B` is openbc-bot; any
other says the player's program is not the original game, which the server logs and shows in `players` as `other`. The bit says it is on a modem; a modem player in a game of more than four gets
[state updates](state.md#rates) less often. The server answers, in this order:

1. [Match settings](rounds.md#match-settings) (`0x35`)
2. [Scores](rounds.md#scores) of players in the game and of those who have left
3. Every ship as it is now ([objects](objects.md)); one in warp follows when it arrives
4. Torpedoes and bolts in flight
5. Holes in the hulls (`0x29`, [contacts](contacts.md#holes-in-hulls))
6. The new-player event, `0x17`, to the newcomer and everyone else in the game

```text
[17][class:i32 = 0x866][event:i32 = 0x8000F1][source:i32 = 0][destination:i32 = the seat's ship ID][player number:u8]
```

A repeated "ready" gets `0x35` and `0x17` again, and the state (steps 2 to 5) at most once in 5 seconds (with a mod's
mission script, that also goes for `0x35`, and the script sends the scores). The server
never sends a `0x2A`, and never sends `0x17` with another event code.

## Peer states

The server takes a player through: connecting, waiting (between rounds), checking, checking the last round, lobby,
in game; or refused. Game messages other than the check answers and `0x27` are rejected before the lobby. Relays and
broadcasts go to players in game, a new ship too; a player in the lobby gets the ships after their `0x2A`
([`peer.h`](../../include/openbc/peer.h)).

## Checks

[JOIN-05](../validation/pages/checks/JOIN-05.md), [JOIN-06](../validation/pages/checks/JOIN-06.md),
[JOIN-07](../validation/pages/checks/JOIN-07.md), [JOIN-08](../validation/pages/checks/JOIN-08.md),
[JOIN-18](../validation/pages/checks/JOIN-18.md), [JOIN-19](../validation/pages/checks/JOIN-19.md),
[JOIN-20](../validation/pages/checks/JOIN-20.md). Tests: `existing_ships_come_after_the_mission` in
[`test_join_flow.c`](../../tests/test_join_flow.c).

## Applies to

openbc-server at `b1a00877`.
