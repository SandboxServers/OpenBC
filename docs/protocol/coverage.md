# Message reconciliation

Every message we know, with who sends it, where it's described and which check covers it.

"C" is a client, "S" the server. "C to S, kept" means the server reads it and passes nothing on. The check pages give
the current grade and what is missing; this page doesn't repeat them. A check that records a comparison holds for the
builds it names, not for every build.

## Game messages

| Opcode | Message | Direction in openbc-server | Page | Check |
|---|---|---|---|---|
| `0x00` | Settings | S to C | [Handshake](handshake.md) | [RX-GAME_INITIALIZE](../validation/pages/checks/RX-GAME_INITIALIZE.md) |
| `0x01` | Game initialize | S to C | [Handshake](handshake.md) | [RX-GAME_INITIALIZE_DONE](../validation/pages/checks/RX-GAME_INITIALIZE_DONE.md) |
| `0x02` | Create object | S to C; a client's is dropped | [Objects](objects.md) | [RX-CREATE_OBJECT](../validation/pages/checks/RX-CREATE_OBJECT.md) |
| `0x03` | Create player's ship | Both, checked | [Objects](objects.md) | [RX-CREATE_PLAYER_OBJECT](../validation/pages/checks/RX-CREATE_PLAYER_OBJECT.md) |
| `0x06` | Script event | S to C; C to S, kept | [Events](events.md) | [RX-HOST_EVENT](../validation/pages/checks/RX-HOST_EVENT.md) |
| `0x07` | Start firing | Both | [Weapons](weapons.md) | [RX-START_FIRING](../validation/pages/checks/RX-START_FIRING.md) |
| `0x08` | Stop firing | Both | [Weapons](weapons.md) | [RX-STOP_FIRING](../validation/pages/checks/RX-STOP_FIRING.md) |
| `0x09` | Stop at target | C to others | [Weapons](weapons.md) | [RX-STOP_FIRING_AT_TARGET](../validation/pages/checks/RX-STOP_FIRING_AT_TARGET.md) |
| `0x0A` | System switched | Both | [Events](events.md) | [RX-SUBSYSTEM_STATE_CHANGED](../validation/pages/checks/RX-SUBSYSTEM_STATE_CHANGED.md) |
| `0x0B` | Add to repair list | Dropped | [Events](events.md) | [RX-ADD_TO_REPAIR_LIST](../validation/pages/checks/RX-ADD_TO_REPAIR_LIST.md) |
| `0x0C` | Client event | Dropped | [Events](events.md) | [RX-CLIENT_EVENT](../validation/pages/checks/RX-CLIENT_EVENT.md) |
| `0x0D` | Target changed | C to S, kept | [Events](events.md) | [RX-CHANGED_TARGET](../validation/pages/checks/RX-CHANGED_TARGET.md) |
| `0x0E` | Start cloak | C to others | [Weapons](weapons.md) | [RX-START_CLOAKING](../validation/pages/checks/RX-START_CLOAKING.md) |
| `0x0F` | Stop cloak | C to others | [Weapons](weapons.md) | [RX-STOP_CLOAKING](../validation/pages/checks/RX-STOP_CLOAKING.md) |
| `0x10` | Warp | C to others | [Weapons](weapons.md) | [RX-START_WARP](../validation/pages/checks/RX-START_WARP.md) |
| `0x11` | Repair priority | C to others | [Events](events.md) | [RX-REPAIR_LIST_PRIORITY](../validation/pages/checks/RX-REPAIR_LIST_PRIORITY.md) |
| `0x12` | Phaser level | C to others | [Weapons](weapons.md) | [RX-SET_PHASER_LEVEL](../validation/pages/checks/RX-SET_PHASER_LEVEL.md) |
| `0x13` | Self-destruct | C to S, kept | [Contacts](contacts.md#death) | [RX-SELF_DESTRUCT_REQUEST](../validation/pages/checks/RX-SELF_DESTRUCT_REQUEST.md) |
| `0x14` | Delete object | S to C; C to S, kept | [Objects](objects.md#removal-and-recreation) | [RX-DELETE_OBJECT_FROM_GAME](../validation/pages/checks/RX-DELETE_OBJECT_FROM_GAME.md) |
| `0x15` | Collision report | C to S, kept | [Contacts](contacts.md) | [RX-CLIENT_COLLISION](../validation/pages/checks/RX-CLIENT_COLLISION.md) |
| `0x16` | Collision setting | Not sent; a client's is logged as unhandled | [Handshake](handshake.md) | [RX-COLLISION_ENABLED](../validation/pages/checks/RX-COLLISION_ENABLED.md) |
| `0x17` | New player | S to C | [Handshake](handshake.md#ready) | [RX-NEW_PLAYER_IN_GAME](../validation/pages/checks/RX-NEW_PLAYER_IN_GAME.md) |
| `0x18` | Player left | S to C | [Departure](departure.md) | [RX-DELETE_PLAYER_FROM_GAME](../validation/pages/checks/RX-DELETE_PLAYER_FROM_GAME.md) |
| `0x19` | Torpedo | C to others; S for ships it flies | [Weapons](weapons.md) | [RX-CREATE_TORP](../validation/pages/checks/RX-CREATE_TORP.md) |
| `0x1A` | Pulse | C to others; S for ships it flies | [Weapons](weapons.md) | [RX-CREATE_PULSE](../validation/pages/checks/RX-CREATE_PULSE.md) |
| `0x1B` | Torpedo type | C to others; S for ships it flies | [Weapons](weapons.md) | [RX-TORPEDO_TYPE_CHANGED](../validation/pages/checks/RX-TORPEDO_TYPE_CHANGED.md) |
| `0x1C` | State update | Input from C; S builds its own | [State](state.md) | [RX-SHIP_UPDATE](../validation/pages/checks/RX-SHIP_UPDATE.md) |
| `0x1D` | This ship exists | S to C | [Objects](objects.md#telling-everyone) | [RX-VERIFY_ENTER_SET](../validation/pages/checks/RX-VERIFY_ENTER_SET.md) |
| `0x1E` | Send me this object | C to S | [Objects](objects.md#telling-everyone) | [RX-SEND_OBJECT](../validation/pages/checks/RX-SEND_OBJECT.md) |
| `0x1F` | Entered a set | S to C, after a warp; a client's is dropped | [Objects](objects.md#entering-a-set) | [RX-VERIFY_EXITED_WARP](../validation/pages/checks/RX-VERIFY_EXITED_WARP.md) |
| `0x20`, `0x21` | File check | S to C, C to S | [Handshake](handshake.md) | [JOIN-18](../validation/pages/checks/JOIN-18.md) |
| `0x22`, `0x23` | Refused | S to C | [Handshake](handshake.md#judging) | [JOIN-19](../validation/pages/checks/JOIN-19.md) |
| `0x25`, `0x27` | Our own file, and that it arrived (optional) | S to C, C to S | [Handshake](handshake.md#the-servers-own-file) | |
| `0x28` | Unknown, before settings; also after our own file | S to C | [Handshake](handshake.md#settings) | |
| `0x29` | Holes | S to a joiner, and after a warp | [Contacts](contacts.md#holes-in-hulls) | [RX-DAMAGE_VOLUME](../validation/pages/checks/RX-DAMAGE_VOLUME.md) |
| `0x2A` | Ready | C to S | [Handshake](handshake.md#ready) | [RX-CLIENT_READY](../validation/pages/checks/RX-CLIENT_READY.md) |
| `0x2C` to `0x41` | Script messages | See rounds | [Rounds](rounds.md) | |

Numbers `0x04` and `0x05` are not game messages; boot and goodbye are [transport messages](reliability.md).
The only file the server ever sends with `0x25` is one script of ours, and only where its owner turns that on.

## Transport messages

| Type | Direction | Check |
|---|---|---|
| `0x00` identity | Both | [JOIN-17](../validation/pages/checks/JOIN-17.md) |
| `0x01` acknowledgement | Both | [NET-02](../validation/pages/checks/NET-02.md) |
| `0x02` nothing | S to C; clients' are ignored | [NET-11](../validation/pages/checks/NET-11.md) |
| `0x03` connect | Both | [JOIN-01](../validation/pages/checks/JOIN-01.md) |
| `0x04` boot, `0x05` goodbye | S to C; a client sends `0x05` | [JOIN-16](../validation/pages/checks/JOIN-16.md) |
| `0x06` | A client's is taken as goodbye | [NET-13](../validation/pages/checks/NET-13.md) |
| `0x32` game message | Both | [NET-01](../validation/pages/checks/NET-01.md) |

## Not known

| Not known | What would settle it |
|---|---|
| What `0x28` means | Reading what the original's client does with it, or a stock client run in which it is left out |
| What `0x16` looks like: it is in no recording of either server | A recording in which the collision option is changed at the original's menu |
| Whether `0x09` is ever sent, and what it and `0x0B`, `0x0C` are for | The code that sends them in the original; no recording holds one |
| How a `0x1E` request looks on the wire | A recorded scene in which a client misses a ship's create |
| Whether `0x1F` matches in full | Its full pairs; one pair of warp flights so far ([format](../wire-formats/enter-set-wire-format.md)) |
| Why an older trace counts four `0x0E`/`0x0F` messages | A recording of the original with cloaking ships in which one appears |
| The weapon values mods put in `0x29` ([page](../wire-formats/explosion-wire-format.md)) | A recording of the original with such a mod's weapon hitting |
| What a client does with the target object of `0x17`; the original and our server send different ones | A stock client run with another value, or reading the client's handler |

## Applies to

openbc-server at `b1a00877`. Check pages are generated from [checks.csv](../validation/checks.csv).
