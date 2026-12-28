#include "test_util.h"
#include "openbc/game_events.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"
#include <string.h>

/*
 * What one player's game sends is passed on to the others only in the shape a stock game
 * sends it: the original makes an object of whatever class an event names and uses it
 * unchecked. With the server's own code in this process.
 */

/* As player 1's stock client sent them in a game on the original's server. */
typedef struct { const u8 *msg; int len; } sample_t;

static const u8 START[] = { 0x07, 0x28,0x81,0,0, 0xD8,0,0x80,0, 0,0,0,0,
                            0x05,0,0,0x40, 0,0,0,0, 0,0,0,0 };
static const u8 STOP[] = { 0x08, 0x01,0x01,0,0, 0xDA,0,0x80,0, 0,0,0,0, 0x05,0,0,0x40 };
static const u8 SWITCH[] = { 0x0A, 0x04,0x01,0,0, 0xDD,0,0x80,0, 0,0,0,0,
                             0x2E,0,0x04,0x40, 0x00 };          /* another's ship */
static const u8 PRIORITY[] = { 0x11, 0x0C,0x01,0,0, 0x76,0,0x80,0, 0xD2,0x05,0x02,0,
                               0x85,0,0,0x40, 0x84,0,0,0x40 };
static const u8 PHASERS[] = { 0x12, 0x05,0x01,0,0, 0xE0,0,0x80,0, 0,0,0,0,
                              0x05,0,0,0x40, 0x00 };
static const u8 TORPEDOES[] = { 0x1B, 0x05,0x01,0,0, 0xFE,0,0x80,0, 0x07,0,0,0x40,
                                0x07,0,0,0x40, 0x01 };
static const u8 WARP[] = { 0x10, 0x2A,0x81,0,0, 0xED,0,0x80,0, 0,0,0,0, 0xFF,0xFF,0xFF,0x3F,
                           4, 'V','e','g','a', 0,0,0x80,0x3F, 0,0,0,0x40, 0,0,0x40,0x40,
                           0,0,0x80,0x40 };             /* where to, and how long */

#define SAMPLE(x) { x, (int)sizeof(x) }
static const sample_t SAMPLES[] = {
    SAMPLE(START), SAMPLE(STOP), SAMPLE(SWITCH), SAMPLE(PRIORITY), SAMPLE(PHASERS),
    SAMPLE(TORPEDOES), SAMPLE(WARP)
};
#define SAMPLE_COUNT ((int)(sizeof(SAMPLES) / sizeof(SAMPLES[0])))

static void two_players(void)
{
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    memset(&g_peers, 0, sizeof(g_peers));
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[2].state = PEER_IN_GAME;
}

/* What player 1 sends; how many messages player 2 then gets. */
static int reaches(const u8 *msg, int len)
{
    u8 copy[256];
    two_players();
    memcpy(copy, msg, (size_t)len);
    bc_handle_payload(1, copy, len);

    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[2].reliable_out.first; e; e = e->next)
        n++;
    return n;
}

TEST(what_a_stock_client_sends_is_passed_on)
{
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        ASSERT(bc_event_message_is_stock(SAMPLES[i].msg, SAMPLES[i].len));
        ASSERT_EQ_INT(reaches(SAMPLES[i].msg, SAMPLES[i].len), 1);
    }
}

TEST(a_message_cut_short_or_longer_reaches_nobody)
{
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        for (int len = 1; len < SAMPLES[i].len; len++)
            ASSERT_EQ_INT(reaches(SAMPLES[i].msg, len), 0);
        u8 longer[64] = { 0 };
        memcpy(longer, SAMPLES[i].msg, (size_t)SAMPLES[i].len);
        ASSERT_EQ_INT(reaches(longer, SAMPLES[i].len + 1), 0);
    }
}

TEST(a_class_the_message_does_not_carry_reaches_nobody)
{
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        u8 bad[64];
        memcpy(bad, SAMPLES[i].msg, (size_t)SAMPLES[i].len);
        bad[1] ^= 0x40;
        ASSERT_EQ_INT(reaches(bad, SAMPLES[i].len), 0);
    }
}

/* The receiver of these keeps the event number sent: any event of the game's otherwise. */
TEST(another_event_number_reaches_nobody)
{
    u8 bad[64];
    memcpy(bad, PRIORITY, sizeof(PRIORITY));
    bad[5] ^= 1;
    ASSERT_EQ_INT(reaches(bad, (int)sizeof(PRIORITY)), 0);
    memcpy(bad, PHASERS, sizeof(PHASERS));
    bad[5] ^= 1;
    ASSERT_EQ_INT(reaches(bad, (int)sizeof(PHASERS)), 0);
}

TEST(an_order_to_another_players_system_reaches_nobody)
{
    const sample_t own[] = { SAMPLE(START), SAMPLE(PRIORITY), SAMPLE(PHASERS),
                             SAMPLE(TORPEDOES) };
    for (int i = 0; i < 4; i++) {
        u8 bad[64];
        memcpy(bad, own[i].msg, (size_t)own[i].len);
        bad[15] = 0x04;                 /* the second seat's numbers */
        ASSERT_EQ_INT(reaches(bad, own[i].len), 0);
    }
}

/* No stock client sends these; the last two are the host's alone. */
TEST(kinds_no_client_sends_reach_nobody)
{
    u8 msg[32];
    memset(msg, 0, sizeof(msg));
    memcpy(msg, STOP, sizeof(STOP));
    msg[0] = BC_OP_ADD_REPAIR_LIST;
    ASSERT_EQ_INT(reaches(msg, (int)sizeof(STOP)), 0);
    msg[0] = BC_OP_CLIENT_EVENT;
    ASSERT_EQ_INT(reaches(msg, (int)sizeof(STOP)), 0);
    msg[0] = BC_OP_EXPLOSION;
    ASSERT_EQ_INT(reaches(msg, 14), 0);
}

/* A ship of a class a game cannot build would be built of nothing and used. */
TEST(a_ship_of_no_ships_class_reaches_nobody)
{
    u8 ship[64] = { 0x03, 0x00, 0x02,  0x08,0x80,0,0,  0xFF,0xFF,0xFF,0x3F, 5 };
    ASSERT_EQ_INT(reaches(ship, 40) > 0, 1);
    ship[3] = 0x77;
    ASSERT_EQ_INT(reaches(ship, 40), 0);
}

/* The original takes the length of the name for a signed number. */
TEST(a_warp_to_a_name_too_long_reaches_nobody)
{
    static u8 warp[34 + 255];
    memcpy(warp, WARP, 17);
    warp[17] = 127;
    ASSERT(bc_event_message_is_stock(warp, 34 + 127));
    warp[17] = 128;
    ASSERT(!bc_event_message_is_stock(warp, 34 + 128));
    warp[17] = 255;
    ASSERT(!bc_event_message_is_stock(warp, 34 + 255));
}

TEST_MAIN_BEGIN()
    RUN(a_warp_to_a_name_too_long_reaches_nobody);
    RUN(what_a_stock_client_sends_is_passed_on);
    RUN(a_message_cut_short_or_longer_reaches_nobody);
    RUN(a_class_the_message_does_not_carry_reaches_nobody);
    RUN(another_event_number_reaches_nobody);
    RUN(an_order_to_another_players_system_reaches_nobody);
    RUN(kinds_no_client_sends_reach_nobody);
    RUN(a_ship_of_no_ships_class_reaches_nobody);
    two_players();
TEST_MAIN_END()
