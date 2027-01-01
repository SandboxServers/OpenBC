/* ports: 29999 */
/* Who the server takes for one of its own captains. */

#include "test_util.h"
#include "server_captains.h"
#include "server_ships.h"
#include "openbc/net.h"
#include "openbc/log.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/server_state.h"
#include "openbc/opcodes.h"
#include "openbc/game_builders.h"

#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#  include <sys/stat.h>
#  include <unistd.h>
#endif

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
    bc_hold_round_clock(100.0f, 600.0f, 0.0f);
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

/* The captains' program ends and nobody is there: what was left of the round stays, also
 * over the reset an idle server makes of its clock. */
TEST(an_empty_server_keeps_the_held_time)
{
    ASSERT(bc_captains_prepare(1));
    bc_peers_init(&g_peers);
    g_time_limit = 1;
    g_game_ended = false;
    g_game_time = 100.0f;
    g_round_end_time = 130.0f;                  /* 30 seconds left */
    bc_keep_empty_server_open();
    ASSERT(g_round_end_time == 130.0f);

    /* As the loop does it: an hour's clock back to nothing, one tick on. */
    g_round_end_time = 3630.0f - 3600.0f;       /* what it dropped, taken off */
    bc_hold_round_clock(3600.0f, 0.5f, 3600.0f);
    ASSERT(g_round_end_time == 30.5f);

    ASSERT(bc_captains_prepare(0));             /* an ordinary server starts over */
    g_game_time = 100.0f;
    g_round_end_time = 130.0f;
    bc_keep_empty_server_open();
    ASSERT(g_round_end_time == 160.0f);
}

/* Mission5's starbase burning ends no round among captains, and the first person after
 * it finds a whole mission, also one who was in that round. */
TEST(a_starbase_lost_among_captains_ends_nothing)
{
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    ASSERT(bc_captains_prepare(1));
    bc_peers_init(&g_peers);
    g_time_limit = 0;
    g_frag_limit = 0;
    g_game_ended = false;
    base->state = PEER_IN_GAME;
    base->has_ship = false;
    base->ship.dying_time = 0.0f;
    g_base_lost = true;
    bc_server_ships_tick(0.1f);
    ASSERT(!g_game_ended);

    bc_note_person_left(address(127, 0, 0, 1));
    bc_round_for_first_person(address(127, 0, 0, 1));
    ASSERT(!g_base_lost);
    ASSERT(!g_game_ended);
}

/* The round ended while people were there, they left, and one comes back. */
TEST(an_ended_round_is_new_for_whoever_comes_among_captains)
{
    ASSERT(bc_captains_prepare(1));
    bc_peers_init(&g_peers);
    g_time_limit = 1;
    g_game_ended = true;
    bc_note_person_left(address(127, 0, 0, 1));
    bc_round_for_first_person(address(127, 0, 0, 1));
    ASSERT(!g_game_ended);
    g_time_limit = 0;                           /* and with no limit at all */
    g_game_ended = true;
    bc_round_for_first_person(address(127, 0, 0, 1));
    ASSERT(!g_game_ended);
}

/* A seat's ships keep below the late torpedoes, also from where a seat was left. */
TEST(ship_numbers_go_round_below_the_late_torpedoes)
{
    const i32 base = bc_make_ship_id(15);
    ASSERT(bc_ship_number(15, 0, 0, 0x80) == base);
    ASSERT(bc_ship_number(15, base + 0x2FF80, 0, 0x80) == base + 0x2FF80);
    ASSERT(bc_ship_number(15, base + 0x2FF80, 1, 0x80) == base + 0x80);
    ASSERT(bc_ship_number(15, base + 0x2FF80, 2, 0x80) == base + 0x100);
    for (int life = 0; life < 4000; life++)
        ASSERT(bc_ship_number(15, 0, life, 0x80) - base < BC_SHIP_NUMBERS_END);
}

/* The program is beside the server's own file, however the server was found; one that
 * cannot be started is not tried again, and the server is an ordinary one. */
TEST(captains_are_looked_for_beside_the_server_and_given_up)
{
    char bare[700], full[700];
    bc_captains_program("openbc-server", bare, sizeof(bare));    /* as through PATH */
    ASSERT(strstr(bare, "tests") != NULL);       /* this program's own folder */
    bc_captains_program("elsewhere/openbc-server", full, sizeof(full));
    ASSERT(strcmp(bare, full) == 0);

    ASSERT(bc_captains_prepare(2));              /* no openbc-bot beside this test */
    ASSERT(!bc_captains_start("openbc-server", 0, 29999, NULL, false, NULL, 0));
    ASSERT_EQ_INT(0, bc_captains_seats());
    ASSERT(!bc_captains_tick(bc_ms_now() + 60000u));

#ifdef __linux__
    /* One that starts and ends at once, again and again, is left alone after five. */
    bc_captains_program("openbc-server", full, sizeof(full));
    FILE *f = fopen(full, "w");
    ASSERT(f != NULL);
    fputs("#!/bin/sh\nexit 3\n", f);
    fclose(f);
    ASSERT_EQ_INT(0, chmod(full, 0700));
    ASSERT(bc_captains_prepare(2));
    ASSERT(bc_captains_start("openbc-server", 0, 29999, NULL, false, NULL, 0));
    u32 now = bc_ms_now();
    int ends = 0;
    while (bc_captains_seats() > 0 && ends < 20) {
        bool ended = false;                      /* at once, by the clock the server has */
        for (int i = 0; i < 500 && !ended; i++) {
            ended = bc_captains_tick(now);
            if (!ended) usleep(10000);
        }
        ASSERT(ended);
        ends++;
        now += 6000u;
        bc_captains_tick(now);                   /* starts it again */
    }
    remove(full);
    ASSERT_EQ_INT(5, ends);
    ASSERT_EQ_INT(0, bc_captains_seats());
#endif
}

/* [server].captain_ships is looked at before the start, and a wrong name says so. */
TEST(the_ships_named_for_captains_must_be_theirs)
{
    static bc_ship_class_t ships[5];    /* too large for a stack on Windows */
    static bc_game_registry_t reg;
    static const char *const NAMES[5] = { "Falke", "Habicht", "Turm", "Kahn", "Geist" };
    static const char *const FACTIONS[5] = { "Rot", "Blau", "Rot", "Blau", "Blau" };
    static const struct { const char *names, *says; bool teams; } WRONG[] = {
        { "Falke,Spatz", "names Spatz, and the game's data has no such ship", false },
        { "falke", "no such ship", false },
        { "Falk", "no such ship", false },
        { "Falke,", NULL, false },
        { "Turm", "names Turm, which can't both fly and shoot", false },
        { "Falke,Kahn", "names Kahn, which can't both fly and shoot", false },
        { "Geist", "names Geist, which players can't choose", false },
        { "Fal\"ke", "a quote or a backslash", false },
        { "Falke\\", "a quote or a backslash", false },
        { "Falke", "no ship for one side", true },
        { "Falke,Habicht", NULL, true },
        { "Falke", NULL, false },
        { "", NULL, true },
    };
    char why[300];
    memset(ships, 0, sizeof(ships));
    for (int i = 0; i < 5; i++) {
        snprintf(ships[i].name, sizeof(ships[i].name), "%s", NAMES[i]);
        snprintf(ships[i].faction, sizeof(ships[i].faction), "%s", FACTIONS[i]);
        ships[i].max_speed = i == 2 ? 0.0f : 5.0f;
        ships[i].phaser_banks = i == 3 ? 0 : 2;
    }
    ships[4].off_menu = true;
    memset(&reg, 0, sizeof(reg));
    reg.ships = ships;
    reg.ship_count = 5;
    for (size_t i = 0; i < sizeof(WRONG) / sizeof(WRONG[0]); i++) {
        why[0] = '\0';
        ASSERT(bc_captains_ships(&reg, WRONG[i].names, WRONG[i].teams, "Rot", why,
                                 sizeof(why)) == !WRONG[i].says);
        ASSERT(!WRONG[i].says || strstr(why, WRONG[i].says));
    }
}

TEST_MAIN_BEGIN()
    RUN(the_ships_named_for_captains_must_be_theirs);
    RUN(only_the_secret_from_this_computer_is_a_captain);
    RUN(captains_alone_end_no_round);
    RUN(a_seats_numbers_go_on);
    RUN(an_empty_server_keeps_the_held_time);
    RUN(a_starbase_lost_among_captains_ends_nothing);
    RUN(captains_are_looked_for_beside_the_server_and_given_up);
    RUN(an_ended_round_is_new_for_whoever_comes_among_captains);
    RUN(ship_numbers_go_round_below_the_late_torpedoes);
TEST_MAIN_END()
