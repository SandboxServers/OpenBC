# Flag 0x40 — Cloak State


```
        bit     cloak_active     0 = visible, 1 = cloaked
```

The field is one **packed boolean**, not a 0/1 byte (see `docs/protocol/stream-primitives.md`). It joins the bit byte opened by the 0x01 hash bit when there is one, so it usually adds no bytes. Alone in a packet it is a byte: `0x20` visible, `0x21` cloaked.

It is written **before** the 0x20 health block, although its flag is the higher one. In a server's `0x7D` update of a Bird of Prey the shared byte is `0x64`: three bits, has_hash 0, cloak 0, and 1 for "a power byte follows" from the health of the shield generator.

**Observed from a stock client** (28 updates, Bird of Prey that never cloaked): dirty flags `0xDD`, bit byte `0x41` (two bits: has_hash 1, cloak 0), and the same 33 bytes as a `0x9D` update without the flag. The value 1 has not been seen in a kept capture.

**When sent**: ships that can cloak carry it in every full update, whether or not it changed. Ships that cannot cloak never send it.

**Size**: 0 or 1 byte.
