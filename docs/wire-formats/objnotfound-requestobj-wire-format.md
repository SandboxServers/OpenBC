# VerifyObject and RequestObj Wire Formats (Opcodes 0x1D and 0x1E)

How a client gets a ship it missed. (The file name is from when 0x1D was taken for an
"object not found" answer; it is not one.)

| Opcode | Script name | Direction | Meaning |
|--------|-------------|-----------|---------|
| 0x1D | `App.VERIFY_ENTER_SET_MESSAGE` | host to all | This ship is in the game: ask if you lack it |
| 0x1E | `App.SEND_OBJECT_MESSAGE` | client to host | Send me this ship |

Both are 5 bytes and reliable: the opcode and the object's ID (i32, low byte first).

```
CLIENT                              HOST
  | -- 0x03 (its new ship) ---------> |
  |        others: <-- 0x03 --------- |  relayed
  |   everyone:    <-- 0x1D (ID) ---- |  the owner too
  | -- 0x1E (ID) -------------------> |  only from a client without that object
  | <-- 0x03 (the ship as it is now)  |
```

## When 0x1D is sent

Each time a ship enters a star system, so once for every spawn, to every player in the
game. In the recorded three-player game there is one per player for each of the 13
spawns, and no 0x1E: nobody had missed one.

A client that does not know the object answers with 0x1E. **Never answer a 0x1E with a
0x1D**: the client would ask again without end.

## Answering 0x1E

The host sends the ship, in the form of [ObjCreateTeam](objcreate-wire-format/README.md), to
the player that asked. It says how the ship is now: place, attitude, speed, health,
shields and power. It says nothing if there is no such object, or if the ship is
exploding or gone.

After the ship, the original sends a 0x29 for every hole in its hull. In multiplayer the
original never redraws a hull for them. OpenBC does not send them.

A player who joins gets every ship in the game the same way, in answer to its 0x2A. The
original also sends the torpedoes in flight, as 0x02; OpenBC does too, to a player who joins.

## Related

- [enter-set-wire-format.md](enter-set-wire-format.md): opcode 0x1F, for ships leaving warp
- [../network-flows/README.md](../network-flows/README.md): joining a game
