# AUDIT-06: names and directions found wrong, and what was done

AUDIT-02's own list of 27 December was never in the repository; it was found again on 1 January in the project's working
records (messages, events, suspects and proposed checks). The rows below come from the documentation
work's comparison of the RX-* and TX-* rows of [checks.csv](checks.csv) and of every protocol page with the code, the
recordings and the original's rebuilt source, then held against that list.

Its messages and events are now here: [audit-02-messages.csv](audit-02-messages.csv) (61) and
[audit-02-events.csv](audit-02-events.csv) (24), as made on 27 December from reading, nothing run. Left out are the
columns and remarks on how our server behaved then, which no longer describe it. Its suspects and proposed checks are
about that behaviour and are not part of AUDIT-06.

## The two lists

| | Holds |
|---|---|
| Both | The third byte of `0x02`/`0x03` is a player number; `0x17` is never for a leaver; `0x04` game message and `0x04` boot are different things; the transport types; who sends `0x06`, `0x13`, `0x16`, `0x2A`, `0x41`; the ship-data checksum runs in multiplayer |
| Only this one | Field sizes and encodings (state update, systems block, checksum and GameSpy answers, cipher, vectors, script streams), timing, which events travel in `0x06`, torpedo and event fields, `0x28` |
| Only AUDIT-02's | How our server then behaved otherwise than the original (its suspects), and ten proposed checks. That is behaviour, not names or documents: not part of this audit, and not checked again here |

What AUDIT-02's list says about documents: the opcode table's rows for `0x04`, `0x06`, `0x13`, `0x16`, `0x2A` and
`0x41`, the transport types on two pages, the leaver and refusal pages, and the last byte of `0x17`. All are mended,
here or by earlier changes.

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
| Old message names used as labels | DeletePlayerUI, DeletePlayerAnim, HostMsg, PythonEvent2, UICollisionSetting | current protocol, wire format, flow and system pages, this change; old bug reports and dated audit pages stay as written |
| Check titles `TX-0x17`, `TX-0x29` | Old names | `#481` (evidence engineering) |

| From AUDIT-02's list: `0x13`, `0x2A`, `0x41` | `0x13` is sent without the guarantee; `0x2A` goes client to server only; `0x41` starts at a client | protocol reference, this change |
| From AUDIT-02's list: ship-data checksum | Said to be dead code in multiplayer; the original runs it there | [page](../bugs/subsystem-integrity-hash.md), this change |

## Names in the code, mended by engineering

Renamed in `#510` (`855afabd`); no bytes on the wire change. Until that is in the main branch the code still says what
the second column shows.

| Where | Said | Is |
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
| `opcodes.h`, `BC_OP_UI_SETTINGS` | UI settings | `0x16` is the collision setting |
| `game_builders.h`, comment on `BC_EVENT_TORP_TYPE_CHANGE` | The receiver's number | The sender's (notify) number, by AUDIT-02's list |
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
