#ifndef OPENBC_SERVER_HANDSHAKE_H
#define OPENBC_SERVER_HANDSHAKE_H

#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/transport.h"
#include "openbc/reliable.h"
#include "openbc/peer.h"

/* Handle a new connection request from a client. key: see bc_connect_key(). */
void bc_handle_connect(const bc_addr_t *from, u32 key);
/* The same; captain: one of the server's own, known by its secret. */
void bc_handle_connect_as(const bc_addr_t *from, u32 key, bool captain);

/* A living client is silent for 5 seconds when idle and 13 while it loads, over 207
 * recorded games. One silent longer than this, asked for again from where it was, is
 * taken to be gone. */
#define BC_REPLACE_SILENT_MS 15000

/* A player's connect, with the address it says it has. Ours: a seat from the same sender
 * and the same said address, under another key, silent for BC_REPLACE_SILENT_MS, leaves
 * when who connects says its name (bc_take_own_seat). On a full server the name is
 * asked for first, without a seat. A seat that is talking is never touched. */
void bc_handle_connect_said(const bc_addr_t *from, u32 key, bool captain, u32 said);

/* A first name is here: if a silent seat of the same computer has it, that player leaves,
 * as any player does, and nobody is one player twice. */
void bc_take_own_seat(int slot);

/* The name in a first name message (type 0x00 without its first two bytes), "" if none. */
void bc_identity_name(const u8 *body, int len, char name[BC_PLAYER_NAME_SIZE]);

/* One who was asked their name at the door of a full server has said it (server_door.h).
 * A silent seat of theirs under that name leaves, and they are seated under the number
 * they were given, asked: what has been sent to them so far, which becomes the seat's.
 * False if there is no seat for them; then nothing is changed. */
bool bc_seat_caller(const bc_addr_t *from, u32 key, u32 said, u8 number,
                    const char *name, bc_reliable_queue_t *asked);

/* Begin to ask a connected client about its files. */
void bc_start_checksums(int slot);
/* The player's game has our file (client_fix.h) */
void bc_handle_file_received(int slot);
/* The player's game showed it has our file, as we make it; and a part of it */
bool bc_client_has_fix(int slot);
bool bc_client_has_part(int slot, u32 part);
/* Give up on a file box nobody answers; about once a second */
void bc_client_fix_tick(u32 now_ms);
/* A kill's line comes up on the screens: warnings wait */
void bc_note_kill(u32 now_ms);

/* Handle a checksum response from a client during handshake. */
void bc_handle_checksum_response(int peer_slot,
                                 const bc_transport_msg_t *msg);

/* Once a tick: whoever waited for the seat's wreck to go is started once it has. */
void bc_seat_wait_tick(void);

/* Send a joining client the scores and every ship already in the game.
 * Call after MissionInit: the client has nowhere to put them before that. */
void bc_send_late_join_state(int peer_slot, bool listed);

/* A player has fired: keep with the torpedo of this number what a late joiner is told. */
void bc_torpedo_launched(int index, int shooter_slot);

/* A stock client loses two of a count it cannot refill each time its scripts ask a
 * torpedo without a name for its name, and crashes when it runs out, after some 5,200
 * shots. A torpedo object with a name costs nothing and makes no launch sound.
 *
 * With --named-shots-after set, a player's game is sent others' shots that way where
 * the original would be silent too: torpedoes not fired as a group, and all but one
 * bolt of each salvo (the sounds of a salvo's bolts add up in the game, so it is heard
 * as one, quieter). The rest, the shots that sound, come as the original's until the
 * game has been in that many shots without a name, its own ones included; after that
 * only those aimed at the player or fired from close by. That uses up much less, not
 * nothing. Silence for these too, late in a battle, would gain a player who fires all
 * the time only 2 to 5 minutes in 65 to 78 (reckoned from six games), and no ship should
 * attack unheard.
 *
 * For each fire message: bc_shot_fired() passes it on to those who get it as it is, the
 * launch tracked by bc_torpedo_launched() goes to the rest by name, and bc_shot_over()
 * sends the message to any of the rest that no launch reached. */
typedef struct {
    bool bolt;          /* a pulse bolt, else a torpedo */
    bool sounds;        /* the original's players hear it leave: see above */
    i32  weapon;        /* the cannon or tube */
    i32  target;        /* the ship it is aimed at, 0 = none */
    u32  at_ms;         /* when it reached us, by bc_ms_now() */
} bc_fired_t;
void bc_shot_fired(int shooter_slot, const bc_fired_t *shot, const u8 *payload, int len);
void bc_shot_over(const u8 *payload, int len);

/* A player is in the game, or has gone: the count goes with the address they come from,
 * for a game that was not restarted still has its own. */
void bc_shots_join(int slot);
void bc_shots_leave(int slot);

/* Keep what the games in play have counted, now and then: a server may go without
 * their leaving. */
void bc_shots_save(void);

/* Record who a player is, from their identity message (type 0x00 without its
 * first two bytes), or from their address if body is NULL.  The first time,
 * introduce them and every other known player to each other. */
void bc_learn_identity(int slot, const u8 *body, int len);

/* Queue for `to` the message that announces the player in seat `about` (0x17). A stock
 * client that reads it before it has that player's introduction crashes, and the two
 * travel in separate queues: while `to` has not acknowledged the introduction, the
 * message is held back, and it is dropped if either of the two goes meanwhile. */
void bc_announce_player(int to, int about, const u8 *msg, int len);
/* `to` has acknowledged something of the transport's own: send what waited for it. */
void bc_announce_release(int to);
/* MissionInit has just been queued for `to`. Until it is acknowledged, and while they are
 * not yet in, news of a leaver is held back; bc_announce_release() sends it. */
void bc_mission_init_queued(int to, bool queued);

/* Whether a player in the game never got it. No ship is told to such a game: its script
 * would fail on it. The next "ready" that gets it gets the ships as well. */
bool bc_mission_init_missing(int to);
/* Tell `to` that the player in seat `about` was thrown out. */
void bc_tell_thrown_out(int to, int about, u8 reason);

/* Tells `to` that the player in seat `about` has left, as for any leaver. */
void bc_tell_gone(int to, int about);
void bc_announce_give_up(int to);

/* Tell the others that a player has left, or was not heard from any more, and lose
 * the ship as in any death. Then give up the seat. */
void bc_handle_peer_disconnect(int slot, bool timed_out);

/* Restore preserved score/team state for reconnecting players by name. */
void bc_try_restore_reconnect_score(int slot, const char *name);

/* Reads the global peer table and the file-box state, then defers to
 * bc_peer_first_answer_overdue: true when a seat should be taken back for not having
 * validated its first checksum round in time. */
bool bc_join_first_answer_overdue(int slot, u32 now_ms);

#endif /* OPENBC_SERVER_HANDSHAKE_H */
