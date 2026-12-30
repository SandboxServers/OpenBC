#ifndef OPENBC_WORLD_H
#define OPENBC_WORLD_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"

/* What a map has besides ships: planets, suns, asteroids and nebulae. Every client
 * makes them for itself and only the server lets them hurt ships, so nothing about
 * them is ever sent. They come from data/.../maps, written by tools/scrape_maps.py. */

#define BC_MAX_BODIES           128
#define BC_MAX_NEBULAE          16
#define BC_MAX_NEBULA_SPHERES   16
#define BC_MAP_NAME             64      /* with its end; a longer one is refused */

typedef enum { BC_BODY_PLANET, BC_BODY_SUN, BC_BODY_ASTEROID } bc_body_kind_t;

typedef struct {
    bc_body_kind_t kind;
    char      name[32];
    bc_vec3_t pos;
    f32       radius;           /* of its surface; an asteroid's on average */
    f32       extent;           /* the size the game goes by; a sun's has its glow */
    f32       atmosphere;       /* how far that reaches above the surface */
    f32       shield_damage;    /* a second, at the bottom of the atmosphere */
    f32       hull_damage;
} bc_body_t;

typedef struct {
    int       sphere_count;
    bc_vec3_t centre[BC_MAX_NEBULA_SPHERES];
    f32       radius[BC_MAX_NEBULA_SPHERES];
    f32       shield_damage;    /* a second */
    f32       hull_damage;
    f32       sensors;          /* what a way through it counts to sensors: 1 is as it is */
} bc_nebula_t;

typedef struct {
    char        name[BC_MAP_NAME];      /* of the region, as the clients know it */
    bc_body_t   bodies[BC_MAX_BODIES];
    int         body_count;
    bc_nebula_t nebulae[BC_MAX_NEBULAE];
    int         nebula_count;
} bc_world_t;

/* Load the map with this number. Without data for it the map has nothing in it, and
 * this says false. So it does if the data is damaged or more than fits, and then
 * *damaged is set. */
bool bc_world_load(bc_world_t *world, const char *data_dir, int system, bool *damaged);

/* The planet or sun a ship touches, or NULL. That is the end of the ship. */
const bc_body_t *bc_world_touched(const bc_world_t *world, const bc_ship_state_t *ship,
                                  const bc_ship_class_t *cls);

/* What the shields and the hull of a ship lose in a second to the atmospheres and
 * nebulae it is in, for each of them in turn: call with source 0, 1, ... up to
 * bc_world_sources(). False if this one does nothing. An atmosphere does more the
 * deeper and faster the ship is, and nothing to one that hardly moves. */
int  bc_world_sources(const bc_world_t *world);
bool bc_world_burn(const bc_world_t *world, int source, const bc_ship_state_t *ship,
                   const bc_ship_class_t *cls, f32 *shields, f32 *hull);

/* Does a ship of this radius at pos reach into a nebula? */
bool bc_world_in_nebula(const bc_world_t *world, bc_vec3_t pos, f32 radius);

/* How far one point is from another to sensors: the true distance, and for each nebula
 * (sensors - 1) times what it counts of the way. It can be more or less than the true
 * one, and below zero; a sensor range is held against it. */
f32 bc_world_seen_distance(const bc_world_t *world, bc_vec3_t from, bc_vec3_t to);

/* Is a planet or a sun in the way of a phaser? A bank does not fire then. */
bool bc_world_hides(const bc_world_t *world, bc_vec3_t from, bc_vec3_t to);

/* The first body that stops a shot between two points, or NULL. With rocks_only only
 * asteroids count: a phaser that fires at all is not stopped by a planet. */
const bc_body_t *bc_world_stops(const bc_world_t *world, bc_vec3_t from, bc_vec3_t to,
                                bool rocks_only, bc_vec3_t *point);

/* Would the game put a ship of this size here? */
bool bc_world_is_free(const bc_world_t *world, bc_vec3_t pos, f32 radius);

#endif /* OPENBC_WORLD_H */
