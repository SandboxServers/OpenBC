#ifndef OPENBC_SERVER_ROTATION_H
#define OPENBC_SERVER_ROTATION_H

#include <stdbool.h>
#include <stddef.h>

/* A new map each round. Not in the original, which has no change of map. */

#define BC_ROTATION_MAX 32

/* The maps as numbers with commas, "1,4,9", played in that order or shuffled, each
 * once before any comes again. NULL or "" turns the rotation off. */
bool bc_rotation_set(const char *list, bool shuffled, char *why, size_t why_size);

/* Where the maps' data is, "" when there is none. */
void bc_rotation_data(const char *data_dir);

/* The map of the round to come, ahead of the list; the list then goes on. */
bool bc_rotation_queue(int system);

/* The map the next round will be on; the one being played when it does not change. */
int bc_rotation_next(void);

/* Move the server to the map of the next round. True if it is another one: the
 * players in the game are then to be told. */
bool bc_rotation_advance(void);

#endif /* OPENBC_SERVER_ROTATION_H */
