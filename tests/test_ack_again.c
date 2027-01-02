#include "test_util.h"
#include "openbc/ack_again.h"

/* How many of the next ten seconds' packets carry an acknowledgement, and when. */
static int sends(bc_ack_again_t *a, u32 from, u32 *first, u32 *last)
{
    int n = 0;
    for (u32 t = from; t < from + 10000; t += 10) {
        bc_outbox_t out;
        bc_outbox_init(&out);
        if (!bc_ack_again_put(a, &out, t)) continue;
        if (!n) *first = t;
        *last = t;
        n++;
    }
    return n;
}

TEST(said_eight_more_times_over_five_seconds)
{
    static bc_ack_again_t a;
    u32 first = 0, last = 0;
    bc_ack_again_keep(&a, 7, 0, false, 0, 1000);
    ASSERT_EQ_INT(sends(&a, 1000, &first, &last), BC_ACK_SENDS - 1);
    ASSERT_EQ_INT((int)first, 1680);
    ASSERT_EQ_INT((int)last, 1000 + 8 * BC_ACK_AGAIN_MS);
}

TEST(the_same_one_again_is_not_held_twice)
{
    static bc_ack_again_t a;
    u32 first = 0, last = 0;
    bc_ack_again_keep(&a, 7, 0, false, 0, 1000);
    bc_ack_again_keep(&a, 7, 0, false, 0, 1100);
    bc_outbox_t out;
    bc_outbox_init(&out);
    ASSERT_EQ_INT(bc_ack_again_put(&a, &out, 1780), 1);
    ASSERT_EQ_INT(sends(&a, 1790, &first, &last), BC_ACK_SENDS - 2);
}

TEST(channels_and_fragments_are_their_own)
{
    static bc_ack_again_t a;
    bc_ack_again_keep(&a, 7, 0x00, false, 0, 0);
    bc_ack_again_keep(&a, 7, 0x02, false, 0, 0);
    bc_ack_again_keep(&a, 7, 0x00, true, 0, 0);
    bc_ack_again_keep(&a, 7, 0x00, true, 1, 0);
    bc_outbox_t out;
    bc_outbox_init(&out);
    ASSERT_EQ_INT(bc_ack_again_put(&a, &out, BC_ACK_AGAIN_MS), 4);
    ASSERT_EQ_INT(out.pos, 2 + 4 + 4 + 5 + 5);
}

TEST(more_than_are_held_drops_the_oldest)
{
    static bc_ack_again_t a;
    for (u16 i = 0; i < BC_ACK_HELD + 3; i++)
        bc_ack_again_keep(&a, i, 0, false, 0, 0);
    bc_outbox_t out;
    bc_outbox_init(&out);
    ASSERT_EQ_INT(bc_ack_again_put(&a, &out, BC_ACK_AGAIN_MS), BC_ACK_HELD);
}

TEST_MAIN_BEGIN()
    RUN(said_eight_more_times_over_five_seconds);
    RUN(the_same_one_again_is_not_held_twice);
    RUN(channels_and_fragments_are_their_own);
    RUN(more_than_are_held_drops_the_oldest);
TEST_MAIN_END()
