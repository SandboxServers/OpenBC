#ifndef OPENBC_VIEWER_UPDATE_H
#define OPENBC_VIEWER_UPDATE_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"

/* What one player was last told about one ship. As in the original, every player has
 * a record of every ship: how often a player hears of a ship depends on how far away
 * it is, an offset counts from the last whole position that player was sent, and the
 * ship's systems take turns for each player separately.
 *
 * All zero is a record of nothing told yet: the first update then holds everything. */
typedef struct {
    bool      told;           /* anything at all */
    f32       last_time;      /* game time of the last update, on the raster of due times */
    f32       full_time;      /* of the last one with every part */
    f32       whole_time;     /* of the last whole position */
    bc_vec3_t base;           /* that position */
    u8        offset[5], fwd[3], up[3], speed[2];   /* as packed */
    bool      cloaked;
    u8        next_system;    /* whose turn it is, by its place in the serialization list */
} bc_viewer_record_t;

/* Seconds between two updates of a ship close by. players: everybody in the game. */
f32 bc_viewer_base_interval(int players, bool viewer_on_modem);

/* The same for a ship this far from the viewer's own. */
f32 bc_viewer_interval(f32 base, f32 distance);

/* Whether the next update is due, and if so note that it goes out now. */
bool bc_viewer_due(bc_viewer_record_t *rec, f32 now, f32 base, f32 interval);

/* Build the update and remember what it says. Once a second it holds everything, in
 * between what changed, and always the next few systems. own: it goes to the ship's
 * owner, who is told of the systems only. Returns the length, 0 if there is nothing
 * to say, -1 if it does not fit. */
int bc_viewer_build_update(bc_viewer_record_t *rec, const bc_ship_state_t *ship,
                           const bc_ship_class_t *cls, bool own, f32 now,
                           u8 *buf, int size);

#endif /* OPENBC_VIEWER_UPDATE_H */
