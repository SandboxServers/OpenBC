#ifndef OPENBC_SERVER_SCRIPT_INSIDE_H
#define OPENBC_SERVER_SCRIPT_INSIDE_H

/* What the files share that give the game to a mission's script: how a function of the game's
 * is written, and who has which part of it. One script's game at a time. */

#include "server_script_math.h"
#include "openbc/helm.h"
#include "openbc/opcodes.h"
#include "openbc/ship_state.h"
#include "openbc/types.h"
#include "script/orders.h"

#include <math.h>
#include <string.h>

#define FN(name) static py_val name(py_vm *vm, py_val self, const py_val *arg, int n)
#define IDLE (void)vm; (void)self; (void)arg; (void)n
#define COUNT(list) (sizeof(list) / sizeof((list)[0]))
#define FIND(list) find(vm, list, COUNT(list), name, self)

typedef struct { const char *name; py_fn fn; } entry;
typedef struct { const char *name; i32 value; } number;

static inline py_val nothing(void) { return (py_val){ .kind = PY_NULL }; }

static inline py_val find(py_vm *vm, const entry *list, size_t count, const char *name, py_val self)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].name, name)) return py_native_named(vm, list[i].name, list[i].fn, self);
    return nothing();
}
static inline py_val find_number(const number *list, size_t count, const char *name)
{
    for (size_t i = 0; i < count; i++) if (!strcmp(list[i].name, name)) return py_int(list[i].value);
    return nothing();
}

static inline i32 whole(const py_val *arg, int n, int i)
{
    return i < n ? (i32)fmax(-2147483648.0, fmin(2147483647.0, py_number(arg[i], 0.0))) : 0;
}
static inline f32 real(const py_val *arg, int n, int i)
{
    const double v = i < n ? py_number(arg[i], 0.0) : 0.0;
    return v > -1e30 && v < 1e30 ? (f32)v : 0.0f;
}

/* --- server_script_ship.c: the ships the script knows, and groups of names of them --- */

#define BC_SCRIPT_NAME 64
#define BC_SCRIPT_SHIPS (BC_SHIP_SLOTS * 2)

/* LEAVING: out of the game, and nobody finds it any more; its row stays until all have heard. */
typedef enum { FREE, HERE, BURNING, LEAVING } bc_script_ship_state_t;
typedef struct {
    bc_script_ship_state_t state;
    i32  id, player;
    int  slot, species;
    char name[BC_SCRIPT_NAME];
    char script[BC_SCRIPT_NAME];                    /* a player's, as that player's game named it */
    f32  radius, burnt;                             /* game time at which it has burned out */
    bool station;                                   /* it fires at the ships of targets */
    bool in_warp;                                   /* a story has heard it leave */
    bool in_cloud;                                  /* and that it is in a nebula */
    f32 burnt_at;                                   /* and when it last heard it burn */
    py_val targets;
    bool passes, unhurt;                            /* runs into nothing; takes no harm by it */
    i32  through[8];                                /* ships it does not run into; 0: free */
} bc_script_ship_t;

extern bc_script_ship_t g_script_ships[BC_SCRIPT_SHIPS];

/* All of them away. In play what a script does to a ship is done to the server's. */
void bc_script_ships_clear(bool in_play);
void bc_script_ships_hold(py_vm *vm);               /* for py_watch() */
bool bc_script_ships_in_play(void);
bc_script_ship_t *bc_script_ship_new(void);         /* NULL: there are too many */
bc_script_ship_t *bc_script_ship_by_id(i32 id);
bc_script_ship_t *bc_script_ship_in(int slot);      /* the one that is no wreck */
bc_script_ship_t *bc_script_ship_named(const char *name);
bc_script_ship_t *bc_script_ship_of(py_vm *vm, py_val v);  /* NULL: raised */
py_val bc_script_a_ship(py_vm *vm, const bc_script_ship_t *s);      /* NULL: None */
py_val bc_script_the_set(py_vm *vm);

typedef struct { u8 told; bool changed; u32 version; } bc_script_group_t;       /* told: what it tells */
enum { BC_GROUP_ENTERED = 1, BC_GROUP_EXITED = 2, BC_GROUP_DESTROYED = 4, BC_GROUP_CHANGED = 8 };
py_val bc_script_group(py_vm *vm);
bc_script_group_t *bc_script_group_of(py_val v);    /* NULL: it is none */
bool   bc_script_in_group(py_val group, const char *name);

/* What App has of these; without a kind if it is something else. So for all below. */
py_val bc_script_ship_app(py_vm *vm, const char *name);

/* --- server_script_parts.c: a ship's systems --- */

/* A figure a script watches, as a share of the most it can be */
enum { BC_FIGURE_CONDITION, BC_FIGURE_SHIELD, BC_FIGURE_BATTERY, BC_FIGURE_RESERVE, BC_FIGURE_CHARGE };
typedef struct { u8 what; u16 part; } bc_script_figure_t;
int    bc_script_figure_number(bc_script_figure_t f);
bc_script_figure_t bc_script_figure(int number);
f32    bc_script_figure_now(const bc_script_ship_t *s, bc_script_figure_t f);

/* The ship itself, and its class. One that is only tried has a whole one of its own, one whose
 * wreck is gone already a lost one. NULL: the data has no such ship. */
bc_ship_state_t *bc_script_ship_state(const bc_script_ship_t *s, const bc_ship_class_t **cls);

/* For who picks a target, and who steers: means of all weapon systems, and of the hull; whether
 * the engines are not disabled; their power as wanted, which is then set. */
f32    bc_script_weapons_share(const bc_script_ship_t *s);
f32    bc_script_hull_share(const bc_script_ship_t *s);
bool   bc_script_engines_work(const bc_script_ship_t *s);
f32    bc_script_engine_power(const bc_script_ship_t *s, f32 want);
void   bc_script_parts_alert(const bc_script_ship_t *s, int level);  /* 0 green to 2 red: what is on */

/* For who fires. What a script's value stands for among the weapons a ship fires; -1: none. */
typedef enum { BC_GUNS_PHASERS, BC_GUNS_TUBES, BC_GUNS_CANNONS, BC_GUNS_KINDS } bc_guns_t;
int    bc_script_weapons_of(py_val v, const bc_script_ship_t *s);
/* What of a ship can be aimed at, by its place: a system that can, else its parts that can.
 * Of the kind App.CT_... (0: any), or not worn down only. Returns how many. */
int    bc_script_aims(const bc_script_ship_t *s, i32 kind, bool working, u16 *out, int most);
bool   bc_script_aim_point(const bc_script_ship_t *s, int hp, bc_vec3_t *at);       /* in its own frame */
bool   bc_script_worn(const bc_script_ship_t *s, int hp);
/* How much it is worth to be fired at from there */
f32    bc_script_aim_worth(const bc_script_ship_t *s, int hp, bc_vec3_t from, bool disable_first);
i32    bc_script_kind_number(const char *name);     /* App.CT_...'s */

void   bc_script_parts_clear(void);
void   bc_script_parts_settle(void);                /* after a call: what it did to them counts now */
void   bc_script_parts_look(py_vm *vm);             /* each tick: what has failed, works again, ... */
py_val bc_script_parts_attr(py_vm *vm, py_val self, const char *name);      /* of a ship */
py_val bc_script_part_by_id(py_vm *vm, i32 id);     /* None: there is none */
py_val bc_script_parts_app(py_vm *vm, const char *name);

/* --- server_script_events.c: who hears of what, clocks, limits, who is near whom --- */

bool   bc_script_events_start(py_vm *vm);           /* false: no memory */
void   bc_script_events_stop(void);
void   bc_script_events_hold(py_vm *vm);            /* these two for py_watch() */
void   bc_script_events_gone(py_val v);
void   bc_script_events_tick(void);
void   bc_script_events_deliver(void);              /* what waits, after a call from outside */
u32    bc_script_events_steps(void);                /* its calls took, since it was asked last */

void   bc_script_event_again(py_vm *vm, py_val event);      /* on its way once more; nothing if it is none */
int    bc_script_event_kind(const char *name);      /* App.ET_...'s number; -1: too many */
int    bc_script_event_known(const char *name);     /* 0: no script has asked for it */
const char *bc_script_event_name(int type);         /* "": none of that number */
bool   bc_script_clock_stop(i32 id);                /* false: there is none */
bool   bc_script_event_heard(const char *kind);
void   bc_script_event_post(const char *kind, py_val from, py_val to);
void   bc_script_ship_came(const bc_script_ship_t *ship);
void   bc_script_ship_goes(const bc_script_ship_t *ship);   /* while it is still there */

py_val bc_script_watcher(py_vm *vm, i32 ship, bc_script_figure_t figure);
bool   bc_script_near_attach(py_vm *vm, py_val v, i32 ship);        /* false: raised */
py_val bc_script_near_by_id(i32 id);                /* without a kind: there is none */
void   bc_script_forget_instance(py_val instance);  /* nothing reaches this object any more */

/* A script's method, called from outside. *said: its own error has been told of. */
bool   bc_script_call_method(py_val instance, const char *method, const py_val *arg, int n,
                             py_val *result, bool *said);

py_val bc_script_events_manager(py_vm *vm, const char *name);       /* of App.g_k... */
py_val bc_script_events_app(py_vm *vm, const char *name);

/* --- server_script_helm.c: flying a ship, and space beside ships --- */

#define BC_SCRIPT_CT_SHIP    1
#define BC_SCRIPT_CT_TORPEDO 121

typedef struct {
    i32  ship;
    bool flown;                                     /* a script has flown it: it follows its helm */
    bc_helm_t helm;
    u8   alert;                                     /* 0 green, 1 yellow, 2 red */
    i32  target;                                    /* 0: none */
    bool jumps;                                     /* to somewhere in the same place */
    i32  jump_to;
    f32  jump_near;
} bc_script_flight_t;
typedef struct { i32 id; bc_vec3_t pos, vel, accel; f32 radius; bool cloaked; } bc_script_thing_t;

void   bc_script_helm_clear(void);
bool   bc_script_helm_step(int slot, f32 dt);       /* false: no script has flown it */
bc_script_flight_t *bc_script_flight(const bc_script_ship_t *s);
/* It has been pushed: if no script flies it yet, it drifts and slows down from now on, as one
 * with its engines at zero, and does not go back to where it was. */
void   bc_script_helm_pushed(const bc_script_ship_t *s);
f32    bc_script_turn_toward(const bc_script_ship_t *s, bc_vec3_t direction);       /* the seconds it takes */
void   bc_script_impulse(const bc_script_ship_t *s, f32 impulse, bc_vec3_t along, bool in_ship);
void   bc_script_aim_at(py_vm *vm, const bc_script_ship_t *s, i32 target);
/* Every ship and body in the ship's place but itself */
int    bc_script_things_near(const bc_script_ship_t *s, bc_script_thing_t *out, int most);
void   bc_script_torpedoes_look(py_vm *vm);         /* each tick: which are new, which gone */
bool   bc_script_is_thing(py_val v);                /* a planet or a torpedo */
py_val bc_script_space(py_vm *vm);                  /* who is near what */
py_val bc_script_set_attr(py_vm *vm, py_val self, const char *name);
py_val bc_script_helm_attr(py_vm *vm, py_val self, const char *name);       /* of a ship */
py_val bc_script_helm_app(py_vm *vm, const char *name);

/* --- server_script_orders.c: the orders scripts give ships --- */

typedef enum { BC_NATIVE_NONE, BC_NATIVE_TARGET, BC_NATIVE_AVOID, BC_NATIVE_FIRE, BC_NATIVE_POWER } bc_script_native_t;

bool   bc_script_orders_start(py_vm *vm);           /* false: no memory */
void   bc_script_orders_stop(void);
void   bc_script_orders_hold(py_vm *vm);            /* these two for py_watch() */
void   bc_script_orders_gone(py_val v);
void   bc_script_orders_give(i32 ship, py_val order);       /* None: no more; done when no script runs */
py_val bc_script_orders_it_has(py_vm *vm, i32 ship);        /* with what it was given last, or None */
void   bc_script_orders_settle(void);               /* what waits for that, after a call from outside */
void   bc_script_orders_ship_goes(i32 ship);
void   bc_script_orders_tick(f32 dt, u32 steps);    /* no new one is asked after so many steps */
u32    bc_script_orders_steps(void);                /* its calls took in the last tick */
bc_orders_t *bc_script_orders(void);
py_vm *bc_script_orders_vm(void);
py_val bc_script_order_script(i32 order);           /* without a kind: it has none */
/* An order's function by the name others have for it, if it has one. In a script only; false: raised. */
bool   bc_script_order_calls(py_vm *vm, i32 order, const char *name, const py_val *arg, int n);
py_val bc_script_orders_app(py_vm *vm, const char *name);

/* --- server_script_native.c: those the game carries out itself --- */

bool   bc_script_natives_start(void);
void   bc_script_natives_stop(void);
bc_script_native_t bc_script_native_kind(py_val script);
bool   bc_script_native_set(py_vm *vm, bc_script_native_t kind, i32 order, py_val script);  /* false: raised */
void   bc_script_native_gone(i32 order);
bool   bc_script_native_at(py_vm *vm, i32 order, py_val name);     /* its SetTarget; false: raised */
py_val bc_script_native_update(py_vm *vm, i32 order, i32 ship, py_val script);
f32    bc_script_native_again_in(i32 order);
void   bc_script_natives_look(py_vm *vm);           /* each tick */
void   bc_script_natives_ship_came(const bc_script_ship_t *s);
void   bc_script_natives_hurt(i32 ship, i32 by, f32 share);

/* --- server_script_guns.c: the weapons of the ships they fly --- */

void   bc_script_guns_clear(void);
void   bc_script_guns_tick(void);
/* A target more on the list of those weapons, or another point of it, in its own frame; one off
 * it, 0 for all; whether it is on it, 0 for whether any is. */
void   bc_script_guns_fire_at(const bc_script_ship_t *s, bc_guns_t which, i32 target, bc_vec3_t at);
void   bc_script_guns_cease(const bc_script_ship_t *s, bc_guns_t which, i32 target);
bool   bc_script_guns_aims_at(const bc_script_ship_t *s, bc_guns_t which, i32 target);
int    bc_script_guns_ready(const bc_script_ship_t *s, int tube);  /* torpedoes in it; -1: not the server's */
bool   bc_script_guns_counts(const bc_script_ship_t *s, int tube, u32 *shots, u32 *loaded);   /* how often it did, ever */
i32    bc_script_guns_left(const bc_script_ship_t *s, int kind);   /* torpedoes; below 0: not known */
void   bc_script_guns_refill(const bc_script_ship_t *s, int kind);
void   bc_script_guns_load(const bc_script_ship_t *s, int kind, bool at_once);
void   bc_script_guns_fire_ahead(const bc_script_ship_t *s, int hp);     /* the tube at this place, straight ahead */

/* --- server_script_story.c: sequences and what a story mission shows --- */

/* On for a mission that is not a multiplayer one; off, its functions give nothing. */
void   bc_script_story_start(py_vm *vm, const char *mission);
void   bc_script_story_stop(void);
bool   bc_script_story_on(void);
void   bc_script_story_hold(py_vm *vm);             /* for py_watch() */
void   bc_script_story_tick(void);
/* An event for the action manager: the step it is about is over. false: not for it */
bool   bc_script_story_takes(py_val to, py_val about);
void   bc_script_story_starting(bool starting);     /* "the player" waits to be made */
void   bc_script_story_joined(int slot);           /* told the goals and a running cutscene */
u32    bc_script_story_steps(void);                 /* its calls took in the last tick */
/* The mission's regions. One that is on the server's maps is a real place. */
int    bc_script_story_place_of(py_val set);        /* -1: no ship can be there; -2: no region */
py_val bc_script_story_set_of(py_vm *vm, int place);  /* the region a ship in that place is in */
bool   bc_script_story_in_players(int place);
py_val bc_script_for_the_eye(py_vm *vm);            /* takes anything, does nothing */
py_val bc_script_damage_ship(py_vm *vm, py_val self, const py_val *arg, int n);
py_val bc_script_set_share(py_vm *vm, py_val self, const py_val *arg, int n);
py_val bc_script_story_bridge(py_vm *vm, const char *name);   /* of Bridge.BridgeUtils */
/* the ship goes, without a wreck; the caller sees to it that it's no player's */
void   bc_script_mission_delete(bc_script_ship_t *s);
/* pSet.DeleteObjectFromSet(name) in the region of that place */
void   bc_script_story_delete_named(const char *name, int place);
py_val bc_script_preload_ship(py_vm *vm, py_val self, const py_val *arg, int n);
py_val bc_script_the_mission(py_vm *vm);          /* the episode is the same object here */
const py_type *bc_script_story_stands(void *ctx, const char *full);     /* for py_host.stands */
/* A ship warps, in a campaign mission: it has left its set; it is in its new one. */
void   bc_script_ship_left(const bc_script_ship_t *ship);
void   bc_script_ship_arrived(const bc_script_ship_t *ship);
/* to the mission's own handlers of that event, which the server's raising does not reach */
void   bc_script_mission_news(const char *kind, i32 ship_id);
int    bc_script_story_players_place(void);
/* pSet.IsLocationEmptyTG(point, radius, ...) of the set that stands for this place */
py_val bc_script_place_is_free(py_vm *vm, const py_val *arg, int n, int place);
const char *bc_script_story_region_of(py_val set);
const char *bc_script_story_players_region(void);
/* A named place the mission has made in that region */
bool   bc_script_story_place(const char *region, const char *name,
                             bc_vec3_t *pos, bc_vec3_t *fwd, bc_vec3_t *up);
/* A rule of the single player's the mission goes on without, said once: the written list */
enum { STORY_FRIENDLY_FIRE, STORY_WARP, STORY_VIEWSCREEN, STORY_INVINCIBLE, STORY_SPLASH, STORY_PRIORITY,
       STORY_SENSORS, STORY_FIRING, STORY_ORDERS, STORY_STOCK, STORY_SAVING, STORY_LOADS };
void   bc_script_story_left_out(int what);
extern bool bc_story_try;                           /* --story-try */
/* A mission asks to be told of these events. false: never raised here, and not left out */
bool   bc_script_story_hears(const char *event);
py_val bc_script_mission_ship_attr(py_vm *vm, py_val self, const char *name);   /* a ship's */
void   bc_script_story_failed(const char *what);    /* it needs that: the round ends */
py_val bc_script_story_app(py_vm *vm, const char *name);
py_val bc_script_story_ship(py_vm *vm, py_val self, const char *name);     /* a ship's */
py_val bc_script_story_mission_lib(py_vm *vm, const char *name);
py_val bc_script_story_manager(py_vm *vm, const char *name);
py_val bc_script_story_mission(py_vm *vm, const char *name);   /* the mission's own */
py_val bc_script_story_helper(py_vm *vm, const char *name);   /* loadspacehelper's */

/* --- server_script_mission.c --- */

py_val bc_script_mission_side(const char *name);    /* the friends or the enemies, whoever name it; without a kind: none do */

int    bc_script_random(int below);                 /* the game's dice */

#endif
