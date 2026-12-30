#ifndef OPENBC_SERVER_SCRIPTS_H
#define OPENBC_SERVER_SCRIPTS_H

/* The scripts of a modded game the server may run, only with --scripts. */

#include <stdbool.h>
#include <stddef.h>

#define BC_KNOWN_SCRIPTS "manifests/known-scripts.txt"

/* Reads the scripts of the projectiles in the registry, and what they import, from a game's
 * folder and holds them against the list. False: the server must not start, and why says
 * which file it is about and what to do. With any, unknown files are taken as well, and the
 * log names every one of them. */
bool bc_scripts_open(const char *game, const char *list, bool any, char *why, size_t room);
void bc_scripts_close(void);

#endif
