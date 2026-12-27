#include "test_util.h"
#include "openbc/player_ids.h"
#include "openbc/opcodes.h"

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
    for (int id = 5; id <= BC_LAST_PLAYER_ID; id++)
        ASSERT_EQ_INT(bc_player_id_take(&ids, 2, 60000), id);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 2, 60000), 3);
}

/* Clients delete a departed player by number, 15 seconds after the goodbye. */
TEST(a_number_rests_before_it_is_used_again)
{
    bc_player_ids_t ids;
    memset(&ids, 0, sizeof(ids));
    u32 now = 0xFFFFF000u;                  /* the clock wraps meanwhile */
    for (int id = BC_FIRST_PLAYER_ID; id <= BC_LAST_PLAYER_ID; id++)
        ASSERT_EQ_INT(bc_player_id_take(&ids, 1, now + (id > 2 ? 10000 : 0)), id);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 1, now + 10000 + BC_PLAYER_ID_REST_MS + 1), 2);
    /* All rest: the one that has waited longest in turn is taken all the same */
    memset(&ids, 0, sizeof(ids));
    for (int id = BC_FIRST_PLAYER_ID; id <= BC_LAST_PLAYER_ID; id++)
        bc_player_id_take(&ids, 1, now);
    ASSERT_EQ_INT(bc_player_id_take(&ids, 1, now), 2);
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

TEST_MAIN_BEGIN()
    RUN(numbers_of_a_fresh_server);
    RUN(a_number_comes_round_again_last);
    RUN(a_number_rests_before_it_is_used_again);
    RUN(nobody_and_out_of_range);
TEST_MAIN_END()
