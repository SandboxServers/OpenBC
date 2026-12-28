#ifndef OPENBC_COLLISION_H
#define OPENBC_COLLISION_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"

/* Push the server's copies of two ships apart if their hulls meet. As on the original,
 * this does no damage: that comes from what the players report. But the other players see
 * the copies, so it decides how fast a ship is that they run into. *touching is kept
 * from call to call: the first contact is a bounce, the ones after it a slight push.
 * Returns true while they touch. */
bool bc_ships_bounce(bc_ship_state_t *a, const bc_ship_class_t *a_cls,
                     bc_ship_state_t *b, const bc_ship_class_t *b_cls,
                     bool *touching, f32 dt);

#endif /* OPENBC_COLLISION_H */
