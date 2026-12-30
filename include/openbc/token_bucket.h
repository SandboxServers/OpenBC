#ifndef OPENBC_TOKEN_BUCKET_H
#define OPENBC_TOKEN_BUCKET_H

#include "openbc/types.h"
#include <stdbool.h>

/* A token bucket with a deep burst and a slow refill, owned by the caller (one per player
 * and kind of event). Zeroed is "untouched": the first take fills it to `burst`, so a
 * bucket never starts empty. */
typedef struct {
    i32  tokens;   /* whole events it may still pass right now */
    u32  last;     /* when tokens were last refilled (ms) */
    u32  held;     /* events dropped since the last one got through */
    bool init;     /* has this bucket been filled yet */
} bc_token_t;

/* Take one token. Returns true to pass the event, false to drop it. On the first event
 * passed after some were dropped, *dropped is how many were held back (0 otherwise), so
 * the caller logs who and how much exactly once per flood. `burst` is the depth, `refill_
 * per_sec` the sustained rate it drains back at. Time differences are signed, so a stamp a
 * hair newer than `now` reads as ~0, never as a 49-day gap. */
bool bc_token_take(bc_token_t *b, i32 burst, i32 refill_per_sec, u32 now, u32 *dropped);

#endif /* OPENBC_TOKEN_BUCKET_H */
