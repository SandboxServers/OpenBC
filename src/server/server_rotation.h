#ifndef OPENBC_SERVER_ROTATION_H
#define OPENBC_SERVER_ROTATION_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/* A new map each round. Not in the original, which has no change of map. */

#define BC_ROTATION_MAX 32

/* The maps as numbers with commas, "1,4,9", played in that order or shuffled, each
 * once before any comes again. NULL or "" turns the rotation off. One that is not fit for
 * several players is left out, and a list of nothing else refused. */
bool bc_rotation_set(const char *list, bool shuffled, char *why, size_t why_size);

/* Take over what a map's data names its region: ships are told in it, and the clients
 * know it by that. A name of its own (a mod's) is what players are told as well. */
void bc_rotation_name_map(int system, const char *region);

/* The system a server list is told, as the original tells it: "Albirea" where the map's
 * data names the region "Albirea3". A name of its own (a mod's) is told as it is. */
static inline const char *bc_rotation_listed_system(const char *key, const char *name)
{
    return name && name[0] && strncmp(key, name, strlen(name)) == 0 ? name : key;
}

/* A map whose data says that it is not fit for several players is left out: no list and no
 * --all-maps has it. Says so in the log. */
void bc_rotation_leave_out(int system, const char *why);
bool bc_rotation_leaves_out(int system);

/* Where the maps' data is, "" when there is none. */
void bc_rotation_data(const char *data_dir);

/* Whether a list of maps was given. */
bool bc_rotation_listed(void);

/* Draw the map to begin on from the list, so that a server started again does not
 * always begin on the same one. False without a list. */
bool bc_rotation_start(void);

/* The map of the round to come, ahead of the list; the list then goes on. Not with
 * --all-maps. */
bool bc_rotation_queue(int system);

/* The map the next round will be on; the one being played when it does not change. */
int bc_rotation_next(void);

/* Move the server to the map of the next round. True if it is another one: the
 * players in the game are then to be told. */
bool bc_rotation_advance(void);

/* Whether the map changes: a list of maps is configured, or one was queued and played. */
bool bc_rotation_on(void);

/* The player's clock. The client counts a time limit down by a timer it makes at each
 * MissionInit that carries one and never removes, one faster with every timer (N
 * squared after N), and each MissionInit adds a clock to the screen without taking the
 * last one away. So a game is sent the limit once, with the last MissionInit of its
 * first join, and only where the map never changes: it then runs, and a new round sets
 * it anew. Where maps change the next MissionInit would leave that clock standing
 * still, so no limit is sent there and the time is said in chat. A game with our file
 * (client_fix.h) has one timer and one clock whatever it is sent, and gets the limit
 * every time. */
void bc_rotation_clock(int seat, bool shown);  /* what the player in this seat has now */
/* To one who joins and gets no clock: the time left, at once. */
void bc_rotation_say_left(int seat);
void bc_rotation_tick(void);           /* every tick */

#endif /* OPENBC_SERVER_ROTATION_H */
