/* The orders of a computer ship: who is asked, in which sequence, and what the answers lead
 * to. The scripts are stood in for by answers set beforehand; what happened is written down
 * as a line of short words. */
#include "test_util.h"
#include "../src/server/script/orders.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define SHIP 7
#define FEW  64

typedef struct { i32 id; char name; int answer; f32 wait; bool fails; } leaf_t;
static leaf_t g_leaf[FEW];
static int    g_leaves, g_gone, g_random, g_blocks, g_over;
static bool   g_over_for_good, g_time = true, g_tell_all;
static char   g_said[4000];
static i32    g_take_from, g_take, g_forget;      /* done while A is asked */
static bc_orders_t *g_o;
static f64    g_now;

static void say(const char *fmt, ...)
{
    const size_t at = strlen(g_said);
    va_list ap;
    va_start(ap, fmt);
    if (at < sizeof(g_said) - 40) vsnprintf(g_said + at, sizeof(g_said) - at, fmt, ap);
    va_end(ap);
}
static bool said(const char *what)
{
    const bool same = strcmp(g_said, what) == 0;
    if (!same) printf("\n    said '%s', not '%s' ", g_said, what);
    g_said[0] = '\0';
    return same;
}
static leaf_t *leaf(i32 id)
{
    for (int i = 0; i < g_leaves; i++) if (g_leaf[i].id == id) return &g_leaf[i];
    return NULL;
}
static bool on_update(void *ctx, i32 id, int *answer)
{
    (void)ctx;
    leaf_t *l = leaf(id);
    if (!l) return false;
    say("%c ", l->name);
    if (l->name == 'A' && g_take) bc_order_take(g_o, g_take_from, g_take);
    if (l->name == 'A' && g_forget) bc_orders_forget(g_o, g_forget);
    if (l->fails) return false;
    *answer = l->answer;
    return true;
}
static f32 on_again(void *ctx, i32 id) { (void)ctx; return leaf(id) ? leaf(id)->wait : 0.0f; }
static void on_news(void *ctx, i32 id, bc_order_news_t what)
{
    (void)ctx;
    if (g_tell_all && leaf(id)) say("%c%c ", leaf(id)->name, "+-fl0"[what]);
}
static void on_condition(void *ctx, i32 id, bool active)
{
    (void)ctx; (void)id;
    if (g_tell_all) say("c%c ", active ? '+' : '-');
}
static int on_random(void *ctx, int below) { (void)ctx; return g_random % below; }
static bool on_build(void *ctx, i32 id)
{
    (void)ctx;
    say("b%d ", g_blocks);
    if (g_blocks < 0) return false;
    if (--g_blocks == 0) {
        const i32 made = bc_order_make(g_o, BC_ORDER_PLAIN, SHIP);
        g_leaf[g_leaves++] = (leaf_t){ .id = made, .name = 'B', .answer = BC_US_ACTIVE };
        bc_order_put(g_o, id, made, 0);
    }
    return true;
}
static void on_gone(void *ctx, i32 id) { (void)ctx; (void)id; g_gone++; }
static void on_over(void *ctx, i32 owner, i32 order, bool for_good)
{
    (void)ctx; (void)order;
    if (owner >= SHIP) g_over++;
    g_over_for_good = for_good;
}
static bool on_time(void *ctx) { (void)ctx; return g_time; }

static void fresh(void)
{
    const bc_order_host_t host = { NULL, on_update, on_again, on_news, on_condition, on_random,
                                   on_build, on_gone, on_over, on_time };
    bc_orders_free(g_o);
    g_o = bc_orders_new(&host);
    memset(g_leaf, 0, sizeof(g_leaf));
    g_leaves = g_gone = g_random = g_blocks = g_over = 0;
    g_take_from = g_take = g_forget = 0;
    g_time = true;
    g_tell_all = g_over_for_good = false;
    g_said[0] = '\0';
    g_now = 1.0;
}
static i32 made_of(bc_order_kind_t kind, char name, int answer, i32 owner)
{
    const i32 id = bc_order_make(g_o, kind, owner);
    g_leaf[g_leaves++] = (leaf_t){ .id = id, .name = name, .answer = answer };
    return id;
}
static i32 plain(char name, int answer) { return made_of(BC_ORDER_PLAIN, name, answer, SHIP); }
static i32 of(bc_order_kind_t kind) { return bc_order_make(g_o, kind, SHIP); }
static void go(i32 root)                    /* its first turn only looks for something to build */
{
    bc_orders_give(g_o, root);
    bc_orders_tick(g_o, g_now, 0.03f);
}
static void turn(void)
{
    g_now += 1.0;
    bc_orders_tick(g_o, g_now, 0.03f);
}

TEST(the_first_with_something_to_do_does_it)
{
    fresh();
    const i32 list = of(BC_ORDER_PRIORITIES), a = plain('A', BC_US_ACTIVE), b = plain('C', BC_US_ACTIVE);
    ASSERT(bc_order_put(g_o, list, b, 5) && bc_order_put(g_o, list, a, 1));
    ASSERT(bc_order_of_priority(g_o, list, 5) == b && bc_order_of_priority(g_o, list, 1) == a);
    go(list);
    ASSERT(said(""));
    turn();
    ASSERT(said("A ") && bc_order_focus(g_o, a) && !bc_order_active(g_o, b));
    leaf(a)->answer = BC_US_DORMANT;                /* it says so itself, so the next has a go */
    turn();
    ASSERT(said("A C ") && !bc_order_focus(g_o, a) && bc_order_focus(g_o, b));
    leaf(a)->answer = BC_US_DONE;
    turn();
    ASSERT(said("A C "));
    turn();
    ASSERT(said("C "));                             /* what is done isn't asked again */
    leaf(b)->answer = BC_US_DONE;
    turn();
    ASSERT(said("C ") && g_over == 1 && g_over_for_good && g_gone == 3);
    ASSERT(bc_orders_of(g_o, SHIP) == 0);
}

TEST(what_may_not_be_interrupted_goes_on)
{
    fresh();
    const i32 list = of(BC_ORDER_PRIORITIES), a = plain('A', BC_US_DORMANT), b = plain('C', BC_US_ACTIVE);
    bc_order_put(g_o, list, a, 1);
    bc_order_put(g_o, list, b, 2);
    bc_order_interruptable(g_o, b, false);
    go(list);
    turn();
    ASSERT(said("A C "));
    turn();
    ASSERT(said("C "));                             /* the first isn't even asked */
    bc_order_interruptable(g_o, b, true);
    turn();
    ASSERT(said("A C "));
}

TEST(it_is_asked_when_it_said_so)
{
    fresh();
    const i32 a = plain('A', BC_US_ACTIVE);
    leaf(a)->wait = 2.5f;
    go(a);
    turn();
    turn();
    turn();
    ASSERT(said("A "));
    turn();
    ASSERT(said("A "));
    leaf(a)->fails = true;                          /* a script that fails is done */
    turn(); turn(); turn();
    ASSERT(said("A ") && g_over == 1);
}

TEST(a_sequence_goes_through_and_round)
{
    fresh();
    const i32 s = of(BC_ORDER_SEQUENCE), a = plain('A', BC_US_DONE), b = plain('C', BC_US_ACTIVE);
    const int twice = 2;
    bc_order_put(g_o, s, a, 0);
    bc_order_put(g_o, s, b, 0);
    bc_order_sequence(g_o, s, &twice, NULL, NULL, NULL);
    go(s);
    turn();
    ASSERT(said("A C "));
    turn();
    ASSERT(said("C "));
    leaf(b)->answer = BC_US_DONE;
    turn();
    /* Each once in a turn; and where all of them were done it is, with a round left or not,
     * unless it is to look twice. */
    ASSERT(said("C A ") && g_over == 1);
}

TEST(a_sequence_for_ever_looks_twice)
{
    fresh();
    const i32 s = of(BC_ORDER_SEQUENCE), a = plain('A', BC_US_DONE);
    const int always = -1;
    const bool yes = true;
    bc_order_put(g_o, s, a, 0);
    bc_order_sequence(g_o, s, &always, NULL, &yes, NULL);
    go(s);
    turn();
    ASSERT(said("A A ") && g_over == 1);
}

TEST(a_sequence_waits_for_one_with_nothing_to_do_or_skips_it)
{
    fresh();
    const i32 s = of(BC_ORDER_SEQUENCE), a = plain('A', BC_US_DORMANT), b = plain('C', BC_US_ACTIVE);
    const bool yes = true;
    bc_order_put(g_o, s, a, 0);
    bc_order_put(g_o, s, b, 0);
    go(s);
    turn();
    ASSERT(said("A "));
    bc_order_sequence(g_o, s, NULL, NULL, NULL, &yes);
    turn();
    ASSERT(said("A C "));
}

TEST(a_random_one_takes_each_once)
{
    fresh();
    const i32 r = of(BC_ORDER_RANDOM), a = plain('A', BC_US_DONE), b = plain('C', BC_US_DONE),
              c = plain('D', BC_US_DONE);
    bc_order_put(g_o, r, a, 0);
    bc_order_put(g_o, r, b, 0);
    bc_order_put(g_o, r, c, 0);
    g_random = 1;
    go(r);
    turn();
    ASSERT(said("C D A ") && g_over == 1);
}

TEST(a_random_one_stays_with_what_it_took)
{
    fresh();
    const i32 r = of(BC_ORDER_RANDOM), a = plain('A', BC_US_ACTIVE), b = plain('C', BC_US_ACTIVE);
    bc_order_put(g_o, r, a, 0);
    bc_order_put(g_o, r, b, 0);
    go(r);
    turn();
    g_random = 1;
    turn();
    ASSERT(said("A A "));
    leaf(a)->answer = BC_US_DONE;                   /* it ran: that was it */
    turn();
    ASSERT(said("A ") && g_over == 1);
}

TEST(conditions_decide)
{
    fresh();
    const i32 k = of(BC_ORDER_CONDITIONAL), a = plain('A', BC_US_ACTIVE);
    const i32 c1 = bc_condition_make(g_o, 0), c2 = bc_condition_make(g_o, 0);
    const u8 only_first[4] = { BC_US_DORMANT, BC_US_ACTIVE, 77, BC_US_DONE };
    bc_order_put(g_o, k, a, 0);
    ASSERT(bc_order_condition(g_o, k, c1) && bc_order_condition(g_o, k, c2));
    ASSERT(bc_order_condition_count(g_o, k) == 2 && bc_order_condition_at(g_o, k, 1) == c2);
    bc_order_table(g_o, k, only_first, 2);
    ASSERT(bc_order_dormant(g_o, k));
    go(k);
    turn();
    ASSERT(said("") && g_over == 1 && !g_over_for_good);
    bc_condition_set(g_o, c1, true);
    turn();
    ASSERT(said("A ") && bc_condition_status(g_o, c1));
    bc_order_interruptable(g_o, a, false);
    bc_condition_set(g_o, c1, false);
    turn();
    ASSERT(said("A "));                             /* it may not be interrupted */
    bc_order_interruptable(g_o, a, true);
    turn();
    ASSERT(said(""));
    bc_condition_set(g_o, c1, true);
    bc_condition_set(g_o, c2, true);
    turn();
    ASSERT(g_over_for_good && !bc_condition_there(g_o, c1) && g_gone == 4);
}

TEST(what_comes_before_says_whether_the_rest_is_asked)
{
    fresh();
    const i32 p = made_of(BC_ORDER_PREPROCESSING, 'P', BC_PS_NORMAL, SHIP), a = plain('A', BC_US_ACTIVE);
    bc_order_put(g_o, p, a, 0);
    leaf(p)->wait = 1.5f;
    go(p);
    turn();
    ASSERT(said("P A "));
    leaf(p)->answer = BC_PS_SKIP_DORMANT;
    turn();
    ASSERT(said("A "));                             /* not its time yet: the old answer holds */
    turn();
    ASSERT(said("P ") && bc_order_dormant(g_o, p));
    bc_order_force(g_o, p, BC_FDS_FALSE);
    ASSERT(!bc_order_dormant(g_o, p));
    bc_order_force(g_o, p, BC_FDS_NORMAL);
    leaf(p)->answer = BC_PS_SKIP_ACTIVE;
    leaf(p)->wait = 100.0f;
    bc_order_ask_now(g_o, p);
    turn();
    turn();
    ASSERT(said("P "));
    leaf(p)->fails = true;                          /* then its answer from before holds */
    bc_order_said(g_o, p, BC_PS_NORMAL);
    bc_order_ask_now(g_o, p);
    turn();
    ASSERT(said("P A "));
}

TEST(a_builder_is_built_before_it_flies)
{
    fresh();
    const i32 list = of(BC_ORDER_PRIORITIES), b = of(BC_ORDER_BUILDER);
    bc_order_put(g_o, list, b, 1);
    g_blocks = 9;
    bc_orders_give(g_o, list);
    bc_orders_tick(g_o, g_now, 0.03f);
    ASSERT(said("b9 b8 b7 b6 b5 b4 b3 "));
    turn();
    ASSERT(said("b2 b1 "));
    turn();
    ASSERT(said(""));
    turn();
    ASSERT(said("B "));
    fresh();
    const i32 bad = of(BC_ORDER_BUILDER);
    g_blocks = -1;
    go(bad);
    turn();
    turn();
    ASSERT(said("b-1 ") && g_over == 1 && g_over_for_good);
}

TEST(everybody_is_told)
{
    fresh();
    const i32 p = made_of(BC_ORDER_PREPROCESSING, 'P', BC_PS_NORMAL, SHIP), k = of(BC_ORDER_CONDITIONAL),
              a = plain('A', BC_US_ACTIVE), c = bc_condition_make(g_o, SHIP);
    const u8 yes[2] = { BC_US_ACTIVE, BC_US_DONE };
    bc_order_put(g_o, k, a, 0);
    bc_order_put(g_o, p, k, 0);
    bc_order_condition(g_o, k, c);
    bc_order_table(g_o, k, yes, 1);
    g_tell_all = true;
    go(p);
    turn();
    ASSERT(said("P+ A+ c+ Pf P Af A "));
    bc_order_reset(g_o, p);
    ASSERT(said("P0 A0 "));
    bc_condition_set(g_o, c, true);
    turn();
    ASSERT(said("P Al Pl P- A- c- "));
}

TEST(orders_may_be_taken_away_while_they_are_asked)
{
    fresh();
    const i32 list = of(BC_ORDER_PRIORITIES), a = plain('A', BC_US_DONE), b = plain('C', BC_US_ACTIVE),
              d = plain('D', BC_US_ACTIVE);
    bc_order_put(g_o, list, a, 1);
    bc_order_put(g_o, list, b, 2);
    bc_order_put(g_o, list, d, 3);
    g_take_from = list;
    g_take = b;
    go(list);
    turn();
    ASSERT(said("A D ") && bc_order_kind(g_o, b) == BC_ORDER_NONE && g_gone == 1);
    /* All of the ship's, itself among them */
    fresh();
    const i32 list2 = of(BC_ORDER_PRIORITIES), a2 = plain('A', BC_US_DONE);
    bc_order_put(g_o, list2, a2, 1);
    g_forget = SHIP;
    go(list2);
    turn();
    ASSERT(g_gone == 2 && bc_orders_of(g_o, SHIP) == 0 && g_over == 0);
    turn();
    ASSERT(said("A "));
}

TEST(new_orders_end_the_old_ones)
{
    fresh();
    const i32 a = plain('A', BC_US_ACTIVE), b = plain('C', BC_US_ACTIVE);
    go(a);
    turn();
    ASSERT(bc_orders_give(g_o, b) && bc_orders_of(g_o, SHIP) == b);
    ASSERT(bc_order_kind(g_o, a) == BC_ORDER_NONE && g_gone == 1);
    turn();
    turn();
    ASSERT(said("A C "));
}

TEST(nothing_holds_itself_or_two_have_it)
{
    fresh();
    const i32 a = of(BC_ORDER_SEQUENCE), b = of(BC_ORDER_SEQUENCE), c = of(BC_ORDER_SEQUENCE);
    ASSERT(bc_order_put(g_o, a, b, 0) && bc_order_put(g_o, b, c, 0));
    ASSERT(!bc_order_put(g_o, c, a, 0) && !bc_order_put(g_o, a, a, 0) && !bc_order_put(g_o, a, c, 0));
    const i32 of_another = bc_order_make(g_o, BC_ORDER_PLAIN, SHIP + 1);
    ASSERT(!bc_order_put(g_o, a, of_another, 0));
    ASSERT(!bc_order_put(g_o, of_another, a, 0) && !bc_order_put(g_o, 12345, a, 0));
    i32 deep = of(BC_ORDER_SEQUENCE);
    int n = 1;
    for (; n < 100; n++) {
        const i32 above = of(BC_ORDER_SEQUENCE);
        if (!bc_order_put(g_o, above, deep, 0)) break;
        deep = above;
    }
    ASSERT(n == BC_ORDER_DEPTH);
    const i32 k = of(BC_ORDER_CONDITIONAL);
    for (int i = 0; i < BC_ORDER_CONDITIONS; i++)
        ASSERT(bc_order_condition(g_o, k, bc_condition_make(g_o, 0)));
    ASSERT(!bc_order_condition(g_o, k, bc_condition_make(g_o, 0)));
}

TEST(a_tree_that_asks_for_ever_is_left)
{
    fresh();
    /* Each looks twice whether all is done, and holds one that does the same. */
    const int always = -1;
    const bool yes = true;
    i32 top = plain('A', BC_US_DONE);
    for (int i = 0; i < 30; i++) {
        const i32 above = of(BC_ORDER_SEQUENCE);
        bc_order_put(g_o, above, top, 0);
        bc_order_sequence(g_o, above, &always, NULL, &yes, NULL);
        top = above;
    }
    go(top);
    turn();
    ASSERT(strlen(g_said) > 100 && g_over == 0);
}

TEST(the_table_is_full_and_empties_again)
{
    fresh();
    i32 last = 0;
    int n = 0;
    for (i32 id; (id = of(BC_ORDER_PLAIN)) != 0; n++) last = id;
    ASSERT(n == BC_MAX_ORDERS && bc_order_kind(g_o, last) == BC_ORDER_PLAIN);
    bc_orders_forget(g_o, SHIP);
    ASSERT(g_gone == n && bc_order_kind(g_o, last) == BC_ORDER_NONE);
    for (int i = 0; i < BC_MAX_ORDERS; i++) ASSERT(of(BC_ORDER_PLAIN) != last);
    for (n = 0; bc_condition_make(g_o, 0); n++) {}
    ASSERT(n == BC_MAX_CONDITIONS);
    bc_orders_forget(g_o, 0);
    ASSERT(bc_condition_make(g_o, 0) != 0);
}

TEST(all_ships_get_their_turn)
{
    fresh();
    for (int i = 0; i < 10; i++)
        bc_orders_give(g_o, made_of(BC_ORDER_PLAIN, (char)('a' + i), BC_US_ACTIVE, SHIP + i));
    for (int i = 0; i < 10; i++) bc_orders_tick(g_o, 1.0, 0.05f);       /* to look for builders */
    ASSERT(said(""));
    bc_orders_tick(g_o, 2.0, 0.05f);
    ASSERT(said("a "));
    bc_orders_tick(g_o, 2.1, 0.2f);
    ASSERT(said("b c d e "));
    g_time = false;                                 /* no time left: they come first next time */
    bc_orders_tick(g_o, 2.2, 0.2f);
    ASSERT(said(""));
    g_time = true;
    bc_orders_tick(g_o, 2.3, 9.0f);
    ASSERT(said("f g h i j a b c d e "));
}

TEST_MAIN_BEGIN()
    RUN(the_first_with_something_to_do_does_it);
    RUN(what_may_not_be_interrupted_goes_on);
    RUN(it_is_asked_when_it_said_so);
    RUN(a_sequence_goes_through_and_round);
    RUN(a_sequence_for_ever_looks_twice);
    RUN(a_sequence_waits_for_one_with_nothing_to_do_or_skips_it);
    RUN(a_random_one_takes_each_once);
    RUN(a_random_one_stays_with_what_it_took);
    RUN(conditions_decide);
    RUN(what_comes_before_says_whether_the_rest_is_asked);
    RUN(a_builder_is_built_before_it_flies);
    RUN(everybody_is_told);
    RUN(orders_may_be_taken_away_while_they_are_asked);
    RUN(new_orders_end_the_old_ones);
    RUN(nothing_holds_itself_or_two_have_it);
    RUN(a_tree_that_asks_for_ever_is_left);
    RUN(the_table_is_full_and_empties_again);
    RUN(all_ships_get_their_turn);
    bc_orders_free(g_o);
TEST_MAIN_END()
