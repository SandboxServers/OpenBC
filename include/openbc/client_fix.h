#ifndef OPENBC_CLIENT_FIX_H
#define OPENBC_CLIENT_FIX_H

#include "openbc/types.h"

/* The one file a server may send a player's game: OpenBC's own script against the
 * crash in long games and the clock that runs ever faster. Its name and content are
 * fixed here; nothing else is ever sent, and no file is read from disk for it. */

/* The name the game keeps it under, and the folder asked about */
#define BC_CLIENT_FIX_NAME  "OpenBCTorpedoFix.py"
#define BC_CLIENT_FIX_PATH  "Scripts/Multiplayer/" BC_CLIENT_FIX_NAME
#define BC_CLIENT_FIX_DIR   "scripts/Multiplayer"

/* The number of the check that asks for it: none of the game's own (0-3, 0xFF) */
#define BC_CLIENT_FIX_ROUND 4

#define BC_CLIENT_FIX_MAX   6000

/* The file's content. Returns its length, or -1 when buf is too small. */
int bc_client_fix_text(u8 *buf, int buf_size);

#endif
