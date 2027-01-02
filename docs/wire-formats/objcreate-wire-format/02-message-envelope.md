# Message Envelope


The game message payload (after transport-layer framing) begins with:

```
Offset  Size  Type    Field
------  ----  ----    -----
0       1     u8      opcode              0x02 or 0x03
1       1     i8      owner_player_slot   The owner's seat minus 1 (0-15)
```

If the opcode is 0x03, an additional byte follows:

```
2       1     i8      player_number       The owner's player number (e.g., 2 or 3)
```

This third byte was long taken for a team. It is the owner's player number; teams travel in [`0x41`](../../protocol/rounds.md#teams). Our server sets it to the sender's own number, whatever was sent, because a wrong value isn't valid to a stock client.

**Envelope size**: 2 bytes for opcode 0x02, 3 bytes for opcode 0x03.

The remainder of the message is a serialized object stream.

