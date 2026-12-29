/* Where a game's clock begins: OPENBC_GAME_START in milliseconds. */
#ifndef OPENBC_GAME_START_H
#define OPENBC_GAME_START_H

/* Not zero: programs use 0 for "never" */
#define GAME_START_MS 60000u
/* No later than this: the game's clock is to stay fine-grained. */
#define GAME_START_MAX_MS 600000u

/* The start text names, or GAME_START_MS where there is none or it is not a whole
 * number from GAME_START_MS to GAME_START_MAX_MS. */
static inline unsigned openbc_game_start(const char *text)
{
    unsigned long at = 0;
    if (!text || !*text) return GAME_START_MS;
    for (; *text; text++) {
        if (*text < '0' || *text > '9') return GAME_START_MS;
        at = at * 10 + (unsigned long)(*text - '0');
        if (at > GAME_START_MAX_MS) return GAME_START_MS;
    }
    return at < GAME_START_MS ? GAME_START_MS : (unsigned)at;
}

#endif
