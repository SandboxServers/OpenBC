#ifndef OPENBC_SHOT_RECORD_H
#define OPENBC_SHOT_RECORD_H

#include "openbc/types.h"

#include <stdbool.h>

/* How many shots each running game has been in, kept from one stay to the next, and
 * through a folder that several servers share from one server to the next.
 *
 * A running game is known again by the number it sends to join: it is drawn from the
 * time the game has been running (see bc_shot_record_same_game). A game that was
 * closed and started again does not fit, and starts from nothing.
 *
 * Addresses are kept only as a keyed hash.
 * Each server writes one file of its own there and reads the others', so nothing is
 * ever locked. A folder that is missing, broken or slow costs only what it would have
 * told. */

/* folder: NULL or "" keeps the record in this server's memory alone. key_file: what
 * the addresses are hashed with, the same for every server of the folder; NULL or ""
 * makes and uses one in the folder. A named file that cannot be used keeps this
 * server out of the folder. */
void bc_shot_record_open(const char *folder, const char *key_file);
void bc_shot_record_close(void);

/* What this game has behind it: 0 and false if nothing fits. ip as the peer has it,
 * key its connect number, joined_ms the wall clock when that arrived. */
void bc_shot_record_find(u32 ip, u32 key, u64 joined_ms, u32 *shots, bool *told);

/* Keep how far this stay has come. */
void bc_shot_record_note(u32 ip, u32 key, u64 joined_ms, u32 shots, bool told);

/* Write the folder's file, if anything has changed. */
void bc_shot_record_write(void);

/* Whether the connect numbers of two joins, each with the wall clock in ms when it
 * arrived, can be of one game that ran in between. */
bool bc_shot_record_same_game(u32 key1, u64 ms1, u32 key2, u64 ms2);

#endif /* OPENBC_SHOT_RECORD_H */
