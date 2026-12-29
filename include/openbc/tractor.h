#ifndef OPENBC_TRACTOR_H
#define OPENBC_TRACTOR_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"

/* Tractor beams. A player can only tow: slow the target down, then draw it to a point
 * just off the projector. Every game in a match does that to its own copy of the target,
 * the target's own game included, and so does the host. The beam does no damage and,
 * unlike what the scripts suggest, does not slow the ship it comes from.
 *
 * A ship holds one target, with one projector at a time. ship->tractor_target_id is who
 * its player holds; ship->tractor_beam is the projector whose beam is on, if any does
 * reach. The beam comes back by itself when it can, for as long as the target is held. */

#define BC_TRACTOR_REACH      500.0f  /* per unit of the projector's full charge */
#define BC_TRACTOR_START      0.05f   /* of the main battery, to put a beam on */
#define BC_TRACTOR_KEEP       0.01f   /* of the main battery, to keep it on */
#define BC_TRACTOR_TOW_SPEED  3.0f    /* most a target is drawn in, units a second */
#define BC_TRACTOR_TOW_POINT  10.0f   /* where to: this far out from the projector */

/* The object ID of the ship's tractor beam system, or -1 if it has none. */
i32 bc_tractor_system_id(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* Hold a ship. aim is the point aimed at, in the target's own frame. Returns false,
 * and changes nothing, if the system does not work. */
bool bc_tractor_hold(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     i32 target_id, bc_vec3_t aim);

/* Let go. */
void bc_tractor_release(bc_ship_state_t *ship);

/* Do the sensors work at all: on, powered and not too damaged? */
bool bc_ship_sees(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* Do they show this target, as the original's sensors decide it for a ship that no
 * player of that game flies? Never a fully cloaked one. Above 120 percent power
 * everything outside a nebula; else what is within the ship's base range, scaled by
 * the power and the sensors' condition. With no range in the data, everything.
 * in_nebula: either ship is in one. A target in a nebula is seen only within the part
 * of that range the nebula leaves (nebula_sensors, 1 for a target outside any), and
 * power above 100 percent adds nothing to it. An observer inside, its target outside,
 * sees as far as ever. Both measured on map 5.
 *
 * Not for refusing what a player's own game has decided: that also goes on showing
 * whatever it has once identified, at any distance. Probes are not looked at. */
/* How far the sensors reach now; 0 if they do not work. */
f32 bc_ship_sensor_range(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

bool bc_ship_sees_target(const bc_ship_state_t *observer, const bc_ship_class_t *cls,
                         const bc_ship_state_t *target, bool in_nebula, f32 nebula_sensors);

/* Is the system there, on, and not too damaged? One that is not lets go for good. */
bool bc_tractor_works(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* Does a line from one point to another meet some other ship than the target? */
typedef bool (*bc_tractor_blocked_fn)(bc_vec3_t from, bc_vec3_t to, void *user_data);

/* Choose the projector that holds the target now, the last one first, and pull with it
 * for dt seconds. blocked may be NULL. Returns whether a beam is on. */
bool bc_tractor_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     bc_ship_state_t *target, const bc_ship_class_t *target_cls,
                     f32 dt, bc_tractor_blocked_fn blocked, void *user_data);

#endif /* OPENBC_TRACTOR_H */
