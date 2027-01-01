#include "test_util.h"
#include "fixtures/module_path.h"
#include "openbc/module_loader.h"
#include "openbc/log.h"
#include "openbc/game_events.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/ship_data.h"
#include "openbc/game_builders.h"
#include "openbc/ship_power.h"
#include "openbc/server_state.h"
#include <math.h>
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
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
    memset(&g_peers, 0, sizeof(g_peers));
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[2].state = PEER_IN_GAME;
    g_peers.peers[1].object_id = bc_make_ship_id(0);
    g_peers.peers[2].object_id = bc_make_ship_id(1);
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
    /* What only a host says. The original's host takes these from a player, and with them
     * its game time, its collision setting and its player number. */
    static const u8 host_only[] = { BC_OP_SETTINGS, BC_OP_GAME_INIT, BC_OP_UI_SETTINGS,
                                    BC_MSG_END_GAME };
    for (int i = 0; i < (int)sizeof(host_only); i++) {
        msg[0] = host_only[i];
        ASSERT_EQ_INT(reaches(msg, (int)sizeof(STOP)), 0);
    }
}

/* A ship of a class a game cannot build would be built of nothing and used. */
TEST(a_ship_of_no_ships_class_reaches_nobody)
{
    u8 ship[64] = { 0x03, 0x00, 0x02,  0x08,0x80,0,0,  0xFF,0xFF,0xFF,0x3F, 5 };
    ASSERT_EQ_INT(reaches(ship, 49) > 0, 1);
    ship[11] = 46;                                  /* a species the game has not */
    ASSERT_EQ_INT(reaches(ship, 49), 0);
    ship[11] = 0;
    ASSERT_EQ_INT(reaches(ship, 49), 0);
    ship[11] = 5;
    ship[3] = 0x77;
    ASSERT_EQ_INT(reaches(ship, 49), 0);
}

/* The two names of a ship's create: each within the message, none counted beyond. */
TEST(a_ship_whose_names_do_not_fit_reaches_nobody)
{
    /* [op][seat][player], 44 bytes of the ship, "Ab", "Set" */
    u8 ship[64] = { 0x03, 0x00, 0x02,  0x08,0x80,0,0,  0xFF,0xFF,0xFF,0x3F, 5 };
    const int name = 47, set = 50, len = 54;
    ship[name] = 2; ship[name + 1] = 'A'; ship[name + 2] = 'b';
    ship[set] = 3; memcpy(ship + set + 1, "Set", 3);
    ASSERT(reaches(ship, len) > 0);
    for (int cut = 21; cut < len; cut++) ASSERT_EQ_INT(reaches(ship, cut), 0);
    const int lengths[] = { name, set };
    for (int i = 0; i < 2; i++) {
        u8 bad[64];
        memcpy(bad, ship, sizeof(bad));
        bad[lengths[i]] = 60;
        ASSERT_EQ_INT(reaches(bad, len), 0);
        bad[lengths[i]] = 0x80;
        ASSERT_EQ_INT(reaches(bad, len), 0);
    }
}

TEST(a_setting_the_game_has_not_reaches_nobody)
{
    u8 msg[18];
    memcpy(msg, PHASERS, sizeof(msg));
    for (int level = 0; level < 3; level++) {
        msg[17] = (u8)level;
        ASSERT_EQ_INT(reaches(msg, 18), 1);
    }
    msg[17] = 3;
    ASSERT_EQ_INT(reaches(msg, 18), 0);
    msg[17] = 0xFF;
    ASSERT_EQ_INT(reaches(msg, 18), 0);
    memcpy(msg, SWITCH, sizeof(msg));
    msg[17] = 2;
    ASSERT_EQ_INT(reaches(msg, 18), 0);
    const u8 team[6] = { 0x41, 2,0,0,0, 2 };
    ASSERT(!bc_message_is_whole(team, 6));
}

/* A shot is passed on under its sender's player number, whatever it says. */
TEST(a_shot_names_its_sender)
{
    /* [op][weapon:4][player][direction:3][flags] */
    const u8 shot[10] = { 0x1A, 0x06,0,0,0x40, 9, 0,0,0x7F, 0x00 };
    ASSERT(reaches(shot, 10) > 0);
    const u8 *told = g_peers.peers[2].reliable_out.first->data + 5;
    ASSERT_EQ(told[5], bc_player_id_of(&g_player_ids, 1));
}

static bc_game_registry_t g_data;

/* A ship's systems: all there, each setting one the game has. */
TEST(a_ships_systems_must_be_complete_and_in_range)
{
    ASSERT(bc_registry_load_dir(&g_data, "data/vanilla-1.1"));
    for (int i = 0; i < g_data.ship_count; i++) {
        const bc_ship_class_t *cls = &g_data.ships[i];
        u8 state[256];
        int len = bc_ship_build_spawn_health(NULL, cls, state, (int)sizeof(state));
        ASSERT(len > 0);
        ASSERT(bc_ship_spawn_state_is_sound(cls, state, len));
        for (int cut = 0; cut < len; cut++)
            ASSERT(!bc_ship_spawn_state_is_sound(cls, state, cut));
        ASSERT(!bc_ship_spawn_state_is_sound(cls, state, len + 1));
    }
}

/* Any one byte made 0xFE: refused where it is a setting (torpedo kind, phaser level,
 * tractor mode), taken where it is only a condition or a charge. */
TEST(a_torpedo_slot_past_an_empty_one_can_be_loaded)
{
    static bc_ship_class_t mod;
    ASSERT(bc_registry_load_dir(&g_data, "data/vanilla-1.1"));
    mod = *bc_registry_find_ship(&g_data, 5);
    memset(mod.torpedo_types, 0, sizeof(mod.torpedo_types));
    mod.torpedo_types[1] = 2;
    mod.torpedo_types[3] = 4;                   /* slots 0 and 2 name nothing */

    bc_ship_state_t ship;
    bc_ship_init(&ship, &mod, 0, 0x3FFFFFFF, 0, 0);
    u8 state[256];
    for (int slot = 0; slot < 6; slot++) {
        ship.torpedo_type = (u8)slot;
        int len = bc_ship_build_spawn_health(&ship, &mod, state, (int)sizeof(state));
        ASSERT(len > 0);
        ASSERT_EQ((int)bc_ship_spawn_state_is_sound(&mod, state, len),
                  (int)(slot == 0 || slot == 1 || slot == 3));
    }
}

/* The game tells of a torpedo group as of any other when a mod's ship has no tube in it. */
TEST(a_group_without_weapons_is_told_of_like_any_other)
{
    static bc_ship_class_t mod;
    ASSERT(bc_registry_load_dir(&g_data, "data/vanilla-1.1"));
    mod = *bc_registry_find_ship(&g_data, 5);
    bc_ss_entry_t *tubes = NULL;
    for (int i = 0; i < mod.ser_list.count; i++) {
        bc_ss_entry_t *e = &mod.ser_list.entries[i];
        if (e->child_count > 0 && e->child_hp_index[0] < mod.subsystem_count &&
            strcmp(mod.subsystems[e->child_hp_index[0]].type, "torpedo_tube") == 0) tubes = e;
    }
    ASSERT(tubes != NULL);
    int had = tubes->child_count;

    bc_ship_state_t ship;
    bc_ship_init(&ship, &mod, 0, 0x3FFFFFFF, 0, 0);
    u8 state[256];
    int whole = bc_ship_build_spawn_health(&ship, &mod, state, (int)sizeof(state));
    tubes->child_count = 0;
    snprintf(tubes->weapons, sizeof(tubes->weapons), "torpedo_tube");
    int len = bc_ship_build_spawn_health(&ship, &mod, state, (int)sizeof(state));
    ASSERT_EQ_INT(len, whole - had);            /* a byte for each tube, no more */
    ASSERT(bc_ship_spawn_state_is_sound(&mod, state, len));
    tubes->weapons[0] = '\0';
    ASSERT(!bc_ship_spawn_state_is_sound(&mod, state, len));
}

TEST(a_ship_of_no_length_is_not_built)
{
    u8 msg[64], blob[8] = { 0 };
    ASSERT_EQ(bc_build_object_create_team(msg, (int)sizeof(msg), 0, 0, blob, -1), -1);
}

/* What original clients did send must all pass, kind by kind */
TEST(the_ships_original_clients_made_are_sound)
{
    ASSERT(bc_registry_load_dir(&g_data, "data/vanilla-1.1"));
    FILE *f = fopen("tests/fixtures/stock_ship_creates.txt", "r");
    ASSERT(f != NULL);
    char line[1024];
    int ships = 0;
    while (fgets(line, sizeof(line), f)) {
        u8 blob[512];
        int len = 0;
        unsigned v;
        if (line[0] == '#') continue;
        while (sscanf(line + 2 * len, "%2x", &v) == 1) blob[len++] = (u8)v;
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_data, blob[8]);
        ASSERT(cls != NULL);
        int at = 44;                            /* the player's name, then the set's */
        at += 1 + blob[at];
        at += 1 + blob[at];
        ASSERT(bc_ship_spawn_state_is_sound(cls, blob + at, len - at));
        ships++;
    }
    fclose(f);
    ASSERT_EQ(ships, 16);
}

TEST(a_setting_in_a_ships_systems_has_a_range)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_data, 5);     /* Sovereign */
    u8 state[256];
    if (!cls) {                                 /* run on its own */
        ASSERT(bc_registry_load_dir(&g_data, "data/vanilla-1.1"));
        cls = bc_registry_find_ship(&g_data, 5);
    }
    ASSERT(cls != NULL);
    int len = bc_ship_build_spawn_health(NULL, cls, state, (int)sizeof(state));
    int refused = 0;
    for (int i = 0; i < len; i++) {
        u8 bad[256];
        memcpy(bad, state, (size_t)len);
        bad[i] = 0xFE;
        refused += !bc_ship_spawn_state_is_sound(cls, bad, len);
    }
    ASSERT_EQ_INT(refused, 3);
}

TEST(chat_and_a_team_choice_must_be_complete)
{
    u8 chat[16] = { 0x2C, 2,0,0,0, 3,0, 'h','i','!' };
    ASSERT(bc_message_is_whole(chat, 10));
    ASSERT(!bc_message_is_whole(chat, 9));
    ASSERT(!bc_message_is_whole(chat, 11));
    ASSERT(!bc_message_is_whole(chat, 6));
    chat[6] = 0xFF;
    ASSERT(!bc_message_is_whole(chat, 10));
    ASSERT_EQ_INT(reaches(chat, 10), 0);

    u8 team[8] = { 0x41, 2,0,0,0, 1 };
    ASSERT(bc_message_is_whole(team, 6));
    for (int len = 1; len < 6; len++) ASSERT_EQ_INT(reaches(team, len), 0);
}

/* The type is taken as a place in the ship's list of them. */
TEST(a_torpedo_type_no_ship_has_reaches_nobody)
{
    u8 msg[sizeof(TORPEDOES)];
    memcpy(msg, TORPEDOES, sizeof(TORPEDOES));
    msg[17] = 4;
    ASSERT_EQ_INT(reaches(msg, (int)sizeof(msg)), 0);
    msg[17] = 0xFF;
    ASSERT_EQ_INT(reaches(msg, (int)sizeof(msg)), 0);
}

/* A player's name, however it came, is ended when the others are told it. */
TEST(a_name_without_an_end_is_told_with_one)
{
    /* [number, two bytes of head][player][address:4] then "abc" and half a letter */
    static const u8 SENT[] = { 0xC0,0x01,0x00, 2, 127,0,0,1, 'a',0, 'b',0, 'c',0, 'd' };
    two_players();
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[2].state = PEER_IN_GAME;
    bc_learn_identity(1, SENT, (int)sizeof(SENT));

    /* [type][length][flags][number:2] then what is told */
    const bc_reliable_entry_t *e = g_peers.peers[1].system_out.first;
    ASSERT(e != NULL);
    const u8 *told = e->data + 5;
    static const u8 NAME[] = { 'a',0, 'b',0, 'c',0, 0,0 };
    ASSERT_EQ_INT(e->data[1], 5 + 5 + (int)sizeof(NAME));
    ASSERT(memcmp(told + 5, NAME, sizeof(NAME)) == 0);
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

/* A place or a time that is none would be flown to by every game that hears of it. */
TEST(a_warp_to_no_place_reaches_nobody)
{
    static u8 warp[34 + 10];
    const f32 good[4] = { -99.0f, 40.0f, 7.0f, 5.0f };
    const f32 bad[] = { NAN, INFINITY, -INFINITY, 1.0e10f, -1.0e10f };
    memcpy(warp, WARP, 17);
    warp[17] = 10;
    memset(warp + 18, 'a', 10);
    memcpy(warp + 28, good, sizeof(good));
    ASSERT(bc_event_message_is_stock(warp, sizeof(warp)));
    for (int i = 0; i < 4; i++)
        for (size_t k = 0; k < sizeof(bad) / sizeof(bad[0]); k++) {
            memcpy(warp + 28, good, sizeof(good));
            memcpy(warp + 28 + 4 * i, &bad[k], 4);
            ASSERT(!bc_event_message_is_stock(warp, sizeof(warp)));
        }
}

TEST(a_state_message_must_name_a_system)
{
    u8 msg[sizeof(SWITCH)];
    memcpy(msg, SWITCH, sizeof(SWITCH));
    u32 own = (u32)bc_make_ship_id(0), other = (u32)bc_make_ship_id(1);
    const u32 ships[] = { own, other };
    for (int s = 0; s < 2; s++) {
        for (int i = 0; i < 4; i++) msg[13 + i] = (u8)(ships[s] >> (8 * i));
        two_players();
        g_peers.peers[1].ship.object_id = (int)own;
        g_peers.peers[2].ship.object_id = (int)other;
        bc_handle_payload(1, msg, (int)sizeof(msg));
        ASSERT(g_peers.peers[2].reliable_out.first == NULL);
    }
    /* nor what is near no ship */
    for (int i = 0; i < 4; i++) msg[13 + i] = (u8)((other + 0x1000) >> (8 * i));
    two_players();
    g_peers.peers[1].ship.object_id = (int)own;
    g_peers.peers[2].ship.object_id = (int)other;
    bc_handle_payload(1, msg, (int)sizeof(msg));
    ASSERT(g_peers.peers[2].reliable_out.first == NULL);
    /* a system of either ship passes */
    for (int s = 0; s < 2; s++) {
        for (int i = 0; i < 4; i++) msg[13 + i] = (u8)((ships[s] + 5) >> (8 * i));
        two_players();
        g_peers.peers[1].ship.object_id = (int)own;
        g_peers.peers[2].ship.object_id = (int)other;
        bc_handle_payload(1, msg, (int)sizeof(msg));
        ASSERT(g_peers.peers[2].reliable_out.first != NULL);
    }
}

/* A stock client's torpedo: [tube:4][player][flags][direction:3][target:4][offset:4] */
static const u8 TORPEDO_SHOT[] = { 0x19, 0x06,0x01,0,0x40, 2, 1, 0x92,0xE8,0x39,
                                   0xFF,0xFF,0x0F,0x40, 0,0xB1,0x9D,0x14 };

/* Species 3 is a ship with torpedo tubes and no cannons. */
static int fire_reaches_of(u16 species, u8 opcode, int weapon_id)
{
    u8 msg[32] = { 0 };
    int len = opcode == BC_OP_TORPEDO_FIRE ? (int)sizeof(TORPEDO_SHOT) : 10;
    if (opcode == BC_OP_TORPEDO_FIRE) memcpy(msg, TORPEDO_SHOT, sizeof(TORPEDO_SHOT));
    msg[0] = opcode;
    for (int i = 0; i < 4; i++) msg[1 + i] = (u8)((u32)weapon_id >> (8 * i));

    two_players();
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = bc_registry_find_ship_index(&g_registry, species);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    p->object_id = bc_make_ship_id(0);
    bc_ship_init(&p->ship, cls, p->class_index, p->object_id, 1, 0);
    bc_ship_assign_subsystem_ids(&p->ship, cls);
    bc_handle_payload(1, msg, len);

    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[2].reliable_out.first; e; e = e->next)
        n++;
    return n;
}

#define fire_reaches(opcode, id) fire_reaches_of(3, opcode, id)

TEST(a_shot_names_a_weapon_of_the_ship)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    g_registry_loaded = true;
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_registry, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, bc_registry_find_ship_index(&g_registry, 3),
                 bc_make_ship_id(0), 1, 0);
    bc_ship_assign_subsystem_ids(&ship, cls);
    int tubes = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        bool tube = strcmp(cls->subsystems[i].type, "torpedo_tube") == 0;
        tubes += tube;
        ASSERT_EQ_INT(fire_reaches(BC_OP_TORPEDO_FIRE, ship.subsys_obj_id[i]), tube);
        ASSERT_EQ_INT(fire_reaches(BC_OP_PULSE_FIRE, ship.subsys_obj_id[i]), 0);
    }
    ASSERT(tubes > 0);
    ASSERT_EQ_INT(fire_reaches(BC_OP_TORPEDO_FIRE, ship.object_id), 0);
    ASSERT_EQ_INT(fire_reaches(BC_OP_TORPEDO_FIRE, ship.object_id + 200), 0);
    g_registry_loaded = false;
}

/* Every tube and cannon of every ship a player can choose. */
TEST(every_ships_weapons_may_be_fired)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    g_registry_loaded = true;
    int ships = 0;
    for (u16 species = 1; species <= 64; species++) {
        int index = bc_registry_find_ship_index(&g_registry, species);
        if (index < 0) continue;
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, index);
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, index, bc_make_ship_id(0), 1, 0);
        bc_ship_assign_subsystem_ids(&ship, cls);
        for (int i = 0; i < cls->subsystem_count; i++) {
            const char *type = cls->subsystems[i].type;
            bool tube = strcmp(type, "torpedo_tube") == 0;
            bool cannon = strcmp(type, "pulse_weapon") == 0;
            if (!tube && !cannon) continue;
            ASSERT_EQ_INT(fire_reaches_of(species, tube ? BC_OP_TORPEDO_FIRE
                                                        : BC_OP_PULSE_FIRE,
                                          ship.subsys_obj_id[i]), 1);
        }
        ships++;
    }
    ASSERT(ships >= 16);
    g_registry_loaded = false;
}

/* Whether a torpedo from that tube is now kept from the others */
static bool shot_dropped(int tube)
{
    u8 msg[sizeof(TORPEDO_SHOT)];
    memcpy(msg, TORPEDO_SHOT, sizeof(TORPEDO_SHOT));
    for (int i = 0; i < 4; i++) msg[1 + i] = (u8)((u32)tube >> (8 * i));
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    bc_handle_payload(1, msg, (int)sizeof(msg));
    return g_peers.peers[2].reliable_out.first == NULL;
}

/* A shot from the ship just lost, or from the one before the present one, is a real one */
TEST(a_shot_of_a_ship_lost_or_left_passes)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    g_registry_loaded = true;
    int index = bc_registry_find_ship_index(&g_registry, 3);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, index);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, index, bc_make_ship_id(0), 1, 0);
    bc_ship_assign_subsystem_ids(&ship, cls);
    int tube = 0;
    for (int i = 0; i < cls->subsystem_count && !tube; i++)
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") == 0) tube = ship.subsys_obj_id[i];

    /* it burns */
    ASSERT_EQ_INT(fire_reaches(BC_OP_TORPEDO_FIRE, tube), 1);
    g_peers.peers[1].has_ship = false;
    g_peers.peers[1].ship.dying_time = 5.0f;
    ASSERT(!shot_dropped(tube));

    /* the next one is there, as the original makes it: [03][player][team][ship] */
    u8 create[512] = { BC_OP_OBJ_CREATE_TEAM, 0, 2 };
    FILE *f = fopen("tests/fixtures/stock_ship_creates.txt", "r");
    ASSERT(f != NULL);
    char line[1024];
    int len = 0;
    unsigned v;
    do { ASSERT(fgets(line, sizeof(line), f) != NULL); } while (line[0] == '#');
    fclose(f);
    while (sscanf(line + 2 * len, "%2x", &v) == 1) create[3 + len++] = (u8)v;
    u32 next = (u32)bc_make_ship_id(0) + 0x80;
    for (int i = 0; i < 4; i++) create[7 + i] = (u8)(next >> (8 * i));
    bc_handle_payload(1, create, 3 + len);
    ASSERT_EQ((u32)g_peers.peers[1].ship.object_id, next);
    ASSERT(!shot_dropped(tube));
    g_registry_loaded = false;
}

/* A mod's data may not say how its systems are numbered: nothing is asked then */
TEST(a_ship_whose_numbers_are_not_known_fires_as_before)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    g_registry_loaded = true;
    g_registry.ships[bc_registry_find_ship_index(&g_registry, 3)].ser_list.entries[0].part = 0;
    ASSERT_EQ_INT(fire_reaches(BC_OP_TORPEDO_FIRE, bc_make_ship_id(0) + 200), 1);
    g_registry_loaded = false;
}

/* A third player as well: what "everybody" means needs more than one other. */
static void three_players(void)
{
    two_players();
    g_peers.peers[3].state = PEER_IN_GAME;
    g_peers.peers[3].object_id = bc_make_ship_id(2);
    for (int slot = 1; slot <= 3; slot++)       /* the numbers the seats have */
        bc_player_id_sit(&g_player_ids, slot, slot + 1, 0);
}

/* Whether a player's queue holds exactly these messages, in this order. */
static bool holds(int slot, const sample_t *msgs, int count)
{
    const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first;
    for (int i = 0; i < count; i++, e = e->next)
        if (!e || e->len != msgs[i].len + 5 ||
            memcmp(e->data + 5, msgs[i].msg, (size_t)msgs[i].len) != 0) return false;
    return e == NULL;
}

/* What player 1 sends in a row, handled from a copy. */
static void says(const sample_t *msgs, int count)
{
    u8 copy[64];
    three_players();
    for (int i = 0; i < count; i++) {
        memcpy(copy, msgs[i].msg, (size_t)msgs[i].len);
        bc_handle_payload(1, copy, msgs[i].len);
    }
}

TEST(a_shot_or_an_order_reaches_every_other_player_in_order_and_not_its_sender)
{
    u8 torpedo[sizeof(TORPEDO_SHOT)];
    u8 pulse[10] = { 0x1A, 0x06,0,0,0x40, 0, 0,0,0x7F, 0x00 };
    memcpy(torpedo, TORPEDO_SHOT, sizeof(torpedo));
    three_players();
    torpedo[5] = pulse[5] = (u8)bc_player_id_of(&g_player_ids, 1);
    const sample_t sent[] = { SAMPLE(START), SAMPLE(torpedo), SAMPLE(pulse), SAMPLE(STOP),
                              SAMPLE(PRIORITY), SAMPLE(PHASERS), SAMPLE(TORPEDOES) };
    says(sent, 7);
    ASSERT(holds(2, sent, 7));
    ASSERT(holds(3, sent, 7));
    ASSERT(holds(1, sent, 0));
}

TEST(chat_and_a_team_choice_reach_everybody_the_sender_too)
{
    u8 chat[10] = { 0x2C, 0,0,0,0, 3,0, 'h','i','!' };
    u8 team[6] = { 0x41, 0,0,0,0, 1 };
    three_players();
    chat[1] = team[1] = (u8)bc_player_id_of(&g_player_ids, 1);
    const sample_t sent[] = { SAMPLE(chat), SAMPLE(team) };
    says(sent, 2);
    for (int slot = 1; slot <= 3; slot++) ASSERT(holds(slot, sent, 2));
}

TEST(team_chat_reaches_the_sender_and_their_side_only)
{
    u8 chat[10] = { 0x2D, 0,0,0,0, 3,0, 'h','i','!' };
    three_players();
    chat[1] = (u8)bc_player_id_of(&g_player_ids, 1);
    const bool mode = g_team_mode;
    g_team_mode = true;
    for (int slot = 1; slot <= 3; slot++) {
        g_peers.peers[slot].has_ship = true;
        g_peers.peers[slot].ship.team_id = g_player_teams[slot] = slot == 3;
    }
    bc_handle_payload(1, chat, (int)sizeof(chat));
    g_team_mode = mode;
    const sample_t sent[] = { SAMPLE(chat) };
    ASSERT(holds(1, sent, 1));
    ASSERT(holds(2, sent, 1));
    ASSERT(holds(3, sent, 0));
}

TEST(a_clients_end_of_the_game_reaches_nobody)
{
    u8 end[8];
    int len = bc_build_end_game(end, (int)sizeof(end), 0);
    ASSERT_EQ_INT(len, 5);
    const sample_t sent[] = { { end, len } };
    says(sent, 1);
    for (int slot = 1; slot <= 3; slot++) ASSERT(holds(slot, sent, 0));
}

static int observed_chat;

static void intercept(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    const obc_packet_t *p = ctx->event_data;
    if (api && ctx->sender_slot == 1 && p->data.chat.sender_id == 2 &&
        p->wire[1] == 2 && !strcmp(p->data.chat.message, "hi!"))
        observed_chat++;
    ctx->cancelled = true;
}

TEST(protocol_dll_sees_only_complete_chat_with_corrected_sender)
{
    static obc_module_loader_t loader;
    static obc_server_cfg_t cfg;
    obc_event_bus_init();
    obc_config_defaults(&cfg);
    cfg.module_count = 1;
    snprintf(cfg.modules[0].name, sizeof(cfg.modules[0].name), "protocol");
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll), "build/modules/protocol" MODULE_EXT);
    ASSERT_EQ_INT(0, obc_module_loader_init(&loader, &cfg));
    ASSERT(obc_module_decoder() != NULL);
    ASSERT_EQ_INT(0, obc_event_subscribe("chat", intercept, 50));
    three_players();
    observed_chat = 0;
    u8 chat[] = { BC_MSG_CHAT, 99,0,0,0, 3,0, 'h','i','!' };
    bc_handle_payload(1, chat, sizeof(chat) - 1);
    ASSERT_EQ_INT(0, observed_chat);
    bc_handle_payload(1, chat, sizeof(chat));
    ASSERT_EQ_INT(1, observed_chat);
    for (int i = 1; i <= 3; ++i) ASSERT(holds(i, NULL, 0));
    obc_module_loader_shutdown(&loader);
    ASSERT(!obc_module_decoder());
    obc_event_bus_shutdown();
}

static int callback_count;
static void count_and_cancel(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    callback_count++;
    ctx->cancelled = true;
}

static void suppress_create(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    ctx->suppress_relay = true;
}

TEST(a_suppressed_spawn_is_not_replayed_and_a_loss_is_reported_once)
{
    static obc_module_loader_t loader;
    static obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    ASSERT(obc_config_load_str(
        "[game]\nmission_file='tests/fixtures/binding-kill.toml'\n"
        "[[modules]]\nname='native'\ndll='build/tests/binding" MODULE_EXT "'\n"
        "[[modules]]\nname='filter'\nlua='tests/fixtures/wave2.lua'\n", &cfg));
    obc_event_bus_init();
    ASSERT_EQ_INT(0, obc_module_loader_init(&loader, &cfg));
    ASSERT_EQ_INT(0, obc_event_subscribe("obj_create", suppress_create, 0));
    ASSERT_EQ_INT(0, obc_event_subscribe("observed_loss", count_and_cancel, 0));
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    g_registry_loaded = true;
    three_players();
    u8 create[516] = { BC_OP_OBJ_CREATE_TEAM, 0, 2 };
    FILE *f = fopen("tests/fixtures/stock_ship_creates.txt", "r");
    ASSERT(f != NULL);
    char line[1024];
    do { ASSERT(fgets(line, sizeof(line), f) != NULL); } while (line[0] == '#');
    fclose(f);
    int len = 0;
    unsigned v;
    while (sscanf(line + 2 * len, "%2x", &v) == 1) create[3 + len++] = (u8)v;
    u32 id = (u32)bc_make_ship_id(0) + 0x80;
    u8 request[5] = { BC_OP_REQUEST_OBJ };
    for (int i = 0; i < 4; i++) request[i+1] = create[7+i] = (u8)(id >> (8 * i));
    bc_handle_payload(1, create, 3 + len);
    ASSERT(g_peers.peers[1].has_ship && !g_peers.peers[1].spawn_len);
    bc_handle_payload(2, request, sizeof(request));
    ASSERT(holds(2, NULL, 0));
    callback_count = 0;
    u8 destruct = BC_OP_HOST_MSG;
    bc_handle_payload(1, &destruct, 1);
    bc_handle_payload(1, &destruct, 1);
    ASSERT_EQ_INT(1, callback_count);
    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();
    g_registry_loaded = false;
}

TEST(rejected_client_messages_do_not_fire_events)
{
    three_players();
    obc_event_bus_init();
    callback_count = 0;
    ASSERT_EQ_INT(0, obc_event_subscribe("end_game", count_and_cancel, 10));
    ASSERT_EQ_INT(0, obc_event_subscribe("restart_game", count_and_cancel, 10));
    ASSERT_EQ_INT(0, obc_event_subscribe("team_message", count_and_cancel, 10));
    u8 end[] = { BC_MSG_END_GAME, 1, 0, 0, 0 };
    u8 restart[] = { BC_MSG_RESTART, 1 };
    u8 team[] = { BC_MSG_TEAM_MESSAGE, 3, 0, 0, 0, 1 };
    bc_handle_payload(1, end, sizeof(end));
    bc_handle_payload(1, restart, sizeof(restart));
    bc_handle_payload(2, restart, 1);
    bc_handle_payload(1, team, sizeof(team));
    ASSERT_EQ_INT(0, callback_count);
    obc_event_bus_shutdown();
}

TEST(cancelled_shots_still_spend_the_fire_budget)
{
    three_players();
    obc_event_bus_init();
    callback_count = 0;
    ASSERT_EQ_INT(0, obc_event_subscribe("pulse_fire", count_and_cancel, 10));
    u8 pulse[] = { 0x1A, 0x06,0,0,0x40, 2, 0,0,0x7F, 0x00 };
    g_peers.peers[1].fire_bucket = (bc_token_t){ .tokens = 1, .last = bc_ms_now() + 1000, .init = true };
    bc_handle_payload(1, pulse, sizeof(pulse));
    bc_handle_payload(1, pulse, sizeof(pulse));
    ASSERT_EQ_INT(1, callback_count);
    ASSERT_EQ_INT(1, g_peers.peers[1].fire_bucket.held);
    ASSERT(holds(2, NULL, 0));
    obc_event_bus_shutdown();
}

TEST(loaded_chat_filters_by_team_and_configuration)
{
    static obc_module_loader_t loader;
    static obc_server_cfg_t cfg;
    obc_event_bus_init();
    obc_config_defaults(&cfg);
    const char *base = "[[modules]]\nname='chat'\ndll='build/modules/chat" MODULE_EXT "'\n";
    ASSERT(obc_config_load_str(base, &cfg));
    ASSERT_EQ_INT(0, obc_module_loader_init(&loader, &cfg));
    three_players();
    bool old = g_team_mode;
    g_team_mode = true;
    for (int i = 1; i <= 3; ++i) {
        g_peers.peers[i].has_ship = i != 1;
        g_player_teams[i] = i == 3;
    }
    u8 chat[] = { BC_MSG_TEAM_CHAT, 2,0,0,0, 3,0, 'h','i','!' };
    const sample_t sent[] = { SAMPLE(chat) };
    bc_handle_payload(1, chat, sizeof(chat));
    ASSERT(holds(2, sent, 1) && holds(3, NULL, 0));
    obc_module_loader_shutdown(&loader);
    char config[256];
    snprintf(config, sizeof(config), "%s[modules.config]\nteam_chat_enabled=false\n", base);
    ASSERT(obc_config_load_str(config, &cfg));
    ASSERT_EQ_INT(0, obc_module_loader_init(&loader, &cfg));
    g_peers.peers[1].has_ship = true;
    bc_handle_payload(1, chat, sizeof(chat));
    ASSERT(holds(1, NULL, 0) && holds(2, sent, 1) && holds(3, NULL, 0));
    g_team_mode = old;
    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();
}

TEST_MAIN_BEGIN()
    RUN(a_suppressed_spawn_is_not_replayed_and_a_loss_is_reported_once);
    RUN(rejected_client_messages_do_not_fire_events);
    RUN(cancelled_shots_still_spend_the_fire_budget);
    RUN(loaded_chat_filters_by_team_and_configuration);
    RUN(protocol_dll_sees_only_complete_chat_with_corrected_sender);
    /* Replay the existing stock and malformed-message corpus through the DLL. */
    static obc_module_loader_t loader;
    static obc_server_cfg_t cfg;
    obc_event_bus_init();
    obc_config_defaults(&cfg);
    if (!obc_config_load_str("[[modules]]\nname='protocol'\ndll='build/modules/protocol"
                             MODULE_EXT "'\n", &cfg) ||
        obc_module_loader_init(&loader, &cfg) || !obc_module_decoder()) return 1;
    RUN(a_shot_or_an_order_reaches_every_other_player_in_order_and_not_its_sender);
    RUN(chat_and_a_team_choice_reach_everybody_the_sender_too);
    RUN(a_clients_end_of_the_game_reaches_nobody);
    RUN(team_chat_reaches_the_sender_and_their_side_only);
    RUN(a_ship_whose_numbers_are_not_known_fires_as_before);
    RUN(a_shot_of_a_ship_lost_or_left_passes);
    RUN(every_ships_weapons_may_be_fired);
    RUN(a_shot_names_a_weapon_of_the_ship);
    RUN(a_state_message_must_name_a_system);
    RUN(a_warp_to_a_name_too_long_reaches_nobody);
    RUN(a_warp_to_no_place_reaches_nobody);
    RUN(what_a_stock_client_sends_is_passed_on);
    RUN(a_message_cut_short_or_longer_reaches_nobody);
    RUN(a_class_the_message_does_not_carry_reaches_nobody);
    RUN(another_event_number_reaches_nobody);
    RUN(an_order_to_another_players_system_reaches_nobody);
    RUN(kinds_no_client_sends_reach_nobody);
    RUN(a_ship_of_no_ships_class_reaches_nobody);
    RUN(a_ship_whose_names_do_not_fit_reaches_nobody);
    RUN(a_setting_the_game_has_not_reaches_nobody);
    RUN(a_shot_names_its_sender);
    RUN(a_ships_systems_must_be_complete_and_in_range);
    RUN(the_ships_original_clients_made_are_sound);
    RUN(a_setting_in_a_ships_systems_has_a_range);
    RUN(a_torpedo_slot_past_an_empty_one_can_be_loaded);
    RUN(a_group_without_weapons_is_told_of_like_any_other);
    RUN(a_ship_of_no_length_is_not_built);
    RUN(chat_and_a_team_choice_must_be_complete);
    RUN(a_torpedo_type_no_ship_has_reaches_nobody);
    RUN(a_name_without_an_end_is_told_with_one);
    two_players();
    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();
TEST_MAIN_END()
