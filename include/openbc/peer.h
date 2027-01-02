#ifndef OPENBC_PEER_H
#define OPENBC_PEER_H

#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/opcodes.h"
#include "openbc/transport.h"
#include "openbc/inbox.h"
#include "openbc/reliable.h"
#include "openbc/ack_again.h"
#include "openbc/ship_state.h"
#include "openbc/token_bucket.h"

/*
 * Peer management -- tracks connected clients in a fixed-size slot array.
 *
 * BC supports up to 6 players. Each peer progresses through states:
 *   EMPTY -> CONNECTING -> CHECKSUMMING -> LOBBY -> IN_GAME -> (disconnect)
 * One who comes between two rounds is WAITING before CHECKSUMMING; one who was told
 * to go is REFUSED until he does.
 */

/* A game says up to 32 letters of a name, and a duplicate gets a digit more; the
 * original passes all of them on. */
#define BC_PLAYER_NAME_SIZE 34

typedef enum {
    PEER_EMPTY,               /* Slot is available */
    PEER_CONNECTING,          /* Connection handshake in progress */
    PEER_REFUSED,             /* Told why, still to leave */
    PEER_WAITING,             /* Connected, the next round has yet to begin */
    PEER_CHECKSUMMING,        /* Running 4-round checksum validation */
    PEER_CHECKSUMMING_FINAL,  /* Waiting for 0xFF checksum round response */
    PEER_LOBBY,               /* In lobby, waiting for game start */
    PEER_IN_GAME,             /* Actively playing */
} peer_state_t;

/*
 * MAINTENANCE HAZARD -- GCC -O2 DEAD-STORE ELIMINATION
 *
 * i686-w64-mingw32-gcc -O2 silently drops stores into this struct that
 * follow a memset() when it can prove the destination is already zero.
 * bc_peers_add() and bc_peers_remove() use volatile byte-copy loops to
 * force the writes through.
 *
 * Adding ANY new field to bc_peer_t, or to any type embedded here
 * (bc_ship_state_t, bc_outbox_t, bc_reliable_queue_t, etc.), can retrigger
 * this bug on the next Win32 -O2 build -- the new field may silently read
 * back as zero when it should have been written.  After adding fields:
 *   1. Rebuild with i686-w64-mingw32-gcc -O2
 *   2. Verify peer state is intact after bc_peers_add() on a real client connect
 *   3. If the new field is a non-zero sentinel, add a volatile write for it in
 *      bc_peers_add() and bc_peers_remove() in peer.c
 * See peer.c for the volatile workaround and CLAUDE.md for the full history.
 */
typedef struct {
    peer_state_t      state;
    bc_addr_t         addr;
    u32               last_recv_time;  /* Timestamp of last received packet (ms) */
    u8                checksum_round;  /* Current checksum round (0-3) */
    i32               object_id;       /* Player's ship object ID (-1 if none) */
    u32               connect_time;    /* GetTickCount() when peer connected */
    u32               connect_key;     /* The client's random number for this attempt */
    u32               said_ip;         /* the address its connect said it has */
    u32               state_time;      /* When it began to wait, or was refused */
    u32               join_start;      /* When the file-check rounds really began (for
                                          the join-progress deadline); its own stamp so
                                          the file-box timer on state_time cannot move it */
    char                name[BC_PLAYER_NAME_SIZE];
    bool                renamed;         /* Somebody here had the name already */
    bool                unnamed;         /* keepalive_data holds the "P<seat>" placeholder,
                                            not a real name yet: the first real identity replaces it */
    char                asked_name[BC_PLAYER_NAME_SIZE];  /* the name its game gave */
    /* The client's identity message, to tell the others: 8 bytes, then the name,
     * two bytes a letter, with its end. */
    u8                  keepalive_data[8 + 2 * BC_PLAYER_NAME_SIZE];
    int                 keepalive_len;     /* Length of cached keepalive (0 = none) */
    u8                  spawn_payload[512]; /* Cached ObjCreateTeam for late-join forwarding */
    int                 spawn_len;         /* 0 = no ship spawned yet */
    i32                 score;             /* Preserved across disconnect for rejoin */
    i32                 kills;             /* Kill count */
    i32                 deaths;            /* Death count */
    bool                captain;         /* one of the server's own computer captains */
    u32                 arrived;         /* counts up with every connection: who came first */
    bool                not_the_game;    /* openbc-bot, which says so with its ready:
                                          * it has no shots to run out of */
    bool                other_game;      /* a person whose ready carries a mark of
                                          * its own: another program than the
                                          * original game */
    bc_inbox_t          inbox;           /* Reliable messages coming in */
    bc_reliable_queue_t reliable_out;    /* Game messages sent, until ACKed */
    bc_reliable_queue_t system_out;      /* The transport's own: who is who, goodbyes */
    bc_outbox_t         outbox;          /* Outgoing message accumulator */

    /* Server-authoritative ship state (Phase E) */
    bc_ship_state_t     ship;            /* Server-tracked ship HP, position, etc. */
    int                 class_index;     /* Index into registry->ships[] (-1 = none) */
    bool                has_ship;        /* True after ObjCreateTeam parsed */
    u32                 last_fire_time[BC_MAX_SUBSYSTEMS];  /* Anti-cheat: last fire ms, by cannon */
    u32                 last_torpedo_time[BC_MAX_TORPEDO_TUBES]; /* Anti-cheat: last torp ms */
    u8                  fire_violations; /* Rapid-fire violation counter */
    u32                 violation_window_start; /* Window start for rate-limit tracking */
    bc_token_t          fire_bucket;     /* Paces how fast this peer's weapon shots are relayed */
    bc_token_t          patience;        /* Spent by each held-back shot; empty => thrown out */

    /* Respawn */
    f32                 respawn_timer;  /* Countdown to respawn (0 = not waiting) */
    int                 respawn_class;  /* Ship class for respawn (-1 = none) */
    u32       state_sent_ms;        /* when the game's state was last sent */
    u16       data_checksum_seen;   /* the last its ship sent, to log it once */
    bc_ack_again_t ack_again;       /* acknowledgements still to be repeated */
} bc_peer_t;

typedef struct {
    bc_peer_t peers[BC_SHIP_SLOTS];    /* no connections from BC_BASE_SLOT on */
    int       more_ships;              /* slots in use past BC_BASE_SLOT, set at start */
    int       count;  /* Number of non-empty peers */
    /* Seats left by somebody who had flown, and when, see bc_peers_add_player(). */
    bool      vacated[BC_MAX_PLAYERS];
    u32       vacated_ms[BC_MAX_PLAYERS];
    u32       arrivals;                /* connections taken so far */
} bc_peer_mgr_t;

/* How long a seat rests. Its next player's ship gets the same object number, and a
 * screen that still has the old wreck then never shows the new ship. The original does
 * that too; here the seat is passed over while another is free (SPAWN-08). Wrecks were
 * seen to stay 5 to 16 s. */
#define BC_SEAT_REST_MS 20000

/* Initialize peer manager (all slots empty; more_ships stays) */
void bc_peers_init(bc_peer_mgr_t *mgr);

/* Find a peer by address. Returns slot index, or -1 if not found. */
int bc_peers_find(const bc_peer_mgr_t *mgr, const bc_addr_t *addr);

/* Allocate a new peer slot. Returns slot index, or -1 if full. */
int bc_peers_add(bc_peer_mgr_t *mgr, const bc_addr_t *addr);

/* A seat of 1..max_seats for a newcomer, -1 if none is empty: the lowest that has
 * rested, else the one that has rested longest. Nobody waits for a seat.
 * burning, if given, holds for each seat the seconds its last wreck still burns: such a
 * seat is taken only when no other is free, the one that is done soonest. */
int bc_peers_add_player(bc_peer_mgr_t *mgr, const bc_addr_t *addr, int max_seats,
                        u32 now_ms,
                        const float *burning);

/* Before bc_peers_remove() of a player: a seat from which a ship was flown rests. */
void bc_peers_vacate(bc_peer_mgr_t *mgr, int slot, u32 now_ms);

/* Remove a peer (set slot to EMPTY). */
void bc_peers_remove(bc_peer_mgr_t *mgr, int slot);

/* Check for timed-out peers. Removes peers with no activity for timeout_ms.
 * Returns number of peers removed. */
int bc_peers_timeout(bc_peer_mgr_t *mgr, u32 now_ms, u32 timeout_ms);

/* True when a peer (not one of our own captains) is still running its checksum rounds
 * and has been at it longer than BC_JOIN_LIMIT_MS -- alive but never finishing its
 * join, so its seat should be reclaimed. A peer in the lobby or waiting between rounds
 * returns false: those waits are legitimate and may be long. */
bool bc_peer_join_overdue(const bc_peer_t *p, u32 now_ms);

/* True when a peer (not one of our own captains) has been running its checksum rounds
 * longer than BC_FIRST_ANSWER_MS with none yet validated -- counted from join_start, which
 * is stamped after the file box, so a person's time there is not in it. The caller skips a
 * peer still at the file box. A peer that has validated a round, or reached a later state,
 * returns false and is left to the longer bc_peer_join_overdue limit. */
bool bc_peer_first_answer_overdue(const bc_peer_t *p, u32 now_ms);

/* How long that is: BC_FIRST_ANSWER_MS, or BC_FIRST_ANSWER_MODDED_MS with a mod. */
extern u32 bc_first_answer_ms;

/* How long a peer may send nothing before it is taken for gone: BC_SILENCE_LIMIT_MS,
 * and not less than the above while the first answer is still waited for. */
u32 bc_peer_silence_limit_ms(const bc_peer_t *p);

/* How many seats the given address (network order) holds that are connected but not yet in
 * the game -- the connecting, waiting and checksumming states, captains aside. */
int bc_unfinished_from_addr(const bc_peer_mgr_t *mgr, u32 ip);

#endif /* OPENBC_PEER_H */
