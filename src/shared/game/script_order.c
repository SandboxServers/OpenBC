#include "openbc/script_order.h"

/* The dictionary as its Python places integer keys: a number starts at ~number, goes on
 * by steps from a polynomial when that place is taken, the table doubles when two thirds
 * are filled (looked at before every write, also one to a key already there), and a walk
 * goes by place. */
#define PLACES (2 * BC_SCRIPT_KEYS)

typedef struct {
    int size, used;
    i32 at[PLACES];             /* -1 is free */
} script_dict_t;

static void place(script_dict_t *d, i32 key)
{
    static const u32 polys[] = { 4 + 3, 8 + 3, 16 + 3, 32 + 5, 64 + 3, 128 + 3, 256 + 29 };
    const u32 mask = (u32)d->size - 1;
    const u32 i = ~(u32)key & mask;
    u32 step = ((u32)key ^ ((u32)key >> 3)) & mask;
    if (!step) step = mask;
    u32 p = i;
    while (d->at[p] >= 0 && d->at[p] != key) {
        p = (i + step) & mask;
        if (d->at[p] < 0 || d->at[p] == key) break;
        step <<= 1;
        if (step > mask) {
            int log2 = 0;
            while ((4 << log2) < d->size) log2++;
            step ^= polys[log2];
        }
    }
    if (d->at[p] < 0) d->used++;
    d->at[p] = key;
}

static void walk(const script_dict_t *d, i32 *keys)
{
    for (int p = 0, n = 0; p < d->size; p++)
        if (d->at[p] >= 0) keys[n++] = d->at[p];
}

static void put(script_dict_t *d, i32 key)
{
    if (d->used * 3 >= d->size * 2) {
        const script_dict_t old = *d;
        for (d->size = 4; d->size <= old.used * 2; d->size *= 2) {}
        for (int p = 0; p < d->size; p++) d->at[p] = -1;
        d->used = 0;
        for (int p = 0; p < old.size; p++)
            if (old.at[p] >= 0) place(d, old.at[p]);
    }
    place(d, key);
}

void bc_script_score_order(i32 *keys, int n)
{
    if (n < 2 || n > BC_SCRIPT_KEYS) return;
    /* The scripts copy the keys of the kills, then of the deaths, into one more
     * dictionary and walk that: two dictionaries one after the other, each key written
     * twice to the second. Teams have one. */
    script_dict_t kills = { 0 }, both = { 0 };
    for (int i = 0; i < n; i++) put(&kills, keys[i]);
    walk(&kills, keys);
    for (int again = 0; again < 2; again++)
        for (int i = 0; i < n; i++) put(&both, keys[i]);
    walk(&both, keys);
}
