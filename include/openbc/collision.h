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

/* The same, and where they meet, in the world, and how hard each is pushed: what the damage
 * of ships goes by that no player reports. */
typedef struct { bc_vec3_t at; f32 force_a, force_b; } bc_contact_t;
bool bc_ships_collide(bc_ship_state_t *a, const bc_ship_class_t *a_cls,
                      bc_ship_state_t *b, const bc_ship_class_t *b_cls,
                      bool *touching, f32 dt, bc_contact_t *contact);

#endif /* OPENBC_COLLISION_H */
