/* What a bot does when a round ends: nothing with a ship, until the restart.
 *
 * The bot's own message handling and tick, compiled in, with no host behind the
 * socket. */

#include "test_util.h"

#define main openbc_bot_main
#include "../src/bot/main.c"
#undef main

#include "openbc/opcodes.h"
#include "openbc/client_fix.h"

/* Messages waiting to be delivered and bytes waiting to be sent. */
static int queued(const bot_t *b)
{
    int n = b->net.out_len;
    for (int i = 0; i < BOT_MAX_PENDING; i++) n += b->net.pending[i].used ? 1 : 0;
    return n;
}

/* There is no host to acknowledge: taken as delivered, or the bot gives up. */
static void delivered(bot_t *b)
{
    memset(b->net.pending, 0, sizeof(b->net.pending));
}

static void hear_opcode(bot_t *b, u8 opcode)
{
    u8 msg[8] = { opcode };
    on_message(b, msg, opcode == BC_MSG_END_GAME ? 5 : 1);
}

TEST(a_bot_has_no_ship_from_the_end_of_a_round_to_the_restart)
{
    static bot_t b;
    bc_addr_t host;
    u32 now;

    ASSERT(bc_net_init());
    ASSERT(bc_registry_load_dir(&g_reg, g_data));
    ASSERT(bot_resolve("127.0.0.1:9", &host));
    memset(&b, 0, sizeof(b));
    snprintf(b.net.name, sizeof(b.net.name), "Roundbot");
    ASSERT(bot_client_open(&b.net, &host));
    b.net.on_message = on_message;
    b.net.ctx = &b;
    b.net.state = BOT_IN_GAME;
    b.shown_state = BOT_IN_GAME;
    b.net.slot = 1;
    b.net.wire_slot = 2;
    b.net.system_index = 1;
    now = bc_ms_now();

    b.spawn_due = true;
    b.spawn_at_ms = now;
    bot_tick(&b, now, 0.01f);
    ASSERT_EQ_INT(1, b.spawns);
    ASSERT(b.flying);
    delivered(&b);

    b.died_trace = 42;          /* a loss heard of, and not yet told */
    b.died_conn = 7;
    hear_opcode(&b, BC_MSG_END_GAME);
    ASSERT(b.died_trace == 0 && b.died_conn == 0);
    ASSERT(!b.flying);
    ASSERT(own_ship(&b) == NULL);

    int before = queued(&b);
    u16 game = b.net.game_counter, low = b.net.low_counter;
    for (int i = 1; i <= 50; i++) bot_tick(&b, now + (u32)i * 200u, 0.2f);
    ASSERT_EQ_INT(1, b.spawns);
    ASSERT_EQ_INT((int)game, (int)b.net.game_counter);
    ASSERT_EQ_INT((int)low, (int)b.net.low_counter);
    ASSERT(queued(&b) <= before);

    /* Due to come back when the end arrives, or told to meanwhile: it waits. */
    b.spawn_due = true;
    b.spawn_at_ms = now;
    bot_tick(&b, now + 11000u, 0.01f);
    ASSERT_EQ_INT(1, b.spawns);

    b.world.team_of[3] = 2;                 /* a side said in the old round */
    hear_opcode(&b, BC_MSG_RESTART);
    ASSERT_EQ_INT(0, b.world.team_of[3]);
    bot_tick(&b, bc_ms_now() + RESTART_SPAWN_MS + 100u, 0.01f);
    ASSERT_EQ_INT(2, b.spawns);
    ASSERT(b.flying);
}

/* A full server of captains: never two in one class, though there are hardly more
 * classes than captains, and each still gets to fly them all. */
TEST(captains_of_one_program_never_fly_the_same_ship_twice_at_once)
{
    ASSERT(bc_registry_load_dir(&g_reg, g_data));
    int menu[BC_MAX_SHIPS];
    const int classes = bot_menu_ships(&g_reg, "", -1, menu);
    static bool flown[MAX_BOTS][BC_MAX_SHIPS];
    g_bot_count = 14;
    memset(g_bots, 0, sizeof(g_bots));
    for (int i = 0; i < g_bot_count; i++) bot_mind_init(&g_bots[i].mind, (u32)i + 1u, 0.0f);
    u32 dice = 7;
    for (int turn = 0; turn < 4000; turn++) {
        dice = dice * 1103515245u + 12345u;
        bot_t *b = &g_bots[(dice >> 16) % (u32)g_bot_count];
        b->flying = false;
        deal(b);
        b->flying = true;
        ASSERT(!g_reg.ships[b->class_index].server_only);
        flown[b - g_bots][b->class_index] = true;
        for (int i = 0; i < g_bot_count; i++)
            if (&g_bots[i] != b && g_bots[i].flying)
                ASSERT(g_bots[i].class_index != b->class_index);
    }
    for (int i = 0; i < g_bot_count; i++) {
        int all = 0;
        for (int k = 0; k < g_reg.ship_count; k++) all += flown[i][k];
        ASSERT_EQ_INT(classes, all);
    }
}

/* With every map at once a captain alone goes to where somebody is, by a warp, and a new
 * round in the middle of one finds it at the start again. On one map it never goes. */
TEST(a_captain_goes_where_somebody_is_by_a_warp)
{
    bot_t *b = &g_bots[0];
    bc_addr_t host;
    ASSERT(bc_net_init());
    ASSERT(bc_registry_load_dir(&g_reg, g_data));
    ASSERT(bot_resolve("127.0.0.1:9", &host));
    for (int maps = 1; maps <= 2; maps++) {
        memset(g_bots, 0, sizeof(g_bots));
        g_bot_count = 1;
        g_mind = true;
        snprintf(b->net.name, sizeof(b->net.name), "Captain");
        ASSERT(bot_client_open(&b->net, &host));
        b->net.on_message = on_message;
        b->net.ctx = b;
        b->net.state = b->shown_state = BOT_IN_GAME;
        b->net.slot = 1;
        b->net.wire_slot = 2;
        b->net.system_index = 3;
        b->systems[0] = maps > 1 ? 1 : 3;
        b->systems[1] = 3;
        b->system_count = maps;
        bot_mind_init(&b->mind, 5, 0.0f);
        u32 now = bc_ms_now();
        b->spawn_due = true;
        b->spawn_at_ms = now;
        bot_tick(b, now, 0.01f);
        ASSERT(b->flying && b->ship.st.place == 0);

        rc_ship_t *who = &b->world.ships[RC_MAX_SHIPS - 1];
        who->present = true;
        who->id = 0x4007FFFF;
        who->species = 1;
        who->owner = 5;
        who->team = 6;
        who->pos[0] = 500.0f;
        snprintf(who->region, sizeof(who->region), "Multi1");
        int waited = 0;
        for (; waited < 600 && !b->warp_ms; waited++) {
            bot_tick(b, now += 100u, 0.1f);
            delivered(b);
            b->net.heard_ms = now;
        }
        ASSERT(maps > 1 ? waited > 140 && waited < 460 : waited == 600);
        if (maps == 1) continue;
        ASSERT_EQ_INT(BC_PLACE_WARPING, b->ship.st.place);
        ASSERT(bc_vec3_dist(b->warp_out, (bc_vec3_t){ 500.0f, 0.0f, 0.0f }) < 111.0f);
        for (int i = 0; i < 80; i++) {
            bot_tick(b, now += 100u, 0.1f);
            delivered(b);
            b->net.heard_ms = now;
        }
        ASSERT(b->warp_ms && bc_vec3_dist(b->ship.st.pos, b->warp_out) < 0.01f);
        u8 msg[16] = { BC_OP_ENTER_SET };
        const i32 n = 7;
        memcpy(msg + 1, &b->ship.st.object_id, 4);
        memcpy(msg + 5, &n, 4);
        memcpy(msg + 9, "Multi1", 7);
        on_message(b, msg, 16);
        bot_tick(b, now += 100u, 0.1f);
        ASSERT(!b->warp_ms && b->flying);
        ASSERT(strcmp(here(b), "Multi1") == 0 && b->ship.st.place > 0);

        snprintf(who->region, sizeof(who->region), "Multi3");
        for (int i = 0; i < 1200 && !b->warp_ms; i++) {
            bot_tick(b, now += 100u, 0.1f);
            delivered(b);
            b->net.heard_ms = now;
        }
        ASSERT(b->warp_ms != 0);
        hear_opcode(b, BC_MSG_RESTART);
        ASSERT(!b->flying);
        for (int i = 0; i < 50 && !b->flying; i++) bot_tick(b, now += 100u, 0.1f);
        ASSERT(b->flying && !b->warp_ms && b->ship.st.place == 0);
        ASSERT(strcmp(here(b), "Multi3") == 0);
    }
    g_mind = false;
}

/* A person beside a starbase: no spot near them is inside it or against them. */
TEST(a_captain_does_not_come_out_of_warp_into_a_station)
{
    bot_t *b = &g_bots[0];
    ASSERT(bc_registry_load_dir(&g_reg, g_data));
    const bc_ship_class_t *base = NULL;
    for (int i = 0; i < g_reg.ship_count; i++)
        if (strstr(g_reg.ships[i].name, "Starbase") && g_reg.ships[i].hull.known &&
            (!base || g_reg.ships[i].radius > base->radius))
            base = &g_reg.ships[i];
    ASSERT(base != NULL);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, 1);
    memset(g_bots, 0, sizeof(g_bots));
    load_maps(b, 1);
    const int place = bc_world_place(&g_map, "Multi1", 6);
    ASSERT(place >= 0);

    rc_ship_t *station = &b->world.ships[0], *who = &b->world.ships[1];
    station->present = who->present = true;
    station->id = 0x4003FFFF;
    station->species = (u8)base->species_id;
    station->team = 0xFF;
    station->fwd[1] = station->up[2] = 1.0f;
    who->id = 0x4007FFFF;
    who->species = 1;
    who->owner = 5;
    who->team = 6;
    who->pos[1] = -90.0f;
    snprintf(station->region, sizeof(station->region), "Multi1");
    snprintf(who->region, sizeof(who->region), "Multi1");

    const bot_obstacle_t there[2] = { as_obstacle(b, station, 0), as_obstacle(b, who, 0) };
    bot_mind_init(&b->mind, 5, 0.0f);
    for (int i = 0; i < 50; i++) {
        bc_vec3_t spot;
        ASSERT(spot_near(b, cls, place, &spot));
        ASSERT(bot_start_free(spot, bot_hull_reach(cls), there, 2));
    }
}

/* The station systems are told by their own number. A captain loads their places, warps to
 * somebody in one and back, and names the script a game has for it. */
TEST(a_captain_warps_to_a_station_system_and_back)
{
    bot_t *b = &g_bots[0];
    bc_addr_t host;
    ASSERT(bc_net_init());
    ASSERT(bc_registry_load_dir(&g_reg, g_data));
    ASSERT(bot_resolve("127.0.0.1:9", &host));

    static const struct { const char *place, *script; } NAMES[] = {
        { "Starbase12", "Systems.Starbase12.Starbase12" },
        { "Vesuvi6", "Systems.Vesuvi.Vesuvi6" },
    };
    for (int k = 0; k < 2; k++) {
        u8 msg[128];
        const int len = (int)strlen(NAMES[k].script);
        const int n = bot_build_warp(1, NAMES[k].place, (bc_vec3_t){ 0, 0, 0 }, msg, sizeof(msg));
        ASSERT(n > 18 + len);
        ASSERT_EQ_INT(len, msg[17]);
        ASSERT(memcmp(msg + 18, NAMES[k].script, (size_t)len) == 0);
    }

    for (int k = 0; k < 2; k++) {
        memset(g_bots, 0, sizeof(g_bots));
        g_bot_count = 1;
        g_mind = true;
        snprintf(b->net.name, sizeof(b->net.name), "Captain");
        ASSERT(bot_client_open(&b->net, &host));
        b->net.on_message = on_message;
        b->net.ctx = b;
        b->net.state = b->shown_state = BOT_IN_GAME;
        b->net.slot = 1;
        b->net.wire_slot = 2;
        b->net.system_index = 2;    /* not a list another test has loaded */
        b->systems[0] = BC_STATIONS_SYSTEM;
        b->systems[1] = 2;
        b->system_count = 2;
        bot_mind_init(&b->mind, 5, 0.0f);
        u32 now = bc_ms_now();
        b->spawn_due = true;
        b->spawn_at_ms = now;
        bot_tick(b, now, 0.01f);
        ASSERT(b->flying && b->ship.st.place == 0);
        ASSERT(bc_world_place(&g_map, NAMES[k].place, (int)strlen(NAMES[k].place)) > 0);

        rc_ship_t *who = &b->world.ships[RC_MAX_SHIPS - 1];
        who->present = true;
        who->id = 0x4007FFFF;
        who->species = 1;
        who->owner = 5;
        who->team = 6;
        who->pos[0] = 500.0f;
        const char *there[2] = { NAMES[k].place, g_map.places[0] };
        for (int leg = 0; leg < 2; leg++) {
            snprintf(who->region, sizeof(who->region), "%s", there[leg]);
            for (int i = 0; i < 1500 && !b->warp_ms; i++) {
                bot_tick(b, now += 100u, 0.1f);
                delivered(b);
                b->net.heard_ms = now;
            }
            ASSERT(b->warp_ms != 0);
            for (int i = 0; i < 130 && b->warp_ms; i++) {
                bot_tick(b, now += 100u, 0.1f);
                delivered(b);
                b->net.heard_ms = now;
            }
            ASSERT(!b->warp_ms && b->flying);
            ASSERT(strcmp(here(b), there[leg]) == 0);
        }
        bot_client_leave(&b->net);
    }
    g_mind = false;
}

TEST_MAIN_BEGIN()
    RUN(a_captain_goes_where_somebody_is_by_a_warp);
    RUN(a_captain_does_not_come_out_of_warp_into_a_station);
    RUN(a_captain_warps_to_a_station_system_and_back);
    RUN(a_bot_has_no_ship_from_the_end_of_a_round_to_the_restart);
    RUN(captains_of_one_program_never_fly_the_same_ship_twice_at_once);
TEST_MAIN_END()
