#ifndef OPENBC_BOT_ORDERS_H
#define OPENBC_BOT_ORDERS_H

#include "bot/bot_ship.h"

/* A bot in a lab scene's seat: it does one thing at a time, as told, the way the
 * stock client's pilot does it (tools/stock_pilot/Local.py, Act), and nothing of
 * its own. The words:
 *   fly PERCENT            turn 0 0 YAW           face NAME      beside NAME X Y Z
 *   target NAME            aim NAME_OF_SYSTEM     fire primary|secondary 0|1
 *   alert 0|1|2            power NAME_OF_SYSTEM PERCENT          selfdestruct
 *   chat TEXT              teamchat TEXT
 *   do attack|phasers|torpedoes|pulse NAME        do hold
 * A "do" stands for every ship until the next; the rest goes with the ship. */

typedef struct {
    const char  *name;          /* of its player */
    bot_target_t ship;
} bot_seen_t;

typedef struct {
    f32  throttle;              /* part of full speed, set by "fly" */
    f32  turn;                  /* part of the fastest turn, to the right */
    f32  yaw;                   /* how fast it turns now, radians a second */
    char target[32];            /* who is selected */
    char doing[12];             /* "attack", "phasers", "torpedoes", "pulse"; "" = hold */
    bool primary, secondary;    /* the fire keys held down */
    bool nearest;               /* the "do" goes for whoever is nearest */
} bot_orders_t;

/* A new ship: no speed, no turn, nothing selected, no key held. */
void bot_orders_new_ship(bot_orders_t *o);

/* Do one order. sender is our number in chat. False if it cannot be done as a
 * stock client would do it. */
bool bot_orders_do(bot_orders_t *o, bot_ship_t *s, const char *words,
                   const bot_seen_t *seen, int count, i32 sender,
                   bot_emit_fn emit, void *ctx);

/* Fly and fire for dt seconds. */
void bot_orders_tick(bot_orders_t *o, bot_ship_t *s, const bot_seen_t *seen, int count,
                     f32 dt, bot_emit_fn emit, void *ctx);

#endif /* OPENBC_BOT_ORDERS_H */
