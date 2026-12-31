#ifndef OPENBC_HELM_H
#define OPENBC_HELM_H

/* Flying a ship that has no player: what its orders ask of its engines, and what comes of it.
 * The rules are the original's for every ship it moves itself. A turn here is an axis times
 * an angle in radians, right-handed, in the world. */

#include "openbc/movement.h"
#include "openbc/ship_state.h"
#include "openbc/types.h"

#include <stdbool.h>

/* What the ship can do now: its class's figures, by what its engines are worth. */
typedef struct { f32 speed, accel, spin, spin_accel; } bc_helm_limits_t;

typedef struct {
    f32       impulse;                          /* -1 to 1 of its speed */
    bc_vec3_t along;                            /* which way */
    bool      in_ship;                          /* that is said as seen from the ship */
    bc_vec3_t spin_from, spin_to;               /* the angular acceleration now, and at the end */
    f32       spin_for;                         /* in so many seconds; 0: it holds */
    bool      steady;                           /* it comes to this spin and keeps it instead */
    bc_vec3_t spin;
} bc_helm_t;

typedef enum {
    BC_HELM_RUNS,
    BC_HELM_NO_ENGINES,                         /* disabled or switched off: it slows down */
    BC_HELM_DYING                               /* it drifts on as it was */
} bc_helm_state_t;

bc_helm_limits_t bc_helm_limits(const bc_ship_class_t *cls, f32 engine_power);

void bc_helm_impulse(bc_helm_t *helm, f32 impulse, bc_vec3_t along, bool in_ship);
void bc_helm_speed(bc_helm_t *helm, bc_helm_limits_t can, f32 speed, bc_vec3_t along, bool in_ship);

/* To make this turn and be at rest after it, as fast as it can. Returns the seconds it takes,
 * found to a sixteenth, 30 at most. */
f32 bc_helm_turn(bc_helm_t *helm, bc_helm_limits_t can, bc_vec3_t spin_now, bc_vec3_t turn);
void bc_helm_spin(bc_helm_t *helm, bc_vec3_t spin);

/* The turn that takes one direction to another; of two that are opposite, about `up`. */
bc_vec3_t bc_turn_to(bc_vec3_t from, bc_vec3_t to, bc_vec3_t up);
/* And with a second one: that is brought round after the first. It may be the long way. */
bc_vec3_t bc_turn_to_both(bc_vec3_t from, bc_vec3_t from_up, bc_vec3_t to, bc_vec3_t to_up,
                          bc_vec3_t up);

/* Where something will be if it goes on as it does. */
bc_vec3_t bc_predicted(bc_vec3_t pos, bc_vec3_t vel, bc_vec3_t accel, f32 seconds);

void bc_helm_step(bc_ship_state_t *ship, bc_helm_t *helm, bc_helm_limits_t can,
                  bc_helm_state_t state, f32 dt);

#endif
