#include "openbc/nearest.h"

#include <string.h>

#define LONGEST 63

/* How many letters to add, drop, change or swap with the next to get from a to b. */
static size_t distance(const char *a, const char *b)
{
    const size_t la = strlen(a), lb = strlen(b);
    if (la > LONGEST || lb > LONGEST) return LONGEST;
    size_t row[3][LONGEST + 1];
    for (size_t j = 0; j <= lb; j++) row[0][j] = j;
    for (size_t i = 1; i <= la; i++) {
        size_t *now = row[i % 3];
        const size_t *last = row[(i + 2) % 3], *before = row[(i + 1) % 3];
        now[0] = i;
        for (size_t j = 1; j <= lb; j++) {
            size_t best = last[j - 1] + (a[i - 1] != b[j - 1]);
            if (last[j] + 1 < best) best = last[j] + 1;
            if (now[j - 1] + 1 < best) best = now[j - 1] + 1;
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] &&
                before[j - 2] + 1 < best)
                best = before[j - 2] + 1;
            now[j] = best;
        }
    }
    return row[la % 3][lb];
}

const char *bc_nearest(const char *word, const char *const *known, size_t count)
{
    const char *found = NULL;
    size_t least = strlen(word) / 4 + 2;    /* one more than is still close */
    for (size_t i = 0; i < count; i++) {
        const size_t d = distance(word, known[i]);
        if (d < least) {
            least = d;
            found = known[i];
        }
    }
    return found;
}
