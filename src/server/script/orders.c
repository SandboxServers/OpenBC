#include "orders.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#define ROUND       0.5f        /* seconds in which every ship gets a turn */
#define BUILDS      7           /* blocks of a builder in a turn */
#define MOST_STEPS  20000       /* orders asked in one turn; a script's tree may ask for ever */
#define PLACE_BITS  12          /* of a number; above it how often the place was used */

typedef struct {
    bc_order_kind_t kind;
    i32  id, owner;
    int  parent, first, next;           /* places, -1: none */
    bool gone, active, focus, interruptable;
    int  priority;                      /* in a list: its own; */
    bool done, free_, tried;            /* what the order above notes about it */
    int  current;                       /* the one it is at, -1: none */
    int  status;
    f64  ask_at;
    bool ask_now, asked;
    bc_order_forced_t forced;
    int  loops, loops_left, dormant;
    bool reset_after, check_twice, skip_dormant, ran;
    int  condition[BC_ORDER_CONDITIONS], conditions, table_for;
    u8   table[1 << BC_ORDER_CONDITIONS];
} order_t;

typedef struct { i32 id, owner; int used_by; bool gone, status, active; } condition_t;
typedef struct { int root; bool had_turn, building; } tree_t;

struct bc_orders {
    bc_order_host_t host;
    order_t     order[BC_MAX_ORDERS];
    condition_t condition[BC_MAX_CONDITIONS];
    tree_t      tree[BC_MAX_ORDER_TREES];
    u16         used[BC_MAX_ORDERS], c_used[BC_MAX_CONDITIONS];
    int         from, c_from;           /* look for a free place from here */
    int         asking;                 /* somebody is being asked: nothing is freed */
    bool        to_sweep;
    int         steps;
    f64         now;
};

/* ---- Places ---- */

#define CONDITION_BIT 0x40000000

static i32 number(int place, u16 *used, bool condition)
{
    *used = (u16)(*used % 0x3FFF + 1);
    return (i32)((u32)*used << PLACE_BITS | (u32)place) | (condition ? CONDITION_BIT : 0);
}

static int place_of(const bc_orders_t *o, i32 id)
{
    const int at = id & ((1 << PLACE_BITS) - 1);
    if (id <= 0 || id & CONDITION_BIT || at >= BC_MAX_ORDERS) return -1;
    return o->order[at].id == id && !o->order[at].gone ? at : -1;
}

static int condition_of(const bc_orders_t *o, i32 id)
{
    const int at = id & ((1 << PLACE_BITS) - 1);
    if (id <= 0 || !(id & CONDITION_BIT) || at >= BC_MAX_CONDITIONS) return -1;
    return o->condition[at].id == id && !o->condition[at].gone ? at : -1;
}

/* The next one in the same order above that is still there */
static int there(const bc_orders_t *o, int at)
{
    while (at >= 0 && o->order[at].gone) at = o->order[at].next;
    return at;
}
static int first_of(const bc_orders_t *o, int n) { return there(o, o->order[n].first); }
static int next_of(const bc_orders_t *o, int n) { return there(o, o->order[n].next); }
static int count_of(const bc_orders_t *o, int n)
{
    int count = 0;
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k)) count++;
    return count;
}
static int current_of(const bc_orders_t *o, int n)
{
    const int k = o->order[n].current;
    return k >= 0 && !o->order[k].gone ? k : -1;
}

static bool has_script(bc_order_kind_t kind)
{
    return kind == BC_ORDER_PLAIN || kind == BC_ORDER_PREPROCESSING;
}

static void tell(bc_orders_t *o, int n, bc_order_news_t what)
{
    if (!has_script(o->order[n].kind)) return;
    o->asking++;
    o->host.news(o->host.ctx, o->order[n].id, what);
    o->asking--;
}

static void condition_active(bc_orders_t *o, int c, bool active)
{
    o->condition[c].active = active;
    o->asking++;
    o->host.condition(o->host.ctx, o->condition[c].id, active);
    o->asking--;
}

/* ---- What each kind does ---- */

static int  update(bc_orders_t *o, int n);
static void reset(bc_orders_t *o, int n);

static bool interruptable(const bc_orders_t *o, int n)
{
    const order_t *a = &o->order[n];
    while (a->interruptable && a->active) {
        const int k = a->kind == BC_ORDER_PLAIN ? -1 : current_of(o, n);
        if (k < 0) return true;
        n = k;
        a = &o->order[n];
    }
    return a->interruptable;
}

static void lose_focus(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    if (a->kind == BC_ORDER_PLAIN) {
        a->focus = false;
        tell(o, n, BC_ORDER_LOST_FOCUS);
        return;
    }
    const int k = current_of(o, n);
    if (k >= 0 && o->order[k].focus) lose_focus(o, k);
    a->focus = false;
    tell(o, n, BC_ORDER_LOST_FOCUS);
}

static void get_focus(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    a->focus = true;
    if (a->kind == BC_ORDER_PLAIN) a->ask_at = o->now;
    if (a->kind == BC_ORDER_PREPROCESSING || a->kind == BC_ORDER_BUILDER) a->ask_at = 0.0;
    tell(o, n, BC_ORDER_GOT_FOCUS);
}

static void set_active(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    a->active = true;
    tell(o, n, BC_ORDER_ACTIVE);
    const int now_at = current_of(o, n);
    switch (a->kind) {
    case BC_ORDER_PRIORITIES:
        for (int k = first_of(o, n); k >= 0; k = next_of(o, k)) {
            if (!o->order[k].done && !o->order[k].active) set_active(o, k);
            if (k == now_at) break;
        }
        break;
    case BC_ORDER_RANDOM:
        reset(o, n);
        break;
    case BC_ORDER_CONDITIONAL:
        if (now_at >= 0 && a->status == BC_US_ACTIVE && !o->order[now_at].active)
            set_active(o, now_at);
        for (int i = 0; i < a->conditions; i++)
            if (!o->condition[a->condition[i]].gone) condition_active(o, a->condition[i], true);
        break;
    case BC_ORDER_SEQUENCE: case BC_ORDER_PREPROCESSING: case BC_ORDER_BUILDER:
        if (now_at >= 0 && !o->order[now_at].active) set_active(o, now_at);
        break;
    default: break;
    }
}

static void set_inactive(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    /* The original's random order goes on calling itself active. */
    if (a->kind != BC_ORDER_RANDOM) a->active = false;
    tell(o, n, BC_ORDER_INACTIVE);
    if (a->kind == BC_ORDER_PREPROCESSING || a->kind == BC_ORDER_BUILDER) a->ask_at = 0.0;
    if (a->kind == BC_ORDER_PRIORITIES) {
        for (int k = first_of(o, n); k >= 0; k = next_of(o, k))
            if (o->order[k].active) set_inactive(o, k);
    } else {
        const int k = current_of(o, n);
        if (k >= 0 && o->order[k].active) set_inactive(o, k);
    }
    if (a->kind == BC_ORDER_CONDITIONAL)
        for (int i = 0; i < a->conditions; i++)
            if (!o->condition[a->condition[i]].gone) condition_active(o, a->condition[i], false);
    if (a->kind == BC_ORDER_SEQUENCE && a->reset_after) reset(o, n);
}

static bool out_of_steps(bc_orders_t *o) { return ++o->steps > MOST_STEPS; }

static bool dormant(bc_orders_t *o, int n)
{
    const order_t *a = &o->order[n];
    if (out_of_steps(o)) return false;
    const int now_at = current_of(o, n);
    int k, count = 0;
    switch (a->kind) {
    case BC_ORDER_PRIORITIES:
        if (a->active && now_at >= 0 && !interruptable(o, now_at)) return false;
        for (k = first_of(o, n); k >= 0; k = next_of(o, k)) {
            if (o->order[k].done) continue;
            if (!dormant(o, k)) return false;
            count++;
        }
        return count > 0;
    case BC_ORDER_SEQUENCE:
        for (k = first_of(o, n); k >= 0; k = next_of(o, k), count++)
            if (!dormant(o, k)) return false;
        return count > 0;
    case BC_ORDER_RANDOM:
        return now_at >= 0 && dormant(o, now_at);
    case BC_ORDER_CONDITIONAL:
        if (a->active && now_at >= 0 && o->order[now_at].active && !interruptable(o, now_at))
            return false;
        if (a->status == BC_US_DORMANT) return true;
        return a->status == BC_US_ACTIVE && now_at >= 0 && dormant(o, now_at);
    case BC_ORDER_PREPROCESSING: case BC_ORDER_BUILDER:
        if (a->forced != BC_FDS_NORMAL) return a->forced == BC_FDS_TRUE;
        if (a->status == BC_PS_SKIP_DORMANT && !a->ask_now)
            return !(a->active && now_at >= 0 && !interruptable(o, now_at));
        return now_at >= 0 && dormant(o, now_at);
    default: return false;
    }
}

static void sequence_at(bc_orders_t *o, int n, int k)
{
    const int was = current_of(o, n);
    if (was >= 0) {
        if (o->order[was].focus) lose_focus(o, was);
        if (o->order[was].active) set_inactive(o, was);
    }
    o->order[n].current = k;
    if (k >= 0) {
        reset(o, k);
        set_active(o, k);
    }
}

static void random_at(bc_orders_t *o, int n, int k)
{
    const int was = current_of(o, n);
    if (was >= 0 && o->order[was].active) set_inactive(o, was);
    o->order[n].current = k;
    if (o->order[n].active && k >= 0) {
        set_active(o, k);
        reset(o, k);
    }
    o->order[n].ran = false;
}

static bool random_next(bc_orders_t *o, int n)
{
    random_at(o, n, -1);
    int left = 0;
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k)) left += o->order[k].free_;
    while (left > 0) {
        int nth = o->host.random(o->host.ctx, left), k = first_of(o, n);
        for (; k >= 0; k = next_of(o, k)) if (o->order[k].free_ && nth-- == 0) break;
        if (k < 0) return false;
        if (!dormant(o, k)) {
            random_at(o, n, k);
            return true;
        }
        o->order[k].free_ = false;
        o->order[n].dormant++;
        left--;
    }
    return false;
}

static void reset(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    if (out_of_steps(o)) return;
    int k;
    switch (a->kind) {
    case BC_ORDER_PLAIN:
        tell(o, n, BC_ORDER_RESET);
        a->ask_at = 0.0;
        break;
    case BC_ORDER_PRIORITIES: {
        bool before = true;
        for (k = first_of(o, n); k >= 0; k = next_of(o, k)) {
            reset(o, k);
            o->order[k].done = false;
            if (a->active && before && !o->order[k].active) set_active(o, k);
            if (k == a->current) before = false;
        }
        break;
    }
    case BC_ORDER_SEQUENCE:
        a->loops_left = a->loops;
        sequence_at(o, n, -1);
        break;
    case BC_ORDER_RANDOM:
        for (k = first_of(o, n); k >= 0; k = next_of(o, k)) o->order[k].free_ = true;
        a->dormant = 0;
        random_at(o, n, -1);
        break;
    default:
        tell(o, n, BC_ORDER_RESET);
        k = current_of(o, n);
        if (k >= 0) reset(o, k);
        break;
    }
}

static int update_priorities(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    int asleep = 0;
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k)) {
        order_t *b = &o->order[k];
        if (b->done) continue;
        if (!b->active) set_active(o, k);
        if (k != a->current) {
            const int was = current_of(o, n);
            if (was >= 0 && !interruptable(o, was)) continue;
            if (dormant(o, k)) {
                asleep++;
                continue;
            }
            if (was >= 0 && o->order[was].focus) lose_focus(o, was);
            a->current = k;
            if (!b->active) set_active(o, k);
        }
        if (!b->focus) get_focus(o, k);
        const int status = update(o, k);
        if (status == BC_US_ACTIVE) {
            for (int j = next_of(o, k); j >= 0; j = next_of(o, j))
                if (o->order[j].active) set_inactive(o, j);
            return BC_US_ACTIVE;
        }
        if (status == BC_US_DONE) b->done = true;
        if (status == BC_US_DORMANT) asleep++;
        if (b->focus) lose_focus(o, k);
        if (k == a->current) a->current = -1;
    }
    return asleep ? BC_US_DORMANT : BC_US_DONE;
}

static int update_sequence(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    for (int again = 0; ; again++) {
        int asked = 0, asleep = 0;
        const int count = count_of(o, n);
        while (count > 0 && a->loops_left != 0 && asked < count) {
            if (current_of(o, n) < 0) sequence_at(o, n, first_of(o, n));
            const int k = current_of(o, n);
            if (k < 0) break;
            if (!o->order[k].focus) get_focus(o, k);
            const int status = update(o, k);
            asked++;
            if (status != BC_US_DONE && (status != BC_US_DORMANT || !a->skip_dormant))
                return BC_US_ACTIVE;
            lose_focus(o, k);
            if (status == BC_US_DORMANT) asleep++;
            const int then = next_of(o, k);
            if (then >= 0) sequence_at(o, n, then);
            else if (a->loops_left < 0 || --a->loops_left > 0) sequence_at(o, n, first_of(o, n));
        }
        if (asleep) return BC_US_DORMANT;
        if (!a->check_twice || again) return BC_US_DONE;
    }
}

static int update_random(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    if (current_of(o, n) < 0 && !random_next(o, n)) return a->dormant ? BC_US_DORMANT : BC_US_DONE;
    do {
        const int k = current_of(o, n);
        if (k < 0) break;
        if (!o->order[k].active) set_active(o, k);
        if (!o->order[k].focus) get_focus(o, k);
        const int status = update(o, k);
        if (status == BC_US_ACTIVE) a->ran = true;
        if (status != BC_US_DORMANT && status != BC_US_DONE) return status;
        if (status == BC_US_DORMANT) a->dormant++;
        lose_focus(o, k);
        set_inactive(o, k);
        if (a->ran) return status;
        o->order[k].free_ = false;
    } while (random_next(o, n));
    return a->dormant ? BC_US_DORMANT : BC_US_DONE;
}

static int inner(bc_orders_t *o, int k)
{
    if (!o->order[k].focus) get_focus(o, k);
    return update(o, k);
}

static int update_conditional(bc_orders_t *o, int n)
{
    const order_t *a = &o->order[n];
    const int k = current_of(o, n);
    if (k < 0) return a->status == BC_US_ACTIVE ? BC_US_DONE : a->status;
    if (a->status != BC_US_ACTIVE && (!o->order[k].active || interruptable(o, k))) return a->status;
    if (!o->order[k].active) set_active(o, k);
    return inner(o, k);
}

static void build(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    o->asking++;
    const bool built = o->host.build(o->host.ctx, a->id);
    o->asking--;
    a->status = built ? BC_PS_SKIP_ACTIVE : BC_PS_DONE;
}

static int update_preprocessing(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    if (a->ask_now || o->now >= a->ask_at) {
        a->ask_now = false;
        if (a->kind == BC_ORDER_BUILDER) {
            if (current_of(o, n) < 0) {             /* one that failed isn't tried again */
                if (a->status != BC_PS_DONE) build(o, n);
            } else {
                a->ask_at = DBL_MAX;
                a->status = BC_PS_NORMAL;
            }
        } else {
            int answer = a->status;
            o->asking++;
            if (o->host.update(o->host.ctx, a->id, &answer)) a->status = answer;
            const f32 wait = o->host.again_in(o->host.ctx, a->id);
            o->asking--;
            if (wait >= 0.0f) a->ask_at = o->now + (f64)wait;
            /* Asking for another go in its own update is forgotten, as there. */
            a->ask_now = false;
        }
    }
    const int k = current_of(o, n);
    if (k >= 0 && ((o->order[k].active && !interruptable(o, k)) || a->status == BC_PS_NORMAL))
        return inner(o, k);
    return a->status == BC_PS_NORMAL || a->status == BC_PS_SKIP_ACTIVE ? BC_US_ACTIVE :
           a->status == BC_PS_SKIP_DORMANT ? BC_US_DORMANT : BC_US_DONE;
}

static int update(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    if (out_of_steps(o)) return BC_US_ACTIVE;
    switch (a->kind) {
    case BC_ORDER_PLAIN:
        if (o->now >= a->ask_at) {
            int answer = BC_US_DONE;
            o->asking++;
            if (!o->host.update(o->host.ctx, a->id, &answer)) answer = BC_US_DONE;
            const f32 wait = answer == BC_US_DONE ? -1.0f : o->host.again_in(o->host.ctx, a->id);
            o->asking--;
            if (answer != BC_US_DONE) a->ask_at = o->now + (wait > 0.0f ? (f64)wait : 0.0);
            a->status = answer;
        }
        return a->status;
    case BC_ORDER_PRIORITIES:  return update_priorities(o, n);
    case BC_ORDER_SEQUENCE:    return update_sequence(o, n);
    case BC_ORDER_RANDOM:      return update_random(o, n);
    case BC_ORDER_CONDITIONAL: return update_conditional(o, n);
    case BC_ORDER_PREPROCESSING: case BC_ORDER_BUILDER: return update_preprocessing(o, n);
    default: return BC_US_DONE;
    }
}

/* ---- Making and taking away ---- */

bc_orders_t *bc_orders_new(const bc_order_host_t *host)
{
    bc_orders_t *o = calloc(1, sizeof(*o));
    if (!o) return NULL;
    o->host = *host;
    for (int i = 0; i < BC_MAX_ORDER_TREES; i++) o->tree[i].root = -1;
    return o;
}

void bc_orders_free(bc_orders_t *o) { free(o); }

i32 bc_order_make(bc_orders_t *o, bc_order_kind_t kind, i32 owner)
{
    if (kind <= BC_ORDER_NONE || kind > BC_ORDER_BUILDER) return 0;
    for (int i = 0; i < BC_MAX_ORDERS; i++) {
        const int at = (o->from + i) % BC_MAX_ORDERS;
        order_t *a = &o->order[at];
        if (a->id) continue;
        memset(a, 0, sizeof(*a));
        a->kind = kind;
        a->owner = owner;
        a->parent = a->first = a->next = a->current = -1;
        a->interruptable = a->free_ = true;
        a->loops = a->loops_left = 1;
        a->status = kind == BC_ORDER_PLAIN ? BC_US_DONE :
                    kind == BC_ORDER_CONDITIONAL ? BC_US_INVALID : BC_PS_NORMAL;
        a->id = number(at, &o->used[at], false);
        o->from = at + 1;
        return a->id;
    }
    return 0;
}

i32 bc_condition_make(bc_orders_t *o, i32 owner)
{
    for (int i = 0; i < BC_MAX_CONDITIONS; i++) {
        const int at = (o->c_from + i) % BC_MAX_CONDITIONS;
        condition_t *c = &o->condition[at];
        if (c->id) continue;
        *c = (condition_t){ .owner = owner, .active = true };
        c->id = number(at, &o->c_used[at], true);
        o->c_from = at + 1;
        return c->id;
    }
    return 0;
}

static void sweep(bc_orders_t *o)
{
    if (o->asking || !o->to_sweep) return;
    o->to_sweep = false;
    for (int i = 0; i < BC_MAX_ORDER_TREES; i++)
        if (o->tree[i].root >= 0 && o->order[o->tree[i].root].gone) o->tree[i].root = -1;
    for (int i = 0; i < BC_MAX_ORDERS; i++) {
        order_t *a = &o->order[i];
        if (!a->id || a->gone) continue;
        for (int *to = &a->first; *to >= 0; )
            if (o->order[*to].gone) *to = o->order[*to].next;
            else to = &o->order[*to].next;
        if (a->current >= 0 && o->order[a->current].gone) a->current = -1;
    }
    for (int i = 0; i < BC_MAX_ORDERS; i++) {
        if (!o->order[i].id || !o->order[i].gone) continue;
        const i32 id = o->order[i].id;
        o->order[i].id = 0;
        o->host.gone(o->host.ctx, id);
    }
    for (int i = 0; i < BC_MAX_CONDITIONS; i++) {
        if (!o->condition[i].id || !o->condition[i].gone) continue;
        const i32 id = o->condition[i].id;
        o->condition[i].id = 0;
        o->host.gone(o->host.ctx, id);
    }
}

static void drop(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    if (a->gone) return;
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k)) drop(o, k);
    a->gone = o->to_sweep = true;
    /* A condition nobody has any more goes too. */
    for (int i = 0; i < a->conditions; i++) {
        condition_t *c = &o->condition[a->condition[i]];
        if (!c->gone && --c->used_by <= 0) c->gone = true;
    }
}

/* It is told that it is over, and goes */
static void end(bc_orders_t *o, int n)
{
    if (o->order[n].focus) lose_focus(o, n);
    if (o->order[n].active) set_inactive(o, n);
    drop(o, n);
}

void bc_orders_forget(bc_orders_t *o, i32 owner)
{
    for (int i = 0; i < BC_MAX_ORDERS; i++)
        if (o->order[i].id && o->order[i].owner == owner) drop(o, i);
    for (int i = 0; i < BC_MAX_CONDITIONS; i++)
        if (o->condition[i].id && o->condition[i].owner == owner && o->condition[i].used_by <= 0)
            o->condition[i].gone = o->to_sweep = true;
    sweep(o);
}

void bc_condition_drop(bc_orders_t *o, i32 id)
{
    const int c = condition_of(o, id);
    if (c < 0) return;
    o->condition[c].gone = o->to_sweep = true;
    sweep(o);
}
void bc_condition_used(bc_orders_t *o, i32 id, bool more)
{
    const int c = condition_of(o, id);
    if (c < 0) return;
    o->condition[c].used_by += more ? 1 : -1;
    if (!more && o->condition[c].used_by <= 0) bc_condition_drop(o, id);
}

/* ---- What scripts ask and say ---- */

bc_order_kind_t bc_order_kind(const bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    return n < 0 ? BC_ORDER_NONE : o->order[n].kind;
}
i32 bc_order_owner(const bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    return n < 0 ? 0 : o->order[n].owner;
}
bool bc_order_active(const bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    return n >= 0 && o->order[n].active;
}
bool bc_order_focus(const bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    return n >= 0 && o->order[n].focus;
}
bool bc_order_dormant(bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    if (!o->asking) o->steps = 0;
    return n >= 0 && dormant(o, n);
}

static int tree_from(const bc_orders_t *o, int n, bool focus, i32 *out, int most)
{
    if (most <= 0 || (focus && !o->order[n].focus)) return 0;
    int count = 0;
    out[count++] = o->order[n].id;
    /* The original's random order tells of all below the one it is at. */
    if (o->order[n].kind == BC_ORDER_RANDOM && focus) {
        for (int k = first_of(o, n); k >= 0; k = next_of(o, k))
            if (o->order[k].focus) count += tree_from(o, k, false, out + count, most - count);
        return count;
    }
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k))
        count += tree_from(o, k, focus, out + count, most - count);
    return count;
}

int bc_order_tree(const bc_orders_t *o, i32 id, bool focus, i32 *out, int most)
{
    const int n = place_of(o, id);
    return n < 0 ? 0 : tree_from(o, n, focus, out, most);
}

static int height(const bc_orders_t *o, int n)
{
    int most = 0;
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k)) {
        const int h = height(o, k);
        if (h > most) most = h;
    }
    return most + 1;
}

bool bc_order_put(bc_orders_t *o, i32 into, i32 id, int priority)
{
    const int n = place_of(o, into), k = place_of(o, id);
    if (n < 0 || k < 0 || o->order[k].parent >= 0 || o->order[n].kind == BC_ORDER_PLAIN ||
        o->order[k].owner != o->order[n].owner)
        return false;
    for (int i = 0; i < BC_MAX_ORDER_TREES; i++) if (o->tree[i].root == k) return false;
    int depth = height(o, k);
    for (int p = n; p >= 0; p = o->order[p].parent, depth++) if (p == k) return false;
    if (depth > BC_ORDER_DEPTH) return false;
    order_t *a = &o->order[n], *b = &o->order[k];
    if (a->kind >= BC_ORDER_CONDITIONAL) {
        const int was = current_of(o, n);
        if (was >= 0) drop(o, was);
    }
    int *to = &a->first;
    while (*to >= 0 && (a->kind != BC_ORDER_PRIORITIES || o->order[*to].priority <= priority))
        to = &o->order[*to].next;
    b->next = *to;
    b->parent = n;
    b->priority = priority;
    *to = k;
    if (a->kind >= BC_ORDER_CONDITIONAL) a->current = k;
    if (a->kind == BC_ORDER_RANDOM) {
        for (int i = first_of(o, n); i >= 0; i = next_of(o, i)) o->order[i].free_ = true;
        a->dormant = 0;
    }
    sweep(o);
    return true;
}

bool bc_order_take(bc_orders_t *o, i32 from, i32 id)
{
    const int n = place_of(o, from), k = place_of(o, id);
    if (n < 0 || k < 0 || o->order[k].parent != n) return false;
    if (o->order[n].current == k) o->order[n].current = -1;
    end(o, k);
    sweep(o);
    return true;
}

i32 bc_order_of_priority(const bc_orders_t *o, i32 of, int priority)
{
    const int n = place_of(o, of);
    if (n < 0) return 0;
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k))
        if (o->order[k].priority == priority) return o->order[k].id;
    return 0;
}

void bc_order_interruptable(bc_orders_t *o, i32 id, bool yes)
{
    const int n = place_of(o, id);
    if (n >= 0) o->order[n].interruptable = yes;
}

void bc_order_sequence(bc_orders_t *o, i32 id, const int *loops, const bool *reset_after,
                       const bool *check_twice, const bool *skip_dormant)
{
    const int n = place_of(o, id);
    if (n < 0) return;
    if (loops) o->order[n].loops = o->order[n].loops_left = *loops;
    if (reset_after) o->order[n].reset_after = *reset_after;
    if (check_twice) o->order[n].check_twice = *check_twice;
    if (skip_dormant) o->order[n].skip_dormant = *skip_dormant;
}

void bc_order_ask_now(bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    if (n >= 0) o->order[n].ask_now = true;
}
void bc_order_force(bc_orders_t *o, i32 id, bc_order_forced_t how)
{
    const int n = place_of(o, id);
    if (n >= 0) o->order[n].forced = how;
}
void bc_order_said(bc_orders_t *o, i32 id, bc_order_pre_t answer)
{
    const int n = place_of(o, id);
    if (n >= 0 && o->order[n].kind >= BC_ORDER_PREPROCESSING) o->order[n].status = answer;
}
void bc_order_reset(bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    if (n < 0) return;
    if (!o->asking) o->steps = 0;
    reset(o, n);
    sweep(o);
}

/* ---- Conditions ---- */

static void judge(bc_orders_t *o, int n)
{
    order_t *a = &o->order[n];
    int which = 0;
    a->status = BC_US_INVALID;
    if (a->conditions != a->table_for) return;
    for (int i = 0; i < a->conditions; i++) which |= o->condition[a->condition[i]].status << i;
    a->status = a->table[which];
}

bool bc_order_condition(bc_orders_t *o, i32 id, i32 condition)
{
    const int n = place_of(o, id), c = condition_of(o, condition);
    if (n < 0 || c < 0 || o->order[n].kind != BC_ORDER_CONDITIONAL ||
        o->order[n].conditions >= BC_ORDER_CONDITIONS)
        return false;
    if (!o->condition[c].owner) o->condition[c].owner = o->order[n].owner;
    if (o->condition[c].owner != o->order[n].owner) return false;
    o->order[n].condition[o->order[n].conditions++] = c;
    o->condition[c].used_by++;
    return true;
}

int bc_order_condition_count(const bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    return n < 0 ? 0 : o->order[n].conditions;
}
i32 bc_order_condition_at(const bc_orders_t *o, i32 id, int i)
{
    const int n = place_of(o, id);
    if (n < 0 || i < 0 || i >= o->order[n].conditions) return 0;
    return o->condition[o->order[n].condition[i]].id;
}

void bc_order_table(bc_orders_t *o, i32 id, const u8 *status, int conditions)
{
    const int n = place_of(o, id);
    if (n < 0 || conditions < 0 || conditions > BC_ORDER_CONDITIONS) return;
    o->order[n].table_for = conditions;
    for (int i = 0; i < 1 << conditions; i++)
        o->order[n].table[i] = status[i] > BC_US_INVALID ? BC_US_INVALID : status[i];
    judge(o, n);
}

bool bc_condition_there(const bc_orders_t *o, i32 id) { return condition_of(o, id) >= 0; }
bool bc_condition_status(const bc_orders_t *o, i32 id)
{
    const int c = condition_of(o, id);
    return c >= 0 && o->condition[c].status;
}
bool bc_condition_active(const bc_orders_t *o, i32 id)
{
    const int c = condition_of(o, id);
    return c >= 0 && o->condition[c].active;
}

void bc_condition_set(bc_orders_t *o, i32 id, bool status)
{
    const int c = condition_of(o, id);
    if (c < 0 || o->condition[c].status == status) return;
    o->condition[c].status = status;
    if (o->condition[c].used_by <= 0) return;
    for (int n = 0; n < BC_MAX_ORDERS; n++) {
        const order_t *a = &o->order[n];
        if (!a->id || a->gone || a->kind != BC_ORDER_CONDITIONAL) continue;
        for (int i = 0; i < a->conditions; i++)
            if (a->condition[i] == c) {
                judge(o, n);
                break;
            }
    }
}

/* ---- Whose turn it is ---- */

i32 bc_orders_of(const bc_orders_t *o, i32 owner)
{
    for (int i = 0; i < BC_MAX_ORDER_TREES; i++) {
        const int n = o->tree[i].root;
        if (n >= 0 && !o->order[n].gone && o->order[n].owner == owner) return o->order[n].id;
    }
    return 0;
}

bool bc_orders_give(bc_orders_t *o, i32 id)
{
    const int n = place_of(o, id);
    if (n < 0 || o->order[n].parent >= 0) return false;
    const i32 before = bc_orders_of(o, o->order[n].owner);
    if (before == id) return true;
    if (before) {
        end(o, place_of(o, before));
        sweep(o);
    }
    for (int i = 0; i < BC_MAX_ORDER_TREES; i++) {
        if (o->tree[i].root >= 0) continue;
        o->tree[i] = (tree_t){ .root = n, .building = true };
        return true;
    }
    return false;
}

/* The next builder without its order, or -1 */
static int builder_in(const bc_orders_t *o, int n)
{
    if (o->order[n].kind == BC_ORDER_BUILDER && current_of(o, n) < 0 &&
        o->order[n].status != BC_PS_DONE)
        return n;
    for (int k = first_of(o, n); k >= 0; k = next_of(o, k)) {
        const int found = builder_in(o, k);
        if (found >= 0) return found;
    }
    return -1;
}

static void turn(bc_orders_t *o, tree_t *t)
{
    const int n = t->root;
    const i32 owner = o->order[n].owner, id = o->order[n].id;
    o->steps = 0;
    o->asking++;
    if (t->building) {
        int built = 0;
        for (int b = builder_in(o, n); b >= 0 && built < BUILDS; b = builder_in(o, n), built++)
            build(o, b);
        if (!built) t->building = false;
        o->asking--;
        sweep(o);
        return;
    }
    if (!o->order[n].active) set_active(o, n);
    if (!o->order[n].focus) get_focus(o, n);
    const int status = update(o, n);
    const bool there_yet = !o->order[n].gone, over = status == BC_US_DONE;
    if (there_yet && over) end(o, n);
    if (there_yet && (over || status == BC_US_DORMANT))
        o->host.over(o->host.ctx, owner, id, over);
    o->asking--;
    sweep(o);
}

void bc_orders_tick(bc_orders_t *o, f64 now, f32 dt)
{
    int count = 0;
    o->now = now;
    for (int i = 0; i < BC_MAX_ORDER_TREES; i++) count += o->tree[i].root >= 0;
    if (!count) return;
    /* What is left over of a turn is lost, as in the game. */
    int turns = dt > 0.0f ? (int)((f32)count * dt / ROUND) : 1;
    if (turns < 1) turns = 1;
    if (turns > count) turns = count;
    for (int k = 0, renewed = 0; k < turns; ) {
        int i = 0;
        while (i < BC_MAX_ORDER_TREES && (o->tree[i].root < 0 || o->tree[i].had_turn)) i++;
        if (i == BC_MAX_ORDER_TREES) {
            if (renewed++) return;
            for (i = 0; i < BC_MAX_ORDER_TREES; i++) o->tree[i].had_turn = false;
            continue;
        }
        if (!o->host.may_go_on(o->host.ctx)) return;
        o->tree[i].had_turn = true;
        turn(o, &o->tree[i]);
        k++;
    }
}
