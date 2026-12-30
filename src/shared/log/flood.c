/* Per-call-site log-flood cap: the token bucket, kept pure and table-owned so it can be
 * driven straight from a test and held per-thread without a lock. See log_flood.h. */
#include "openbc/log_flood.h"

bool bc_log_flood_take(bc_log_flood_t *table, unsigned slots, unsigned probe,
                       i32 burst, i32 refill_per_sec, const void *key,
                       u32 now, u32 *dropped)
{
    *dropped = 0;
    if (!key || slots == 0) return true;

    const unsigned mask = slots - 1;                 /* slots is a power of two */
    const unsigned base = (unsigned)(((size_t)key) >> 4) & mask;

    bc_log_flood_t *slot = NULL, *stalest = NULL;
    for (unsigned k = 0; k < probe; k++) {
        bc_log_flood_t *c = &table[(base + k) & mask];
        if (c->key == key) { slot = c; break; }      /* this call site's own slot */
        if (c->key == NULL) { slot = c; break; }     /* a free slot */
        if (!stalest || (i32)(c->last - stalest->last) < 0) stalest = c;  /* the oldest */
    }
    if (!slot) slot = stalest;                       /* whole run taken: evict the stalest */

    if (slot->key != key) {                          /* fresh (free or evicted): start full */
        slot->key    = key;
        slot->tokens = burst;
        slot->last   = now;
        slot->held   = 0;
        slot->over   = false;
    } else {
        const i32 elapsed = (i32)(now - slot->last);  /* signed: stamp may be newer */
        if (elapsed > 0 && refill_per_sec > 0) {
            const i64 add = (i64)elapsed * refill_per_sec / 1000;
            if (add > 0) {
                const i64 t = (i64)slot->tokens + add;
                slot->tokens = (i32)(t > burst ? burst : t);
                slot->last  += (u32)(add * 1000 / refill_per_sec);  /* keep the remainder */
            }
        }
    }

    if (slot->tokens > 0) {
        slot->tokens--;
        if (slot->over) {                            /* first line through after drops */
            *dropped   = slot->held;
            slot->held = 0;
            slot->over = false;
        }
        return true;
    }
    slot->held++;
    slot->over = true;
    return false;
}
