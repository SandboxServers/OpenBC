#ifndef OPENBC_BOT_MIND_H
#define OPENBC_BOT_MIND_H

#include "bot/bot_ship.h"
#include "bot/world_view.h"

/* What a ship that fights by itself decides: whom to go for, how to fly at them,
 * and what to do with its systems. Nothing here knows about a network, so that the
 * server's own ships can use it too. It is modelled on how the game's own AI
 * fights (torpedo runs, sweeps, evasion, breaking off, attacks from cloak) and on
 * what a player can do; every message it sends is one a stock client sends. */

typedef struct {
    bot_target_t ship;
    f32  radius;
    f32  hull, shields;           /* as far as seen, 0-1; 1 if not */
    bool enemy;
    bool held;                    /* docking: an enemy not to be gone for meanwhile */
    bool in_nebula;               /* it or we are in one */
    f32  nebula_far;              /* what nebulae add to its distance for sensors */
} bot_contact_t;

#define BOT_KNOWN 32              /* ships a captain's sensors remember */

/* What the ship knows of its own state. A part not known is negative. */
typedef struct {
    f32 hull;                     /* 0-1 */
    f32 shields[6];               /* front, rear, top, bottom, left, right; 0-1 */
} bot_self_t;

typedef enum {
    MOVE_RUN,                     /* nose on the target, for torpedoes and cannons */
    MOVE_PASS,                    /* past it and away, to come round again */
    MOVE_SWEEP,                   /* round it, for the banks along the sides */
    MOVE_EVADE,                   /* torpedoes are coming */
    MOVE_SHIELD,                  /* turn a shield that still holds to the enemy */
    MOVE_BREAK_OFF,               /* badly hurt: away, repair, come back */
    MOVE_AMBUSH,                  /* cloaked, to behind the target */
    MOVE_RAM,                     /* nothing left to lose: into it */
    MOVE_HOLD,                    /* all stop, nose on the target */
    MOVE_OPEN                     /* away to the range wanted, to come back */
} bot_move_t;

typedef struct {
    u32 chance;                   /* the state of its own dice */
    f32 rate;                     /* how often it does something of choice; 1 = usual */
    int style;                    /* 0 and 1, after the two fighters of a recorded battle */
    f32 range;                    /* the distance this move fights at */
    f32 close;                    /* 0-1: this ship's taste for a dogfight */
    bc_vec3_t away;               /* out of a crowd; zero with none about */
    f32 pace;                     /* 0-1: how fast, among people, see share_of_speed() */
    bool powered;                 /* this ship's sliders have been set */
    f32 shields_were;             /* their sum at the last look, to notice a hit */
    f32 daring;                   /* 0 careful to 1 reckless, the captain's temper */
    f32 look_sec;                 /* until it looks again for the best target */
    bool finishes;                /* stays on a target until it is down, see pick() */
    f32 far_sec;                  /* how long that target has been out of reach */
    bot_move_t move;
    f32 move_sec;                 /* left of this move */
    f32 age_sec;                  /* and how long it has been going */
    f32 choice_sec;               /* until the next thing of choice */
    f32 threat_sec;               /* left of the alarm over incoming torpedoes */
    f32 broke_off_sec;            /* until it may break off again */
    f32 tractor_sec;              /* left of holding the tractor beam */
    f32 shields_off_sec;          /* left of having the shields down */
    bc_vec3_t threat;             /* where they came from */
    bc_vec3_t side;               /* which way this move goes round */
    i32 target_id;                /* 0 = none */
    int move_count;               /* moves begun, for the log */
    struct {
        i32 id;
        f32 sec;                  /* since its identification began */
    } known[BOT_KNOWN];
    int known_next;
} bot_mind_t;

void bot_mind_init(bot_mind_t *m, u32 seed, f32 rate);

/* A new ship of the same captain. */
void bot_mind_new_ship(bot_mind_t *m);

/* A torpedo was fired at us from there. */
void bot_mind_threat(bot_mind_t *m, bc_vec3_t from);

/* A number from 0 to n-1 by the captain's dice. */
int bot_mind_roll(bot_mind_t *m, int n);

/* The next ship of a captain's deck of all n there are, by class index: deck[*dealt % n]
 * on, shuffled anew when all have been flown. A class another captain is flying (taken)
 * is passed over and stays for later; when all that are left are, a free one is flown
 * out of turn, and when none is free, the next card. */
/* The ships a captain may take, by class index into all: those the original's menu
 * offers and that can fly and shoot, and where side 0 has a faction of its own (side0, else NULL or empty), only
 * that side's. side: 0 or 1, -1 for none. Returns how many. */
int bot_menu_ships(const bc_game_registry_t *reg, const char *side0, int side, int *all);

/* The side of the captain at index of count in a team mission: the captains divide
 * among themselves, one side and the other in turn, however the people stand. An odd
 * one out goes to the side with fewer people. */
int bot_side(int index, int count, const int people[2]);

/* What the server's captain at index (0 to 15) is called. Made-up names, after a
 * "Captain " that tells everybody, mission control too, that it is a computer. */
const char *bot_captain_name(int index);

/* Whether a captain of this side (0 or 1, -1: it is no team mission) goes for that
 * ship. In a team mission only for one known to be on the other side: not one whose
 * player has not said yet. A ship nobody's player, as the starbase is, comes with no
 * team byte; the only one the original has is the defenders' (team 1). */
bool bot_is_enemy(const rc_world_t *w, const rc_ship_t *ship, const bc_ship_class_t *cls,
                  int side);

int bot_deal(bot_mind_t *m, int *deck, const int *all, int n, int *dealt,
             const bool *taken);

const char *bot_move_name(bot_move_t move);

/* Tells telemetry of a manoeuvre begun since the count was `before`. */
void bot_mind_tell(const bot_mind_t *m, int slot, const char *who, int before);

/* Decide, fly and fire for dt seconds. Returns the ship gone for, or NULL. */
const bot_contact_t *bot_mind_tick(bot_mind_t *m, bot_ship_t *s, const bot_self_t *self,
                                   const bot_contact_t *others, int count, f32 dt,
                                   bot_emit_fn emit, void *ctx);

#endif /* OPENBC_BOT_MIND_H */
