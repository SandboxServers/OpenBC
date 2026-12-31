#ifndef OPENBC_BOT_WARP_H
#define OPENBC_BOT_WARP_H

#include "bot_ship.h"
#include "openbc/world.h"

/* With every map at once (the server's --all-maps) people warp about between the maps,
 * and the captains go where they are: with their next ship, or by a warp of their own.
 * On one map none of this is used. */

/* How many people and captains each of a world's places has, by its number. */
typedef struct {
    int people[BC_MAX_PLACES], captains[BC_MAX_PLACES];
} bot_crowd_t;

/* The place that has the fewest captains for its people, -1 where there are no people.
 * roll, a chance number, decides between equals. */
int bot_warp_choose(const bot_crowd_t *crowd, int places, int roll);

/* The warp of a ship, as a player's game sends it (0x10): the script of the region it
 * goes to, where it comes out there and the warp time. Returns the length, 0 for none. */
#define BOT_WARP_SECONDS 5.0f
int bot_build_warp(i32 ship, const char *region, bc_vec3_t out, u8 *buf, int size);

/* Whether a captain has had enough of a place without people. */
typedef struct {
    u32 alone_ms;       /* since when nobody of them is here, 0 = somebody is */
    u32 patience_ms;    /* how long it stays then */
    u32 hurt_ms;        /* when it was last hit */
    u32 came_ms;        /* when its last warp ended, 0 = none */
} bot_stay_t;

/* Told every tick; roll is a chance number. True once it is time to go: not under fire,
 * unless that goes on for long, and not soon after its last warp, so that nobody who
 * hops from map to map draws all captains behind them. */
bool bot_warp_time_to_go(bot_stay_t *s, bool people_here, int roll, u32 now);

/* For --warps: true about every every_ms, from half of it to one and a half. *due_ms is
 * the next time, 0 before the first. */
bool bot_warp_due(u32 *due_ms, u32 every_ms, int roll, u32 now);

/* Its warp drive works, and it is not cloaked. */
bool bot_warp_able(const bot_ship_t *s);

#endif /* OPENBC_BOT_WARP_H */
