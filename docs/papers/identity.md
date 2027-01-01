# From connection to ship object

One player is known by several different numbers, and each lasts a different length of time.

For a player: leaving and coming back can give you a new number and a new ship, while your torpedo still in the air
remains yours.

Read at commit `b1a00877`; what has changed since was read at `9abd876d`. The code and tests named here were read, not run, for this page.
Numbers and order checked against ed287389.

## The identifiers

| Identifier | Given by | Lives until | Given again |
|---|---|---|---|
| Address and port | The network | The connection ends | Any time |
| Seat (1 to 8, or up to 16; 0 is the server's) | [bc_peers_add_player](../../src/server/network/peer.c) | The player leaves or is dropped | The lowest seat that has rested; if none has, the one empty longest; a seat whose wreck still burns last |
| Player number (2 to 110) | [player_ids.h](../../include/openbc/player_ids.h), `bc_player_id_take` | The player leaves | In turn, after a rest; some are kept back, such as 95 to 110 for asking a name at a full server |
| Name | The player's game, numbered if taken | The player leaves | Any time |
| Ship object number | The player's game, within its seat's range | The ship is gone; a burning ship keeps it | A later player in the seat has the same range |
| System numbers | [bc_ship_assign_subsystem_ids](../../src/shared/game/ship_state.c) when the ship is made | With the ship | With the next ship |
| Torpedo slot | [torpedo_tracker.c](../../src/shared/game/torpedo_tracker.c) | It hits, or runs out | Any later torpedo |

The game's own seat number is one less than the server's: the mission settings tell a game seat `n - 1`, and its
object numbers are worked from it ([bc_make_ship_id](../../src/shared/protocol/game_builders.c)). The number in the
direction byte of each packet is the player number, not the seat. The server only warns if it is wrong.

The stock game's host uses numbers up to 126; openbc-server stops at 110 and leaves the rest to people who are only
being refused. This is one of the [deliberate differences](../validation/deliberate-differences.md).

## Why the difference matters

Three things outlive the player who made them.

| Thing | How it is tied to its maker |
|---|---|
| A torpedo in flight | By player number. When its owner leaves, its seat is cleared ([bc_lose_leaving_ship](../../src/server/server_dispatch.c)) so that the seat's next player cannot inherit it |
| Damage already done | Moved from the seat's ledger to a ledger under the player number |
| Score | Kept under the name, so a returning player gets it back |

When such a torpedo hits, the server looks for the name in the seats. If the player is back, they get the credit.
If not, the credit goes to the number that left. When the number is given to someone new, the old entry is dropped,
so the newcomer gets nothing of it.

## One seat, two players

1. Ann has seat 2 and player number 2. She fires a torpedo and leaves.
2. The server clears the torpedo's seat, keeps number 2 on it, and notes her score under "Ann".
3. Bo joins. If seat 2 has rested, or is the only one free, Bo may get seat 2. He gets a new player number.
4. The torpedo hits. The server finds no "Ann" in a seat, so the hit is credited to number 2, not to Bo.
5. Bo's ship has numbers from the same range as Ann's had. The server keeps a list of the ship numbers used in each
   seat (`g_used`), so that an old ship still on a screen can be removed before the number means something else.

The names are made up. Step 3 shows one possible seat; the seat chosen depends on the rest times.

## Checks on the way in

- A message that names a creator or firer must use object numbers from the sender's own range.
- A ship's owner byte is replaced by the sender's player number before it is passed on.
- A position report for any object other than the sender's current ship is ignored.

These are in [server_dispatch.c](../../src/server/server_dispatch.c) (`names_anothers`,
`handle_state_update_input`).

## Names

Others are told each player under an address made from the seat, never the real one (DIFF-18).

A name already in use gets a number, unless the seat that has it is taken for the newcomer's own from before (same
addresses, silent for 15 s), which is then dropped first. The other players are told the name as it was asked for, then the new one
([bc_learn_identity](../../src/server/server_handshake.c)). The score kept for a returning player goes by name (a mod mission's script keeps its own list), so
two people who use the same name at different times are one to the score. That follows from the code; the server
has no accounts.

## Evidence

| Test | Expects |
|---|---|
| [test_player_ids.c](../../tests/test_player_ids.c) | Numbers come round again last and rest first |
| [test_server_door.c](../../tests/test_server_door.c) `a_seat_just_left_is_passed_over` | Seat rest |
| [test_late_join.c](../../tests/test_late_join.c) `a_torpedo_outlives_its_shooter`, `a_number_given_again_has_no_old_entry`, `who_has_left_is_still_credited` | Ownership after leaving |

| Check | Status |
|---|---|
| [JOIN-04](../validation/pages/checks/JOIN-04.md) same names | Matched |
| [JOIN-17](../validation/pages/checks/JOIN-17.md) names and numbers told | Matched |
| [JOIN-21](../validation/pages/checks/JOIN-21.md) kill after leaving | In progress |
| [JOIN-22](../validation/pages/checks/JOIN-22.md) returning score | Deviation |
| [SPAWN-06](../validation/pages/checks/SPAWN-06.md) reused ship number | In progress |
| [SPAWN-07](../validation/pages/checks/SPAWN-07.md) leaver's torpedoes | In progress |

## Unknown

- What a stock game does when two ships ever share an object number in one long session, beyond the cases tested.
- How the original ties two players behind one address apart ([JOIN-03](../validation/pages/checks/JOIN-03.md) has
  not tried it).

## Keeping this right

Reopened by changes to seat choice, player numbers, object numbering or score keeping. Related: [join](join.md),
[state](runtime/state.md).
