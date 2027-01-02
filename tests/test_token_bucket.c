/* The deep-burst, slow-refill token bucket behind the weapon-fire relay limiter: it starts
 * full, drains one per event, refills at a steady rate, and reports exactly once how many
 * events it held back while empty. Pure, so it is driven straight here. */
#include "test_util.h"

#include "openbc/token_bucket.h"

#include <string.h>

/* Fills on first use, drains one per take, drops when empty, refills over time, and reports
 * the held count once when an event next gets through. */
TEST(fills_drains_holds_and_refills)
{
    bc_token_t b;
    memset(&b, 0, sizeof(b));
    u32 d = 0;

    /* First four at t=0: the bucket fills to the depth (4) and lets all four through. */
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ_INT(1, (int)bc_token_take(&b, 4, 1, 0, &d));
        ASSERT_EQ_INT(0, (int)d);
    }

    /* Empty now. These are held; a dropped event reports nothing itself. */
    ASSERT_EQ_INT(0, (int)bc_token_take(&b, 4, 1, 0, &d));    ASSERT_EQ_INT(0, (int)d);
    ASSERT_EQ_INT(0, (int)bc_token_take(&b, 4, 1, 0, &d));    ASSERT_EQ_INT(0, (int)d);
    ASSERT_EQ_INT(0, (int)bc_token_take(&b, 4, 1, 999, &d));  ASSERT_EQ_INT(0, (int)d); /* <1s: no refill */

    /* At one second, refill 1/s adds one token: it gets through, and the three held while
     * empty are reported this once. */
    ASSERT_EQ_INT(1, (int)bc_token_take(&b, 4, 1, 1000, &d));
    ASSERT_EQ_INT(3, (int)d);

    /* Empty again, one more held. Two seconds on, two tokens are back and the one held is
     * reported. */
    ASSERT_EQ_INT(0, (int)bc_token_take(&b, 4, 1, 1000, &d));  ASSERT_EQ_INT(0, (int)d);
    ASSERT_EQ_INT(1, (int)bc_token_take(&b, 4, 1, 3000, &d));
    ASSERT_EQ_INT(1, (int)d);
}

/* A non-positive depth means "no cap": everything passes. */
TEST(no_positive_depth_means_no_cap)
{
    bc_token_t b;
    memset(&b, 0, sizeof(b));
    u32 d = 0;
    for (int i = 0; i < 1000; i++)
        ASSERT_EQ_INT(1, (int)bc_token_take(&b, 0, 60, 0, &d));
}

/* A stamp a hair newer than now must read as no elapsed time, never a 49-day refill. */
TEST(a_newer_stamp_does_not_refill)
{
    bc_token_t b;
    memset(&b, 0, sizeof(b));
    u32 d = 0;
    ASSERT_EQ_INT(1, (int)bc_token_take(&b, 4, 4, 10000, &d));  /* fills at t=10000, 3 left */
    ASSERT_EQ_INT(1, (int)bc_token_take(&b, 4, 4,  9000, &d));  /* now < last: no refill, 2 left */
    ASSERT_EQ_INT(1, (int)bc_token_take(&b, 4, 4,  9000, &d));  /* 1 left */
    ASSERT_EQ_INT(1, (int)bc_token_take(&b, 4, 4,  9000, &d));  /* 0 left */
    ASSERT_EQ_INT(0, (int)bc_token_take(&b, 4, 4,  9000, &d));  /* empty -> dropped */
}

/* The same bucket stands behind the chat limit, at the depth and rate the chat limiter uses:
 * CHAT_BURST (96) deep, g_chat_limit (8 by default) a second. These cases show that the way
 * people actually talk never meets the limit, and only a machine flood is trimmed. */
#define CHAT_DEPTH  96
#define CHAT_RATE   8

/* A quick human burst -- a captain rattling off, or pasting, dozens of lines at once -- is
 * well inside the depth, so every line passes and none is held. */
TEST(chat_a_quick_human_burst_all_passes)
{
    bc_token_t b;
    memset(&b, 0, sizeof(b));
    u32 d = 0;
    for (int i = 0; i < 50; i++) {
        ASSERT_EQ_INT(1, (int)bc_token_take(&b, CHAT_DEPTH, CHAT_RATE, 0, &d));
        ASSERT_EQ_INT(0, (int)d);
    }
}

/* Steady talk over a long evening -- a few lines a second, minute after minute -- stays at or
 * under the refill, so it passes for as long as it goes on. */
TEST(chat_steady_talk_never_trips)
{
    bc_token_t b;
    memset(&b, 0, sizeof(b));
    u32 d = 0;
    for (int s = 0; s < 120; s++)
        for (int line = 0; line < 4; line++) {
            ASSERT_EQ_INT(1, (int)bc_token_take(&b, CHAT_DEPTH, CHAT_RATE, (u32)s * 1000, &d));
            ASSERT_EQ_INT(0, (int)d);
        }
}

/* A machine flood -- hundreds of lines in one instant -- passes only the depth, then the rest
 * are held; the held count is reported once when a line next gets through a second later. */
TEST(chat_a_machine_flood_is_trimmed)
{
    bc_token_t b;
    memset(&b, 0, sizeof(b));
    u32 d = 0;
    int passed = 0;
    for (int i = 0; i < 500; i++)
        passed += (int)bc_token_take(&b, CHAT_DEPTH, CHAT_RATE, 0, &d);
    ASSERT_EQ_INT(CHAT_DEPTH, passed);          /* only the depth got through at t=0 */

    /* One second on, the refill lets CHAT_RATE more through; the first reports the held ones. */
    ASSERT_EQ_INT(1, (int)bc_token_take(&b, CHAT_DEPTH, CHAT_RATE, 1000, &d));
    ASSERT_EQ_INT(500 - CHAT_DEPTH, (int)d);    /* every held line, reported once */
    for (int i = 1; i < CHAT_RATE; i++) {
        ASSERT_EQ_INT(1, (int)bc_token_take(&b, CHAT_DEPTH, CHAT_RATE, 1000, &d));
        ASSERT_EQ_INT(0, (int)d);
    }
    ASSERT_EQ_INT(0, (int)bc_token_take(&b, CHAT_DEPTH, CHAT_RATE, 1000, &d));  /* empty again */
}

TEST_MAIN_BEGIN()
    RUN(fills_drains_holds_and_refills);
    RUN(no_positive_depth_means_no_cap);
    RUN(a_newer_stamp_does_not_refill);
    RUN(chat_a_quick_human_burst_all_passes);
    RUN(chat_steady_talk_never_trips);
    RUN(chat_a_machine_flood_is_trimmed);
TEST_MAIN_END()
