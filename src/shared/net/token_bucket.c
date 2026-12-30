/* A single deep-burst, slow-refill token bucket (N4 relay-flood limiter). Kept pure and
 * caller-owned so it is driven straight from a test and held per-player with no lock.
 * See token_bucket.h. */
#include "openbc/token_bucket.h"

bool bc_token_take(bc_token_t *b, i32 burst, i32 refill_per_sec, u32 now, u32 *dropped)
{
    *dropped = 0;
    if (burst <= 0) return true;              /* a non-positive depth means "no cap" */

    if (!b->init) {                           /* first use: start full */
        b->init   = true;
        b->tokens = burst;
        b->last   = now;
        b->held   = 0;
    } else {
        const i32 elapsed = (i32)(now - b->last);   /* signed: stamp may be newer */
        if (elapsed > 0 && refill_per_sec > 0) {
            const i64 add = (i64)elapsed * refill_per_sec / 1000;
            if (add > 0) {
                const i64 t = (i64)b->tokens + add;
                b->tokens = (i32)(t > burst ? burst : t);
                b->last  += (u32)(add * 1000 / refill_per_sec);  /* keep the remainder */
            }
        }
    }

    if (b->tokens > 0) {
        b->tokens--;
        if (b->held > 0) { *dropped = b->held; b->held = 0; }
        return true;
    }
    b->held++;
    return false;
}
