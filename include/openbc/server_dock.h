#ifndef OPENBC_SERVER_DOCK_H
#define OPENBC_SERVER_DOCK_H

#include "openbc/types.h"

/* --dock-repair: a player's ship that stops near Starbase 12 is repaired there by the
 * server, and every game sees it in the health it is told anyway. Hull, systems
 * (destroyed ones too), shields and batteries; not torpedoes, which only the player's
 * own game counts. */

#define BC_DOCK_STATION     "Starbase 12"
#define BC_DOCK_REACH       200.0f  /* from its middle; its own radius is 181 */
#define BC_DOCK_STILL       0.5f    /* "stopped": no faster than this */
#define BC_DOCK_WAIT_SEC    10.0f   /* so long stopped there before it starts */
#define BC_DOCK_QUIET_SEC   30.0f   /* so long neither hit nor firing */
#define BC_DOCK_FULL_SEC    30.0f   /* from nothing to full */

/* Every tick of the world, after the weapons have had their turn. */
void bc_dock_tick(f32 dt);

/* That seat fired something. */
void bc_dock_shot(int slot);

/* As at the server's start: of every seat nothing is known. */
void bc_dock_reset(void);

#endif /* OPENBC_SERVER_DOCK_H */
