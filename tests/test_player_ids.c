#include "test_util.h"
#include "openbc/player_ids.h"
#include "openbc/opcodes.h"
#include "openbc/gamespy.h"

#include <string.h>

TEST(numbers_of_a_fresh_server)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    ASSERT_EQ_INT(bc_player_id_of(&ids, 0), 1);
    ASSERT_EQ_INT(bc_player_id_of(&ids, 1), 0);
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        ASSERT_EQ_INT(bc_player_id_take(&ids, i, 1000), i + 1);
        ASSERT_EQ_INT(bc_player_id_from_game_slot(i - 1), i + 1);
        ASSERT_EQ_INT(bc_player_slot_of(&ids, i + 1), i);
    }
}

TEST(a_number_comes_round_again_last)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    bc_player_id_take(&ids, 1, 0);
    bc_player_id_take(&ids, 2, 0);
    bc_player_id_leave(&ids, 2, 5000);
    ASSERT_EQ_INT(bc_player_id_of(&ids, 2), 0);
    ASSERT_EQ_INT(bc_player_slot_of(&ids, 3), -1);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 2, 60000), 4);

    /* Round to the start: 2 is still taken, 3 is free again */
    for (int id = 5; id <= (BC_FIRST_CALLER_ID - 1); id++)
        if (id != BC_UNUSED_PLAYER_ID) ASSERT_EQ_INT((int)bc_player_id_take(&ids, 2, 60000), id);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 2, 60000), 3);
}

/* Clients delete a departed player by number, 15 seconds after the goodbye. */
TEST(a_number_rests_before_it_is_used_again)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    u32 now = 0xFFFFF000u;                  /* the clock wraps meanwhile */
    for (int id = BC_FIRST_PLAYER_ID; id <= (BC_FIRST_CALLER_ID - 1); id++)
        if (id != BC_UNUSED_PLAYER_ID)
            ASSERT_EQ_INT((int)bc_player_id_take(&ids, 1, now + (id > 2 ? 10000 : 0)), id);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 1, now + 10000 + BC_PLAYER_ID_REST_MS + 1), 2);
    /* All rest: the one that has waited longest in turn is taken all the same */
    memset(&ids, 0, sizeof(ids));
    for (int id = BC_FIRST_PLAYER_ID; id <= (BC_FIRST_CALLER_ID - 1); id++)
        if (id != BC_UNUSED_PLAYER_ID) bc_player_id_take(&ids, 1, now);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 1, now), 2);
}

/* A server that runs for days: the numbers go round, past the one never given. */
TEST(numbers_go_round_without_92_and_those_in_use)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    ASSERT_EQ_INT((int)bc_player_id_take(&ids, 1, 0), 2);      /* stays all along */
    u32 now = 0;
    for (int n = 0; n < 1000; n++) {
        now += BC_PLAYER_ID_REST_MS + 1;
        const i32 id = bc_player_id_take(&ids, 2, now);
        ASSERT(id != BC_UNUSED_PLAYER_ID && id != 2);
        ASSERT(id >= BC_FIRST_PLAYER_ID && id < BC_FIRST_CALLER_ID);
    }
}

TEST(a_number_that_holds_a_score_is_passed_over)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    u32 now = 0;
    bc_player_id_take(&ids, 1, now);                            /* 2 */
    bc_player_id_leave(&ids, 1, now);
    bc_player_id_keep(&ids, 2);
    for (int n = 0; n < 300; n++) {
        now += BC_PLAYER_ID_REST_MS + 1;
        ASSERT((int)bc_player_id_take(&ids, 1, now) != 2);
    }
    /* Every number holds one: they are given again in turn all the same */
    for (int id = BC_FIRST_PLAYER_ID; id <= (BC_FIRST_CALLER_ID - 1); id++)
        bc_player_id_keep(&ids, id);
    const i32 first = bc_player_id_take(&ids, 1, now + BC_PLAYER_ID_REST_MS + 1);
    ASSERT(first >= BC_FIRST_PLAYER_ID && first != BC_UNUSED_PLAYER_ID);
}

TEST(nobody_and_out_of_range)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    ASSERT_EQ_INT(bc_player_id_of(&ids, -1), 0);
    ASSERT_EQ_INT(bc_player_id_of(&ids, BC_MAX_PLAYERS), 0);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 0, 0), 0);
    ASSERT_EQ_INT(bc_player_id_take(&ids, BC_MAX_PLAYERS, 0), 0);
    ASSERT_EQ_INT(bc_player_slot_of(&ids, 0), -1);      /* not an empty seat */
    ASSERT_EQ_INT(bc_player_id_from_game_slot(-2), 0);
    ASSERT_EQ_INT(bc_player_id_from_game_slot(BC_MAX_PLAYERS), 0);
    ASSERT(!bc_is_valid_player_id(0));
    ASSERT(bc_is_valid_player_id(1));
    ASSERT(bc_is_valid_player_id(BC_LAST_PLAYER_ID));
    ASSERT(!bc_is_valid_player_id(BC_FIRST_GUEST_ID));
}

/* Who is asked their name at the door of a full server takes none of a join's numbers,
 * and none that somebody has. */
TEST(callers_have_numbers_of_their_own)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    u32 now = 100000;
    const int first = bc_player_id_hold(&ids, now);
    ASSERT_EQ_INT(first, BC_FIRST_CALLER_ID);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 1, now), 2);
    bc_player_id_sit(&ids, 2, first, now);
    ASSERT(!ids.held[first]);
    ASSERT_EQ_INT(bc_player_id_of(&ids, 2), first);
    for (int i = 0; i < 100; i++) {             /* round and round, never that one */
        const int held = bc_player_id_hold(&ids, now);
        ASSERT(held > first && held <= BC_LAST_PLAYER_ID);
        ids.held[held] = false;
    }
    for (int i = BC_FIRST_CALLER_ID; i <= BC_LAST_PLAYER_ID; i++) ids.held[i] = true;
    ASSERT_EQ_INT(bc_player_id_hold(&ids, now), 0);
    ASSERT(bc_player_id_any_free(&ids));        /* and a join is not touched */
}

/* The number begins every packet its holder sends, and the server takes a packet for
 * the server list's query by its first byte before it asks who sent it. */
TEST(no_number_given_out_makes_a_packet_a_query)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    u8 seen[256] = { 0 };
    int given = 0;
    const int numbers = (BC_FIRST_CALLER_ID - 1) - BC_FIRST_PLAYER_ID;     /* all but one */
    for (u32 i = 0; i < (u32)numbers; i++) {
        const u8 packet[2] = { (u8)bc_player_id_take(&ids, 1, i * 20000u), 1 };
        ASSERT(!bc_gamespy_is_query(packet, sizeof(packet)));
        given += !seen[packet[0]];
        seen[packet[0]] = 1;
    }
    ASSERT_EQ_INT(given, numbers);
    /* Those refused at the door have numbers of their own. */
    for (int n = BC_FIRST_GUEST_ID; n <= 126; n++) {
        const u8 packet[2] = { (u8)n, 1 };
        ASSERT(!bc_gamespy_is_query(packet, sizeof(packet)));
    }
}

TEST_MAIN_BEGIN()
    RUN(numbers_of_a_fresh_server);
    RUN(callers_have_numbers_of_their_own);
    RUN(a_number_comes_round_again_last);
    RUN(a_number_rests_before_it_is_used_again);
    RUN(numbers_go_round_without_92_and_those_in_use);
    RUN(a_number_that_holds_a_score_is_passed_over);
    RUN(nobody_and_out_of_range);
    RUN(no_number_given_out_makes_a_packet_a_query);
TEST_MAIN_END()
