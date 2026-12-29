#ifndef OPENBC_SERVER_TRACK_H
#define OPENBC_SERVER_TRACK_H

#include "openbc/types.h"

/* Ship tracking (--track): what the server holds for each ship. No-ops when
 * no track file is open. */

/* One line about a player's ship. detail may be NULL. */
void bc_track_peer(int slot, const char *kind, const char *detail);

/* One line per ship, plus ships that appeared or died since the last call. */
void bc_track_all_peers(void);

/* Write down every message players send, for openbc-replay to play again. */
bool bc_record_open(const char *path);
void bc_record_close(void);
/* As bc_track_threaded, for the recording. */
bool bc_record_threaded(bool on);
unsigned long bc_record_dropped(void);
void bc_record_message(int slot, bool reliable, const u8 *payload, int len);

#endif /* OPENBC_SERVER_TRACK_H */
