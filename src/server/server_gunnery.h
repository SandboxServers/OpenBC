#ifndef OPENBC_SERVER_GUNNERY_H
#define OPENBC_SERVER_GUNNERY_H

#include "openbc/opcodes.h"
#include "openbc/ship_state.h"
#include "openbc/types.h"

/* The weapons of a ship the server flies, as the original's weapon systems hold them: a
 * list of targets, told to everybody one by one, beams that go to the first of them a
 * bank can reach, and disruptor cannons that each fire at the first they can hit. Which
 * ships go on the list is the ship's own business. */

typedef struct {
    i32 targets[BC_MAX_PLAYERS];
    int count;
    int at;             /* the one the beams go to */
    f32 idle;           /* how long no bank has reached it */

    /* The cannons, by their bank's number. */
    f32 look;                               /* until they are next looked at */
    f32 cool[BC_MAX_PHASER_BANKS];          /* until it may fire again */
    bool burst[BC_MAX_PHASER_BANKS];        /* it has fired: a shot's charge is enough */
} bc_gunnery_t;

/* Fire at this ship too. Nothing to do if it is on the list. */
void bc_gunnery_add(bc_gunnery_t *g, int slot, i32 target_id);

/* Cease fire: forget them all, and say so. */
void bc_gunnery_stop(bc_gunnery_t *g, int slot);

/* Drop the targets that are gone or cloaked and aim the beams. Call each tick. */
void bc_gunnery_tick(bc_gunnery_t *g, int slot, f32 dt);

#endif /* OPENBC_SERVER_GUNNERY_H */
