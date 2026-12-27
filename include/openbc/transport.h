#ifndef OPENBC_TRANSPORT_H
#define OPENBC_TRANSPORT_H

#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/buffer.h"
#include "openbc/opcodes.h"

/*
 * Transport layer -- handles UDP packet framing and reliable delivery.
 *
 * Packet format (after AlbyRules decrypt):
 *   [direction:1][msg_count:1][transport_msg...]
 *
 * Transport message types:
 *   0x01 ACK:      [0x01][seq:u16 LE][flags:1]               (4 bytes)
 *                  [0x01][seq:u16 LE][flags:1][frag_idx:1] when flags & 1;
 *                  the parsed message's payload is then the frag_idx byte
 *   0x32 Game:     [0x32][flags_len:u16 LE][seq:u16 LE if reliable][payload...]
 *                  flags_len: bit15=reliable, bit13=fragment, bits12-0=total_len
 *   Other:         [type:1][totalLen:1][flags:1][data...]
 *
 * Reliable sequence numbering:
 *   A plain 16-bit number, 0 for the first reliable message sent to somebody, then
 *   one more for each. (The second byte stays 0 for the first 256 messages.) Types
 *   below 0x32 are counted on their own.
 *
 * Direction bytes:
 *   0x01 = from server
 *   0x02 = from client (0x02 + peer_index for multiple clients)
 *   0xFF = initial handshake
 */

#define BC_DIR_SERVER   0x01
#define BC_DIR_CLIENT   0x02
#define BC_DIR_INIT     0xFF

#define BC_MAX_PACKET_SIZE  512
#define BC_MAX_PACKET_MSGS  128    /* as many ACKs as fit in a packet */

/* A parsed transport message from an incoming packet */
typedef struct {
    u8  type;           /* Transport message type (0x00, 0x01, 0x32, etc.) */
    u8  flags;          /* For reliable: reliability flags */
    u16 seq;            /* Sequence number (reliable) */
    u8 *payload;        /* Pointer to game payload (within packet buffer) */
    int payload_len;    /* Length of game payload */
} bc_transport_msg_t;

/* Incoming packet context */
typedef struct {
    u8  direction;      /* Direction byte */
    u8  msg_count;      /* Number of transport messages */
    bc_transport_msg_t msgs[BC_MAX_PACKET_MSGS];
} bc_packet_t;

/* Parse an incoming packet (already decrypted).
 * Returns true on success, fills out pkt structure. */
bool bc_transport_parse(const u8 *data, int len, bc_packet_t *pkt);

/* Build an outgoing packet with a single unreliable game message.
 * Writes to 'out' buffer. Returns total packet length, or -1 on error. */
int bc_transport_build_unreliable(u8 *out, int out_size,
                                  const u8 *payload, int payload_len);

/* Build an outgoing packet with a single reliable game message.
 * Writes to 'out' buffer. Returns total packet length, or -1 on error. */
int bc_transport_build_reliable(u8 *out, int out_size,
                                const u8 *payload, int payload_len,
                                u16 seq);

/* Build an ACK packet for a received reliable message.
 * Returns total packet length. */
int bc_transport_build_ack(u8 *out, int out_size, u16 seq, u8 flags);

/* Build a ConnectAck packet for a newly connected client.
 * Format from trace: [dir=0x02][count=1][0x05][0x0A][0xC0][0x02][0x00][slot][ip:4]
 * slot is 1-based. Returns packet length (12), or -1 on error. */
int bc_transport_build_connect_ack(u8 *out, int out_size, u8 slot, u32 ip_be);

/* Build a shutdown notification packet (ConnectAck format with status=disconnect).
 * Sent to each peer on graceful server shutdown.
 * Format: [dir=0x01][count=1][0x05][0x0A][0xC0][0x00][0x00][slot][ip_be:4]
 * Returns packet length, or -1 on error. */
int bc_transport_build_shutdown_notify(u8 *out, int out_size, u8 slot, u32 ip_be);

/* --- Outbox: multi-message packet accumulator --- */

/* Outbox accumulates multiple transport messages into a single UDP packet.
 * The real BC server packs 2-80 messages per packet (57.5% carry 2+).
 * Call add_* to queue messages, then flush to send them all in one packet. */
typedef struct {
    u8  buf[BC_MAX_PACKET_SIZE];
    /* volatile: i686-w64-mingw32-gcc -O2 eliminates stores to fields of
     * large structs after memset.  bc_outbox_t is embedded in bc_peer_t
     * which is zeroed in bc_peers_add; without volatile, the compiler
     * drops the pos=2 write from bc_outbox_init. */
    volatile int pos;        /* Write cursor (starts at 2, past direction+count) */
    volatile int msg_count;  /* Messages accumulated */
} bc_outbox_t;

/* Reset outbox to empty state. */
void bc_outbox_init(bc_outbox_t *outbox);

/* Queue an unreliable game message. Returns true on success, false if no room. */
bool bc_outbox_add_unreliable(bc_outbox_t *outbox, const u8 *payload, int len);

/* Queue a reliable game message. Returns true on success, false if no room. */
bool bc_outbox_add_reliable(bc_outbox_t *outbox, const u8 *payload, int len, u16 seq);

/* Queue an ACK for a received reliable message. Returns true on success. */
bool bc_outbox_add_ack(bc_outbox_t *outbox, u16 seq, u8 flags);

/* Queue a fragment ACK: [0x01][seq:u16 LE][0x01][frag_idx]
 * The is_fragmented flag (0x01) and frag_idx byte tell the client
 * which specific fragment was received, draining its retransmit queue. */
bool bc_outbox_add_fragment_ack(bc_outbox_t *outbox, u16 seq, u8 frag_idx);

/* Queue the one-byte message of a game with nothing to say. Returns true on success. */
bool bc_outbox_add_keepalive(bc_outbox_t *outbox);

/* Queue a keepalive with identity data: [0x00][totalLen][payload...]
 * Used to echo the client's cached identity data (22 bytes) back.
 * Must use type 0x00, NOT 0x32 game data. */
bool bc_outbox_add_keepalive_data(bc_outbox_t *outbox, const u8 *payload, int len);

/* Flush accumulated messages to a buffer (for testing without sockets).
 * Sets buf[0]=BC_DIR_SERVER, buf[1]=msg_count, copies to out.
 * Returns packet length, or 0 if outbox is empty. Resets outbox. */
int bc_outbox_flush_to_buf(bc_outbox_t *outbox, u8 *out, int out_size);

/* Flush accumulated messages: builds packet, encrypts, sends via socket.
 * No-op if outbox is empty. Resets outbox after sending. */
void bc_outbox_flush(bc_outbox_t *outbox, bc_socket_t *sock, const bc_addr_t *to);

/* Returns true if outbox has pending messages. */
bool bc_outbox_pending(const bc_outbox_t *outbox);

#endif /* OPENBC_TRANSPORT_H */
