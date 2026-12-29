# JOIN-14: A ship whose figures were changed after the file check is thrown out at once, alike on both. Ours did not check this before.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-14

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Fly with a stock ship, then with one whose data (shield, engine or battery values) were changed after the file check

**It passes when:** The host throws the changed one out at its first whole position and never a stock one. Decide what ours does with the checksum

## Proof

tools/stock_host.py --scene altered, nine pairs (fights-m1-host/altered3 to altered11): the second player's shield, engine or battery figure doubled once flying; both servers put that player out within a second with reason 4 (by the host) and keep the other. Ours knows the value for each of the 15 ships a player can choose (measured, data_checksum in ship.json); all 15 flown against ours with the check on, none put out (fights-m1-sum2). A ship without a value, as of a mod, is not checked. tests/test_state_authority.c fails without the check. The value does not change in play: its inputs are the ship data's figures (ShipSubsystems::GetChecksum; in play only scripts could change one). Counted: 1340 recordings with packets, about 356000 whole positions of 13 kinds, one value per kind; the Valentine battle of real players, 5337 positions of 7 kinds, the same values; 16 long fights of stock clients on ours (tools/stock_sums.py, fights-m1-long), 5 to 31 minutes a kind over all 15, 258 ships lost, with cloak, power sliders, torpedo type and spread moved: one value per kind, nobody put out. The freighter is in no player's menu and is not checked. The flights need the pilot order "alter" (work/pilot-next)

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | battery figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | engine figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | engine figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | engine figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | shields figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | shields figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | shields figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | battery figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |
| 2026-12-28 | battery figure changed in flight |  | work/m1-host, c777764 | Matched | the changed ship is put out, reason 4, on both |

## What changed since

- b0de579 server.toml is held to the command line's ranges, and a wrong file starts nothing
- 2c001f8 Host removal: the order "boot NAME" on both hosts, and the scene hostboot (HOST-12)
- fd9d7f9 Console: answers go through the log's queue at every level
- no control characters in any log line
- 4e4a12f Server: a player who is put out holds no beams any more
- flown seconds count to the log's end
