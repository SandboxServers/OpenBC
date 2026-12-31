#ifndef OPENBC_HULL_H
#define OPENBC_HULL_H

#include "openbc/types.h"
#include "openbc/ship_data.h"

/* Where a shot meets a ship. Points are in the ship's own frame (+X right, +Y forward,
 * +Z up). Only for classes whose hull shape is in the data (cls->hull.known). */

/* The outcome of a hull trace. BC_HULL_MISS is 0 so a plain truth test still reads as
 * "did it hit", with a coarse hit counting as a hit. */
typedef enum {
    BC_HULL_MISS = 0,   /* the line does not meet the hull */
    BC_HULL_HIT,        /* it meets the hull; *point is where */
    BC_HULL_COARSE,     /* a very fine grid spent the step budget before the hull was
                         * found; *point is placed where the line enters the hull's box,
                         * so the shot lands coarsely rather than being lost */
} bc_hull_hit_t;

/* The first point of the hull on the way from one point to another. *point is set unless
 * the result is BC_HULL_MISS. */
bc_hull_hit_t bc_hull_trace(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to,
                            bc_vec3_t *point);

/* Is this a box something can be made of: of some size, and no more than that? */
bool bc_hull_box_ok(bc_vec3_t low, bc_vec3_t high);

/* Make the solid of a ship's hull, which collisions are judged by. */
void bc_hull_build_solid(bc_hull_shape_t *h);

/* Do two hulls meet? Each ship's place and attitude are given, and where they meet, about,
 * comes back in the frame both are given in. point may be NULL. */
typedef struct {
    const bc_ship_class_t *cls;
    bc_vec3_t pos, fwd, up;
} bc_hull_pose_t;
bool bc_hulls_touch(const bc_hull_pose_t *a, const bc_hull_pose_t *b, bc_vec3_t *point);

/* The place on a ship's hull nearest to a point, and how far off it is. Only for a
 * class whose hull shape is in the data. */
f32 bc_hull_nearest(const bc_hull_pose_t *ship, bc_vec3_t from, bc_vec3_t *point);

/* Set the damage_point of every system. One that lies outside the hull is hurt where
 * the way from it to the middle of the ship first meets the hull. Where the survey is
 * too coarse to tell, it stays at its position. */
void bc_hull_place_systems(bc_ship_class_t *cls);

/* The shields are a bubble around the ship: an ellipsoid the shape of the hull's box.
 * Which facing does a shot meet first, coming in or, from within, going out? -1 if it
 * does not get there. point may be NULL. */
int bc_shield_trace(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to,
                    bc_vec3_t *point);

/* The facing on the side of the ship a direction points to. */
int bc_shield_side(bc_vec3_t local);

/* Is a point within the shield bubble? */
bool bc_shield_encloses(const bc_ship_class_t *cls, bc_vec3_t point);

#endif /* OPENBC_HULL_H */
