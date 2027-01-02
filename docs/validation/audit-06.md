# AUDIT-06: names and directions found wrong, and what was done

The comparison behind AUDIT-02 was not saved as a list. This is a new one, made by the documentation work on
2026-12-31 and 2027-01-01 from the RX-* and TX-* rows of [checks.csv](checks.csv) and from comparing every protocol
page with the code, the recordings and the original's rebuilt source. It is that work's own comparison, not the lost one.

## Found and mended

| Item | What was found | Mended in |
|---|---|---|
| Opcode table: `0x06`, `0x0B`, `0x0C`, `0x0D`, `0x13`, `0x14`, `0x16` | Wrong direction or meaning; `0x0B`, `0x0C` never sent | [protocol reference](../protocol/protocol-reference.md), `56e5a2c0` |
| `0x17`, `0x18` | `0x17` adds a player and is sent at a join only; `0x18` is a player who left | [delete player pages](../wire-formats/delete-player-ui-wire-format.md), [join flow](../network-flows/join-flow.md), `74790779` |
| `0x29` | A hole in a hull, not an explosion that does damage or a death | [explosion page](../wire-formats/explosion-wire-format.md), architecture and combat pages, `74790779`, `41caa8d1` |
| Client `0x06`, `0x0A` | A client's `0x06` is not passed on; event numbers of `0x0A` | [receiver behaviour](../wire-formats/pythonevent-wire-format/06-receiver-behavior.md), `f085b55f` |
| `0x02`, `0x03` | The third byte is the owner's player number, not a team; a client sends its own create | object create pages, `7c64c4ca` |
| `0x1C` | Field sizes, cf16 encoding, what our server sends | state update pages, `862115ed` |
| Systems block | Cycle sizes, power range, rates | subsystem pages, `a972a320` |
| Script messages | Stream sizes, who gets chat and scores; `0x35` starts with the player limit, not a count | script message pages and join flow, `99de2977` |
| `0x20`, `0x21`, settings | Sizes, sequence numbers, no checksum correction flag; UDP, not TCP | checksum pages, `6e98a33e` |
| GameSpy answers | A bare `\secure\` gets `\validate\` only; field values | [GameSpy](../protocol/gamespy-protocol.md), `7ac2fc98` |
| `0x17` last byte | The player's network number, not a slot | [page](../wire-formats/delete-player-ui-wire-format.md), `3fc87a7a` |
| `0x28` | "No files are left to send", not unknown | protocol reference, handshake, reconciliation, `be1fe0fd` |
| `0x07`, `0x08`, `0x03` to the lobby, script messages | Warp beam guard; a lobby player gets no new ship | newer protocol pages, `be1fe0fd` |
| Transport types, `0x2A`, cipher, vectors, timing | Game data is type `0x32`; `0x2A` is passed to nobody; key words; cv3 is 3 bytes | older protocol pages, `2e4d41a7` |
| Weapon and beam events | Said to travel in `0x06`; it carries the repair events and exploding only | event pages, `d0102be8` |
| `0x07`-`0x12`, `0x15`, `0x19`, `0x1A`, `0x1E` | Torpedo flags and fields; our server checks what it passes on | wire format pages, `d0102be8` |
| Check titles `TX-0x17`, `TX-0x29` | Old names | `#481` (evidence engineering) |

## Found and left: names in the code

These are code, not documents; they are for the code's owner.

| Where | Says | Is |
|---|---|---|
| `opcodes.c`, `BC_OP_DELETE_PLAYER_UI` | DeletePlayerUI | The new-player event |
| `opcodes.c`, `BC_OP_DELETE_PLAYER_ANIM` | DeletePlayerAnim | A player left |
| `opcodes.c`, `BC_OP_EXPLOSION` | Explosion | A hole in a hull |
| `opcodes.c`, `BC_OP_HOST_MSG` | HostMsg | A client's self-destruct |
| `opcodes.c`, `BC_OP_PYTHON_EVENT2` | PythonEvent2 | Target changed |
| `opcodes.c`, `BC_OP_UNKNOWN_28` | PreSettings | No files left to send |
| `opcodes.c`, transport names `0x00`, `0x05` | Keepalive, ConnectACK | Who a peer is; the goodbye |
| `opcodes.c`, transport name `0x06` | Disconnect | Not one of the seven types on the [transport page](../protocol/transport-layer.md); the goodbye is `0x05` |
| `handshake.c`, comment on `0x17` | "0-based game slot"; `0x00060005` at disconnect | The network number; nothing is sent so for a leaver |
| `include/openbc/gamespy.h`, comments | gamever 1.1, location 0, trailing backslash | 60, 1, none |

## Every page, against what

| Pages | Compared against |
|---|---|
| `protocol-reference`, opcode table | Code and recordings (`56e5a2c0`) |
| `protocol/` connect, contacts, departure, events, handshake, objects, reliability, rounds, state, weapons | Today's code, the checks, the original's source where needed; contacts, departure, reliability and state matched |
| `protocol/` README, stream-primitives, tgmessage-routing, timing-constants, transport-cipher, transport-layer | Code, the original's stream and network code |
| `protocol/gamespy-protocol` | `gamespy.c`, `master.c`, HOST-13 |
| `protocol/coverage` | It is the reconciliation itself, read at `b1a00877` |
| `wire-formats/` checksum, objcreate, state update, subsystem, script message | Code, recorded answers, the original's source |
| `wire-formats/` the single pages and event pages | Parsers, builders, `server_dispatch.c`, the original's handlers, checks; README and enter-set matched |

Capture counts, traffic statistics and accounts of how a stock client reacts were not decoded again.

## Not known

The list, with what would settle each point, is in [message reconciliation](../protocol/coverage.md#not-known).
