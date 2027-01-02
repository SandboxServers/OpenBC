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

#define BC_CLIENT_FIX_MAX   32000

/* The parts of the file. The server builds it of those its owner switched on, and of
 * those the player's game already has, so that none is lost on the way between two
 * servers. The torpedo fix is in every one. */
#define BC_FIX_TORPEDO  1u
#define BC_FIX_CLOCK    2u      /* one countdown of the round's time and one clock */
#define BC_FIX_SYSTEMS  4u      /* the single-player systems in the warp menu */
#define BC_FIX_STATIONS 8u      /* Starbase 12 and Vesuvi, their stations the server's */
#define BC_FIX_MENUS    16u     /* a mod's menu that asks what a ship is that is gone */
#define BC_FIX_LIGHT    32u     /* a torpedo's light that outlives it on a ship */
#define BC_FIX_ALL      63u

/* The system number a server with its own stations sends a game that holds the
 * stations part: that part acts in that game alone, and takes no other number. The
 * game reads it as a byte; its own list ends at 9 and mods' lists go well past 10
 * (BC Remastered's to 16), so this is one no list reaches. */
#define BC_STATIONS_SYSTEM  250

/* The content with these parts. Returns its length, or -1 when buf is too small. */
int bc_client_fix_text(u32 parts, u8 *buf, int buf_size);

/* What a file an OpenBC server has sent holds, by the game's hash of its content;
 * 0: not such a file. A game that ran an older one keeps it until it is started anew,
 * and is told so; the list holds every text ever sent, the present ones too. */
u32 bc_client_fix_earlier(u32 content);

#endif
