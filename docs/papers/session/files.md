# The file challenge and its limits

The server compares fingerprints the player's game reports about itself, so the check catches changed installs, not a
game that lies.

*For a player: if a script file of yours is changed or missing, you're told which and don't get in. Extra files are
fine.*

## Claim and scope

The file checks at join and the later test of ship figures, in OpenBC at `3d4c0b7f`. A plain account is in
[how the server checks files](../../how-it-works/file-checks-and-data.md).
Numbers and order checked against ed287389; what has changed since was read at `7fba138b`.

## Vocabulary and state

| Term | Meaning |
|---|---|
| Manifest | Names and fingerprints of the files a player must have. No file contents. |
| Round | One request for one folder and file pattern: 0 to 3, then a final one numbered `0xFF` |
| Data checksum | A per-class figure in the server's ship data, compared with what the game sends about its ship |
| Permissive | No manifest loaded, or `--no-checksum`: hashes aren't compared; a final answer that can't be read is still refused |

| Round | Folder | Files | Subfolders |
|---|---|---|---|
| 0 | `scripts/` | `App.pyc` (also carries the game version) | No |
| 1 | `scripts/` | `Autoexec.pyc` | No |
| 2 | `scripts/ships` | `*.pyc` | Yes |
| 3 | `scripts/mainmenu` | `*.pyc` | No |
| `0xFF` | `Scripts/Multiplayer` | `*.pyc` | Yes |

## Control

| Step | Who |
|---|---|
| Asks | [`bc_start_checksums`](../../../src/server/server_handshake.c), request bytes in [`bc_checksum_request_build`](../../../src/shared/protocol/handshake.c) |
| Computes | The player's game |
| Judges | [`bc_checksum_response_validate` and `bc_checksum_final_validate`](../../../src/shared/protocol/handshake.c) |
| Refuses | [`reject_checksum`](../../../src/server/server_handshake.c) |

## Order and mechanism

1. Each round starts when the one before passes.
2. Round 0 also compares the game version.
3. A file in the manifest must be present with the same content, and so must a listed subfolder. Files and folders not
   in the manifest are ignored.
4. A failure names the first wrong file. The server waits for the game to leave; after 45 seconds it removes it.
5. After the final round the settings are sent, once any wreck from that seat is gone.

A server that offers its own small script (`--torpedo-fix` and the options built on it) asks the game about that file
before round 0, and sends it where it is missing ([`fix_ask`](../../../src/server/server_handshake.c)). Only a server
that cannot do without a part of it, as with `--all-systems`, turns away a game that doesn't take it.

### The separate test at spawn and in flight

Passing the files says nothing about what the game loads later. Two more tests exist:

- At ship creation the server accepts only a species in its data that players may fly, with that class's systems
  ([spawn](spawn.md)).
- Every whole position update carries a checksum of the ship's figures. If the class in the data has one and it differs,
  the player is thrown out ([`handle_state_update_input`](../../../src/server/server_dispatch.c)). A class without one,
  as a mod's may be, isn't checked.

## Quantitative contract

There's no number to compute. The limits are which folders are asked for and that each comparison is of fingerprints.

The `openbc-hash` tool ([`tools/manifest.c`](../../../tools/manifest.c)) writes all five folders, and refuses to write a
list if one is missing or holds no compiled scripts. A manifest without `Scripts/Multiplayer`, as older versions of the
tool made, is loaded with a warning and that folder isn't compared. A manifest and an answer hold up to 512 files a
folder, 64 subfolders and 512 files a subfolder, for large mods.

## Why

| Behaviour | Kind of reason |
|---|---|
| Rounds and folders | Compatibility with the original |
| A missing file is refused | Decision (DIFF-02): the original compares only files both have, so a player can delete one and supply their own |
| A changed multiplayer script is refused, not replaced | Decision (DIFF-03): the server has no game files to send |
| Extra files pass | Compatibility |
| What the original designers meant the check to stop | Unknown |

## Evidence

Matched pages that say "to renew" aren't confirmed on the current code.

| Claim | Evidence |
|---|---|
| Clean install sends the same data as on the original | [JOIN-05](../../validation/pages/checks/JOIN-05.md), Matched, to renew |
| Same questions, same answers | [JOIN-18](../../validation/pages/checks/JOIN-18.md), Matched, to renew |
| Changed, extra and missing files | [JOIN-06](../../validation/pages/checks/JOIN-06.md), deliberate difference, to renew |
| Changed multiplayer script | [JOIN-20](../../validation/pages/checks/JOIN-20.md), deliberate difference, to renew |
| Changed game program file, other version | [JOIN-19](../../validation/pages/checks/JOIN-19.md), In progress. A different version is untried. |
| Changed ship figures throw the player out | [JOIN-14](../../validation/pages/checks/JOIN-14.md), Matched, to renew |
| Ours | [`tests/test_checksum.c`](../../../tests/test_checksum.c). Read, not run for this paper. |

## Interactions

- **Mods.** A changed script is refused; extra files pass. A mod that adds files can join a stock manifest, and whether
  it then works is a separate question.
- **Data folder.** The figure test uses the server's data, so data that doesn't match the players' game throws them
  out.
- **No manifest.** The server says at start that checks are off.

## Reproduction and limits

Join with a copy of a game in which one file under `scripts/ships` has been changed, on a copy you're free to alter.
Limits: the answers come from the game being checked; only the listed folders are covered; whether other script folders
can change play without detection isn't examined.

## Maintenance

Affected pages: [why was I refused](../../play/why-was-i-refused.md),
[how the server checks files](../../how-it-works/file-checks-and-data.md). Reopen on a change to the rounds, the
validators, the manifest tool or the ship data's checksum.
