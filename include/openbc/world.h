#ifndef OPENBC_WORLD_H
#define OPENBC_WORLD_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"

/* What a map has besides ships: planets, suns, asteroids and nebulae. Every client
 * makes them for itself and only the server lets them hurt ships, so nothing about
 * them is ever sent. They come from data/.../maps, written by tools/scrape_maps.py. */

#define BC_MAX_BODIES           512     /* every map and system at once: 336 */
#define BC_MAX_NEBULAE          16
#define BC_MAX_NEBULA_SPHERES   16
#define BC_MAP_NAME             64      /* with its end; a longer one is refused */
#define BC_MAX_PLACES           128     /* all nine maps have twelve, the systems 75 more */
#define BC_MAX_ELSEWHERE        16      /* regions of other maps, kept by name */
#define BC_MAX_MAP_SHIPS        64      /* as BC_MORE_SHIPS, which has their slots */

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
    u8        place;            /* which of the map's places it is in, see bc_world_t */
} bc_body_t;

typedef struct {
    u8        place;
    int       sphere_count;
    bc_vec3_t centre[BC_MAX_NEBULA_SPHERES];
    f32       radius[BC_MAX_NEBULA_SPHERES];
    f32       shield_damage;    /* a second */
    f32       hull_damage;
    f32       sensors;          /* what a way through it counts to sensors: 1 is as it is */
} bc_nebula_t;

typedef enum { BC_FIRES_NEVER, BC_FIRES_WHEN_SHOT_AT, BC_FIRES_ON_SIGHT } bc_fires_t;

/* A ship or station that belongs to no player and that the map has from the start. Unlike
 * the bodies it is the server's: every client is told of it (server_ships.h). */
typedef struct {
    char       name[32];
    u16        species;
    u8         place;
    bc_vec3_t  pos, fwd, up;
    f32        hull;            /* what it starts with, 1 is whole */
    u8         team;            /* 0, 1 or BC_NO_TEAM */
    bc_fires_t fires;           /* on ships that are not of its team, with its phasers */
    f32        fires_after;     /* seconds until it does */
    f32        fires_within;    /* only on ships this near; 0 is at any distance */
    bool       new_round;       /* whole again with each round; else it stays as it is */
    bool       ends_round;      /* the round ends when it has burned out */
    bool       scores;          /* hurting and killing it gives points */
} bc_map_ship_t;

#define BC_NO_TEAM 0xFF

/* A map is one place, or several that ships warp between (Albirea, Poseidon): what is in
 * one is nothing to a ship in another. All are loaded together, each body and nebula with
 * the number of its place, and a ship says where it is in bc_ship_state_t.place. 0 is the
 * place the players start in. */
typedef struct {
    char        name[BC_MAP_NAME];      /* of the region, as the clients know it */
    char        places[BC_MAX_PLACES][BC_MAP_NAME]; /* the regions' names, [0] = name */
    int         place_count;
    /* Regions ships have warped to that are not of this map: a game's Set Course menu
     * keeps the maps of earlier rounds. Their places are numbered from BC_MAX_PLACES and
     * have nothing in them. */
    char        elsewhere[BC_MAX_ELSEWHERE][BC_MAP_NAME];
    int         elsewhere_count;
    bc_body_t   bodies[BC_MAX_BODIES];
    int         body_count;
    bc_nebula_t nebulae[BC_MAX_NEBULAE];
    int         nebula_count;
    bc_map_ship_t ships[BC_MAX_MAP_SHIPS];
    int         ship_count;
    char        unfit[160];     /* of the map last asked for: see bc_world_load() */
} bc_world_t;

/* Load the map with this number. Without data for it the map has nothing in it, and
 * this says false. So it does if the data is damaged or more than fits, and then
 * *damaged is set; and if the data says that the map is not fit for several players, and
 * then world->unfit has the reason and is "" otherwise. */
bool bc_world_load(bc_world_t *world, const char *data_dir, int system, bool *damaged);

/* The same, beside what the world holds already: its places come after the others, so
 * that ships can warp between the maps. If the data is damaged or more than fits, the
 * world is left empty. */
bool bc_world_add(bc_world_t *world, const char *data_dir, int system, bool *damaged);

/* The system number that stands for all the single-player systems together: the game
 * has none with it, and our file in a player's game loads them on it. */
#define BC_SINGLE_SYSTEMS 0
/* For bc_world_add too: the systems whose stations are the server's (maps/stations-*). */
#define BC_STATION_SYSTEMS (-1)

/* Their names, as the game's folders under Systems/ have them; NULL ends the list. The
 * file in the player's game loads the same ones (client_fix.c). */
extern const char *const bc_single_systems[];
extern const char *const bc_station_systems[];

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

/* The number of the place a region of this name is, or -1. */
int bc_world_place(const bc_world_t *world, const char *name, int len);

/* The place a ship warping to this region goes to: one of the map's, else one of its
 * own for the name, so that two who go there meet. -1 without a map or a name. */
int bc_world_visit(bc_world_t *world, const char *name, int len);

/* The region's name of a place, "" for one that has none. */
const char *bc_world_place_name(const bc_world_t *world, u8 place);

/* Does a ship of this radius at pos in this place reach into a nebula? */
bool bc_world_in_nebula(const bc_world_t *world, u8 place, bc_vec3_t pos, f32 radius);

/* How far one point is from another to sensors: the true distance, and for each nebula
 * (sensors - 1) times what it counts of the way. It can be more or less than the true
 * one, and below zero; a sensor range is held against it. */
f32 bc_world_seen_distance(const bc_world_t *world, u8 place, bc_vec3_t from,
                           bc_vec3_t to);

/* Is a planet or a sun in the way of a phaser? A bank does not fire then. */
bool bc_world_hides(const bc_world_t *world, u8 place, bc_vec3_t from, bc_vec3_t to);

/* The first body that stops a shot between two points, or NULL. With rocks_only only
 * asteroids count: a phaser that fires at all is not stopped by a planet. */
const bc_body_t *bc_world_stops(const bc_world_t *world, u8 place, bc_vec3_t from,
                                bc_vec3_t to, bool rocks_only, bc_vec3_t *point);

/* Would the game put a new ship of this size here, in the place players start in? */
bool bc_world_is_free(const bc_world_t *world, u8 place, bc_vec3_t pos, f32 radius);

#endif /* OPENBC_WORLD_H */
