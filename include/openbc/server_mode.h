#ifndef OPENBC_SERVER_MODE_H
#define OPENBC_SERVER_MODE_H

#include "openbc/types.h"

#include <stdbool.h>
#include <stddef.h>

/* What the server has to know of the mission it plays. The original's five are known
 * here; a mod's come from its data, gamemodes/<mission>.json. */
typedef struct {
    bool teams;
    int  starbase;              /* species of the base team 1 defends, 0: there is none */
    bool by_script;             /* its rules are run from the mod's script; needs --scripts */
    bool spectators;            /* its start message has one more byte, whether all watch */
    char side0_faction[32];     /* side 0 flies this faction's ships, side 1 all others;
                                 * empty: either side flies any */
    char short_name[12];        /* for the server list; empty: the server has its own */
} bc_mode_t;

/* Of g_map_name, whatever that is by now. */
const bc_mode_t *bc_mode(void);

/* Install an explicit [mode] for the current mission. */
void bc_mode_set(const bc_mode_t *mode);
const char *bc_stock_mode_file(const char *data_dir);

/* Read what the data in that folder says of g_map_name; NULL: there is no folder. The
 * original's missions are known without it, unless the data is a mod's. False: nobody can
 * say what this mission is, `why` tells the reason, and the server must not start: players
 * would find another game than the one asked for. */
bool bc_mode_load(const char *data_dir, char *why, size_t room);

#endif
