#ifndef OPENBC_SERVER_DOOR_H
#define OPENBC_SERVER_DOOR_H

#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/transport.h"
#include "openbc/player_ids.h"

/*
 * Coming and going: who is told to leave and why, who has to wait for the next round,
 * and the goodbye when the server stops.
 *
 * A stock client that is told to go says goodbye itself, and stands still for up to 15
 * seconds until that is acknowledged. So we go on answering somebody who has no seat.
 */

#define BC_LEAVE_LIMIT_MS     15000   /* how long a goodbye may take, as in the original */
#define BC_ROUND_WAIT_MS      46000   /* 45 tries, a second apart, and the first */

/* The client's random number in a connect message (type 0x03), 0 if it has none. */
u32 bc_connect_key(const bc_transport_msg_t *msg);

/* Turn away somebody who has no seat. reason: one of BC_BOOT_*. */
void bc_refuse_at_door(const bc_addr_t *from, u32 key, u8 reason);

/* Put out somebody who has a seat; it is free again when the client has left. */
void bc_boot_peer(int slot, u8 reason);

/* Throws a player out of a game under way, as the original's host does: all are told,
 * and the player goes when their client says goodbye, or with its silence. */
void bc_throw_out(int slot);

/* The owner's order: throws out the player of this name, '_' standing for a space
 * and '?' for a character that is not printable ASCII.
 * False if nobody of that name has a seat. */
bool bc_boot_by_name(const char *name);

/* The seat of the player so called, as the name can be typed ('_' for a space, '?' for
 * what no keyboard has): 0 for none, -1 for more than one. */
int bc_seat_by_name(const char *name);

/* Somebody has left: go on acknowledging their goodbye, in case an answer is lost. */
void bc_remember_leaver(const bc_addr_t *addr, u32 key);

/* A full server has a seat that has been silent, and this may be who had it, come back:
 * the game is given a number and nothing else, and says its name. No seat, no file check,
 * nobody is told. False if too many are being asked already, and the answer is "full". */
bool bc_door_ask_name(const bc_addr_t *from, u32 key, u32 said);

/* A packet from who is being asked. True if it is dealt with here; false if it is none of
 * theirs, or if it named them and they now have a seat, where it goes on as any other. */
bool bc_door_caller(const bc_addr_t *from, const bc_packet_t *pkt);

/* The numbers of those being asked are nobody else's. */
void bc_door_hold_numbers(bc_player_ids_t *ids);

/* Forget who is being asked, without a word to them. */
void bc_door_forget_callers(void);

/* A packet from an address without a seat. True if it is dealt with; false if it is
 * from a stranger or a new attempt to connect. */
bool bc_door_packet(const bc_addr_t *from, const bc_packet_t *pkt);

/* A goodbye from an address the server no longer knows, or never did: it is
 * acknowledged, as the original does, and nothing else is done. A player who was
 * dropped for silence and wakes says goodbye at once, and its game stands still
 * until that is answered, 15 seconds at the most. One acknowledgement a packet, and an
 * address is answered twice a second at most. True if the packet held a goodbye. */
bool bc_door_goodbye(const bc_addr_t *from, const bc_packet_t *pkt);

/* Every tick: repeat refusals not acknowledged, forget who is gone. */
void bc_door_tick(u32 now_ms);

/* About once a second: let in who waits for a round, or give up on them, and free the
 * seats of the refused. */
void bc_waiting_tick(u32 now_ms);

/* Tell every player that the server stops. */
void bc_goodbye_start(u32 now_ms);

/* Take in what they answer and repeat the goodbye. True when nobody is left to wait for. */
bool bc_goodbye_step(u32 now_ms);

#endif /* OPENBC_SERVER_DOOR_H */
