#ifndef OPENBC_SERVER_SCRIPT_GAME_H
#define OPENBC_SERVER_SCRIPT_GAME_H

/* What the scripts of a modded game see of it (server_scripts.c reads and checks them). */

#include "script/pyrun.h"

/* Loads Effects and finds out which of the registry's projectiles have a hit script that
 * changes the ship. False: it does not run, and why says so. */
bool bc_script_game_start(const py_host *host, char *why, size_t room);
void bc_script_game_stop(void);

/* The same for the script of g_map_name, if the mode is a script's (server_script_mission.h):
 * it is loaded and begun once, so that all it asks for is read while that is allowed. */
bool bc_script_mission_start(const py_host *host, char *why, size_t room);
void bc_script_mission_stop(void);

#endif
