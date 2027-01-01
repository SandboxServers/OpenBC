/* A ship without a player, flown by its orders: it does what they ask within what its engines
 * can, and comes to rest where a turn ends. */
#include "test_util.h"
#include "openbc/helm.h"

#include <math.h>
#include <string.h>

static const bc_helm_limits_t CAN = { 6.0f, 1.5f, 0.3f, 0.1f };
static const bc_vec3_t AHEAD = { 0, 1, 0 }, UP = { 0, 0, 1 }, RIGHT = { 1, 0, 0 };

static bc_ship_state_t a_ship(void)
{
    bc_ship_state_t s;
    memset(&s, 0, sizeof(s));
    s.alive = true;
    s.fwd = AHEAD;
    s.up = UP;
    return s;
}
static bool near_to(f32 a, f32 b, f32 by) { return fabsf(a - b) <= by; }
static f32 fly(bc_ship_state_t *s, bc_helm_t *h, f32 seconds, f32 dt)
{
    f32 fastest = 0.0f;
    for (f32 t = 0.0f; t < seconds - 0.5f * dt; t += dt) {
        const bc_vec3_t before = s->vel;
        bc_helm_step(s, h, CAN, BC_HELM_RUNS, dt);
        const f32 gain = bc_vec3_len(bc_vec3_sub(s->vel, before)) / dt;
        if (gain > fastest) fastest = gain;
    }
    return fastest;
}

TEST(it_speeds_up_no_faster_than_it_can)
{
    bc_ship_state_t s = a_ship();
    bc_helm_t h = { 0 };
    bc_helm_impulse(&h, 1.0f, AHEAD, true);
    ASSERT(fly(&s, &h, 2.0f, 0.05f) <= CAN.accel * 1.001f);
    ASSERT(near_to(s.speed, 3.0f, 0.01f));
    ASSERT(near_to(s.pos.y, 3.0f, 0.01f));                  /* half of a t t */
    fly(&s, &h, 20.0f, 0.05f);
    ASSERT(near_to(s.speed, 6.0f, 0.01f));
    bc_helm_impulse(&h, 7.0f, AHEAD, true);
    ASSERT(h.impulse == 1.0f);
    bc_helm_speed(&h, CAN, 3.0f, AHEAD, true);
    ASSERT(h.impulse == 0.5f);
    bc_helm_speed(&h, (bc_helm_limits_t){ 0 }, 3.0f, AHEAD, true);
    ASSERT(h.impulse == 0.0f);
}

TEST(backward_it_has_a_speed_below_nothing)
{
    bc_ship_state_t s = a_ship();
    bc_helm_t h = { 0 };
    bc_helm_impulse(&h, 1.0f, (bc_vec3_t){ 0, -1, 0 }, true);
    fly(&s, &h, 3.0f, 0.05f);
    ASSERT(s.speed < -4.0f && s.pos.y < 0.0f);
}

TEST(a_turn_ends_where_it_is_to_and_at_rest)
{
    const bc_vec3_t to[] = { { 1, 0, 0 }, { 0, 0, 1 }, { -0.6f, -0.8f, 0 }, { 0, -1, 0 }, { 0, 1, 0 } };
    for (int i = 0; i < 5; i++) {
        for (int fine = 0; fine < 2; fine++) {
            bc_ship_state_t s = a_ship();
            bc_helm_t h = { 0 };
            const bc_vec3_t turn = bc_turn_to(s.fwd, to[i], s.up);
            const f32 takes = bc_helm_turn(&h, CAN, s.spin, turn);
            /* From rest to rest: six times the angle by the time squared is what it needs. */
            const f32 least = sqrtf(6.0f * bc_vec3_len(turn) / CAN.spin_accel);
            ASSERT(takes >= least - 0.001f && takes <= least + 0.0626f);
            fly(&s, &h, takes + 0.2f, fine ? 0.01f : 0.1f);
            ASSERT(bc_vec3_dot(s.fwd, to[i]) > 0.99999f);
            ASSERT(bc_vec3_len(s.spin) < 0.002f && h.spin_for == 0.0f);
            ASSERT(near_to(bc_vec3_dot(s.fwd, s.up), 0.0f, 1e-4f));
        }
    }
}

TEST(a_turn_begun_while_it_turns_ends_right_too)
{
    bc_ship_state_t s = a_ship();
    bc_helm_t h = { 0 };
    bc_helm_turn(&h, CAN, s.spin, bc_turn_to(s.fwd, RIGHT, s.up));
    fly(&s, &h, 2.0f, 0.05f);
    ASSERT(bc_vec3_len(s.spin) > 0.05f);
    const f32 takes = bc_helm_turn(&h, CAN, s.spin, bc_turn_to(s.fwd, UP, s.up));
    ASSERT(takes < 30.0f);
    fly(&s, &h, takes + 0.1f, 0.05f);
    ASSERT(bc_vec3_len(s.spin) < 0.01f);
    /* Its axis moved while it turned, so it is near, and the next plan mends that. */
    ASSERT(bc_vec3_dot(s.fwd, UP) > 0.9f);
}

TEST(both_directions_are_brought_round)
{
    const bc_vec3_t fwd = bc_vec3_normalize((bc_vec3_t){ 1, 2, -1 });
    const bc_vec3_t up = bc_vec3_normalize(bc_vec3_cross(fwd, (bc_vec3_t){ 3, 1, 1 }));
    bc_vec3_t turn = bc_turn_to_both(AHEAD, UP, fwd, up, UP);
    ASSERT(bc_vec3_dot(bc_vec3_turned(AHEAD, turn), fwd) > 0.9999f);
    ASSERT(bc_vec3_dot(bc_vec3_turned(UP, turn), up) > 0.9999f);
    turn = bc_turn_to_both(AHEAD, UP, AHEAD, UP, UP);
    ASSERT(bc_vec3_len(turn) < 1e-3f);
    turn = bc_turn_to_both(AHEAD, UP, AHEAD, (bc_vec3_t){ 0, 0, -1 }, UP);
    ASSERT(near_to(bc_vec3_len(turn), 3.14159f, 1e-3f));
}

TEST(a_steady_spin_is_reached_and_kept)
{
    bc_ship_state_t s = a_ship();
    bc_helm_t h = { 0 };
    bc_helm_spin(&h, (bc_vec3_t){ 0, 0, 0.2f });
    fly(&s, &h, 1.0f, 0.05f);
    ASSERT(near_to(s.spin.z, 0.1f, 0.001f));
    fly(&s, &h, 30.0f, 0.05f);
    ASSERT(near_to(s.spin.z, 0.2f, 0.001f));
    bc_helm_spin(&h, (bc_vec3_t){ 0, 0, 0 });
    fly(&s, &h, 30.0f, 0.05f);
    ASSERT(bc_vec3_len(s.spin) < 0.001f);
}

TEST(without_engines_it_slows_and_dying_it_drifts)
{
    bc_ship_state_t s = a_ship();
    bc_helm_t h = { 0 };
    s.vel = (bc_vec3_t){ 0, 2, 0 };
    s.spin = (bc_vec3_t){ 0, 0, 0.1f };
    bc_helm_impulse(&h, 1.0f, AHEAD, true);
    for (int i = 0; i < 100; i++) bc_helm_step(&s, &h, CAN, BC_HELM_NO_ENGINES, 0.1f);
    ASSERT(near_to(bc_vec3_len(s.vel), 1.0f, 0.01f));       /* a tenth each second */
    for (int i = 0; i < 100; i++) bc_helm_step(&s, &h, CAN, BC_HELM_DYING, 0.1f);
    ASSERT(near_to(bc_vec3_len(s.vel), 1.0f, 0.01f) && near_to(s.spin.z, 0.1f, 1e-4f));
}

TEST(what_goes_on_is_somewhere_else_later)
{
    const bc_vec3_t at = bc_predicted((bc_vec3_t){ 1, 0, 0 }, (bc_vec3_t){ 0, 2, 0 },
                                      (bc_vec3_t){ 0, 0, 4 }, 3.0f);
    ASSERT(at.x == 1.0f && at.y == 6.0f && at.z == 18.0f);
}

static bool all_real(const bc_ship_state_t *s)
{
    return bc_vec3_finite(s->pos) && bc_vec3_finite(s->vel) && bc_vec3_finite(s->fwd) &&
           bc_vec3_finite(s->up) && bc_vec3_finite(s->spin) && isfinite(s->speed);
}

/* Whatever a script hands the helm, the stored ship stays a real number. A script builds
 * its own points, and point arithmetic can overflow a Scale to infinity or make a NaN from a
 * Subtract; handed one as a way to go or a spin, the step holds the ship at the last place and
 * heading it was told of and stops it, as the follow tick does. A real command still flies. */
TEST(it_holds_off_a_place_or_spin_that_is_no_number)
{
    bc_ship_state_t s = a_ship();
    s.pos = s.told.pos = (bc_vec3_t){ 10, 20, 30 };
    s.told.fwd = s.fwd;
    s.told.up = s.up;
    bc_helm_t h = { 0 };
    bc_helm_impulse(&h, 1.0f, (bc_vec3_t){ INFINITY, 0, 0 }, false);
    for (int i = 0; i < 5; i++) bc_helm_step(&s, &h, CAN, BC_HELM_RUNS, 0.1f);
    ASSERT(all_real(&s));
    ASSERT(s.pos.x == 10.0f && s.pos.y == 20.0f && s.pos.z == 30.0f);

    s = a_ship();
    s.told.fwd = s.fwd;
    s.told.up = s.up;
    bc_helm_t g = { 0 };
    bc_helm_spin(&g, (bc_vec3_t){ NAN, 0, 0 });
    for (int i = 0; i < 5; i++) bc_helm_step(&s, &g, CAN, BC_HELM_RUNS, 0.1f);
    ASSERT(all_real(&s));

    s = a_ship();
    bc_helm_t k = { 0 };
    bc_helm_impulse(&k, 1.0f, AHEAD, true);
    for (int i = 0; i < 5; i++) bc_helm_step(&s, &k, CAN, BC_HELM_RUNS, 0.1f);
    ASSERT(all_real(&s) && s.pos.y > 0.0f);
}

TEST_MAIN_BEGIN()
    RUN(it_speeds_up_no_faster_than_it_can);
    RUN(backward_it_has_a_speed_below_nothing);
    RUN(a_turn_ends_where_it_is_to_and_at_rest);
    RUN(a_turn_begun_while_it_turns_ends_right_too);
    RUN(both_directions_are_brought_round);
    RUN(a_steady_spin_is_reached_and_kept);
    RUN(without_engines_it_slows_and_dying_it_drifts);
    RUN(what_goes_on_is_somewhere_else_later);
    RUN(it_holds_off_a_place_or_spin_that_is_no_number);
TEST_MAIN_END()
