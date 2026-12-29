#ifndef OPENBC_SERVER_TEL_H
#define OPENBC_SERVER_TEL_H

/* What the server tells the telemetry about itself, beyond the single TEL() lines in
 * its code. All of it is nothing while telemetry is off. */

#include "openbc/telemetry.h"
#include "openbc/net.h"
#include "openbc/transport.h"

/* A new connection has this seat: everything told of it from now carries one number. */
void bc_stel_connect(int slot);
u32  bc_stel_conn(int slot);

/* A packet, decrypted and parsed. Starts a new trace, which lasts until bc_stel_done(). */
void bc_stel_packet_in(int slot, const bc_addr_t *from, const bc_packet_t *pkt, int len);
void bc_stel_done(void);

/* A packet on its way out, before encryption; sent is what the socket took. */
void bc_stel_packet_out(int slot, const u8 *pkt, int len, int sent, u32 send_us);

/* A message put in a player's queue, or put on the line again. */
void bc_stel_queued(const char *event, int slot, const u8 *payload, int len, int seq);

/* Why the ships queued from here on are being sent; NULL again afterwards. */
void bc_stel_why(const char *why);

/* The player has acknowledged; looked up before the entry goes. */
void bc_stel_ack(int slot, const bc_transport_msg_t *ack);

/* The tick: the time since the last mark belongs to `part`, a literal. */
void bc_stel_tick_start(u32 tick, f32 game_time);
void bc_stel_part(const char *part);
void bc_stel_tick_end(u32 took_us, u32 gap_us, u32 log_us, u32 cpu_us);

/* Every ship as it stands at the end of a tick. */
void bc_stel_ships(void);

#endif /* OPENBC_SERVER_TEL_H */
