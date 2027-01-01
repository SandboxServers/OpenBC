#ifndef OPENBC_SERVER_SCRIPTS_H
#define OPENBC_SERVER_SCRIPTS_H

/* The scripts of a modded game the server may run, only with --scripts. */

#include "openbc/types.h"

#include <stdbool.h>
#include <stddef.h>

#define BC_KNOWN_SCRIPTS "manifests/known-scripts.txt"

/* Reads the scripts of the projectiles in the registry, and what they import, from a game's
 * folder and holds them against the list. False: the server must not start, and why says
 * which file it is about and what to do. With any, unknown files are taken as well, and the
 * log names every one of them. */
bool bc_scripts_open(const char *game, const char *list, bool any, char *why, size_t room);
void bc_scripts_close(void);

/* A torpedo or pulse of this damage has hit the ship in this seat, and the plain damage is
 * done: on the shields, or on the hull. What the mod's own script makes of it is added.
 * Does nothing without --scripts, or for a projectile whose script only looks and sounds. */
void bc_scripts_torpedo_hit(int slot, f32 damage, f32 radius, bool hull);

/* Each tick: what such a script has put off, as giving back after 20 s what it took. */
void bc_scripts_tick(void);

#endif
