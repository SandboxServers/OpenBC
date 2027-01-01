#ifndef OPENBC_ORDERS_H
#define OPENBC_ORDERS_H

/* The orders of ships without a player: trees a script builds out of a few kinds, of which
 * the leaves are scripts that fly. What is asked when, and what an answer leads to, is as in
 * the original, its oddities included, as the scripts were written against them.
 *
 * Nothing here knows a script or a ship: what a script has to say comes through the host.
 * It may do everything below while it is asked. What it takes away then stays until nobody
 * is asked any more; it is gone for everybody else at once. */

#include "openbc/types.h"

#include <stdbool.h>

#define BC_MAX_ORDERS       4096        /* of all ships together */
#define BC_MAX_CONDITIONS   4096        /* sixteen ships with a mod's orders have about 1,500 */
#define BC_MAX_ORDER_TREES  128
#define BC_ORDER_CONDITIONS 8           /* a conditional order has */
#define BC_ORDER_DEPTH      40

typedef enum {
    BC_ORDER_NONE, BC_ORDER_PLAIN, BC_ORDER_PRIORITIES, BC_ORDER_SEQUENCE, BC_ORDER_RANDOM,
    BC_ORDER_CONDITIONAL, BC_ORDER_PREPROCESSING, BC_ORDER_BUILDER
} bc_order_kind_t;

typedef enum { BC_US_ACTIVE, BC_US_DONE, BC_US_DORMANT, BC_US_INVALID } bc_order_status_t;
typedef enum { BC_PS_NORMAL, BC_PS_SKIP_ACTIVE, BC_PS_SKIP_DORMANT, BC_PS_DONE } bc_order_pre_t;
typedef enum { BC_FDS_NORMAL, BC_FDS_TRUE, BC_FDS_FALSE } bc_order_forced_t;

typedef enum {
    BC_ORDER_ACTIVE, BC_ORDER_INACTIVE, BC_ORDER_GOT_FOCUS, BC_ORDER_LOST_FOCUS, BC_ORDER_RESET
} bc_order_news_t;

typedef struct {
    void *ctx;
    /* A plain order's update gives a status, a preprocessing one's what to do with the one in
     * it. False: the script failed. */
    bool (*update)(void *ctx, i32 order, int *answer);
    f32  (*again_in)(void *ctx, i32 order);     /* seconds; below 0: whenever it's asked */
    void (*news)(void *ctx, i32 order, bc_order_news_t what);
    void (*condition)(void *ctx, i32 condition, bool active);
    int  (*random)(void *ctx, int below);
    /* A builder's next block: false when one can't be built. After the last one it has its
     * order (bc_order_put). */
    bool (*build)(void *ctx, i32 order);
    void (*gone)(void *ctx, i32 id);            /* order or condition: forget its script */
    /* A whole tree is over, or says it has nothing to do for now. */
    void (*over)(void *ctx, i32 owner, i32 order, bool for_good);
    bool (*may_go_on)(void *ctx);               /* is there time for one more ship? */
} bc_order_host_t;

typedef struct bc_orders bc_orders_t;

bc_orders_t *bc_orders_new(const bc_order_host_t *host);
void         bc_orders_free(bc_orders_t *o);

/* 0: there are too many. Whatever belongs to an owner goes with it. A condition of owner 0
 * belongs to nobody until an order takes it. */
i32  bc_order_make(bc_orders_t *o, bc_order_kind_t kind, i32 owner);
i32  bc_condition_make(bc_orders_t *o, i32 owner);
void bc_orders_forget(bc_orders_t *o, i32 owner);
/* Somebody but an order has it too, or no longer: it goes with the last who does. One nobody
 * ever had stays, as in the game, until it is dropped. */
void bc_condition_used(bc_orders_t *o, i32 id, bool more);
void bc_condition_drop(bc_orders_t *o, i32 id);

bc_order_kind_t bc_order_kind(const bc_orders_t *o, i32 id);       /* NONE: there is no such */
i32  bc_order_owner(const bc_orders_t *o, i32 id);
bool bc_order_active(const bc_orders_t *o, i32 id);
bool bc_order_focus(const bc_orders_t *o, i32 id);
bool bc_order_dormant(bc_orders_t *o, i32 id);
/* This one and all below it; with `focus` only those that have it. Returns how many. */
int  bc_order_tree(const bc_orders_t *o, i32 id, bool focus, i32 *out, int most);

/* One order into another: at the end, or by its priority, the lowest first. A conditional,
 * preprocessing or builder order has one, and loses the one before. False: it belongs to
 * another already or to another ship, would hold itself, or lies too deep. */
bool bc_order_put(bc_orders_t *o, i32 into, i32 id, int priority);
bool bc_order_take(bc_orders_t *o, i32 from, i32 id);               /* and it is gone */
i32  bc_order_of_priority(const bc_orders_t *o, i32 of, int priority);

void bc_order_interruptable(bc_orders_t *o, i32 id, bool yes);
void bc_order_sequence(bc_orders_t *o, i32 id, const int *loops, const bool *reset,
                       const bool *check_twice, const bool *skip_dormant);  /* NULL: as it is */
void bc_order_ask_now(bc_orders_t *o, i32 id);
void bc_order_force(bc_orders_t *o, i32 id, bc_order_forced_t dormant);
void bc_order_said(bc_orders_t *o, i32 id, bc_order_pre_t answer);
void bc_order_reset(bc_orders_t *o, i32 id);

/* Conditions. The table is made by asking for every combination, the first condition in the
 * lowest bit; what isn't a status counts as invalid. */
bool bc_order_condition(bc_orders_t *o, i32 id, i32 condition);
int  bc_order_condition_count(const bc_orders_t *o, i32 id);
i32  bc_order_condition_at(const bc_orders_t *o, i32 id, int i);
void bc_order_table(bc_orders_t *o, i32 id, const u8 *status, int conditions);
bool bc_condition_there(const bc_orders_t *o, i32 id);
bool bc_condition_status(const bc_orders_t *o, i32 id);
bool bc_condition_active(const bc_orders_t *o, i32 id);
void bc_condition_set(bc_orders_t *o, i32 id, bool status);

/* A ship's orders: they get their turn from now on. The ones before are over. */
bool bc_orders_give(bc_orders_t *o, i32 id);
i32  bc_orders_of(const bc_orders_t *o, i32 owner);                 /* 0: it has none */
/* All ships get a turn each half second, spread evenly. */
void bc_orders_tick(bc_orders_t *o, f64 now, f32 dt);

#endif
