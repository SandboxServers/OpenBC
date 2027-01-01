# The protocol

These pages say what goes over the wire between a stock Bridge Commander 1.1 game and openbc-server, so that you can
write an endpoint that works with either side.

Everything here was read from our code. It says what **openbc-server** does and accepts. Where the original server is
known to differ, or where a comparison has shown both alike, the page says so.

## Reading order

| Step | Page | What it answers |
|---|---|---|
| 1 | [Connect and establish identity](connect.md) | How a player gets in, and which number is which |
| 2 | [Reliable traffic and fragments](reliability.md) | How messages are framed, acknowledged and resent |
| 3 | [File handshake and settings](handshake.md) | The file checks, the settings and the "ready" message |
| 4 | [Object creation and verification](objects.md) | Ships, torpedoes, missing objects, removal |
| 5 | [State updates by observer](state.md) | Position, health and power |
| 6 | [Weapon and target messages](weapons.md) | Firing, aiming, holding and releasing |
| 7 | [Contact and damage messages](contacts.md) | Collisions, damage, death and wrecks |
| 8 | [Events and script messages](events.md) | The shared event envelope and what is passed on |
| 9 | [Chat, scoring and match control](rounds.md) | Chat, teams, scores, end and restart |
| 10 | [Departure and timeout messages](departure.md) | Quit, boot, silence and server shutdown |
| 11 | [Message reconciliation](coverage.md) | Every message, with its page, check and test |

Older pages in this folder and in [wire formats](../wire-formats/README.md) go into more detail on some points. Some of
them disagree with the code, including the cipher key schedule in [transport-cipher.md](transport-cipher.md). Where
they disagree, go by the code.

## Conventions

- Numbers are little-endian. `u8`, `u16` and `u32` are unsigned, `i32` is signed and `f32` is an IEEE float.
- A **bit** is a boolean packed with others. The first bit of a group takes a new byte; later bits go into the same
  byte, **even when other bytes were written in between**, up to five. The top three bits hold how many there are and
  the low five hold the values ([`bc_buf_write_bit`](../../src/shared/protocol/buffer.c)).
- **cf16** is a 16-bit logarithmic number: 1 sign bit, 3 bits of decade, 12 bits of mantissa. **cv3** is a direction in
  3 signed bytes, each axis divided by 127 and the three then brought back to length 1. **cv4** is the same 3 bytes
  followed by a cf16 length, 5 bytes; its axes are divided by 127 and multiplied by the length, and **not** brought to
  length 1. See [`bc_cf16_encode`, `bc_expand_direction` and `bc_buf_read_cv4`](../../src/shared/protocol/buffer.c).
- The first byte of a game message is its **opcode**. Names are in
  [`opcodes.h`](../../include/openbc/opcodes.h).

## A packet

One UDP datagram, at most 512 bytes from the server:

```text
[direction:u8][message count:u8][transport message]...
```

The direction byte is `0x01` from the server, the player's number from a client, and `0xFF` from a client that has no
number yet. Every byte after it is encrypted. Discovery queries, which start with `\`, share the game port and aren't
encrypted; see [discovery formats](gamespy-protocol.md). The default game port is 22101.

## The cipher

The stream starts afresh in every packet, with the key `AlbyRules!` and all state zero. State carries from byte to
byte within the packet. All arithmetic is 32-bit unsigned and overflows.

```text
for each byte p of the packet, after the direction byte:
    for r in 0..4:
        kw[r] = key[2r]*256 + key[2r+1]
        if r > 0: kw[r] ^= kw[r-1]          # kw[r-1] as already advanced
        cross = kw[r] * 0x15A
        sum   = prev + (sum + r) * 0x4E35 + cross
        prev  = cross
        kw[r] = kw[r] * 0x4E35 + 1
        acc   = (sum ^ kw[r])  if r == 0  else  acc ^ (sum ^ kw[r])
    c = p ^ (acc & 0xFF) ^ ((acc >> 8) & 0xFF)
    for j in 0..9: key[j] ^= p              # always the plain byte
```

Two vectors, produced by compiling [`cipher.c`](../../src/shared/protocol/cipher.c) on its own:

| Plain | On the wire |
|---|---|
| `01 00 00 00 00 00` | `01 D6 FE 17 F1 86` |
| `FF 01 03 0F C0 00 00` | `FF D7 33 61 38 B3 5B` |

The round-trip and framing tests are `cipher_round_trip`, `cipher_byte0_preserved` and `cipher_per_packet_reset` in
[`test_protocol.c`](../../tests/test_protocol.c). None of them holds the bytes above.

## Applies to

openbc-server at `b1a00877`, with stock Bridge Commander 1.1 as the client.
