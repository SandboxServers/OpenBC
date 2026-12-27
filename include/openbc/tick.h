#ifndef OPENBC_TICK_H
#define OPENBC_TICK_H

#include "openbc/types.h"

/* The server's loop: health goes out every third tick, about 10 times a second */
#define BC_TICK_MS 33

/* True when a tick is due, and books the next one.
 *
 * Due times are kept on a fixed 33 ms grid instead of counting from the last
 * tick. Windows' millisecond clock advances in steps of about 16 ms, so waiting
 * for 33 ms to pass since the last tick really waits 47, and everything counted
 * in ticks ran at two thirds of its speed. After a stall of more than a tick the
 * grid starts afresh, so there is no burst of ticks to catch up. */
static inline bool bc_tick_due(u32 *next_tick, u32 now)
{
    if ((i32)(now - *next_tick) < 0) return false;
    *next_tick += BC_TICK_MS;
    if ((i32)(now - *next_tick) >= 0) *next_tick = now + BC_TICK_MS;
    return true;
}

/* Time since the match clock started. Kept in whole milliseconds: adding every
 * tick to a 32-bit float of seconds runs at double speed after 6 days and stops
 * after 12. */
typedef struct {
    u64 ms;
} bc_match_clock_t;

/* An empty server older than this starts its clock again. Clients take their
 * game time from us as a 32-bit float, so a small number also keeps them smooth. */
#define BC_MATCH_CLOCK_MAX_IDLE_MS (60u * 60u * 1000u)

static inline f32 bc_match_clock_advance(bc_match_clock_t *clock, u32 elapsed_ms)
{
    clock->ms += elapsed_ms;
    return (f32)((double)clock->ms / 1000.0);
}

/* Returns the seconds taken off the clock, 0 if it runs on. */
static inline f32 bc_match_clock_restart_if_idle(bc_match_clock_t *clock, int players)
{
    if (players > 0 || clock->ms < BC_MATCH_CLOCK_MAX_IDLE_MS) return 0.0f;
    f32 dropped = (f32)((double)clock->ms / 1000.0);
    clock->ms = 0;
    return dropped;
}

#endif /* OPENBC_TICK_H */
