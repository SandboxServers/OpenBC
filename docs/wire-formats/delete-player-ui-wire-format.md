# PlayerJoined (Opcode 0x17) Wire Format

---

## Overview

Opcode 0x17 is a **player list event transport** that carries a serialized event structure to the client's engine event system. Its file is named for an old and wrong name, "DeletePlayerUI": it **adds** a player: it is sent at a join. **Nothing of this kind is
sent when a player leaves** ([measured on the original](../network-flows/disconnect-flow.md)).

The client's engine deserializes the event using its factory system and dispatches it to internal handlers. At join time, this populates the engine's internal player list.

---

## Wire Format

```
Offset  Size  Type     Field            Notes
------  ----  ----     -----            -----
0       1     u8       opcode           Always 0x17
1       4     u32le    factory_class_id Event class identifier (always 0x00000866)
5       4     u32le    event_code       Event type code (context-dependent)
9       4     u32le    src_obj_id       Source object ID (typically 0x00000000)
13      4     u32le    tgt_obj_id       Target object ID (ship or player object)
17      1     u8       player_number    The player's network number
```

**Total**: 18 bytes (1 opcode + 17 payload).

### Factory Class ID

Always `0x00000866`. This identifies the base event class. The engine's factory deserializer uses this to construct the appropriate event object from the stream.

### Event Codes

| Context | Event Code | Meaning |
|---------|-----------|---------|
| Player join | `0x008000F1` | New player notification — adds to engine player list |
| Player removed | `0x00060005` | The original's code has this event. It has not been seen on the wire for a leaver |

### Source and Target Objects

- `src_obj_id`: Typically `0x00000000` (no source) at a join
- `tgt_obj_id`: The original sends a small object ID, the same at every join of a session (`0x00000359` in the recorded one). Our server sends the ID of the newcomer's ship.
- `player_number`: The player's network number: the host is 1, the first player 2, and every join gets a new one. It is not a seat: a player who leaves and joins again gets the next number, on the original and on our server (recorded joins).

---

## Usage Contexts

### Join Time (Server -> Client)

Sent by the server after receiving NewPlayerInGame (0x2A) from the client. Delivered alongside MissionInit (0x35) in the same UDP packet.

```
[0x17][66 08 00 00][F1 00 80 00][00 00 00 00][xx xx xx xx][number]
       class_id     NEW_PLAYER   src=NULL     tgt=objID    number
```

This populates the engine's internal player list. Without this message, the player list accessed by `GetPlayerList()` remains empty, and the scoreboard UI cannot display any players.

---

## Scoreboard Dependency

The client's scoreboard requires **two** conditions to display a player entry:

1. **Engine player list**: The player must exist in the internal player list (populated by opcode 0x17 at join time)
2. **Score dictionary**: The player's network ID must appear in the score tracking dictionaries (populated by SCORE_MESSAGE 0x37 or SCORE_CHANGE 0x36)

If opcode 0x17 is missing or malformed at join time, the player list stays empty and the scoreboard shows nothing regardless of score data.

---

## Hex Example (from stock packet capture)

Join-time message for player 2:

```
17 66 08 00 00 F1 00 80 00 00 00 00 00 4F 06 00 00 02
│  │           │           │           │           │
│  │           │           │           │           └─ wire_peer_id = 2
│  │           │           │           └─ tgt_obj_id = 0x0000064F
│  │           │           └─ src_obj_id = 0x00000000
│  │           └─ event_code = 0x008000F1 (new player)
│  └─ factory_class_id = 0x00000866
└─ opcode = 0x17
```

---

## Related Documents

- [../network-flows/join-flow.md](../network-flows/join-flow.md) -- Join sequence (sends 0x17 after 0x2A)
- [../network-flows/disconnect-flow.md](../network-flows/disconnect-flow.md) -- Disconnect cleanup (a leaver is announced by 0x18, not 0x17)
