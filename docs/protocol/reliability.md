# Reliable traffic and fragments

A reliable message carries a number, is sent again until acknowledged, and is handled once and in order; long ones go
in parts.

Code: [`bc_transport_parse`](../../src/server/network/transport.c),
[`bc_reliable_add`](../../src/server/network/reliable.c), [`bc_inbox_put`](../../src/server/network/inbox.c).

## Transport messages

| Type | Layout | Meaning |
|---|---|---|
| `0x00` | `[type][length][flags][number:u16][body]` | Identity: who a player is |
| `0x01` | `[01][number:u16][flags]` plus `[part]` if flags bit 0 | Acknowledgement |
| `0x02` | `[02]`, nothing else | Nothing to say |
| `0x03` | as `0x00` | Connect, and the server's answer |
| `0x04` | as `0x00`, body `[reason][player number]` | Boot |
| `0x05` | as `0x00`, body `[player number][ip:4]` | Goodbye |
| `0x06` | as `0x00` | Accepted from a client as a goodbye; the server never sends it |
| `0x32` | `[32][length and flags:u16][number:u16 if reliable][payload]` | Game message |

The code calls `0x05` `BC_TRANSPORT_CONNECT_ACK`. That name is misleading: it is the goodbye.

For types `0x00` and `0x03` to `0x06`, `length` is one byte and counts the whole message, type byte included.

For `0x32`, the 16 bits after the type are:

| Bits | Meaning |
|---|---|
| 0 to 12 | Length of the whole message, type byte included |
| 13 | Part of a longer message |
| 14 | Set on the transport's own messages (types below `0x32`) |
| 15 | Reliable: a number follows |

An unreliable game message is `0x32` with bit 15 clear and no number. Read the length as 16 bits: a long message's
length reaches into the flags byte.

## Numbering

Each direction counts from 0 in two separate series: one for game messages (`0x32`), one for the transport's own
(types below `0x32`). Numbers are 16 bits and wrap. A message that can't be queued gets no number, so no gap appears.

## Acknowledgements

The flags byte of an ACK:

| Flags | Acknowledges |
|---|---|
| `0x00` | A game message |
| `0x01` | One part of a game message; the part number follows |
| `0x02` | A transport message (a type below `0x32`) |

The server acknowledges at once and puts the ACK in its next packet. It acknowledges a repeat again without handling
it again.

As the original does, it then says each ACK eight more times, about 0.68 s apart, so that on a line that loses packets
the sender seldom has to send its message again. At most 64 are held per player. Code:
[`ack_again.c`](../../src/server/network/ack_again.c).

## Resending

An unacknowledged message is sent again after 1, 2, 3, 4 and 5 seconds, then after 1 again, and so on, counted from
when a packet carrying it left, not from when it was queued. It is given up
after 6 minutes. Nobody is dropped for not acknowledging; a player is dropped for 45 seconds of silence
([`reliable.h`](../../include/openbc/reliable.h), and [departure](departure.md#four-ways-out) for the other limits). Each tick (33 ms) a player gets at most one packet of resends,
oldest first. A player's queue holds at most 4096 messages or parts and 512 KiB; past that a message is refused and
logged.

Tests: `reliable_retransmit_spacing`, `reliable_queue_outlasts_a_silent_player`,
`reliable_queue_full_uses_no_number` in [`test_protocol.c`](../../tests/test_protocol.c).

## Receiving

- Game messages are handled in number order. A later number waits for the missing one.
- The server holds up to 512 messages and parts, 32 of them kept free for the one due next. What it can't hold it
  doesn't acknowledge, so it comes again.
- A message up to 16384 bytes and 32 parts is put together; anything bigger is passed over.
- Transport messages (below `0x32`) from a client are acknowledged but not put in order.
- Unreliable messages are handled as they arrive.

Tests: `inbox_gives_each_message_once_and_in_order`, `inbox_puts_parts_together`,
`inbox_holds_what_piles_up_behind_a_lost_message`.

## Parts

A game message longer than 412 bytes, header included, is cut into parts that share one number. Each part is
`[32][length][number][part:u8]`, part 0 adds `[parts:u8]`, then the payload slice. Parts are always reliable: an
unreliable message too long for one part is sent reliably instead. Each part is acknowledged on its own.

Test: `reliable_long_message_goes_in_parts`.

## Packing

The original puts its connect answer and first file check in one packet, and `0x28`, the settings and `0x01` in one
(recorded). The server puts several messages in one packet, up to 512 bytes, and sends what it has at the end of each tick or
sooner. A goodbye in a packet is acted on after the rest of that packet.

## Checks and limits

[NET-01](../validation/pages/checks/NET-01.md), [NET-02](../validation/pages/checks/NET-02.md),
[NET-03](../validation/pages/checks/NET-03.md), [NET-08](../validation/pages/checks/NET-08.md),
[NET-11](../validation/pages/checks/NET-11.md). The resend timing and the in-order rule follow comments in the code
that describe the original; this page didn't re-measure them.

## Applies to

openbc-server at `b1a00877`.
