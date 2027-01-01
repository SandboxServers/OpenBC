#ifndef OPENBC_BOT_SHIP_H
#define OPENBC_BOT_SHIP_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/world.h"

/* A bot's own ship: flying it, and the messages a stock client sends for it. */

typedef enum {
    BOT_IDLE,      /* stay put; still gets pushed when rammed */
    BOT_CIRCLE,    /* fly a circle around where it was told to */
    BOT_RAM,       /* chase a target and hit it */
    BOT_COME,      /* fly up to a target and stop beside it */
    BOT_ATTACK     /* keep a target ahead at firing range, and clear of all ships */
} bot_behavior_t;

/* What piloting and collisions need to know about another ship. */
typedef struct {
    bc_vec3_t pos, vel;
    f32       radius;             /* of the sphere it is met as */
    f32       size;               /* the game's radius for the ship */
    f32       mass;
    const bc_ship_class_t *cls;   /* NULL if not known: it is met as a sphere */
    bc_vec3_t fwd, up;            /* only needed with a class */
} bot_obstacle_t;

/* What a bot may fire */
#define BOT_PHASERS   1
#define BOT_TORPEDOES 2
#define BOT_PULSES    4

/* A ship to shoot at */
typedef struct {
    i32       object_id;
    const bc_ship_class_t *cls;
    bc_vec3_t pos, vel, fwd, up;
    bool      cloaked;
} bot_target_t;

#define BOT_MAX_READY 8

/* A torpedo tube as its owner keeps it: what is in it, and a reload time for each
 * place that was emptied (below 0: not reloading). */
typedef struct {
    int ready;
    f32 reload[BOT_MAX_READY];
    f32 fired;                    /* when, by weapon_time */
} bot_tube_t;

/* Takes a message the bot wants sent. */
typedef void (*bot_emit_fn)(void *ctx, const u8 *msg, int len);

typedef struct {
    const bc_ship_class_t *cls;
    bc_ship_state_t st;           /* object id, position, direction, speed */
    bc_vec3_t push;               /* extra velocity from being hit */
    bc_vec3_t apart;              /* and from easing out of a ship it overlaps */
    bc_vec3_t spin;               /* and the turn a hit off its middle gave, rad/s */
    bc_vec3_t home;               /* centre of the circle */
    bool dodging, dodge_ahead;    /* too near a ship; it is in front */
    bc_vec3_t dodge;              /* the way clear of it */
    bool held, held_turn;         /* a station's hull lies ahead: no faster than it can */
    f32 held_speed;               /* stop short of it, */
    bc_vec3_t held_way;           /* and past it this way */
    const bc_world_t *world;      /* whose planets and suns the helm flies round; or NULL */
    bool near_known;              /* the place on a station's hull last found, */
    bc_vec3_t near_point, near_from, near_station;     /* from where, and of which */
    bc_vec3_t sent_abs;           /* last absolute position sent */
    bot_behavior_t behavior;
    int weapons;                  /* BOT_PHASERS | BOT_TORPEDOES | BOT_PULSES */
    f32 phaser_range, torpedo_range;    /* opens fire within these */
    int volley;                   /* tubes to have ready before the first; 0 = any */
    bool in_volley;
    bool pilot_gate;              /* torpedoes only where the game's own pilot fires */
    int aim_sub;                  /* subsystem of the target aimed at, -1 = its hull */
    bool cloak_on;                /* the cloak is switched on */
    f32 pulse_speed;              /* of this ship's bolts, 0 = no cannons */
    f32 pulse_lifetime;           /* of them, 0 = the script names none */
    f32 weapon_due;               /* seconds gathered towards a weapon update */
    f32 weapon_time;              /* of the last one, since the ship appeared */
    f32 pulse_fired[BC_MAX_SUBSYSTEMS];  /* when each cannon fired last */
    int pulse_last;               /* the cannon that did, counting cannons; -1 */
    const bc_projectile_def_t *torpedo;   /* what the tubes hold, or NULL */
    const bc_projectile_def_t *kinds[BC_MAX_AMMO_TYPES];  /* by ammunition slot */
    bool holding;                 /* phasers are being held on their target */
    f32 dry_sec;                 /* how long nothing has fired with the trigger down */
    f32 trigger_sec;             /* and how long that may be before it is let go */
    bot_tube_t tube[BC_MAX_TORPEDO_TUBES];
    int store[BC_MAX_AMMO_TYPES]; /* left of each kind, in tubes too; -1: no end */
    f32 torpedo_fired;            /* when a tube fired last */
    int tube_last;                /* which, counting tubes; -1 */
    int torpedoes_fired, phasers_held;    /* since the ship appeared */
} bot_ship_t;

void bot_ship_init(bot_ship_t *s, const bc_ship_class_t *cls, int class_index,
                   i32 object_id, u8 slot, u8 team, bc_vec3_t pos);

/* Tells the server that all power sliders stand at so many percent, 0-125. */
int bot_build_power(bot_ship_t *s, f32 game_time, int percent, u8 *buf,
                    int size);

/* The region a new ship goes into on this map: as the map's data names it, which is how the
 * clients know it. A mod has maps of its own and counts them its own way. Without data the
 * original's name for that number. */
const char *bot_region(const bc_world_t *map, int number);

/* 0x03 message creating the ship in that region ("Multi1"). */
int bot_build_spawn(const bot_ship_t *s, const char *name, const char *system,
                    u8 *buf, int size);

/* 0x1C message for the ship's movement. `full` sends the absolute position,
 * otherwise the offset from the last absolute one. */
int bot_build_update(bot_ship_t *s, f32 game_time, bool full, u8 *buf, int size);

/* The share of the class's speed, acceleration and turning the engines give. */
f32 bot_ship_engines(const bot_ship_t *s);

/* Fly for dt seconds. target may be NULL. */
void bot_ship_fly(bot_ship_t *s, const bot_obstacle_t *target, f32 dt);

/* What bot_ship_fly does once it knows where to: turn to `aim`, take up `wanted`
 * speed and move, clear of ships if it is dodging one. */
void bot_ship_steer(bot_ship_t *s, bc_vec3_t aim, f32 wanted, bool turn, f32 dt);
/* A dead ship's way while it burns: no engines and no helm, on as it went, but for
 * what bot_ship_bump gives it. */
void bot_ship_drift(bot_ship_t *s, f32 dt);

/* Before that: is a ship too near for one that attacks, and where to turn. */
void bot_ship_look_out(bot_ship_t *s, const bot_obstacle_t *others, int count);

/* What a player says in the chat: "ram", or "Bot2 ram" for one bot only, or
 * "Bot2 attack Ann". False if it is no order for the bot of this name. */
bool bot_parse_order(const char *text, const char *own_name, bot_behavior_t *behavior,
                     char whom[34]);
bool bot_parse_behavior(const char *word, bot_behavior_t *out);

/* "all" (phasers and torpedoes), "full" (pulses too), "phasers", "torpedoes" or "none". */
bool bot_parse_weapons(const char *word, int *out);
bool bot_same_word(const char *a, const char *b);      /* but for upper and lower case */

/* What another ship's cloak bit means for the bot's weapons and eyes. The bit comes
 * on as the cloak starts; the ship counts as cloaked only once that has run. */
typedef struct {
    i32  id;
    int  bit;
    u32  since_ms;      /* 0: already cloaked when first told of */
} bot_cloak_t;

void bot_cloak_told(bot_cloak_t *c, i32 id, int bit, u32 now_ms);
bool bot_fully_cloaked(const bot_cloak_t *c, u32 now_ms, f32 cloak_time);

/* A collision as the ship that reports it sees it. */
typedef struct {
    f32       force;
    bc_vec3_t toward;             /* unit direction to where they meet */
    f32       reach;              /* and how far that is from the middle of the ship */
} bot_impact_t;

/* Push a ship that meets another, as the game does. Returns true while the two
 * overlap and describes the push in *hit. On a new contact it is the difference
 * of their velocities, by the other's share of the mass. While they stay in
 * contact, which *touching keeps from call to call, it is a slight push apart
 * that grows with dt, by the time gone by, so that a slowed bot gets out as fast as any
 * other; the force told is that of one of a stock client's frames at most. Ships whose
 * hulls have been surveyed meet as those. */
bool bot_ship_bump(bot_ship_t *s, const bot_obstacle_t *other, bool *touching,
                   f32 dt, bot_impact_t *hit);

/* Fire at a target, or at nothing if it is NULL, for dt seconds. The bot keeps
 * its own count of charge and loaded tubes, as a client does, and sends what a
 * stock client sends: StartFiring twice when it takes hold of a target,
 * StopFiring when its banks are spent or it lets go, and a message for each
 * torpedo. */
void bot_ship_fire(bot_ship_t *s, const bot_target_t *target, f32 dt,
                   bot_emit_fn emit, void *ctx);

/* The next kind of torpedo after the loaded one that the ship has any of, as the
 * player's button picks it; -1 if there is no other. */
int bot_ship_next_kind(const bot_ship_t *s);

/* Loads another kind: every tube is emptied and each place reloads anew. */
void bot_ship_load_kind(bot_ship_t *s, int kind);

/* Are enough tubes loaded to start a volley? */
bool bot_ship_volley_ready(const bot_ship_t *s);

/* How far a ship's hull reaches, about, for telling when two touch. */
f32 bot_hull_reach(const bc_ship_class_t *cls);

/* Whether a ship of this reach may appear at a place: within no station and too close to
 * no ship. bot_start_clear() leaves such a place as it is. */
bool bot_start_free(bc_vec3_t place, f32 reach, const bot_obstacle_t *others, int count);

/* Where a ship of this reach is to appear when it was to appear at start: there, unless
 * that is within a station's hull or too close to it, or too close to another ship. From
 * a station it goes straight outward, to where it is clear of the hull; from ships, to
 * the nearest place around that none is at. Where every place looked at is taken, the
 * one with the most room of them. */
bc_vec3_t bot_start_clear(bc_vec3_t start, f32 reach, const bot_obstacle_t *others,
                          int count);

/* How a ship of this class tells its health, as rc_layout() of world_view.h has it for the
 * stock ships: a letter for each system and how many parts it has. False if it does not fit. */
bool bot_health_layout(const bc_ship_class_t *cls, char *out, size_t size);

/* 0x15 message reporting that this ship was hit. A stock client reports only
 * its own ship and gives the other one as 0, even when it rammed a player.
 * points is 1, or 2 for a hull that touches in two places. */
int bot_build_collision(const bot_ship_t *s, const bot_impact_t *hit, int points,
                        u8 *buf, int size);

#endif /* OPENBC_BOT_SHIP_H */
