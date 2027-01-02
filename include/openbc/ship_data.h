#ifndef OPENBC_SHIP_DATA_H
#define OPENBC_SHIP_DATA_H

#include "openbc/types.h"

/* Maximum limits. Ships and projectiles are as many as the data holds; their numbers
 * go over the wire in one byte. The rest is room in every ship, with some to spare
 * over the largest seen in mods: 107 systems, 52 of them in one group, 12 engines. */
#define BC_MAX_SHIPS         255
#define BC_MAX_PROJECTILES   255
#define BC_MAX_SUBSYSTEMS    128
#define BC_MAX_SHIELD_FACINGS  6
#define BC_MAX_AMMO_TYPES      4

/* Serialization list formats (for flag 0x20 health round-robin) */
#define BC_SS_FORMAT_BASE     0   /* Hull, Bridge: [cond:u8][children...] */
#define BC_SS_FORMAT_POWERED  1   /* Sensors, Engines, etc.: Base + [bit][power_pct:u8] */
#define BC_SS_FORMAT_POWER    2   /* Reactor only: Base + [main_batt:u8][backup_batt:u8] */
#define BC_SS_FORMAT_SHIELD   3   /* Shield Generator: Base + [bit][power_pct:u8] + 6 facing bytes */
#define BC_SS_MAX_CHILDREN   64   /* Max children per top-level system */
#define BC_MAX_ENGINE_PARTS  16   /* Stock ships have up to 5 pods and nacelles */
#define BC_SS_MAX_ENTRIES    32   /* Max top-level systems (stock ships have 9-13) */

typedef struct { f32 x, y, z; } bc_vec3_t;

typedef struct {
    char    name[64];
    char    type[32];       /* "hull", "phaser", "torpedo_tube", "shield", etc. */
    bc_vec3_t position;
    bc_vec3_t damage_point; /* where shots hurt it, and leave it: position, or the
                             * hull near it if that lies outside */
    bool    damage_point_known;     /* from the data, not worked out */
    f32     radius;
    f32     max_condition;
    f32     disabled_pct;
    bool    is_critical;
    bool    is_targetable;
    f32     repair_complexity;

    /* Weapon-specific (zero if N/A) */
    f32     max_damage;
    f32     max_charge;
    f32     min_firing_charge;
    f32     recharge_rate;
    f32     discharge_rate;         /* of cannons; every phaser discharges 1 a second */
    f32     max_damage_distance;
    f32     damage_radius_factor;   /* size of a phaser's hit; other weapons have
                                     * their projectile's */
    u8      weapon_id;
    char    projectile[32]; /* what a pulse weapon fires, by script name */
    f32     cooldown_time;  /* seconds between a pulse weapon's shots */

    /* Phaser/pulse orientation */
    bc_vec3_t forward;
    bc_vec3_t up;
    f32     arc_width[2];   /* min, max angles */
    f32     arc_height[2];
    f32     length;         /* a bank is an arc with these half-axes; 0 = the */
    f32     width;          /* data does not say, so it is taken as a point */
    bc_vec3_t arc_centre;   /* what the arc lies around; position is its middle */

    /* Torpedo tube */
    f32     reload_delay;
    i32     max_ready;
    f32     immediate_delay;
    bc_vec3_t direction;
    bc_vec3_t right;        /* its arc's sideways axis; zero = the data names none */

    /* Tractor beam */
    f32     normal_power;

    /* Cloak */
    f32     cloak_strength;

    /* Repair */
    f32     max_repair_points;
    i32     num_repair_teams;

    /* Parent container index into subsystem_hp[] (-1 = no parent) */
    int     parent_idx;
} bc_subsystem_def_t;

/* Serialization list entry: one top-level subsystem in the flag 0x20 round-robin.
 * Each entry has a format, an hp_index into subsystem_hp[],
 * and optionally children that are serialized recursively. */
/* Power draw modes for powered subsystems */
#define BC_POWER_MODE_MAIN_FIRST   0  /* Draw from main conduit, fallback to backup */
#define BC_POWER_MODE_BACKUP_FIRST 1  /* Tractors: both batteries, the main one first */
#define BC_POWER_MODE_BACKUP_ONLY  2  /* Cloaks: the backup battery alone */

typedef struct {
    u8  format;                               /* BC_SS_FORMAT_* */
    int hp_index;                             /* index into subsystem_hp[] */
    f32 max_condition;                        /* max HP for this entry */
    int child_count;
    int child_hp_index[BC_SS_MAX_CHILDREN];   /* children's indices into subsystem_hp[] */
    f32 child_max_condition[BC_SS_MAX_CHILDREN];
    f32 normal_power;                         /* power draw units/sec at 100% */
    u8  power_mode;                           /* BC_POWER_MODE_* (0=main-first default) */
    u8  part;                                 /* object ID minus the ship's; 0 = not known */
    u8  child_part[BC_SS_MAX_CHILDREN];
    char weapons[16];                         /* what a group without weapons is for, else "" */
} bc_ss_entry_t;

/* Complete serialization list for a ship class. Determines wire format order
 * for flag 0x20 health round-robin. */
typedef struct {
    bc_ss_entry_t entries[BC_SS_MAX_ENTRIES];
    int count;                                /* number of top-level entries */
    int total_hp_slots;                       /* subsystem_count + container slots */
    int reactor_entry_idx;                    /* which entry is the reactor (-1 if none) */
} bc_ss_list_t;

#define BC_DEFAULT_COOLDOWN 0.3f   /* the game's, for a cannon that names none */

#define BC_PULSE_DAMAGE 0.5f    /* a pulse does half its script's damage in a game */

/* The hull's box in the ship's own frame, and a grid over it: which cells the hull
 * passes through, one bit each, going right, then forward, then up. */
#define BC_HULL_MAX_CELLS (96 * 160 * 192)
#define BC_SOLID_MAX_CELLS (1 << 18)
#define BC_HULL_MAX_POINTS (1 << 17)
struct bc_hull_model;
/* How the hull lies at a point, worked out when a shot first asks and kept. state: 0 not
 * asked yet, 1 the direction stands, 2 too few points around to tell. */
typedef struct { i16 way[3]; i16 state; } bc_hull_lie_t;
typedef struct {
    bool      known;
    bc_vec3_t low, high;
    int       cells[3];
    u8        filled[BC_HULL_MAX_CELLS / 8];
    /* A point of the hull in each filled cell, in their order: how far along the cell
     * it is, four bits each across, forward and up. points_before counts those in the
     * cells before each 64. None if points is 0. */
    int       points;
    u16       point[BC_HULL_MAX_POINTS];
    bc_hull_lie_t *lies;            /* one a point; NULL: worked out every time */
    u32       points_before[BC_HULL_MAX_CELLS / 64 + 1];
    /* The box the shield bubble is made from, the collision model's on the original:
     * measured apart, as parts too thin for the survey of the hull reach past it */
    bool      has_shield_box;
    bc_vec3_t shield_low, shield_high;
    /* The hull as the original collides with it: cubes, filled where the hull passes
     * and inside it (bc_hull_build_solid) */
    bc_vec3_t solid_low;
    int       solid_cells[3];
    f32       solid_cube;           /* the side of one */
    u8        solid[BC_SOLID_MAX_CELLS / 8];
    /* The hull as its model has it, which shots meet instead of the grid (hull_model.h).
     * Only a modded ship's; NULL if there is none. The registry gives it back. */
    struct bc_hull_model *model;
} bc_hull_shape_t;

typedef struct {
    char    name[32];
    u16     species_id;
    u16     data_checksum;     /* what a stock client sends of these figures; 0: unknown */
    bool    server_only;       /* no player may choose it: the server flies it */
    bool    off_menu;          /* the original's ship menu does not list it */
    char    faction[32];
    bool    species_known;     /* the data says what the next two are; only scripts ask */
    bool    stationary;        /* a station, as the ship's own hardpoint file has it */
    i32     species;           /* the hardpoint file's number, another than species_id */
    char    attack_script[32]; /* what it attacks with when the computer flies it, as that file names it */
    f32     hull_hp;
    f32     mass;
    bool    blast_known;       /* the data says what it ends in: a mod with a rule of its own */
    f32     blast_damage;
    f32     blast_reach;
    f32     rotational_inertia;
    f32     sensor_range;      /* the hardpoints' BaseSensorRange; 0 if not known */
    f32     max_speed;
    f32     max_accel;
    f32     max_angular_accel;
    f32     max_angular_velocity;
    f32     shield_hp[BC_MAX_SHIELD_FACINGS];
    f32     shield_recharge[BC_MAX_SHIELD_FACINGS];
    bool    phasers_single;         /* one bank fires at a time */
    bool    pulses_single;          /* one cannon a weapon update */
    bool    pulses_unaimed;         /* a script's ship fires them wherever they point */
    bool    torpedoes_unaimed;
    bool    aiming_not_said;        /* older data: both are taken for aimed */
    bool    can_cloak;
    bool    has_tractor;
    u8      torpedo_tubes;
    u8      phaser_banks;
    u8      pulse_weapons;
    u8      tractor_beams;
    u8      torpedo_types[BC_MAX_AMMO_TYPES]; /* net_type_id per slot, 0 = not known */
    i32     torpedo_store[BC_MAX_AMMO_TYPES]; /* carried per slot, -1 = not known */
    f32     max_repair_points;
    i32     num_repair_teams;
    f32     damage_radius_multiplier;  /* 1.0 = normal, 0.0 = immune */
    f32     damage_falloff_multiplier; /* 1.0 = normal */
    f32     bounding_extent;           /* max distance from origin to any subsystem center */
    f32     radius;                    /* the size a client scales hull points by */
    bc_hull_shape_t hull;
    int     subsystem_count;
    bc_subsystem_def_t subsystems[BC_MAX_SUBSYSTEMS];

    /* Impulse pods, warp nacelles and a mod's weapon groups that can be hit, which are
     * only in the list below. Their health is kept in slots past the subsystems. */
    int     engine_count;
    int     engine_slot[BC_MAX_ENGINE_PARTS];
    bc_subsystem_def_t engines[BC_MAX_ENGINE_PARTS];

    /* Hierarchical serialization list for flag 0x20 health round-robin */
    bc_ss_list_t ser_list;

    /* Reactor / power plant parameters */
    f32     power_output;             /* units/sec at full health */
    f32     main_battery_limit;
    f32     backup_battery_limit;
    f32     main_conduit_capacity;
    f32     backup_conduit_capacity;

    /* How fast its owner may fire: a torpedo every so many ms on average, and so many
     * at once. Never less than the server always allowed. */
    u32     torpedo_ms;
    int     torpedo_burst;

    /* From the data's timings; 0: as in the stock game. */
    f32     cloak_time;
    f32     cloak_shield_delay;
} bc_ship_class_t;

typedef struct {
    char    name[32];
    char    script[32];
    u8      net_type_id;
    /* The kind its script names itself, which a host sends with a projectile already
     * on its way; several scripts share one. 0: the data does not say, so the number
     * above is sent. */
    u8      wire_kind;
    f32     damage;
    f32     launch_speed;
    f32     power_cost;
    f32     guidance_lifetime;
    f32     max_angular_accel;
    f32     lifetime;
    f32     damage_radius_factor;
} bc_projectile_def_t;

#define BC_BURN_LEAST 5.0f              /* the stock game's explosion script */
#define BC_BURN_MORE  10.0f

typedef struct {
    bc_ship_class_t    *ships;          /* ship_count of them, allocated */
    int                 ship_count;
    bc_projectile_def_t *projectiles;
    int                 projectile_count;
    f32                 burn_least;     /* seconds a wreck burns: from this up to */
    f32                 burn_more;      /* this much longer */
    bool                loaded;
    bool                modded;         /* the data says it is a mod's */
} bc_game_registry_t;

/* Load registry from JSON file (monolith format). Returns true on success. */
bool bc_registry_load(bc_game_registry_t *reg, const char *path);

/* Give back what a registry holds. Loading does so first, so a registry has to be
 * all zero before it is loaded for the first time. */
void bc_registry_free(bc_game_registry_t *reg);

/* Load registry from versioned directory (manifest.json entry point).
 * dir should be the path to a directory containing manifest.json, ships/,
 * and projectiles/.  Returns true on success. */
bool bc_registry_load_dir(bc_game_registry_t *reg, const char *dir);

/* Lookup by index (0-based). Returns NULL if out of range. */
const bc_ship_class_t *bc_registry_get_ship(const bc_game_registry_t *reg, int index);

/* Lookup by species_id. Returns NULL if not found. */
const bc_ship_class_t *bc_registry_find_ship(const bc_game_registry_t *reg, u16 species_id);

/* Lookup by species_id, returning index. Returns -1 if not found. */
int bc_registry_find_ship_index(const bc_game_registry_t *reg, u16 species_id);

/* Whether it can fly and fight. A mod's menu has freighters, escape pods and stations too. */
static inline bool bc_ship_fights(const bc_ship_class_t *s)
{
    return s->max_speed > 0.0f && (s->torpedo_tubes || s->phaser_banks || s->pulse_weapons);
}

/* Lookup projectile by net_type_id. Returns NULL if not found. */
const bc_projectile_def_t *bc_registry_find_projectile(const bc_game_registry_t *reg, const char *script);
const bc_projectile_def_t *bc_registry_get_projectile(const bc_game_registry_t *reg, u8 net_type_id);

/* The torpedo a ship of this class has in an ammunition slot. */
const bc_projectile_def_t *bc_registry_get_torpedo(const bc_game_registry_t *reg,
                                                   const bc_ship_class_t *cls, u8 slot);

/* Stands in where the data does not say what a slot holds, as a mod's may not: the
 * photon torpedo. */
#define BC_DEFAULT_TORPEDO 2

/* Size of a ship whose own is not in the data, as a multiple of its
 * bounding_extent. The three measured ships are 1.3 to 1.8 times theirs. */
#define BC_SHIP_RADIUS_GUESS 1.4f

#endif /* OPENBC_SHIP_DATA_H */
