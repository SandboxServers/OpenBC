# Object Reference Encoding


Object reference fields use a three-way encoding:

| Wire Value | Meaning |
|-----------|---------|
| `0x00000000` | NULL (no object) |
| `0xFFFFFFFF` | Sentinel (-1, "self" reference) |
| Any other value | Network object ID |

### Ship Object IDs

Ship object IDs follow a player-based allocation: Player N base = `0x3FFFFFFF + (N * 0x40000)`.

### Subsystem Object IDs

A system's object ID is the ship's ID plus the part number that a client gives it, so it follows from the ship's ID and the ship class ([object creation](../../protocol/objects.md)). The server takes the part numbers from its ship data.

A server implementation must maintain a mapping of subsystem IDs to subsystem objects,
populated when the ship's subsystem list is created during InitObject deserialization.

---

