#ifndef OPENBC_LOG_FLOOD_H
#define OPENBC_LOG_FLOOD_H

#include "openbc/types.h"
#include <stdbool.h>

/* One call site's token bucket. A zero-filled slot (key == NULL) is free. The caller owns
 * the table, so it can be per-thread and need no lock. */
typedef struct {
    const void *key;     /* the call site, by its format-string pointer; NULL = free */
    i32         tokens;  /* whole lines it may still emit right now */
    u64         last;    /* when tokens were last refilled (ms) */
    u32         held;    /* lines dropped since the last one got through */
    bool        over;    /* currently over budget (dropping) */
} bc_log_flood_t;

/* A deep-burst, slow-refill cap keyed by call site, over a table the caller owns.
 *
 * `slots` must be a power of two. A site is found by open addressing: probe up to `probe`
 * slots from its hash for its own slot or a free one; only when that whole run is held by
 * other live sites is the stalest of the run evicted. So two call sites that hash alike
 * get adjacent, stable slots and are each capped on their own -- they do not reset each
 * other.
 *
 * Returns true to emit the line, false to drop it. A dropped line should not be formatted.
 * On the first line let through after some were dropped, *dropped is how many were held
 * back (0 otherwise), so the caller can note the count and a flood is never silent.
 *
 * Time differences are signed, so a slot stamp a hair newer than `now` reads as ~0, never
 * as a long gap; and 64 bits wide, so a call site idle for weeks fills again too. */
bool bc_log_flood_take(bc_log_flood_t *table, unsigned slots, unsigned probe,
                       i32 burst, i32 refill_per_sec, const void *key,
                       u64 now, u32 *dropped);

#endif /* OPENBC_LOG_FLOOD_H */
