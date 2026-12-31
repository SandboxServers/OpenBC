#include "test_util.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"
#include "openbc/world.h"
#include "server_captains.h"
#include "server_gunnery.h"
#include "server_ships.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#  include <direct.h>
#  define make_dir(path) _mkdir(path)
#else
#  include <sys/stat.h>
#  define make_dir(path) mkdir(path, 0755)
#endif

/*
 * The ships a map has that belong to no player (server_ships.h), with the server's own
 * code in this process: read from the map, told to everybody, hit, lost, and made again.
 * The map is made up here; the ships' kinds are of the stock data.
 */

#define FOLDER "test_map_ships_data"
#define FIRST  (BC_BASE_SLOT + 1)

static bool write_map(const char *file, const char *name, const char *ships)
{
    char path[128];
    make_dir(FOLDER);
    make_dir(FOLDER "/maps");
    snprintf(path, sizeof(path), FOLDER "/maps/%s", file);
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "{\"name\":\"%s\",\"bodies\":[],\"nebulae\":[],\"ships\":[%s]}", name, ships);
    return fclose(f) == 0;
}

static void remove_maps(void)
{
    remove(FOLDER "/maps/system-1.json");
    remove(FOLDER "/maps/system-1-1.json");
    remove(FOLDER "/maps/system-2.json");
}

static bool load(int system)
{
    bool damaged = false;
    return bc_world_load(&g_world, FOLDER, system, &damaged) && !damaged;
}

static bool loads(const char *ship)
{
    if (!write_map("system-1.json", "Here", ship)) return false;
    const bool ok = load(1);
    remove_maps();
    return ok;
}

#define SHIP "\"name\":\"Post\",\"species\":3,\"position\":[1,2,3]"

TEST(a_ship_is_read_as_it_stands_or_the_map_is_refused)
{
    ASSERT(loads("{" SHIP "}"));
    const bc_map_ship_t *s = &g_world.ships[0];
    ASSERT_EQ_INT(1, g_world.ship_count);
    ASSERT(!strcmp(s->name, "Post") && s->species == 3 && s->pos.z == 3.0f && s->fwd.y == 1.0f);
    ASSERT(s->hull == 1.0f && s->team == BC_NO_TEAM && s->fires == BC_FIRES_NEVER);
    ASSERT(!s->new_round && !s->ends_round && !s->scores);

    ASSERT(loads("{" SHIP ",\"forward\":[0,0,2],\"up\":[0,5,0],\"hull\":0.2,\"team\":1,"
                 "\"fires\":\"when shot at\",\"fires_after\":7,\"fires_within\":400,"
                 "\"scores\":true,\"ends_round\":true,\"services\":\"dock\"}"));
    ASSERT(s->fwd.z == 1.0f && s->up.y == 1.0f && s->team == 1 && s->scores);
    ASSERT(s->fires == BC_FIRES_WHEN_SHOT_AT && s->fires_after == 7.0f);
    ASSERT(s->new_round);           /* or no round would last after its end */

    static const char *const bad[] = {
        "{\"species\":1,\"position\":[1,2,3]}", "{\"name\":\"\",\"species\":1,\"position\":[1,2,3]}",
        "{\"name\":\"Post\",\"position\":[1,2,3]}", "{\"name\":\"Post\",\"species\":6}",
        "{\"name\":\"Post\",\"species\":256,\"position\":[1,2,3]}",
        "{\"name\":\"Post\",\"species\":-1,\"position\":[1,2,3]}",
        "{\"name\":\"Post\",\"species\":1,\"position\":[1,2]}",
        "{\"name\":\"Post\",\"species\":1,\"position\":[1,2,1e999]}",
        "{\"name\":\"a name of more than thirty-one signs\",\"species\":1,\"position\":[1,2,3]}",
        "{" SHIP ",\"hull\":0}", "{" SHIP ",\"hull\":1.5}", "{" SHIP ",\"hull\":\"half\"}",
        "{" SHIP ",\"team\":2}", "{" SHIP ",\"team\":0.5}", "{" SHIP ",\"team\":255}",
        "{" SHIP ",\"fires\":\"often\"}", "{" SHIP ",\"fires\":1}",
        "{" SHIP ",\"fires_after\":-1}", "{" SHIP ",\"scores\":1}",
        "{" SHIP ",\"forward\":[0,0,1]}",                       /* and up the same way */
        "{" SHIP ",\"forward\":[0,0,0]}", "7",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        if (loads(bad[i])) printf("    taken: %s\n", bad[i]);
        ASSERT(g_world.ship_count == 0);
    }
}

TEST(a_map_has_room_for_64)
{
    static char many[65 * 60];
    ASSERT_EQ_INT(BC_MORE_SHIPS, BC_MAX_MAP_SHIPS);
    for (int n = 64; n <= 65; n++) {
        many[0] = '\0';
        for (int i = 0; i < n; i++)
            strcat(many, i ? ",{" SHIP "}" : "{" SHIP "}");
        ASSERT_EQ_INT(n == 64, loads(many));
    }
}

/* The data of the two systems whose stations are the server's: every map and system,
 * then those, fit, and the three stations are there under the game's names. */
TEST(the_stations_systems_bring_their_three_stations)
{
    bool damaged = false;
    ASSERT(bc_world_load(&g_world, "data/vanilla-1.1", 1, &damaged));
    for (int system = 2; system <= 9; system++)
        bc_world_add(&g_world, "data/vanilla-1.1", system, &damaged);
    ASSERT(bc_world_add(&g_world, "data/vanilla-1.1", BC_SINGLE_SYSTEMS, &damaged));
    const int before = g_world.ship_count;
    ASSERT(bc_world_add(&g_world, "data/vanilla-1.1", BC_STATION_SYSTEMS, &damaged));
    ASSERT_EQ_INT(before + 3, g_world.ship_count);
    static const struct { const char *name, *place; int species; } want[] = {
        { "Starbase 12", "Starbase12", 30 }, { "Facility", "Vesuvi6", 29 },
        { "GekiStation", "Vesuvi5", 29 },
    };
    for (int i = 0; i < 3; i++) {
        const bc_map_ship_t *s = &g_world.ships[before + i];
        ASSERT(!strcmp(s->name, want[i].name) && s->species == want[i].species);
        ASSERT(!strcmp(bc_world_place_name(&g_world, s->place), want[i].place));
        ASSERT(s->fires == BC_FIRES_WHEN_SHOT_AT && s->new_round);
    }
    ASSERT(g_world.ships[before + 2].hull < 0.21f);
}

/* Two players in the first place; the map has one ship there and two in the second. */
static bool two_players(const char *extra)
{
    for (int i = 0; i < BC_MAX_PLAYERS; i++) {
        bc_reliable_clear(&g_peers.peers[i].reliable_out);
        bc_reliable_clear(&g_peers.peers[i].system_out);
        g_player_teams[i] = BC_TEAM_NONE;
        g_player_kills[i] = g_player_scores[i] = g_player_deaths[i] = 0;
    }
    memset(&g_peers, 0, sizeof(g_peers));
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    memset(g_holes, 0, sizeof(g_holes));
    bc_torpedo_mgr_init(&g_torpedoes);
    g_base_lost = g_game_ended = g_team_mode = false;
    g_map_name = "Multiplayer.Episode.Mission1.Mission1";
    g_system_index = 1;
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");

    char ships[1200];
    snprintf(ships, sizeof(ships), "{" SHIP "%s}", extra);
    if (!write_map("system-1.json", "Here", ships)) return false;
    snprintf(ships, sizeof(ships), "{\"name\":\"Far 1\",\"species\":3,\"position\":[0,90,0]%s},"
             "{\"name\":\"Far 2\",\"species\":3,\"position\":[0,-90,0],\"new_round\":true}", extra);
    if (!write_map("system-1-1.json", "There", ships) || !load(1)) return false;
    bc_server_ships_start();
    for (int i = 1; i <= 2; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        const int idx = bc_registry_find_ship_index(&g_registry, 5);
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
        bc_player_id_take(&g_player_ids, i, 0);
        p->state = PEER_IN_GAME;
        p->class_index = idx;
        bc_ship_init(&p->ship, cls, idx, bc_make_ship_id(i - 1), (u8)i, 0);
        bc_ship_assign_subsystem_ids(&p->ship, cls);
        bc_ship_place(&p->ship, 1.0f, 2.0f + 30.0f * (f32)(2 * i - 3), 3.0f);
        p->has_ship = true;
    }
    bc_server_ships_tell_all();
    for (int i = 1; i <= 2; i++) bc_reliable_clear(&g_peers.peers[i].reliable_out);
    remove_maps();
    return g_registry_loaded && g_peers.more_ships == 3;
}

/* How many messages of a kind wait for a player; and of the last, the number it names. */
static int waits(int slot, u8 opcode, int at, i32 *number)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next) {
        if (e->data[5] != opcode) continue;
        n++;
        if (number) memcpy(number, e->data + 5 + at, 4);
    }
    return n;
}

static void forget(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) bc_reliable_clear(&g_peers.peers[i].reliable_out);
}

TEST(each_is_in_its_own_place_with_numbers_of_its_own)
{
    ASSERT(two_players(""));
    for (int k = 0; k < 3; k++) {
        const bc_peer_t *p = &g_peers.peers[FIRST + k];
        const i32 id = p->ship.object_id;
        ASSERT(p->has_ship && p->ship.alive && p->state == PEER_IN_GAME);
        ASSERT_EQ_INT(k > 0, p->ship.place);
        ASSERT_EQ_INT(FIRST + k, bc_server_ship_slot(id));
        ASSERT_EQ_INT(FIRST + k, find_peer_by_object(id));
        ASSERT(bc_server_ships_owns(id) && !bc_server_ships_owns(id - 1));
        /* Past what any seat's ships reach, and clear of newcomers' torpedoes. */
        const i32 in_seat = (id - 0x3FFFFFFF) & 0x3FFFF, seat = (id - 0x3FFFFFFF) >> 18;
        ASSERT(in_seat >= BC_SHIP_NUMBERS_END && seat >= 0 && seat < BC_CLIENT_SEATS - 2);
        for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
            const i32 part = p->ship.subsys_obj_id[i];
            ASSERT(part <= 0 || (part > id && part < id + 0x100));
        }
    }
    ASSERT_EQ_INT(0, bc_server_ships_object());         /* that is the starbase's */
}

TEST(who_joins_is_told_of_all_and_each_in_its_place)
{
    ASSERT(two_players(""));
    g_peers.peers[3].state = PEER_IN_GAME;
    forget();
    bc_send_late_join_state(3, false);
    static const char *const names[] = { "Post", "Far 1", "Far 2" };
    int k = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[3].reliable_out.first; e; e = e->next) {
        const u8 *m = e->data + 5;
        if (m[0] != BC_OP_OBJ_CREATE) continue;
        ASSERT(k < 3);
        const int name = (int)strlen(names[k]);
        const char *place = k ? "There" : "Here";
        ASSERT_EQ_INT(BC_CLIENT_SEATS - 1, m[1]);
        ASSERT(m[46] == name && !memcmp(m + 47, names[k], (size_t)name));
        ASSERT(m[47 + name] == strlen(place) && !memcmp(m + 48 + name, place, strlen(place)));
        k++;
    }
    ASSERT_EQ_INT(3, k);
}

/* A game goes on counting its own numbers after an object of its own seat's. */
TEST(the_player_of_the_last_seat_is_told_another)
{
    ASSERT(two_players(""));
    g_peers.peers[BC_CLIENT_SEATS].state = PEER_IN_GAME;
    bc_send_ship_as_it_is(BC_CLIENT_SEATS, FIRST);
    const bc_reliable_entry_t *e = g_peers.peers[BC_CLIENT_SEATS].reliable_out.first;
    ASSERT(e && e->data[5] == BC_OP_OBJ_CREATE);
    ASSERT_EQ_INT(BC_CLIENT_SEATS - 2, e->data[6]);
}

static void shoot_down(int slot, f32 damage)
{
    const bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    bc_torpedo_t t = { .active = true, .shooter_slot = 1, .shooter_number = 2,
                       .target_id = ship->object_id, .damage = damage,
                       .damage_radius = 3.0f, .pos = ship->pos,
                       .from = { ship->pos.x, ship->pos.y - 500.0f, ship->pos.z },
                       .dir = { 0.0f, 1.0f, 0.0f }, .speed = 100.0f };
    bc_torpedo_hit(&t, ship->object_id, ship->pos, NULL);
}

static void no_shields(int slot)
{
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) g_peers.peers[slot].ship.shield_hp[i] = 0.0f;
}

TEST(one_is_hit_and_lost_and_nobody_scores)
{
    ASSERT(two_players(""));
    const f32 whole = g_peers.peers[FIRST].ship.hull_hp;
    no_shields(FIRST);
    shoot_down(FIRST, 500.0f);
    ASSERT(g_peers.peers[FIRST].ship.hull_hp < whole && g_peers.peers[FIRST].has_ship);
    ASSERT(g_peers.peers[FIRST + 1].ship.hull_hp == whole);
    ASSERT(g_damage_ledger[FIRST][1].hull_damage > 0.0f);
    forget();
    shoot_down(FIRST, 1e7f);
    ASSERT(!g_peers.peers[FIRST].has_ship && g_peers.peers[FIRST].ship.dying_time > 0.0f);
    ASSERT(waits(2, BC_OP_PYTHON_EVENT, 0, NULL) > 0);              /* it explodes for all */
    ASSERT_EQ_INT(0, waits(2, BC_MSG_SCORE_CHANGE, 0, NULL));
    ASSERT_EQ_INT(0, g_player_kills[1]);
    ASSERT_EQ_INT(0, g_player_scores[1]);
    ASSERT(!g_game_ended && !g_base_lost);
}

TEST(one_that_scores_gives_the_kill_and_the_points)
{
    ASSERT(two_players(",\"scores\":true"));
    no_shields(FIRST);
    shoot_down(FIRST, 1e7f);
    ASSERT_EQ_INT(1, waits(2, BC_MSG_SCORE_CHANGE, 0, NULL));
    ASSERT_EQ_INT(1, g_player_kills[1]);
    ASSERT(g_player_scores[1] > 0 && !g_base_lost && !g_game_ended);
}

TEST(a_new_round_leaves_them_but_for_those_that_come_back)
{
    ASSERT(two_players(""));
    i32 old[3], gone = 0, made = 0;
    for (int k = 0; k < 3; k++) old[k] = g_peers.peers[FIRST + k].ship.object_id;
    g_peers.peers[FIRST].ship.hull_hp = 7.0f;               /* damaged, */
    g_peers.peers[FIRST + 1].has_ship = false;              /* lost, */
    g_peers.peers[FIRST + 2].ship.hull_hp = 7.0f;           /* and the one that comes back */
    bc_holes_add(FIRST, (bc_vec3_t){ 0.0f, 1.0f, 0.0f }, 0.3f, 37.5f);
    forget();
    ASSERT(!bc_restart_round("test"));                      /* nobody to wait for */
    ASSERT_EQ_INT(1, waits(2, BC_OP_DESTROY_OBJ, 1, &gone));
    ASSERT_EQ_INT(1, waits(2, BC_OP_OBJ_CREATE, 6, &made));
    ASSERT_EQ_INT(old[2], gone);
    ASSERT_EQ_INT(made, g_peers.peers[FIRST + 2].ship.object_id);
    ASSERT(made != old[2] && g_peers.peers[FIRST + 2].ship.hull_hp > 7.0f);
    ASSERT(g_peers.peers[FIRST].has_ship && g_peers.peers[FIRST].ship.hull_hp == 7.0f);
    ASSERT_EQ_INT(old[0], g_peers.peers[FIRST].ship.object_id);
    ASSERT_EQ_INT(1, g_holes[FIRST].count);
    ASSERT(!g_peers.peers[FIRST + 1].has_ship);
}

TEST(another_map_has_none_of_them)
{
    ASSERT(two_players(""));
    forget();
    bc_server_ships_leave(true);
    ASSERT_EQ_INT(3, waits(2, BC_OP_DESTROY_OBJ, 1, NULL));
    ASSERT(write_map("system-2.json", "Elsewhere", "") && load(2));
    remove_maps();
    bc_server_ships_start();
    ASSERT_EQ_INT(BC_BASE_SLOT + 1, bc_ship_slots());
    for (int k = 0; k < 3; k++) ASSERT(!g_peers.peers[FIRST + k].has_ship);
    /* And back: new and whole, also what does not come with a round. */
    ASSERT(two_players(""));
    ASSERT(g_peers.peers[FIRST].has_ship && g_peers.peers[FIRST + 1].has_ship);
}

TEST(the_round_ends_when_one_that_ends_it_has_burned_out)
{
    ASSERT(two_players(",\"ends_round\":true"));
    bc_peer_t *p = &g_peers.peers[FIRST];
    p->has_ship = false;
    p->ship.dying_time = 1.0f;
    bc_server_ships_tick(0.1f);
    ASSERT(!g_game_ended);
    p->ship.dying_time = 0.0f;
    bc_server_ships_tick(0.1f);
    ASSERT(g_game_ended);
    g_game_ended = false;
}

/* A ship of a map that does not end the round goes with a blast, once, when it has
 * burned out. */
TEST(one_that_has_burned_out_hurts_who_is_near)
{
    ASSERT(two_players(""));
    bc_peer_t *station = &g_peers.peers[FIRST];
    bc_peer_t *close = &g_peers.peers[1], *away = &g_peers.peers[2];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, station->class_index);
    const f32 reach = 2.0f * cls->radius, most = 0.1f * cls->hull_hp;
    bc_ship_place(&close->ship, station->ship.pos.x, station->ship.pos.y + reach / 2,
                  station->ship.pos.z);
    bc_ship_place(&away->ship, station->ship.pos.x, station->ship.pos.y - reach - 1.0f,
                  station->ship.pos.z);
    f32 near_was = 0.0f, far_was = 0.0f, near_is = 0.0f, far_is = 0.0f;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        near_was += close->ship.shield_hp[i];
        far_was += away->ship.shield_hp[i];
    }
    station->has_ship = false;
    station->ship.dying_time = 1.0f;
    bc_server_ships_tick(0.1f);
    const f32 while_burning = close->ship.shield_hp[0];
    station->ship.dying_time = 0.0f;
    bc_server_ships_tick(0.1f);
    bc_server_ships_tick(0.1f);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        near_is += close->ship.shield_hp[i];
        far_is += away->ship.shield_hp[i];
    }
    const f32 full = bc_registry_get_ship(&g_registry, close->class_index)->shield_hp[0];

    ASSERT(while_burning == full);
    ASSERT(fabsf((near_was - near_is) - most / 2) < most / 100);
    ASSERT(far_was == far_is);
}

/* A mod's data may say another blast than the unmodded game's, or none. */
TEST(the_blast_is_the_one_the_data_says)
{
    for (int none = 0; none < 2; none++) {
        ASSERT(two_players(""));
        bc_peer_t *station = &g_peers.peers[FIRST], *close = &g_peers.peers[1];
        bc_ship_class_t *cls = &g_registry.ships[station->class_index];
        const f32 radius = cls->radius;
        cls->blast_known = true;
        cls->blast_damage = none ? 0.0f : 600.0f;
        cls->blast_reach = none ? 0.0f : 8.0f * radius;
        bc_ship_place(&close->ship, station->ship.pos.x, station->ship.pos.y + 4.0f * radius,
                      station->ship.pos.z);
        const f32 was = close->ship.shield_hp[0];
        station->has_ship = false;
        station->ship.dying_time = 1.0f;
        bc_server_ships_tick(0.1f);
        station->ship.dying_time = 0.0f;
        bc_server_ships_tick(0.1f);
        ASSERT(fabsf(was - close->ship.shield_hp[0] - (none ? 0.0f : 50.0f)) < 0.5f);
        ASSERT(close->ship.alive);
    }
}

/* A station with disruptors fires them: a burst of three from a full cannon, then
 * nothing until it has its charge again. */
TEST(a_stations_cannons_fire_in_bursts)
{
    ASSERT(two_players(""));
    bc_peer_t *station = &g_peers.peers[FIRST], *target = &g_peers.peers[1];
    const int idx = bc_registry_find_ship_index(&g_registry, 27);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    const i32 id = station->ship.object_id;
    station->class_index = idx;
    bc_ship_init(&station->ship, cls, idx, id, (u8)FIRST, 0);
    bc_ship_assign_subsystem_ids(&station->ship, cls);
    bc_ship_place(&station->ship, 0.0f, 0.0f, 0.0f);
    bc_ship_place(&target->ship, 0.0f, 100.0f, 0.0f);
    int cannons = 0;
    for (int i = 0; i < cls->subsystem_count; i++)
        cannons += !strcmp(cls->subsystems[i].type, "pulse_weapon");
    ASSERT_EQ_INT(6, cannons);
    forget();
    g_named_shots_after = 1000;                             /* shots are counted */

    bc_gunnery_t guns = {0};
    bc_gunnery_add(&guns, FIRST, target->ship.object_id);
    bc_gunnery_tick(&guns, FIRST, 0.1f);                    /* one step: a shot each */
    const int bear = waits(2, BC_OP_PULSE_FIRE, 0, NULL);
    ASSERT(bear > 0 && bear < cannons);                     /* not all bear */
    for (int i = 1; i < 14; i++) bc_gunnery_tick(&guns, FIRST, 0.1f);
    ASSERT_EQ_INT(3 * bear, waits(2, BC_OP_PULSE_FIRE, 0, NULL));
    ASSERT_EQ_INT(3 * bear, g_torpedoes.count);
    /* 3.5 - 3 shots, at 0.27 a second: the fourth is due two seconds in, without the
     * 3.0 that the first one needed. The test's charge is given by hand. */
    for (int i = 0; i < cannons; i++) guns.cool[i] = 0.0f;
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) station->ship.phaser_charge[i] = 1.0f;
    for (int i = 0; i < 4; i++) bc_gunnery_tick(&guns, FIRST, 0.1f);
    ASSERT_EQ_INT(4 * bear, waits(2, BC_OP_PULSE_FIRE, 0, NULL));

    /* They count as a player's shots do: past the mark, who isn't concerned gets them
     * by name. Who joins now is told of every pulse on its way. */
    g_named_shots_after = 1;
    bc_ship_place(&g_peers.peers[2].ship, 0.0f, -400.0f, 0.0f);
    for (int i = 0; i < cannons; i++) guns.cool[i] = 0.0f;
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) station->ship.phaser_charge[i] = 1.0f;
    for (int i = 0; i < 4; i++) bc_gunnery_tick(&guns, FIRST, 0.1f);
    g_named_shots_after = -1;
    ASSERT_EQ_INT(4 * bear, waits(2, BC_OP_PULSE_FIRE, 0, NULL));
    ASSERT_EQ_INT(bear, waits(2, BC_OP_OBJ_CREATE, 0, NULL));
    ASSERT_EQ_INT(5 * bear, waits(1, BC_OP_PULSE_FIRE, 0, NULL));   /* aimed at this one */
    forget();
    bc_send_late_join_state(3, false);
    int flying = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[3].reliable_out.first; e; e = e->next) {
        i32 class_id;
        memcpy(&class_id, e->data + 7, 4);
        flying += e->data[5] == BC_OP_OBJ_CREATE && class_id == 0x8009;
    }
    ASSERT_EQ_INT(5 * bear, flying);
}

/* Far off, still within a disruptor pulse's ten seconds; and no cannon of a system that
 * is down fires. */
TEST(a_stations_cannons_reach_as_far_as_their_pulse_lives)
{
    ASSERT(two_players(""));
    bc_peer_t *station = &g_peers.peers[FIRST], *target = &g_peers.peers[1];
    const int idx = bc_registry_find_ship_index(&g_registry, 27);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    const i32 id = station->ship.object_id;
    station->class_index = idx;
    bc_ship_init(&station->ship, cls, idx, id, (u8)FIRST, 0);
    bc_ship_assign_subsystem_ids(&station->ship, cls);
    bc_ship_place(&station->ship, 0.0f, 0.0f, 0.0f);
    bc_ship_place(&target->ship, 0.0f, 380.0f, 0.0f);
    forget();
    bc_gunnery_t guns = {0};
    bc_gunnery_add(&guns, FIRST, target->ship.object_id);
    bc_gunnery_tick(&guns, FIRST, 0.1f);
    const int fired = waits(2, BC_OP_PULSE_FIRE, 0, NULL);
    ASSERT(fired > 0);
    for (int i = 0; i < cls->subsystem_count; i++)
        if (!strcmp(cls->subsystems[i].type, "pulse_weapon") &&
            cls->subsystems[i].parent_idx >= 0)
            station->ship.subsystem_hp[cls->subsystems[i].parent_idx] = 0.0f;
    for (int i = 0; i < 8; i++) bc_gunnery_tick(&guns, FIRST, 0.1f);
    ASSERT_EQ_INT(fired, waits(2, BC_OP_PULSE_FIRE, 0, NULL));
}

/* One whose script aims it has its cannons fired by that script: the list of its beams
 * fires none, or each would fire twice. */
TEST(a_list_a_script_aims_fires_no_cannon)
{
    ASSERT(two_players(""));
    bc_peer_t *hunter = &g_peers.peers[FIRST], *target = &g_peers.peers[1];
    const int idx = bc_registry_find_ship_index(&g_registry, 7);     /* beams and cannons */
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    const i32 id = hunter->ship.object_id;
    hunter->class_index = idx;
    bc_ship_place(&target->ship, 0.0f, 100.0f, 0.0f);
    for (int aimed = 0; aimed < 2; aimed++) {
        bc_gunnery_t guns = {0};
        bc_ship_init(&hunter->ship, cls, idx, id, (u8)FIRST, 0);        /* with a full charge */
        bc_ship_assign_subsystem_ids(&hunter->ship, cls);
        bc_ship_place(&hunter->ship, 0.0f, 0.0f, 0.0f);
        forget();
        if (aimed) bc_gunnery_aim(&guns, FIRST, target->ship.object_id, (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
        else bc_gunnery_add(&guns, FIRST, target->ship.object_id);
        ASSERT_EQ_INT(1, waits(2, BC_OP_START_FIRING, 0, NULL));
        for (int i = 0; i < 8; i++) bc_gunnery_tick(&guns, FIRST, 0.1f);
        ASSERT_EQ_INT(target->ship.object_id, hunter->ship.phaser_target_id);
        ASSERT((waits(2, BC_OP_PULSE_FIRE, 0, NULL) > 0) == !aimed);
    }
}

/* What it cannot see it does not take aim at, so nobody is told so again and again. */
TEST(nobody_is_told_of_aim_at_a_cloaked_ship)
{
    ASSERT(two_players(""));
    bc_ship_state_t *target = &g_peers.peers[1].ship;
    bc_gunnery_t guns = {0};
    for (int cloaked = 1; cloaked >= 0; cloaked--) {
        target->cloak_state = cloaked ? BC_CLOAK_CLOAKED : BC_CLOAK_DECLOAKED;
        forget();
        for (int i = 0; i < 4; i++) {
            bc_gunnery_aim(&guns, FIRST, target->object_id, (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
            bc_gunnery_tick(&guns, FIRST, 0.1f);
        }
        ASSERT_EQ_INT(!cloaked, waits(2, BC_OP_START_FIRING, 0, NULL));
        ASSERT_EQ_INT(!cloaked, guns.count);
    }
}

/* A script may reckon with numbers without end; nobody aims there. */
TEST(nobody_aims_at_a_point_without_end)
{
    ASSERT(two_players(""));
    bc_gunnery_t guns = {0};
    static const f32 ODD[] = { INFINITY, NAN, 1e30f };
    forget();
    for (int i = 0; i < 3; i++)
        bc_gunnery_aim(&guns, FIRST, g_peers.peers[1].ship.object_id, (bc_vec3_t){ 0.0f, ODD[i], 0.0f });
    ASSERT_EQ_INT(0, guns.count);
    ASSERT_EQ_INT(0, waits(2, BC_OP_START_FIRING, 0, NULL));
}

/* Whom the ship in this slot was told to fire at: the target of the last such message. */
static int fires_at(int slot, i32 *target)
{
    i32 system = 0;
    const int n = waits(2, BC_OP_START_FIRING, 13, &system);
    waits(2, BC_OP_START_FIRING, 17, target);
    return n && bc_server_ships_owns(system) && slot ? n : 0;
}

TEST(it_fires_on_whom_the_map_says)
{
    i32 target = 0;
    ASSERT(two_players(""));
    bc_server_ships_tick(0.1f);
    ASSERT_EQ_INT(0, fires_at(FIRST, &target));                 /* never */

    ASSERT(two_players(",\"fires\":\"when shot at\""));
    bc_server_ships_tick(0.1f);
    ASSERT_EQ_INT(0, fires_at(FIRST, &target));
    g_damage_ledger[FIRST][2].shield_damage = 5.0f;
    bc_server_ships_tick(3.0f);
    ASSERT_EQ_INT(1, fires_at(FIRST, &target));
    ASSERT_EQ_INT(g_peers.peers[2].ship.object_id, target);

    ASSERT(two_players(",\"fires\":\"on sight\",\"fires_after\":10"));
    bc_server_ships_tick(9.0f);
    ASSERT_EQ_INT(0, fires_at(FIRST, &target));
    bc_server_ships_tick(1.1f);
    ASSERT_EQ_INT(2, fires_at(FIRST, &target));                 /* the two, by the one there */

    ASSERT(two_players(",\"fires\":\"on sight\",\"team\":1"));
    g_player_teams[1] = 0;
    g_player_teams[2] = 1;
    bc_server_ships_tick(0.1f);
    ASSERT_EQ_INT(1, fires_at(FIRST, &target));
    ASSERT_EQ_INT(g_peers.peers[1].ship.object_id, target);

    ASSERT(two_players(",\"fires\":\"on sight\",\"fires_within\":40"));
    g_peers.peers[1].ship.pos.y = -100.0f;
    bc_server_ships_tick(0.1f);
    ASSERT_EQ_INT(1, fires_at(FIRST, &target));
    ASSERT_EQ_INT(g_peers.peers[2].ship.object_id, target);
}

/* The game of a player whose map script builds the station too says so while it loads. */
TEST(a_players_own_copy_is_dropped_and_told_to_nobody)
{
    ASSERT(two_players(""));
    u8 msg[512];
    bc_ship_state_t copy = g_peers.peers[FIRST + 1].ship;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, copy.class_index);
    copy.object_id = bc_make_ship_id(1) + 0x20;
    copy.owner_slot = 1;
    const int len = bc_ship_build_create(&copy, cls, &copy, false, "Far 1", "There", msg,
                                         (int)sizeof(msg));
    i32 dropped = 0;
    forget();
    bc_handle_payload(2, msg, len);
    ASSERT_EQ_INT(1, waits(2, BC_OP_DESTROY_OBJ, 1, &dropped));
    ASSERT_EQ_INT(copy.object_id, dropped);
    ASSERT_EQ_INT(0, waits(1, BC_OP_OBJ_CREATE, 0, NULL));
    ASSERT_EQ_INT(0, waits(1, BC_OP_DESTROY_OBJ, 0, NULL));
    ASSERT(g_peers.peers[2].has_ship && g_peers.peers[FIRST + 1].has_ship);

    /* The game has renamed it by then: two of one name can't be in one place. */
    static const char *const SAID_AS[] = { "Far 1 - D1", "Far 1 - D12" };
    int n;
    for (int i = 0; i < 2; i++) {
        forget();
        n = bc_ship_build_create(&copy, cls, &copy, false, SAID_AS[i], "There", msg,
                                 (int)sizeof(msg));
        bc_handle_payload(2, msg, n);
        ASSERT_EQ_INT(1, waits(2, BC_OP_DESTROY_OBJ, 1, &dropped));
        ASSERT_EQ_INT(copy.object_id, dropped);
        ASSERT_EQ_INT(0, waits(1, BC_OP_OBJ_CREATE, 0, NULL));
    }
    static const char *const OTHERS[] = { "Far 1 - D", "Far 1 - Dx", "Far 1 - ", "Far 1x",
                                          "Far 1 - D1x", "Far" };
    for (int i = 0; i < 6; i++) {
        n = bc_ship_build_create(&copy, cls, &copy, false, OTHERS[i], "There", msg,
                                 (int)sizeof(msg));
        ASSERT(!bc_server_ships_built_twice(2, msg, n));
    }

    /* Not one of the map's: another name, another place, or cut short. */
    forget();
    n = bc_ship_build_create(&copy, cls, &copy, false, "Far 3", "There", msg, (int)sizeof(msg));
    ASSERT(!bc_server_ships_built_twice(2, msg, n));
    n = bc_ship_build_create(&copy, cls, &copy, false, "Far 1", "Here", msg, (int)sizeof(msg));
    ASSERT(!bc_server_ships_built_twice(2, msg, n));
    n = bc_ship_build_create(&copy, cls, &copy, false, "Far 1", "There", msg, (int)sizeof(msg));
    for (int cut = 0; cut < 58; cut++) {
        u8 *exact = malloc((size_t)cut + 1);            /* so that a read past it is seen */
        ASSERT(exact != NULL);
        memcpy(exact, msg, (size_t)cut);
        const bool taken = bc_server_ships_built_twice(2, exact, cut);
        free(exact);
        ASSERT(!taken);
    }
    ASSERT(bc_server_ships_built_twice(2, msg, n));
}

/* What a stock client says of a ship or of one of its systems, from its first byte on, and
 * where in it the number of that stands. The first are recorded in games on the original's
 * server, the number replaced. No game was seen to send one of the others in 518 recorded
 * games there: 0x29 and 0x14 are as that server itself sends them, and the rest have only the
 * shape of an event, which the game writes for all of them alike: unproven. */
static const struct { const char *hex; int at; } SAID[] = {
    { "0728810000d80080000000000003000040ffff034000b19d14", 13 },     /* fires a phaser */
    { "0801010000da0080000000000003000040", 13 },                     /* stops it */
    { "0a04010000dd008000000000001200044000", 13 },                   /* switches off */
    { "110c01000076008000000000001400004008000040", 13 },             /* repair first */
    { "1205010000e0008000000000000300004002", 13 },                   /* phaser level */
    { "1b05010000fe008000080000400800004001", 13 },                   /* torpedo type */
    { "190b0000400201007f00ffff034000b19d14", 1 },                    /* torpedo */
    { "1a06000040020a7e0203ffff0340", 1 },                            /* pulse */
    /* unproven */
    { "090c010000db0080000000000003000040ffff0340", 13 },            /* stops firing at */
    { "0b01010000000000000000000003000040", 13 },                    /* repair list */
    { "0c01010000000000000000000003000040", 13 },                    /* client's event */
    { "0e01010000e30080000000000003000040", 13 },                    /* cloaks */
    { "0f01010000e50080000000000003000040", 13 },                    /* decloaks */
    { "102a810000ed008000000000000300004000" "0000000000000000000000000000a040", 13 },
    { "2903000040", 1 },                          /* blows up: that server's own shape */
    { "1403000040", 1 },                          /* is gone: likewise */
};

static int bytes_of(const char *hex, u8 *out)
{
    int n = 0;
    for (unsigned v; sscanf(hex, "%2x", &v) == 1; hex += 2) out[n++] = (u8)v;
    return n;
}

static int all_waiting(int slot)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next) n++;
    return n;
}

TEST(no_client_speaks_for_them)
{
    for (size_t k = 0; k < sizeof(SAID) / sizeof(SAID[0]); k++) {
        ASSERT(two_players(""));
        const bc_ship_state_t *theirs = &g_peers.peers[FIRST + 2].ship;
        static bc_peer_t before[3];
        for (int i = 0; i < 3; i++) before[i] = g_peers.peers[FIRST + i];
        i32 part = 0;
        for (int i = 0; i < BC_MAX_SUBSYSTEMS && !part; i++) part = theirs->subsys_obj_id[i];
        const i32 ids[] = { theirs->object_id, part };
        u8 msg[64];
        const int n = bytes_of(SAID[k].hex, msg);
        for (int i = 0; i < 2; i++) {
            ASSERT(ids[i] > 0);
            memcpy(msg + SAID[k].at, &ids[i], 4);
            forget();
            ASSERT(bc_server_ships_spoken_for(msg, n));
            bc_handle_payload(1, msg, n);
            if (all_waiting(2)) printf("    passed on: %02X\n", msg[0]);
            ASSERT_EQ_INT(0, all_waiting(2));
            for (int s = 0; s < 3; s++)
                ASSERT(!memcmp(&before[s].ship, &g_peers.peers[FIRST + s].ship, sizeof(before[s].ship)));
        }
        /* The same of the player's own ship is not held for theirs, */
        const i32 own = g_peers.peers[1].ship.object_id;
        memcpy(msg + SAID[k].at, &own, 4);
        ASSERT(!bc_server_ships_spoken_for(msg, n));
        /* nor does the number count anywhere but in its place. */
        for (int at = 1; at + 4 <= n; at++) {
            if (at > SAID[k].at - 4 && at < SAID[k].at + 4) continue;
            u8 odd[64];
            memcpy(odd, msg, (size_t)n);
            memcpy(odd + at, &ids[0], 4);
            ASSERT(!bc_server_ships_spoken_for(odd, n));
        }
        for (int cut = 1; cut < SAID[k].at + 4; cut++) ASSERT(!bc_server_ships_spoken_for(msg, cut));
    }
}

TEST_MAIN_BEGIN()
    RUN(a_ship_is_read_as_it_stands_or_the_map_is_refused);
    RUN(a_map_has_room_for_64);
    RUN(the_stations_systems_bring_their_three_stations);
    RUN(each_is_in_its_own_place_with_numbers_of_its_own);
    RUN(who_joins_is_told_of_all_and_each_in_its_place);
    RUN(the_player_of_the_last_seat_is_told_another);
    RUN(one_is_hit_and_lost_and_nobody_scores);
    RUN(one_that_scores_gives_the_kill_and_the_points);
    RUN(a_new_round_leaves_them_but_for_those_that_come_back);
    RUN(another_map_has_none_of_them);
    RUN(the_round_ends_when_one_that_ends_it_has_burned_out);
    RUN(one_that_has_burned_out_hurts_who_is_near);
    RUN(the_blast_is_the_one_the_data_says);
    RUN(a_stations_cannons_fire_in_bursts);
    RUN(a_stations_cannons_reach_as_far_as_their_pulse_lives);
    RUN(a_list_a_script_aims_fires_no_cannon);
    RUN(nobody_is_told_of_aim_at_a_cloaked_ship);
    RUN(nobody_aims_at_a_point_without_end);
    RUN(it_fires_on_whom_the_map_says);
    RUN(a_players_own_copy_is_dropped_and_told_to_nobody);
    RUN(no_client_speaks_for_them);
TEST_MAIN_END()
