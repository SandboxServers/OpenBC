#ifndef OPENBC_PLAYER_IDS_H
#define OPENBC_PLAYER_IDS_H

#include "openbc/types.h"
#include "openbc/opcodes.h"

/*
 * A player's number: what a client's GetNetID() returns, and what chat, scores, the
 * ship's create message and the first byte of every packet carry. It is not the seat.
 * As in the original, each newcomer gets the next number, and one that was given up
 * comes round again last, and not within 15 seconds: until then the clients still have
 * the old player in their list and delete them by number. One under which a player who
 * has left is still in the score list is passed over while there is another.
 */

#define BC_HOST_PLAYER_ID     1
#define BC_FIRST_PLAYER_ID    2
#define BC_LAST_PLAYER_ID     110     /* the original goes to 126 */
#define BC_FIRST_GUEST_ID     111     /* for those refused at the door */
#define BC_PLAYER_ID_REST_MS  15000
/* The original counts this one as taken from the start and never hands it out. It is the
 * backslash: a player's number begins each of their packets, and a packet that begins with
 * a backslash is a server browser's query. A player with this number could never join. */
#define BC_UNUSED_PLAYER_ID   0x5C

typedef struct {
    u8   of_slot[BC_MAX_PLAYERS];             /* 0 = nobody there */
    u8   last;                                /* the newest number given */
    bool resting[BC_LAST_PLAYER_ID + 1];
    u32  left_ms[BC_LAST_PLAYER_ID + 1];
    bool scored[BC_LAST_PLAYER_ID + 1];       /* the score list still has its last holder */
    bool held[BC_LAST_PLAYER_ID + 1];         /* somebody has yet to hear that its last
                                               * holder left: it names nobody else */
} bc_player_ids_t;

static inline bool bc_is_valid_player_id(i32 player_id)
{
    return player_id >= BC_HOST_PLAYER_ID && player_id <= BC_LAST_PLAYER_ID;
}

/* The number of who sits there, 0 if nobody does. Seat 0 is the host's. */
static inline i32 bc_player_id_of(const bc_player_ids_t *ids, int slot)
{
    if (slot == 0) return BC_HOST_PLAYER_ID;
    return slot > 0 && slot < BC_MAX_PLAYERS ? ids->of_slot[slot] : 0;
}

/* The seat of the player with that number, -1 if there is none. */
static inline int bc_player_slot_of(const bc_player_ids_t *ids, i32 player_id)
{
    for (int i = 1; player_id >= BC_FIRST_PLAYER_ID && i < BC_MAX_PLAYERS; i++)
        if (ids->of_slot[i] == player_id) return i;
    return -1;
}

static inline void bc_player_id_leave(bc_player_ids_t *ids, int slot, u32 now_ms)
{
    if (slot < 1 || slot >= BC_MAX_PLAYERS || ids->of_slot[slot] == 0) return;
    u8 id = ids->of_slot[slot];
    ids->of_slot[slot] = 0;
    ids->resting[id] = true;
    ids->left_ms[id] = now_ms;
}

/* Who had this number has left and is still in the score list under it. */
static inline void bc_player_id_keep(bc_player_ids_t *ids, i32 player_id)
{
    if (player_id >= BC_FIRST_PLAYER_ID && player_id <= BC_LAST_PLAYER_ID)
        ids->scored[player_id] = true;
}

/* Whether there is a number for one more player. */
static inline bool bc_player_id_any_free(const bc_player_ids_t *ids)
{
    for (int id = BC_FIRST_PLAYER_ID; id <= BC_LAST_PLAYER_ID; id++)
        if (id != BC_UNUSED_PLAYER_ID && !ids->held[id] && bc_player_slot_of(ids, id) < 0)
            return true;
    return false;
}

/* A number for who sits down there, 0 if every one is taken or held. */
static inline i32 bc_player_id_take(bc_player_ids_t *ids, int slot, u32 now_ms)
{
    if (slot < 1 || slot >= BC_MAX_PLAYERS) return 0;
    bc_player_id_leave(ids, slot, now_ms);

    int id = ids->last < BC_FIRST_PLAYER_ID ? BC_FIRST_PLAYER_ID - 1 : ids->last;
    /* The first in turn that is free, has rested and holds no score; if there is none,
     * one that holds a score before one that still rests. */
    int best = 0, rank = 4;
    for (int i = BC_FIRST_PLAYER_ID; i <= BC_LAST_PLAYER_ID && rank > 0; i++) {
        id = id >= BC_LAST_PLAYER_ID ? BC_FIRST_PLAYER_ID : id + 1;
        if (id == BC_UNUSED_PLAYER_ID || ids->held[id] ||
            bc_player_slot_of(ids, id) >= 0) continue;
        const bool resting = ids->resting[id] &&
                             now_ms - ids->left_ms[id] <= BC_PLAYER_ID_REST_MS;
        const int its = (resting ? 2 : 0) + (ids->scored[id] ? 1 : 0);
        if (its < rank) {
            best = id;
            rank = its;
        }
    }
    if (!best) return 0;
    ids->resting[best] = false;
    ids->scored[best] = false;
    ids->of_slot[slot] = (u8)best;
    ids->last = (u8)best;
    return best;
}

/* The number of the n-th player, from 0, to join a server that has just started. */
static inline i32 bc_player_id_from_game_slot(int game_slot)
{
    if (game_slot < -1 || game_slot + 1 >= BC_MAX_PLAYERS) return 0;
    return (i32)(BC_FIRST_PLAYER_ID + game_slot);
}

#endif /* OPENBC_PLAYER_IDS_H */
