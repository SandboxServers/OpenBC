#ifndef OPENBC_SHIP_STATE_H
#define OPENBC_SHIP_STATE_H

#include "openbc/types.h"
#include "openbc/ship_data.h"

/* Maximum weapon banks/tubes per ship */
#define BC_MAX_PHASER_BANKS   96   /* phasers and pulse cannons together */
#define BC_MAX_TORPEDO_TUBES  32

/* How often an idle cloaking device looks at its switch (ShipSubsystem::UPDATE_INTERVAL
 * in the original). */
#define BC_CLOAK_TICK         0.33f

/* Cloak states */
#define BC_CLOAK_DECLOAKED    0
#define BC_CLOAK_CLOAKING     1
#define BC_CLOAK_CLOAKED      2
#define BC_CLOAK_DECLOAKING   3

/* Shield facing indices */
#define BC_SHIELD_FRONT   0
#define BC_SHIELD_REAR    1
#define BC_SHIELD_TOP     2
#define BC_SHIELD_BOTTOM  3
#define BC_SHIELD_LEFT    4
#define BC_SHIELD_RIGHT   5

/* How often a game asks for the power of each system of the ship it flies, seconds. */
#define BC_DRAW_INTERVAL 0.33f
#define BC_DRAW_FRAME    (1.0f / 60.0f)

#define BC_PLACE_WARPING 0xFF

/* A warp on the original's host, in seconds from its game's order: the ship is invincible
 * from the warp effect's start and until the arrival is over, and is in the warp set from
 * the effect's flash. */
#define BC_WARP_INVINCIBLE_AFTER 1.0f
#define BC_WARP_SET_AFTER        3.5f
/* When the original's warping ship is out of reach. It stands where it was for about 1.2 s
 * after the warp message, then the warp effect throws it 100 units and more within 0.2 s
 * (read from recordings of an original server: docs/validation/warp-reachable.md). We do
 * not fly that path: a named approximation. A shot that chases the ship past this moment
 * may hit on the original and does not on ours. */
#define BC_WARP_GONE_AFTER       1.2f

typedef struct {
    int        class_index;      /* index into registry->ships[] */
    i32        object_id;
    u8         owner_slot;
    u8         team_id;
    char       player_name[34];      /* BC_PLAYER_NAME_SIZE */
    /* Where on the map the ship is: 0 the place the map starts in, another number after
     * a warp (Albirea, Poseidon), BC_PLACE_WARPING on the way. Compare two only with
     * bc_same_place(). */
    u8         place;
    u8         warp_to;          /* where it will be, while place is BC_PLACE_WARPING */
    u8         warp_from;        /* where it was, see bc_shot_place() */
    f32        warp_left;        /* seconds */
    f32        warp_for;         /* seconds the way has taken so far */
    /* Out of warp, and the arrival not over: as long as this, nothing destroys the ship.
     * The original's warp engines keep it invincible until then. */
    f32        arriving;         /* seconds */
    /* Where its game said it would arrive, in the 0x10 that began the warp */
    bc_vec3_t  warp_exit;
    bool       warp_exit_given;
    /* From the arrival: seconds in which the server flies the copy in itself and takes
     * (0,0,0) from its game for no position. 0: no such time. */
    f32        fly_left;
    /* With every map at once: how long at most no planet or star takes it, DIFF-30 */
    f32        bodies_spare;     /* seconds left, 0 = they do */

    /* Transform */
    bc_vec3_t  pos;              /* to teleport, use bc_ship_place() */
    bc_vec3_t  pos_ref;          /* last absolute position; 0x02 deltas are
                                  * offsets from here, not from pos */
    f32        quat[4];          /* w, x, y, z */
    bc_vec3_t  fwd;
    bc_vec3_t  up;
    f32        speed;            /* negative when flying backward */

    /* What the player's game last reported. The ship above is the server's own
     * copy: it flies after the reported one and lags behind it in turns, see
     * bc_ship_follow_tick(). Shots hit the copy, and the other players see it. */
    struct {
        bc_vec3_t pos;
        bc_vec3_t fwd;
        bc_vec3_t up;
        f32       speed;
        /* The game time of the newest report of each; updates may come late */
        f32       whole_time, guess_time, pos_time, fwd_time, up_time, speed_time;
    } told;
    bc_vec3_t  vel;              /* of the copy, units a second */
    bc_vec3_t  accel;            /* of the copy, units a second squared */
    bc_vec3_t  spin;             /* of the copy, radians a second */

    /* Health */
    f32        hull_hp;          /* same value as the "hull" subsystem_hp slot;
                                  * change it with bc_ship_set_hull_hp() */
    f32        shield_hp[BC_MAX_SHIELD_FACINGS];
    f32        shield_drained[BC_MAX_SHIELD_FACINGS]; /* by hits since then */
    f32        shield_step_accum; /* seconds since the shields last charged */
    f32        shield_gathered;   /* power they were given since then, in seconds of it */
    f32        subsystem_hp[BC_MAX_SUBSYSTEMS]; /* current HP per subsystem */

    /* Cloak */
    u8         cloak_state;
    bool       cloak_requested;  /* what the others are shown */
    bool       cloak_said;       /* last cloak bit accepted from the owner */
    bool       cloak_waiting;    /* asked to cloak with a disabled device */
    bool       cloak_began;      /* the cloak last asked for has started */
    f32        cloak_timer;
    f32        cloak_time;             /* its class's; 0 = as in the stock game */
    f32        cloak_shield_delay;
    bool       cloak_pending;    /* switched on, until the device's next tick acts on it */
    f32        cloak_clock;      /* seconds the device has gathered toward that tick */

    /* The shields around a cloak (CloakingSubsystem::StartTransition and
     * CompleteDecloak). They stop the moment a cloak starts. After a decloak has
     * run they come back only once ShieldDelay (1.0 s) is over: the timer counts
     * that down, and shield_active_now stays 0 meanwhile. */
    f32        shield_delay_timer;     /* seconds remaining; 0 = no pending change */
    u8         shield_delay_pending;   /* shield-active state to apply when timer expires */
    u8         shield_active_now;      /* current (effective) shield-active state */
    u8         shields_seen;           /* whether weapons meet them: as of the last charge */

    /* Weapons */
    f32        phaser_charge[BC_MAX_PHASER_BANKS];
    f32        torpedo_cooldown[BC_MAX_TORPEDO_TUBES];
    u8         torpedo_type;     /* slot in the class's torpedo_types[] */
    bool       torpedo_switching;
    f32        torpedo_switch_timer;

    /* The ship the phasers are held on, and the banks firing at it */
    i32        phaser_target_id;  /* -1 = none */
    bc_vec3_t  phaser_aim;        /* point aimed at, in the target's own frame */
    bool       phaser_firing[BC_MAX_PHASER_BANKS];
    bool       phaser_hidden[BC_MAX_PHASER_BANKS]; /* a planet is in this one's way */
    f32        phaser_reach[BC_MAX_PHASER_BANKS];  /* from the beam's start to what it
                                                     meets of the target; 0 = not known */
    u8         phaser_last;                       /* the bank that fired last */
    f32        phaser_lit[BC_MAX_PHASER_BANKS];   /* seconds since it opened fire */
    f32        phaser_held[BC_MAX_PHASER_BANKS];  /* seconds on target whose damage
                                                   * has not been done yet */
    f32        phaser_look[BC_MAX_PHASER_BANKS];  /* since it looked for a target last */
    f32        phaser_drain[BC_MAX_PHASER_BANKS]; /* since it was last discharged */
    f32        phaser_rested[BC_MAX_PHASER_BANKS]; /* steps of that clock it did not fire
                                                    * in and has not been charged for */
    f32        phaser_frame;  /* held time that is not a whole picture yet */

    /* The ship the tractor beam is held on, see tractor.h */
    i32        tractor_target_id; /* -1 = none */
    bc_vec3_t  tractor_aim;       /* point aimed at, in the target's own frame */
    i8         tractor_beam;      /* the projector whose beam is on, -1 = none */
    u8         tractor_last;      /* the one that was on last */

    /* Power allocation (indexed by ser_list entry index) */
    u8         power_pct[BC_SS_MAX_ENTRIES];     /* 0-125, Powered entries only */
    f32        power_time[BC_SS_MAX_ENTRIES];    /* game time of the owner's last word on it */
    bool       subsys_enabled[BC_SS_MAX_ENTRIES]; /* on/off state per entry */
    u8         phaser_level;                      /* 0=LOW, 1=MED, 2=HIGH */

    /* Reactor / battery state */
    f32        main_battery;
    f32        backup_battery;
    f32        main_conduit_remaining;
    f32        backup_conduit_remaining;
    f32        power_tick_accum;        /* 1-second interval accumulator */
    f32        repair_tick_accum;       /* the same for repairs */
    f32        weapon_tick_accum;       /* 0.33s (3 Hz) interval accumulator for weapon charge/cooldown */

    /* Power efficiency (computed per-frame by reactor tick) */
    f32        efficiency[BC_SS_MAX_ENTRIES];  /* 0.0-1.0 per powered entry */
    f32 since_drawn[BC_SS_MAX_ENTRIES];  /* own ship: since each system asked */

    /* Systems */
    bool       alive;
    f32        dying_time;           /* seconds a destroyed ship keeps exploding */
    f32        dying_step;           /* seconds until the next explosion */
    u8         repair_queue[BC_MAX_SUBSYSTEMS];
    int        repair_count;

    /* PythonEvent subsystem object IDs.
     * Assigned by bc_ship_assign_subsystem_ids() from this ship's object-ID
     * allocation range (ship object ID + per-subsystem offsets). */
    i32        subsys_obj_id[BC_MAX_SUBSYSTEMS];
    i32        repair_subsys_obj_id;  /* the repair subsystem's object ID (-1 if none) */
    u32        instance;              /* telemetry: this ship's number, never used again */
    u32        hits;                  /* times a hit reached its shields or hull */
} bc_ship_state_t;

/* Whether two things at these places can meet: see, hit, bump or hurt each other. A
 * ship on the way to another place meets nothing. */
static inline bool bc_places_meet(u8 a, u8 b) { return a == b && a != BC_PLACE_WARPING; }
/* Where torpedoes, pulse shots and another's tractor beam find a ship, and where its own
 * are fired: where it left, until BC_WARP_GONE_AFTER. Beams do not: they are stopped at
 * once, see stop_beams_of_warp(). */
static inline u8 bc_shot_place(const bc_ship_state_t *s)
{
    return s->place == BC_PLACE_WARPING && s->warp_for < BC_WARP_GONE_AFTER ? s->warp_from
                                                                            : s->place;
}
static inline bool bc_same_place(const bc_ship_state_t *a, const bc_ship_state_t *b)
{
    return bc_places_meet(a->place, b->place);
}

/* Initialize a ship state from registry class data.
 * Sets full HP on hull, shields, all subsystems. */
void bc_ship_init(bc_ship_state_t *ship,
                  const bc_ship_class_t *cls,
                  int class_index,
                  i32 object_id,
                  u8 owner_slot,
                  u8 team_id);

/* Every bank opens fire and discharges by clocks of its own, which start anywhere
 * within their step. bc_ship_init() leaves them at 0, so that tests can tell what
 * happens when; a server calls this after it. */
void bc_ship_shuffle_clocks(bc_ship_state_t *ship);

/* Put the ship at an absolute position and make later deltas relative to it. */
void bc_ship_place(bc_ship_state_t *ship, f32 x, f32 y, f32 z);

/* The ship's game has said it warps to another place of the map, at this warp time.
 * It meets nothing until it is there, which the tick says once: then the server's copy
 * is where the game last reported the ship, not on a way there through the planets. */
void bc_ship_warp(bc_ship_state_t *ship, u8 to, f32 warp_time);
bool bc_ship_warp_tick(bc_ship_state_t *ship, f32 dt);

/* Index of the class's "hull" subsystem, or -1 if it has none. */
int bc_ship_hull_index(const bc_ship_class_t *cls);

/* The HP slots in the order in which one hit hurts them, and so the order in which they
 * go on the repair list: as in the serialization list, each system followed by its parts,
 * and the hull after all others. Returns how many there are. */
int bc_ship_hit_order(const bc_ship_class_t *cls, u8 out[BC_MAX_SUBSYSTEMS]);

/* Set hull health. The hull is also a subsystem, and that copy is the one
 * clients are shown, so both are always written together. */
void bc_ship_set_hull_hp(bc_ship_state_t *ship,
                         const bc_ship_class_t *cls,
                         f32 hp);

/* Definition of the system in a subsystem_hp[] slot, pods and nacelles too; NULL for
 * a weapon group, which has none unless a mod made it one that can be hit. */
const bc_subsystem_def_t *bc_ship_own_part(const bc_ship_class_t *cls, int hp_index);

/* Definition behind a subsystem_hp[] slot, and its full health in *max. A weapon
 * group ("Phasers") has health but no definition of its own; its first weapon
 * stands in for it. NULL if the class does not use the slot. */
const bc_subsystem_def_t *bc_ship_part(const bc_ship_class_t *cls,
                                       int hp_index, f32 *max);

/* A destroyed ship explodes for a while before it is gone, losing part of its
 * hull each time. Stock keeps sending its health until the end. The hull
 * readings of a captured Nebula fit 5% every 0.57-0.59 s, starting at once. */
#define BC_DYING_STEP_SEC  0.58f
#define BC_DYING_HULL_LOSS 0.05f
void bc_ship_start_dying(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 seconds);
void bc_ship_dying_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt);

/* Assign the object IDs of the ship's systems: its own ID plus the part number
 * from the ship data, or the next free number where the data has none. Must be called after bc_ship_init(). */
void bc_ship_assign_subsystem_ids(bc_ship_state_t *ship,
                                  const bc_ship_class_t *cls);

/* No system of such a ship has a number further above the ship's own than this. */
int bc_ship_last_part(const bc_ship_class_t *cls);

#endif /* OPENBC_SHIP_STATE_H */
