#include "test_util.h"
#include "openbc/event_bus.h"

#include <string.h>

/*
 * Unit tests for the event bus (A1 / issue #121).
 *
 * The engine API table (obc_engine_api_t) is defined in module_api.h (A3).
 * Here we pass NULL for the api pointer -- the event bus forwards it unchanged
 * to handlers, so NULL is valid for unit testing.
 */

/* --- Shared handler state ------------------------------------------------- */

static int g_call_order[16];
static int g_call_count = 0;
static int g_sender_slot_received = 0;
static const void *g_data_received = NULL;
static int g_recursive_budget = 0;

static void reset_state(void)
{
    memset(g_call_order, 0, sizeof(g_call_order));
    g_call_count = 0;
    g_sender_slot_received = 0;
    g_data_received = NULL;
    g_recursive_budget = 0;
    obc_event_bus_init();
}

/* Fill out[0..chars-1] with fill, then NUL-terminate.
 * Caller must ensure out has room for at least chars+1 bytes. */
static void make_event_name(char *out, size_t bufsz, size_t chars, char fill)
{
    if (chars + 1 > bufsz) chars = bufsz - 1;
    for (size_t i = 0; i < chars; i++) {
        out[i] = fill;
    }
    out[chars] = '\0';
}

/* --- Handlers ------------------------------------------------------------- */

static void handler_a(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    (void)ctx;
    if (g_call_count < 16) g_call_order[g_call_count] = 'A';
    g_call_count++;
}

static void handler_b(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    (void)ctx;
    if (g_call_count < 16) g_call_order[g_call_count] = 'B';
    g_call_count++;
}

static void handler_c(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    (void)ctx;
    if (g_call_count < 16) g_call_order[g_call_count] = 'C';
    g_call_count++;
}

static void handler_cancel(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    if (g_call_count < 16) g_call_order[g_call_count] = 'X';
    g_call_count++;
    ctx->cancelled = true;
}

static void handler_suppress(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    ctx->suppress_relay = true;
}

static void handler_clear_suppress(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    ctx->suppress_relay = false;
}

static void handler_check_ctx(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    g_sender_slot_received = ctx->sender_slot;
    g_data_received        = ctx->event_data;
}

static void handler_unsubscribe_self(const obc_engine_api_t *api,
                                     obc_event_ctx_t        *ctx)
{
    (void)api;
    (void)ctx;
    obc_event_unsubscribe("self_unsub", handler_unsubscribe_self);
    g_call_count++;
}

/* Handler used by the subscribe-during-fire test: subscribes handler_b
 * for the same event on its first invocation. */
static void handler_sub_during_fire(const obc_engine_api_t *api,
                                    obc_event_ctx_t        *ctx)
{
    (void)api;
    (void)ctx;
    /* Only subscribe once (first call only). */
    if (g_call_count == 0)
        obc_event_subscribe("sub_during", handler_b, 50);
    if (g_call_count < 16) g_call_order[g_call_count] = 'A';
    g_call_count++;
}

static void handler_shutdown_during_fire(const obc_engine_api_t *api,
                                         obc_event_ctx_t        *ctx)
{
    (void)api;
    (void)ctx;
    if (g_call_count < 16) g_call_order[g_call_count] = 'S';
    g_call_count++;
    obc_event_bus_shutdown();
}

static void handler_recursive_fire(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)ctx;
    if (g_call_count < 16) g_call_order[g_call_count] = 'R';
    g_call_count++;

    if (g_recursive_budget > 0) {
        g_recursive_budget--;
        obc_event_fire(api, "recursive", -1, NULL);
    }
}

/* --- Tests ---------------------------------------------------------------- */

TEST(binding_rollback_releases_names)
{
    reset_state();
    char name[32];
    for (int i = 0; i <= OBC_EVENT_MAX_EVENTS; ++i) {
        snprintf(name, sizeof(name), "binding%d", i);
        ASSERT_EQ_INT(0, obc_event_bind(name, handler_a, 50, &g_call_count));
        obc_event_unbind(name, &g_call_count);
    }
    ASSERT_EQ_INT(0, obc_event_subscribe("fresh", handler_a, 50));
}

TEST(single_handler_fires)
{
    reset_state();
    obc_event_subscribe("e", handler_a, 50);
    obc_event_fire(NULL, "e", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);
    ASSERT_EQ_INT(g_call_order[0], 'A');
}

TEST(no_subscribers_no_crash)
{
    reset_state();
    obc_event_fire(NULL, "nobody_listens", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 0);
}

TEST(null_event_name_no_crash)
{
    reset_state();
    obc_event_fire(NULL, NULL, -1, NULL);
    ASSERT_EQ_INT(g_call_count, 0);
}

TEST(empty_event_name_rejected)
{
    reset_state();
    ASSERT_EQ_INT(obc_event_subscribe("", handler_a, 50), -1);
    obc_event_result_t res = obc_event_fire(NULL, "", -1, NULL);
    ASSERT(!res.cancelled);
    ASSERT(!res.suppress_relay);
    obc_event_unsubscribe("", handler_a);
    ASSERT_EQ_INT(g_call_count, 0);
}

TEST(event_name_length_boundary_enforced)
{
    reset_state();
    char boundary[OBC_EVENT_NAME_MAX];
    char too_long[OBC_EVENT_NAME_MAX + 1];
    make_event_name(boundary, sizeof(boundary), OBC_EVENT_NAME_MAX - 1, 'B'); /* length 63 */
    make_event_name(too_long, sizeof(too_long), OBC_EVENT_NAME_MAX, 'L');     /* length 64 (invalid) */

    ASSERT_EQ_INT(obc_event_subscribe(boundary, handler_a, 50), 0);
    ASSERT_EQ_INT(obc_event_subscribe(too_long, handler_b, 50), -1);

    obc_event_fire(NULL, boundary, -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);
    ASSERT_EQ_INT(g_call_order[0], 'A');

    obc_event_result_t res = obc_event_fire(NULL, too_long, -1, NULL);
    ASSERT(!res.cancelled);
    ASSERT(!res.suppress_relay);
    ASSERT_EQ_INT(g_call_count, 1);

    obc_event_unsubscribe(too_long, handler_a);
    obc_event_fire(NULL, boundary, -1, NULL);
    ASSERT_EQ_INT(g_call_count, 2);
}

TEST(priority_ordering)
{
    /* Lower priority number fires first.
     * Register in deliberately wrong order: B(10), A(5), C(20).
     * Expected fire order: A(5), B(10), C(20). */
    reset_state();
    obc_event_subscribe("prio", handler_b, 10);
    obc_event_subscribe("prio", handler_a, 5);
    obc_event_subscribe("prio", handler_c, 20);
    obc_event_fire(NULL, "prio", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 3);
    ASSERT_EQ_INT(g_call_order[0], 'A');
    ASSERT_EQ_INT(g_call_order[1], 'B');
    ASSERT_EQ_INT(g_call_order[2], 'C');
}

TEST(equal_priority_registration_order)
{
    /* Equal priority: registration order is preserved.
     * A registered first at 50, B second at 50 => A fires first. */
    reset_state();
    obc_event_subscribe("eq", handler_a, 50);
    obc_event_subscribe("eq", handler_b, 50);
    obc_event_fire(NULL, "eq", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 2);
    ASSERT_EQ_INT(g_call_order[0], 'A');
    ASSERT_EQ_INT(g_call_order[1], 'B');
}

TEST(cancellation_stops_dispatch)
{
    /* cancel handler at priority 10, handler_a at priority 50.
     * After cancellation, handler_a must not run. */
    reset_state();
    obc_event_subscribe("cancel", handler_cancel, 10);
    obc_event_subscribe("cancel", handler_a, 50);
    obc_event_fire(NULL, "cancel", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);
    ASSERT_EQ_INT(g_call_order[0], 'X');
}

TEST(cancellation_result_returned)
{
    /* obc_event_fire must expose ctx.cancelled via the returned result. */
    reset_state();
    obc_event_subscribe("cancel_ret", handler_cancel, 10);
    obc_event_result_t res = obc_event_fire(NULL, "cancel_ret", -1, NULL);
    ASSERT(res.cancelled);
}

TEST(unsubscribe_removes_handler)
{
    reset_state();
    obc_event_subscribe("unsub", handler_a, 50);
    obc_event_unsubscribe("unsub", handler_a);
    obc_event_fire(NULL, "unsub", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 0);
}

TEST(unsubscribe_unknown_event_no_crash)
{
    reset_state();
    obc_event_unsubscribe("ghost", handler_a);  /* must not crash */
    ASSERT_EQ_INT(g_call_count, 0);
}

TEST(unsubscribe_unknown_handler_no_crash)
{
    reset_state();
    obc_event_subscribe("unk_fn", handler_a, 50);
    obc_event_unsubscribe("unk_fn", handler_b);  /* handler_b was never subbed */
    obc_event_fire(NULL, "unk_fn", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);              /* handler_a still fires */
}

TEST(ctx_sender_slot_and_data_passed)
{
    int payload = 42;
    reset_state();
    obc_event_subscribe("ctx_check", handler_check_ctx, 50);
    obc_event_fire(NULL, "ctx_check", 3, &payload);
    ASSERT_EQ_INT(g_sender_slot_received, 3);
    ASSERT(g_data_received == &payload);
}

TEST(suppress_relay_result_returned)
{
    /* handler sets suppress_relay; obc_event_fire must return it. */
    reset_state();
    obc_event_subscribe("suppress", handler_suppress, 50);
    obc_event_result_t res = obc_event_fire(NULL, "suppress", -1, NULL);
    ASSERT(res.suppress_relay);
}

TEST(suppress_relay_is_latched)
{
    /* Once true, suppress_relay remains true for the rest of the fire cycle. */
    reset_state();
    obc_event_subscribe("suppress_latch", handler_suppress, 10);
    obc_event_subscribe("suppress_latch", handler_clear_suppress, 20);
    obc_event_result_t res = obc_event_fire(NULL, "suppress_latch", -1, NULL);
    ASSERT(res.suppress_relay);
}

TEST(safe_unsubscribe_from_within_handler)
{
    /* handler_unsubscribe_self removes itself during fire.
     * On the second fire it must not be called again. */
    reset_state();
    obc_event_subscribe("self_unsub", handler_unsubscribe_self, 50);
    obc_event_fire(NULL, "self_unsub", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);

    g_call_count = 0;
    obc_event_fire(NULL, "self_unsub", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 0);
}

TEST(multiple_events_independent)
{
    reset_state();
    obc_event_subscribe("ev1", handler_a, 50);
    obc_event_subscribe("ev2", handler_b, 50);

    obc_event_fire(NULL, "ev1", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);
    ASSERT_EQ_INT(g_call_order[0], 'A');

    obc_event_fire(NULL, "ev2", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 2);
    ASSERT_EQ_INT(g_call_order[1], 'B');
}

TEST(priority_clamp_high)
{
    /* priority > 255 is clamped to 255 -- should still subscribe without error */
    reset_state();
    int rc = obc_event_subscribe("clamp_hi", handler_a, 1000);
    ASSERT_EQ_INT(rc, 0);
    obc_event_fire(NULL, "clamp_hi", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);
}

TEST(priority_clamp_low)
{
    /* negative priority clamped to 0 */
    reset_state();
    int rc = obc_event_subscribe("clamp_lo", handler_a, -5);
    ASSERT_EQ_INT(rc, 0);
    obc_event_fire(NULL, "clamp_lo", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);
}

/* --- Edge-case / capacity tests ------------------------------------------ */

TEST(max_subscribers_overflow)
{
    /* Subscribing OBC_EVENT_MAX_SUBS+1 handlers to the same event must fail
     * on the last call and leave exactly OBC_EVENT_MAX_SUBS active. */
    reset_state();
    int ok = 0, fail = 0;
    for (int i = 0; i <= OBC_EVENT_MAX_SUBS; i++) {
        int rc = obc_event_subscribe("cap_subs", handler_a, 50);
        if (rc == 0) ok++;
        else         fail++;
    }
    ASSERT_EQ_INT(ok,   OBC_EVENT_MAX_SUBS);
    ASSERT_EQ_INT(fail, 1);
    /* All valid subscribers fire. */
    obc_event_fire(NULL, "cap_subs", -1, NULL);
    ASSERT_EQ_INT(g_call_count, OBC_EVENT_MAX_SUBS);
}

TEST(max_events_overflow)
{
    /* Registering OBC_EVENT_MAX_EVENTS+1 distinct event names must fail on
     * the last one. Use obc_event_bus_init() to wipe everything first. */
    reset_state();
    char name[OBC_EVENT_NAME_MAX];
    int ok = 0, fail = 0;
    for (int i = 0; i <= OBC_EVENT_MAX_EVENTS; i++) {
        snprintf(name, sizeof(name), "evt_%d", i);
        int rc = obc_event_subscribe(name, handler_a, 50);
        if (rc == 0) ok++;
        else         fail++;
    }
    ASSERT_EQ_INT(ok,   OBC_EVENT_MAX_EVENTS);
    ASSERT_EQ_INT(fail, 1);
}

TEST(duplicate_handler_fires_twice)
{
    /* Subscribing the same function twice allows two invocations.
     * Unsubscribing once removes only the first occurrence; one remains. */
    reset_state();
    obc_event_subscribe("dup", handler_a, 50);
    obc_event_subscribe("dup", handler_a, 50);
    obc_event_fire(NULL, "dup", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 2);

    g_call_count = 0;
    obc_event_unsubscribe("dup", handler_a);
    obc_event_fire(NULL, "dup", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);
}

TEST(subscribe_during_fire_deferred)
{
    /* handler_sub_during_fire subscribes handler_b on the first invocation.
     * handler_b must NOT run in that same fire() cycle; it must run on the
     * next fire(). */
    reset_state();
    obc_event_subscribe("sub_during", handler_sub_during_fire, 10);

    /* First fire: handler_sub_during_fire runs, subscribes handler_b (deferred). */
    obc_event_fire(NULL, "sub_during", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 1);            /* only handler_sub_during_fire */
    ASSERT_EQ_INT(g_call_order[0], 'A');

    /* Second fire (no reset): deferred addition should now be active. */
    obc_event_fire(NULL, "sub_during", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 3);
    ASSERT_EQ_INT(g_call_order[1], 'A');
    ASSERT_EQ_INT(g_call_order[2], 'B');
}

TEST(recursive_fire_depth_guard)
{
    /* Recursive self-fire should be bounded by the internal fire-depth guard. */
    reset_state();
    g_recursive_budget = 32; /* Without a depth guard, all 33 calls would run. */
    obc_event_subscribe("recursive", handler_recursive_fire, 50);
    obc_event_fire(NULL, "recursive", -1, NULL);

    ASSERT(g_call_count > 0);
    ASSERT(g_call_count <= OBC_EVENT_MAX_FIRE_DEPTH);
    ASSERT(g_recursive_budget > 0);
}

TEST(shutdown_during_fire_is_ignored)
{
    /* shutdown() called from a handler must not clear active dispatch state. */
    reset_state();
    obc_event_subscribe("shutdown_guard", handler_shutdown_during_fire, 10);
    obc_event_subscribe("shutdown_guard", handler_b, 50);

    obc_event_fire(NULL, "shutdown_guard", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 2);
    ASSERT_EQ_INT(g_call_order[0], 'S');
    ASSERT_EQ_INT(g_call_order[1], 'B');

    g_call_count = 0;
    memset(g_call_order, 0, sizeof(g_call_order));
    obc_event_fire(NULL, "shutdown_guard", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 2);
    ASSERT_EQ_INT(g_call_order[0], 'S');
    ASSERT_EQ_INT(g_call_order[1], 'B');

    obc_event_bus_shutdown(); /* out-of-fire shutdown should clear everything */
    g_call_count = 0;
    obc_event_fire(NULL, "shutdown_guard", -1, NULL);
    ASSERT_EQ_INT(g_call_count, 0);
}

TEST_MAIN_BEGIN()
    RUN(binding_rollback_releases_names);
    RUN(single_handler_fires);
    RUN(no_subscribers_no_crash);
    RUN(null_event_name_no_crash);
    RUN(empty_event_name_rejected);
    RUN(event_name_length_boundary_enforced);
    RUN(priority_ordering);
    RUN(equal_priority_registration_order);
    RUN(cancellation_stops_dispatch);
    RUN(cancellation_result_returned);
    RUN(unsubscribe_removes_handler);
    RUN(unsubscribe_unknown_event_no_crash);
    RUN(unsubscribe_unknown_handler_no_crash);
    RUN(ctx_sender_slot_and_data_passed);
    RUN(suppress_relay_result_returned);
    RUN(suppress_relay_is_latched);
    RUN(safe_unsubscribe_from_within_handler);
    RUN(multiple_events_independent);
    RUN(priority_clamp_high);
    RUN(priority_clamp_low);
    RUN(max_subscribers_overflow);
    RUN(max_events_overflow);
    RUN(duplicate_handler_fires_twice);
    RUN(subscribe_during_fire_deferred);
    RUN(recursive_fire_depth_guard);
    RUN(shutdown_during_fire_is_ignored);
TEST_MAIN_END()
