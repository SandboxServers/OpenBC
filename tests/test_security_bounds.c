/*
 * test_security_bounds.c — the server never keeps or sends a non-finite position.
 *
 * A player reports its ship's place in a StateUpdate; the server flies its own copy
 * after it with bc_ship_follow_tick(). If the reported place is near the float maximum
 * and then the opposite one, the gap between them overflows to infinity and the step
 * makes the copy's position NaN. That NaN used to be stored and sent to every player in
 * the system. bc_ship_follow_tick() now holds the ship at the last told place instead,
 * so a bad report can never poison the others' view or the server's distance tests.
 *
 * The StateUpdate guard that refuses such a place before it is ever stored
 * (BC_POS_LIMIT in server_dispatch.c) is a separate, server-level check; this is the
 * movement last-resort that guarantees the invariant whatever reaches it.
 */

#include "test_util.h"
#include "openbc/movement.h"
#include "openbc/ship_state.h"
#include "openbc/ship_data.h"
#include <math.h>

static bc_ship_class_t a_class(void)
{
    bc_ship_class_t cls;
    memset(&cls, 0, sizeof(cls));
    cls.max_speed = 100.0f;
    cls.max_accel = 50.0f;
    cls.max_angular_accel = 1.0f;
    return cls;
}

static bool pos_finite(const bc_ship_state_t *s)
{
    return isfinite(s->pos.x) && isfinite(s->pos.y) && isfinite(s->pos.z);
}

/* The overflow case from the report: two near-float-max places of opposite sign. */
TEST(a_huge_opposite_report_never_makes_the_position_nan)
{
    bc_ship_class_t cls = a_class();
    bc_ship_state_t ship;
    memset(&ship, 0, sizeof(ship));
    ship.alive = true;
    ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    ship.up  = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    ship.pos = (bc_vec3_t){ 3.0e38f, 0.0f, 0.0f };
    ship.told.pos = (bc_vec3_t){ -3.0e38f, 0.0f, 0.0f };
    ship.told.fwd = ship.fwd;
    ship.told.up = ship.up;
    ship.told.speed = 50.0f;

    for (int i = 0; i < 4; i++)
        bc_ship_follow_tick(&ship, &cls, 1.0f, 0.05f);

    ASSERT(pos_finite(&ship));
    ASSERT(isfinite(ship.speed));
}

/* After a bad report, an ordinary one must bring the ship back to a sane place and it
 * must stay finite from then on. */
TEST(the_ship_recovers_after_a_bad_report)
{
    bc_ship_class_t cls = a_class();
    bc_ship_state_t ship;
    memset(&ship, 0, sizeof(ship));
    ship.alive = true;
    ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    ship.up  = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    /* A bad report: the copy's position has gone non-finite, but the place it was last
     * told is sane. */
    ship.pos = (bc_vec3_t){ INFINITY, -INFINITY, 0.0f };
    ship.told.pos = (bc_vec3_t){ 10.0f, 20.0f, 0.0f };
    ship.told.fwd = ship.fwd;
    ship.told.up = ship.up;
    ship.told.speed = 50.0f;
    bc_ship_follow_tick(&ship, &cls, 1.0f, 0.05f);

    /* The fallback puts the copy back at the told place, not at the origin or anywhere
     * else -- so this both proves it is finite and that it is the right value. */
    ASSERT(pos_finite(&ship));
    ASSERT(ship.pos.x == ship.told.pos.x && ship.pos.y == ship.told.pos.y &&
           ship.pos.z == ship.told.pos.z);

    /* A further, sane report: a real report moves told.pos only, never ship.pos. The
     * copy must chase it -- closing the gap, not teleporting -- and stay finite and in
     * bounds the whole way. */
    ship.told.pos = (bc_vec3_t){ 300.0f, 400.0f, 0.0f };
    bc_vec3_t t = ship.told.pos;
    float gap_before = (ship.pos.x - t.x) * (ship.pos.x - t.x) +
                       (ship.pos.y - t.y) * (ship.pos.y - t.y);
    for (int i = 0; i < 20; i++)
        bc_ship_follow_tick(&ship, &cls, 1.0f, 0.05f);
    float gap_after = (ship.pos.x - t.x) * (ship.pos.x - t.x) +
                      (ship.pos.y - t.y) * (ship.pos.y - t.y);

    ASSERT(pos_finite(&ship));
    ASSERT(gap_after < gap_before);     /* it closed the gap, gradually */
    ASSERT(fabsf(ship.pos.x) < BC_POS_LIMIT && fabsf(ship.pos.y) < BC_POS_LIMIT);
}

/* An ordinary report is untouched: the copy still trails the told place as before. */
TEST(an_ordinary_report_is_left_alone)
{
    bc_ship_class_t cls = a_class();
    bc_ship_state_t ship;
    memset(&ship, 0, sizeof(ship));
    ship.alive = true;
    ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    ship.up  = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    ship.pos = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    ship.told.pos = (bc_vec3_t){ 0.0f, 500.0f, 0.0f };
    ship.told.fwd = ship.fwd;
    ship.told.up = ship.up;
    ship.told.speed = 80.0f;
    for (int i = 0; i < 40; i++)
        bc_ship_follow_tick(&ship, &cls, 1.0f, 0.05f);

    ASSERT(pos_finite(&ship));
    ASSERT(ship.pos.y > 100.0f);                 /* it moved toward the told place */
    ASSERT(fabsf(ship.pos.x) < 1.0f);            /* and stayed on the line */
}

TEST_MAIN_BEGIN()
    RUN(a_huge_opposite_report_never_makes_the_position_nan);
    RUN(the_ship_recovers_after_a_bad_report);
    RUN(an_ordinary_report_is_left_alone);
TEST_MAIN_END()
