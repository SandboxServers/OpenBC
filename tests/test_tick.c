#include "test_util.h"
#include "openbc/log.h"
#include "openbc/tick.h"

/* Ticks in ten seconds of a clock that moves step_us at a time. */
static int ticks_in_ten_seconds(u32 start_ms, u32 step_us)
{
    u32 next = start_ms + BC_TICK_MS;
    int ticks = 0;
    for (u32 us = step_us; us <= 10000000u; us += step_us)
        if (bc_tick_due(&next, start_ms + us / 1000u)) ticks++;
    return ticks;
}

TEST(rate_does_not_depend_on_the_clock)
{
    ASSERT(ticks_in_ten_seconds(0, 1000) == 303);
    int coarse = ticks_in_ten_seconds(0, 15625);   /* Windows */
    ASSERT(coarse >= 301 && coarse <= 303);
}

/* The server's own clock. In 15.6 ms steps (GetTickCount) the ticks came 31 or
 * 47 ms apart. Half, not all: a busy machine can hold the test up. */
TEST(the_clock_moves_in_fine_steps)
{
    int fine = 0;
    u32 last = bc_ms_now();
    for (int i = 0; i < 100; i++) {
        u32 now;
        while ((now = bc_ms_now()) == last) { }
        if (now - last <= 2) fine++;
        last = now;
    }
    ASSERT(fine > 50);
}

TEST(rate_survives_the_clock_wrapping)
{
    ASSERT(ticks_in_ten_seconds(0xFFFFFFFFu - 5000u, 1000) == 303);
}

TEST(no_burst_after_a_stall)
{
    u32 next = 33;
    ASSERT(bc_tick_due(&next, 33));
    ASSERT(!bc_tick_due(&next, 65));
    ASSERT(bc_tick_due(&next, 5000));
    ASSERT(!bc_tick_due(&next, 5001));
    ASSERT(!bc_tick_due(&next, 5032));
    ASSERT(bc_tick_due(&next, 5033));
}

#define DAY_MS (24u * 60u * 60u * 1000u)

/* A server that is never empty: ten seconds of ticks take ten seconds */
TEST(match_clock_keeps_time_for_a_month)
{
    for (u32 day = 0; day <= 30; day++) {
        bc_match_clock_t clock = { (u64)day * DAY_MS };
        f32 before = bc_match_clock_advance(&clock, 0), after = before;
        for (int i = 0; i < 303; i++) after = bc_match_clock_advance(&clock, BC_TICK_MS);
        ASSERT(after - before > 9.7f && after - before < 10.3f);
    }
}

TEST(match_clock_restarts_only_when_empty_and_old)
{
    bc_match_clock_t clock = { BC_MATCH_CLOCK_MAX_IDLE_MS };
    ASSERT(bc_match_clock_restart_if_idle(&clock, 1) == 0.0f);
    ASSERT(clock.ms == BC_MATCH_CLOCK_MAX_IDLE_MS);
    ASSERT(bc_match_clock_restart_if_idle(&clock, 0) == 3600.0f);
    ASSERT(clock.ms == 0);
    clock.ms = BC_MATCH_CLOCK_MAX_IDLE_MS - 1;
    ASSERT(bc_match_clock_restart_if_idle(&clock, 0) == 0.0f);
}

TEST_MAIN_BEGIN()
    RUN(rate_does_not_depend_on_the_clock);
    RUN(the_clock_moves_in_fine_steps);
    RUN(rate_survives_the_clock_wrapping);
    RUN(no_burst_after_a_stall);
    RUN(match_clock_keeps_time_for_a_month);
    RUN(match_clock_restarts_only_when_empty_and_old);
TEST_MAIN_END()
