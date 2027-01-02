#ifndef OPENBC_TORPEDO_TRACKER_H
#define OPENBC_TORPEDO_TRACKER_H

#include "openbc/types.h"
#include "openbc/ship_data.h"

#define BC_MAX_TORPEDOES 512      /* pulses count; a mod's ship may have 52 cannons */

/* How long a torpedo flies when the data does not say: the game's default. */
#define BC_TORPEDO_LIFETIME_SEC 60.0f

/* A guided torpedo fired by another player turns harder and is guided for
 * longer than its data says. To a dedicated server every torpedo is one. */
#define BC_TORPEDO_TURN_FACTOR     1.5f
#define BC_TORPEDO_GUIDANCE_FACTOR 1.25f

/* One that is guided for less than this many seconds, as many of a mod's are, is
 * steered in steps this long, whatever the length of a tick: the original steers once a
 * picture, on a host that draws nothing 64 times a second. In a whole tick such a one
 * would turn all the way at once and come in from another side. */
#define BC_TORPEDO_BRIEF_GUIDANCE  1.0f
#define BC_TORPEDO_FINE_STEP       (1.0f / 64.0f)

typedef struct {
    bool      active;
    int       shooter_slot;
    u8        net_type;         /* what kind of projectile, as clients number them */
    bool      pulse;            /* a pulse cannon's bolt, not a tube's torpedo */
    /* Who fired it and where, as they were then: a player who joins is told this,
     * whatever has become of the shooter. No system: nobody can be told of it. */
    i32       shooter_ship;
    u8        shooter_number, system_len;
    u8        system[32];
    i32       target_id;        /* -1 = nothing to steer at */
    bc_vec3_t aim;              /* point aimed at, in the target's own frame */
    bc_vec3_t last_seen;        /* where that point was before it cloaked */
    bc_vec3_t pos;
    bc_vec3_t from;             /* where the last step began */
    bc_vec3_t dir;              /* unit direction */
    f32       speed;
    f32       damage;
    f32       damage_radius;
    f32       lifetime;         /* seconds left */
    f32       guidance;         /* seconds of guidance, and those left */
    f32       guidance_left;
    f32       max_turn;         /* rad/s with all its guidance left */
    bool      brief;            /* steered in fine steps */
    f32       owed;             /* and the time since the last of them */
    u64       trace;            /* telemetry: what fired it */
    u32       shot;             /* and its number, never used again */
    u32       shooter_instance; /* the ship that fired it, whatever the seat has now */
    u8        place;            /* the place it flies in: its shooter's at launch */
} bc_torpedo_t;

/* What a torpedo is steered by. */
typedef struct {
    bc_vec3_t point;            /* the point aimed at, in world space */
    bc_vec3_t vel;              /* the ship's velocity */
    bc_vec3_t accel;            /* and acceleration */
    bool      cloaked;
    u8        place;            /* one in another than the torpedo's is not there for it */
} bc_torpedo_target_t;

/* Look up the aim point of a ship. False if the ship is gone. */
typedef bool (*bc_torpedo_target_fn)(i32 target_id, bc_vec3_t aim,
                                      bc_torpedo_target_t *out,
                                      void *user_data);

/* Does a torpedo of this player, flying in this place, meet a ship between from and
 * to? If so, give the ship and the point. Never the ship that fired it (shooter_ship,
 * its number; -1 unknown): the player may have left it behind. */
typedef bool (*bc_torpedo_meet_fn)(int shooter_slot, i32 shooter_ship, u8 place,
                                    bc_vec3_t from, bc_vec3_t to, i32 *out_id,
                                    bc_vec3_t *out_point, void *user_data);

/* Called when a torpedo hits a ship. Returns the damage it flies on with: what got
 * through the shields and has yet to reach the hull, or 0 if it is used up. */
typedef f32 (*bc_torpedo_hit_fn)(const bc_torpedo_t *torpedo, i32 ship_id,
                                   bc_vec3_t point, void *user_data);

typedef struct {
    bc_torpedo_t torpedoes[BC_MAX_TORPEDOES];
    int count;
} bc_torpedo_mgr_t;

/* Initialize torpedo manager (all slots inactive) */
void bc_torpedo_mgr_init(bc_torpedo_mgr_t *mgr);

/* Spawn a torpedo as the server sees one that a player fired: with the stock
 * factors above for a guided one, and otherwise pointed at where the target will
 * be. dir is a unit vector. target is NULL if there is none.
 * Returns slot index, or -1 if full. */
/* Is this kind guided so briefly that it is steered in fine steps? None of the game's
 * own is. */
bool bc_torpedo_is_brief(const bc_projectile_def_t *kind);

/* Whether one more would fly: bc_torpedo_spawn() gives -1 if not. */
bool bc_torpedo_has_room(const bc_torpedo_mgr_t *mgr);

int bc_torpedo_spawn(bc_torpedo_mgr_t *mgr, const bc_projectile_def_t *kind,
                      int shooter_slot, i32 target_id, bc_vec3_t aim,
                      const bc_torpedo_target_t *target,
                      bc_vec3_t pos, bc_vec3_t dir, f32 speed);

/* Fly all torpedoes for dt seconds. A torpedo keeps its speed. While it is
 * guided it turns toward where its aim point will be, more slowly the less
 * guidance it has left, or to where that point was last seen if the ship has
 * cloaked. It hits whatever ship it meets on the way, and lasts for as long as
 * on_hit leaves it damage to carry, its blast shrinking with it. */
void bc_torpedo_tick(bc_torpedo_mgr_t *mgr, f32 dt,
                      bc_torpedo_target_fn get_target,
                      bc_torpedo_meet_fn meet,
                      bc_torpedo_hit_fn on_hit,
                      void *user_data);

#endif /* OPENBC_TORPEDO_TRACKER_H */
