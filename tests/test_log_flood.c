/* N11: the per-call-site log-flood cap. The bucket is tested straight through its pure
 * module (deterministic, with crafted colliding keys); the wiring in put_line is tested
 * through the log file (off by default, on when asked, trace never capped). */
#include "test_util.h"
#include "openbc/log.h"
#include "openbc/log_flood.h"

#include <stdio.h>
#ifdef _WIN32
#  include <windows.h>
#else
#  include <unistd.h>
#  define Sleep(ms) usleep((ms) * 1000)
#endif

#define LOG_PATH "test_log_flood_tmp.log"

/* ---- the pure bucket ---- */

/* Two keys that hash to the same base slot must each be capped on their own: open
 * addressing gives them neighbouring slots, so alternating between them does not reset
 * either (the bug the old one-slot version had). */
TEST(colliding_keys_are_capped_independently)
{
    bc_log_flood_t table[8];            /* power of two */
    memset(table, 0, sizeof(table));
    /* 0x1000>>4 = 0x100, 0x2000>>4 = 0x200; both & 7 == 0: same base slot. */
    const void *a = (const void *)(size_t)0x1000;
    const void *b = (const void *)(size_t)0x2000;
    u32 dropped = 0;

    /* burst 3, no refill, alternating a,b,a,b,... Each gets exactly 3 through, then is
     * capped -- neither resets the other. */
    for (int i = 0; i < 3; i++) {
        ASSERT(bc_log_flood_take(table, 8, 8, 3, 0, a, 100, &dropped));
        ASSERT(bc_log_flood_take(table, 8, 8, 3, 0, b, 100, &dropped));
    }
    ASSERT(!bc_log_flood_take(table, 8, 8, 3, 0, a, 100, &dropped));
    ASSERT(!bc_log_flood_take(table, 8, 8, 3, 0, b, 100, &dropped));
}

/* A drained site fills again, slowly, as time passes. */
TEST(the_bucket_refills_over_time)
{
    bc_log_flood_t table[8];
    memset(table, 0, sizeof(table));
    const void *k = (const void *)(size_t)0x30;
    u32 dropped = 0;

    ASSERT(bc_log_flood_take(table, 8, 8, 2, 1000, k, 0, &dropped));   /* burst 2 */
    ASSERT(bc_log_flood_take(table, 8, 8, 2, 1000, k, 0, &dropped));
    ASSERT(!bc_log_flood_take(table, 8, 8, 2, 1000, k, 0, &dropped));  /* drained */
    /* 1000/s refill: 3 ms later, ~3 tokens (capped at burst 2) are back. */
    ASSERT(bc_log_flood_take(table, 8, 8, 2, 1000, k, 3, &dropped));
}

/* The first line through after drops reports how many were held back; nothing is silent. */
TEST(the_held_back_count_is_reported)
{
    bc_log_flood_t table[8];
    memset(table, 0, sizeof(table));
    const void *k = (const void *)(size_t)0x50;
    u32 dropped = 0;

    ASSERT(bc_log_flood_take(table, 8, 8, 1, 1000, k, 0, &dropped));   /* burst 1: one through */
    for (int i = 0; i < 4; i++)
        ASSERT(!bc_log_flood_take(table, 8, 8, 1, 1000, k, 0, &dropped));  /* 4 held */
    ASSERT_EQ_INT(0, (int)dropped);                                   /* not reported while dropping */

    ASSERT(bc_log_flood_take(table, 8, 8, 1, 1000, k, 2, &dropped));  /* refilled: through */
    ASSERT_EQ_INT(4, (int)dropped);                                  /* the 4 held are reported */
}

/* A call site that was drained and then said nothing for 25 days, more than a signed 32-bit
 * count of milliseconds holds, is full again. */
TEST(a_long_silence_fills_the_bucket)
{
    bc_log_flood_t table[8];
    memset(table, 0, sizeof(table));
    const void *k = (const void *)(size_t)0x70;
    u32 dropped = 0;
    ASSERT(bc_log_flood_take(table, 8, 8, 1, 5, k, 0, &dropped));
    ASSERT(!bc_log_flood_take(table, 8, 8, 1, 5, k, 0, &dropped));
    ASSERT(bc_log_flood_take(table, 8, 8, 1, 5, k, 25ull * 24 * 3600 * 1000, &dropped));
    ASSERT_EQ_INT(1, (int)dropped);
}

/* ---- the wiring in put_line ---- */

static int count(const char *needle)
{
    static char text[1 << 18];     /* big enough for every line this test writes */
    FILE *f = fopen(LOG_PATH, "rb");
    size_t n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
    if (f) fclose(f);
    size_t kept = 0;               /* Windows ends its lines with \r\n */
    for (size_t i = 0; i < n; i++) if (text[i] != '\r') text[kept++] = text[i];
    text[kept] = '\0';
    int c = 0;
    size_t len = strlen(needle);
    for (const char *p = text; (p = strstr(p, needle)) != NULL; p += len) c++;
    return c;
}

/* Off by default: every line is written, so tests, the farm and the graders see them all. */
TEST(off_by_default_nothing_is_capped)
{
    remove(LOG_PATH);
    bc_log_init(LOG_INFO, LOG_PATH);
    for (int i = 0; i < 1000; i++) LOG_WARN("flood", "default line %d", i);
    bc_log_shutdown();
    ASSERT_EQ_INT(1000, count("default line"));
}

/* On, a flood of one line is cut well below what was emitted; a capture level is not. */
TEST(on_a_flood_is_capped_but_trace_is_not)
{
    remove(LOG_PATH);
    bc_log_flood_cap(true);
    bc_log_init(LOG_TRACE, LOG_PATH);   /* so trace lines are emitted at all */
    for (int i = 0; i < 1000; i++) LOG_WARN("flood", "capped line %d", i);
    for (int i = 0; i < 1000; i++) bc_log(LOG_TRACE, "cap", "trace line %d", i);
    bc_log_shutdown();
    bc_log_flood_cap(false);

    const int capped = count("capped line");
    ASSERT(capped < 1000 && capped > 0);          /* the flood was cut */
    ASSERT_EQ_INT(1000, count("trace line"));     /* a capture level is left whole */
}

/* The count is told whatever the length of the line that tells it, and the line stays whole:
 * around the end of the fixed buffer, and past it. */
TEST(the_count_is_told_on_long_lines_too)
{
    static char body[9100];
    static const int around[] = { 8100, 8150, 8160, 8165, 8170, 8175, 8180, 8190, 9000 };
    bc_log_flood_cap(true);
    for (size_t i = 0; i < sizeof(around) / sizeof(around[0]); i++) {
        remove(LOG_PATH);
        bc_log_init(LOG_WARN, LOG_PATH);
        memset(body, 'x', sizeof(body));
        body[around[i]] = '\0';
        char fmt[16];                    /* a call site of its own for each length */
        static char formats[16][8];
        snprintf(fmt, sizeof(fmt), "%%s!");
        memcpy(formats[i], fmt, 4);
        for (int k = 0; k < 600; k++) bc_log(LOG_WARN, "f", formats[i], "short");
        Sleep(450);                      /* two lines' worth of refill */
        bc_log(LOG_WARN, "f", formats[i], body);
        bc_log_shutdown();
        ASSERT_EQ_INT(1, count("x! (+"));
        ASSERT(count(" suppressed)\n") >= 1);     /* a slow machine lets a short one through */
    }
    bc_log_flood_cap(false);
}

TEST_MAIN_BEGIN()
    RUN(colliding_keys_are_capped_independently);
    RUN(the_bucket_refills_over_time);
    RUN(the_held_back_count_is_reported);
    RUN(a_long_silence_fills_the_bucket);
    RUN(off_by_default_nothing_is_capped);
    RUN(on_a_flood_is_capped_but_trace_is_not);
    RUN(the_count_is_told_on_long_lines_too);
TEST_MAIN_END()
