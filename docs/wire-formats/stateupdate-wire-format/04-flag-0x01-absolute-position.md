# Flag 0x01 — Absolute Position


Sent periodically to reset the delta compression baseline and provide authoritative position.

```
Offset  Size  Type           Field           Description
------  ----  ----           -----           -----------
+0      4     f32            position_x      World X coordinate
+4      4     f32            position_y      World Y coordinate
+8      4     f32            position_z      World Z coordinate
+12     1     bitpacked      has_hash        Boolean: is integrity hash present?
[if has_hash AND multiplayer:]
+13     2     u16            subsys_hash     XOR-folded subsystem integrity hash
```

All floats are IEEE 754 single-precision, little-endian.

The `has_hash` field is a **bit-packed boolean** (see Bit Packing below), NOT a raw byte. Alone it appears on the wire as `0x21` (true) or `0x20` (false); when the same message carries the cloak bit, the two share one byte (`0x41` or `0x40` for the first of the two).

When absolute position is sent, the delta compression baseline is reset: saved position becomes the current position, and the delta direction/magnitude are cleared to zero.

**Total size**: 13 bytes (no hash) or 15 bytes (with hash).

### Subsystem Integrity Hash

The hash is an anti-cheat mechanism. The sender computes a 32-bit hash from the figures of the ship's subsystems (what its data say of them, not their health, so it never changes in play), XOR-folds it to 16 bits, and transmits it. The receiver computes the same hash locally and compares.

**Hash algorithm**:
```
accumulator = 0x00000000

For each subsystem (shields, hull, sensors, engines, weapons, cloak, repair, crew, power):
    For each property float value in the subsystem:
        ival = truncate_to_int(abs(value))
        if value < 0: ival = -ival
        accumulator = accumulator XOR ival  (byte-by-byte XOR)
        accumulator = rotate_left(accumulator, 1)

wire_hash = (accumulator >> 16) XOR (accumulator & 0xFFFF)
```

If the received hash does not match the locally computed hash, the sender is kicked from the game (anti-cheat violation): measured, a client with a shield, engine or battery figure doubled after the file check is put out within a second with boot reason 4.

OpenBC does not compute the value. It holds what a stock client sends for each ship a player can choose (`data_checksum` in `ship.json`, measured) and puts out a player whose value differs; a ship without one is not checked.

