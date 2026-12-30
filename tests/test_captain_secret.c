/* Who the server takes for one of its own captains. */

#include "test_util.h"
#include "server_captains.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/server_state.h"
#include "openbc/opcodes.h"
#include "openbc/game_builders.h"

#include <stdlib.h>
#include <string.h>

static u32 address(u8 a, u8 b, u8 c, u8 d)
{
    const u8 bytes[4] = { a, b, c, d };
    u32 ip;
    memcpy(&ip, bytes, sizeof(ip));
    return ip;
}

/* The password field of a connect: two bytes a letter, ended with a zero. */
static int field(u8 *out, const char *word)
{
    int n = 0;
    for (; *word; word++) { out[n++] = (u8)*word; out[n++] = 0; }
    out[n++] = 0;
    out[n++] = 0;
    return n;
}

TEST(only_the_secret_from_this_computer_is_a_captain)
{
    const u32 here = address(127, 0, 0, 1), lan = address(192, 168, 7, 3);
    u8 said[160], other[160];
    char secret[64];

    ASSERT(bc_captains_prepare(0));
    ASSERT(!bc_captains_knows((const u8 *)"", 0, here, 0));

    ASSERT(bc_captains_prepare(3));
    ASSERT_EQ_INT(3, bc_captains_seats());
    const char *set = getenv("OPENBC_CAPTAIN_SECRET");
    ASSERT(set != NULL && strlen(set) == 32);
    snprintf(secret, sizeof(secret), "%s", set);
    const int n = field(said, secret);
    ASSERT(bc_captains_knows(said, n, here, 0));
    ASSERT(!bc_captains_knows(said, n, lan, 0));              /* from elsewhere */
    ASSERT(bc_captains_knows(said, n, lan, lan));             /* the one address there is */
    ASSERT(!bc_captains_knows(NULL, 0, here, 0));             /* a name alone, or nothing */
    secret[31] = secret[31] == '0' ? '1' : '0';
    ASSERT(!bc_captains_knows(other, field(other, secret), here, 0));
    secret[31] = '\0';
    ASSERT(!bc_captains_knows(other, field(other, secret), here, 0));

    /* A new one at each start */
    ASSERT(bc_captains_prepare(3));
    ASSERT(!bc_captains_knows(said, n, here, 0));
}

/* A time limit that ran out among captains ends nothing, and the first person to come
 * finds the round new. */
TEST(captains_alone_end_no_round)
{
    bc_addr_t at = { 0, 0 };
    ASSERT(bc_captains_prepare(1));
    bc_peers_init(&g_peers);
    g_info.maxplayers = 2;
    g_time_limit = 1;
    g_game_ended = false;
    at.ip = address(127, 0, 0, 1);
    at.port = 1;
    const int slot = bc_peers_add_player(&g_peers, &at, 3, 0, 0);
    ASSERT(slot > 0);
    g_peers.peers[slot].captain = true;
    g_peers.peers[slot].score = 700;
    g_game_time = 100.0f;
    g_round_end_time = 60.0f;

    bc_check_time_limit();
    ASSERT(!g_game_ended);

    at.port = 2;
    bc_handle_connect(&at, 5);
    ASSERT_EQ_INT(0, g_peers.peers[slot].score);
    ASSERT(g_round_end_time == 160.0f);
    bc_check_time_limit();
    ASSERT(!g_game_ended);

    /* The person leaves; the time stands, and on their return the round is theirs. */
    const int person = slot == 1 ? 2 : 1;
    g_peers.peers[person].state = PEER_IN_GAME;
    bc_handle_peer_disconnect(person, false);
    bc_hold_round_clock(500.0f);
    ASSERT(g_round_end_time == 660.0f);
    g_peers.peers[slot].score = 900;
    bc_round_for_first_person(at.ip);    /* as their connect does */
    ASSERT(bc_peers_add_player(&g_peers, &at, 3, 0, 0) == person);
    g_peers.peers[person].state = PEER_IN_GAME;
    ASSERT_EQ_INT(900, g_peers.peers[slot].score);
    ASSERT(g_round_end_time == 660.0f);
    g_round_end_time = 160.0f;
    g_game_time = 161.0f;
    bc_check_time_limit();
    ASSERT(g_game_ended);
}

/* No captain is told a number that its seat has had. */
TEST(a_seats_numbers_go_on)
{
    const i32 first = bc_make_ship_id(2);
    ASSERT(bc_next_ship_number(2) == first);
    bc_note_ship_number(2, first, true);
    ASSERT(bc_next_ship_number(2) == first + BC_SHIP_NUMBER_STEP);
    bc_note_ship_number(2, first + 3 * BC_SHIP_NUMBER_STEP, true);
    bc_note_ship_number(2, first + BC_SHIP_NUMBER_STEP, true);      /* heard late */
    ASSERT(bc_next_ship_number(2) == first + 4 * BC_SHIP_NUMBER_STEP);
    bc_note_ship_number(2, first + 4 * BC_SHIP_NUMBER_STEP, false); /* a person */
    ASSERT(bc_next_ship_number(2) ==
           first + 4 * BC_SHIP_NUMBER_STEP + BC_PERSON_NUMBER_ROOM);
    bc_note_ship_number(2, bc_make_ship_id(3), true);               /* not this seat's */
    ASSERT(bc_next_ship_number(2) ==
           first + 4 * BC_SHIP_NUMBER_STEP + BC_PERSON_NUMBER_ROOM);
    bc_note_ship_number(2, first + 0x30000 - BC_SHIP_NUMBER_STEP, true);
    ASSERT(bc_next_ship_number(2) == first + BC_SHIP_NUMBER_STEP);  /* round again */
}

TEST_MAIN_BEGIN()
    RUN(only_the_secret_from_this_computer_is_a_captain);
    RUN(captains_alone_end_no_round);
    RUN(a_seats_numbers_go_on);
TEST_MAIN_END()
