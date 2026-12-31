#ifndef OPENBC_SERVER_DOCK_H
#define OPENBC_SERVER_DOCK_H

#include "openbc/types.h"

/* Docking at Starbase 12, with --stations. The player's game flies the ship in (the
 * players' file lets the game's own docking run, its repair off); the server sees it
 * stopped at the station's docking point and repairs it there, at once as in single
 * player, and every game learns it from the health it is told anyway. Hull, systems
 * (destroyed ones too), shields and batteries; not torpedoes, which only the player's
 * own game counts and refills. */

#include "openbc/ship_state.h"

#define BC_DOCK_STATION     "Starbase 12"
/* The middle of the way in, from the station's middle, right, forward and up
 * (fedstarbase.py: "Docking Entry Start" and "End", about 20 to either side). */
#define BC_DOCK_RIGHT       (-58.3f)
#define BC_DOCK_FORWARD     (-63.1f)
#define BC_DOCK_UP          17.0f
#define BC_DOCK_REACH       30.0f
#define BC_DOCK_STILL       0.5f    /* "stopped": no faster than this */
#define BC_DOCK_QUIET_SEC   10.0f   /* so long neither hit nor firing */
/* A person's ship that comes to the dock so long quiet is docking: the server's own
 * captains are told not to choose it until it leaves, or fires, or so long has passed
 * (a docking takes well under it; a ship parked there is not safe for good). */
#define BC_DOCK_HELD_SEC    90.0f
/* Those seconds are counted over its visits: leaving and coming back does not begin
 * them anew, only so long away from the dock does, or another ship. */
#define BC_DOCK_AWAY_SEC    60.0f

/* Every tick of the world, after the weapons have had their turn. */
void bc_dock_tick(f32 dt);

/* That seat fired something. */
void bc_dock_shot(int slot);

/* Whether that seat's ship is on its way in or out, or at the dock: it runs into
 * nothing there, so that two can dock at once. */
bool bc_dock_inside(int slot);

/* Where the docking point is now; false without a station. */
bool bc_dock_point(bc_vec3_t *at, u8 *place);

/* As at the server's start: of every seat nothing is known. */
void bc_dock_reset(void);

#endif /* OPENBC_SERVER_DOCK_H */
