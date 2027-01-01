/* ports: 29907 */
/* A server with captains of its own: it starts them, they take no person's seat, the
 * server list counts people only, and they come back after their program ends.
 *
 * Needs openbc-bot beside the server, and runs on Linux only: it ends that program. */

#include "test_util.h"
#include "test_harness.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"
#include "openbc/player_ids.h"
#include "ship_systems.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PORT      29907
#define CAPTAINS  14
#define MANIFEST  "tests/fixtures/manifest.json"
#define GAME_DIR  "tests/fixtures/"

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s (%d people of %d, %d names)\n", __FILE__, __LINE__, \
               #cond, g_people, g_of, g_names); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

static int g_people, g_of, g_names;          /* as the server list last told */

typedef struct {
    int limit;
    u32 ships;                               /* a bit for each seat a ship came for */
    u32 ids[256];
    int made, repeated;                      /* ship numbers, and any told twice */
} heard_t;

static void hear(void *ctx, const u8 *msg, int len)
{
    heard_t *h = ctx;
    if (len >= 2 && msg[0] == BC_MSG_MISSION_INIT) h->limit = msg[1];
    if (len >= 11 && msg[0] == BC_OP_OBJ_CREATE_TEAM && msg[1] < 16) {
        u32 id;
        memcpy(&id, msg + 7, 4);
        h->ships |= 1u << msg[1];
        for (int i = 0; i < h->made; i++) h->repeated += h->ids[i] == id;
        if (h->made < 256) h->ids[h->made++] = id;
    }
}

static int ones(u32 v) { int n = 0; for (; v; v >>= 1) n += (int)(v & 1u); return n; }

/* The number behind a key of the server list's answer, -1 if it is not there. */
static int told(const char *answer, const char *key)
{
    const char *at = strstr(answer, key);
    return at ? atoi(at + strlen(key)) : -1;
}

static bool ask_list(void)
{
    static const char query[] = "\\status\\";
    bc_socket_t s;
    bc_addr_t at = { 0, 0 }, from;
    const u8 ip[4] = { 127, 0, 0, 1 }, port[2] = { PORT >> 8, PORT & 0xFF };
    static char answer[8192];
    u8 buf[1600];
    int len, used = 0;
    memcpy(&at.ip, ip, 4);
    memcpy(&at.port, port, 2);
    if (!bc_socket_open(&s, 0)) return false;
    bc_socket_send(&s, &at, (const u8 *)query, (int)sizeof(query) - 1);
    Sleep(300);
    while ((len = bc_socket_recv(&s, &from, buf, sizeof(buf))) > 0 &&
           used + len < (int)sizeof(answer)) {
        memcpy(answer + used, buf, (size_t)len);
        used += len;
    }
    answer[used] = '\0';
    bc_socket_close(&s);
    g_people = told(answer, "\\numplayers\\");
    g_of = told(answer, "\\maxplayers\\");
    g_names = 0;
    for (const char *p = answer; (p = strstr(p, "\\player_")) != NULL; p++) g_names++;
    return used > 0;
}

/* A player who is not read for long takes late re-sends for news: read while waiting. */
static bc_test_client_t *g_reading;

/* How many are in the game, captains among them: the server list names only people, so
 * this goes by the server's log. */
static int in_game(void)
{
    char path[256], line[512];
    u32 there = 0;
    snprintf(path, sizeof(path), "server_test_%u%s.log", PORT, test_part_tag());
    FILE *in = fopen(path, "r");
    if (!in) return 0;
    while (fgets(line, sizeof(line), in)) {
        const char *at;
        int slot;
        if (strstr(line, "sent NewPlayerInGame") && (at = strstr(line, "slot=")) != NULL &&
            sscanf(at, "slot=%d", &slot) == 1 && slot > 0 && slot < 32)
            there |= 1u << slot;
        else if (strstr(line, "Player removed") && (at = strstr(line, "(slot ")) != NULL &&
                 sscanf(at, "(slot %d", &slot) == 1 && slot > 0 && slot < 32)
            there &= ~(1u << slot);
    }
    fclose(in);
    return ones(there);
}

/* Until so many are in the game, and no longer than this. */
static bool in_game_within(int players, int ms)
{
    for (int waited = 0; waited < ms; waited += 500) {
        if (in_game() == players) return true;
        if (g_reading) test_client_drain(g_reading, 200);
        else Sleep(200);
        Sleep(300);
    }
    return false;
}

TEST(captains_fill_the_game_and_leave_the_seats_to_people)
{
    static bc_test_client_t a, b, c;
    static heard_t first, second;
    bc_test_server_t srv;
    bool srv_ok = false, net_ok = false, a_ok = false, b_ok = false;
    int fail = 0, waited = 0;

    CHECK(bc_net_init());
    net_ok = true;
    g_test_server_args[0] = "--max";
    g_test_server_args[1] = "3";
    g_test_server_args[2] = "--captains";
    g_test_server_args[3] = "14";
    CHECK(test_server_start(&srv, PORT, MANIFEST));
    srv_ok = true;

    CHECK(in_game_within(CAPTAINS, 30000));
    CHECK(ask_list());
    CHECK(g_people == 0 && g_of == 2);
    CHECK(g_names == 1);                     /* the server itself, and no captain */
    Sleep(3000);                             /* they make their ships */

    CHECK(test_client_connect_observed(&a, PORT, "Ann", 14, GAME_DIR, hear, &first));
    a_ok = true;
    /* All ships come, however long a busy machine takes: how many, and when, is told. */
    const u32 joined = bc_ms_now();
    do {
        test_client_drain(&a, 500);
        waited = (int)(bc_ms_now() - joined);
    } while (waited < 20000 && (waited < 2000 || ones(first.ships) < CAPTAINS));
    if (waited > 3000) printf("(%d ships after %d ms) ", ones(first.ships), waited);
    CHECK(first.limit == 16);
    CHECK(ones(first.ships) == CAPTAINS);
    {
        /* Each captain is told to the others under an address of its own. */
        int told_of = 0, amiss = 0;
        u32 used = 0;
        for (int n = 0; n < 16; n++) {
            if (strncmp(a.known[n], "Captain", 7) != 0) continue;
            const u8 *ip = a.known_ip[n];
            told_of++;
            amiss += ip[0] != 240 || ip[3] >= 32 || (used >> ip[3] & 1u);
            used |= 1u << (ip[3] & 31);
        }
        CHECK(told_of == CAPTAINS && amiss == 0);
    }
    CHECK(test_client_connect_observed(&b, PORT, "Ben", 15, GAME_DIR, hear, &second));
    b_ok = true;
    test_client_drain(&b, 500);
    CHECK(ask_list());
    CHECK(g_people == 2 && g_of == 2 && g_names == 2);
    CHECK(!test_client_connect(&c, PORT, "Cat", 16, GAME_DIR));      /* people are full */

    /* A captain is not who may begin the next round: the first person is. */
    {
        const u8 restart[1] = { BC_MSG_RESTART };
        u8 seen = 0;
        CHECK(test_client_send_reliable(&a, restart, 1));
        for (int i = 0; i < 40 && !seen; i++) {
            int len = 0;
            const u8 *msg = test_client_recv_msg(&a, &len, 100);
            seen = msg && len > 0 && msg[0] == BC_MSG_RESTART;
        }
        CHECK(seen);
    }
    test_client_disconnect(&b);
    b_ok = false;

#ifdef __linux__
    test_client_drain(&a, 6000);             /* the ships of the new round are in */
    const int before = first.made;
    g_reading = &a;
    {
        char command[64];
        snprintf(command, sizeof(command), "pkill -KILL -P %d openbc-bot", (int)srv.pid);
        CHECK(system(command) == 0);
    }
    CHECK(in_game_within(1, 3000));            /* Ann alone, without waiting for silence */
    CHECK(in_game_within(CAPTAINS + 1, 40000));
    CHECK(ask_list());
    CHECK(g_people == 1 && g_names == 1);
    g_reading = NULL;
    test_client_drain(&a, 6000);             /* the new ones make their ships */
    CHECK(first.made >= before + CAPTAINS);
    CHECK(first.repeated == 0);
#endif

cleanup:
    g_reading = NULL;
    if (b_ok) test_client_disconnect(&b);
    if (a_ok) test_client_disconnect(&a);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);
}

typedef struct {
    u8 side[256];                                 /* by player number: team + 1 */
    u8 species[256];                              /* of its ship, 0: none told */
} sides_t;
static void hear_sides(void *ctx, const u8 *msg, int len)
{
    sides_t *s = ctx;
    if (len >= 6 && msg[0] == BC_MSG_TEAM_MESSAGE && msg[5] < 2)
        s->side[msg[1]] = (u8)(msg[5] + 1);
    if (len >= 18 && msg[0] == BC_MSG_SCORE_INIT && msg[17] < 2)
        s->side[msg[1]] = (u8)(msg[17] + 1);
    /* [op][owner][player][class:4][id:4][species] */
    if (len >= 12 && msg[0] == BC_OP_OBJ_CREATE_TEAM)
        s->species[msg[2]] = msg[11];
}

/* A team mission with captains, seen by somebody who joins after their ships are there.
 * Returns how many checks failed. */
static int team_mission(int mission, int captains, sides_t *out, int on[2])
{
    static bc_test_client_t a;
    bc_test_server_t srv;
    bool srv_ok = false, net_ok = false, a_ok = false;
    int fail = 0;
    char count[8];
    memset(out, 0, sizeof(*out));
    on[0] = on[1] = 0;
    snprintf(count, sizeof(count), "%d", captains);

    FILE *toml = fopen("test_captain_teams.toml", "w");
    CHECK(toml != NULL);
    fprintf(toml, "[game]\nmap = \"Multiplayer.Episode.Mission%d.Mission%d\"\n",
            mission, mission);
    fclose(toml);
    CHECK(bc_net_init());
    net_ok = true;
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    g_test_server_args[0] = "--config";
    g_test_server_args[1] = "test_captain_teams.toml";
    g_test_server_args[2] = "--captains";
    g_test_server_args[3] = count;
    CHECK(test_server_start(&srv, PORT, MANIFEST));
    srv_ok = true;
    CHECK(in_game_within(captains, 30000));
    Sleep(3000);
    CHECK(test_client_connect_observed(&a, PORT, "Ann", 14, GAME_DIR, hear_sides, out));
    a_ok = true;
    test_client_drain(&a, 3000);
    for (int i = 0; i < 256; i++)
        if (out->side[i]) on[out->side[i] - 1]++;
    printf("(%d and %d) ", on[0], on[1]);

cleanup:
    if (a_ok) test_client_disconnect(&a);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    remove("test_captain_teams.toml");
    return fail;
}

/* In a team mission the captains take sides, as many on one as on the other. */
TEST(captains_take_both_sides_of_a_team_mission)
{
    static sides_t sides;
    int on[2];
    ASSERT(team_mission(2, 6, &sides, on) == 0);
    ASSERT(on[0] == 3 && on[1] == 3);
}

/* In Mission3 the first side flies the Federation's ships, the second the others: from
 * the data's mission file, which the server tells its captains of. */
TEST(captains_fly_their_side_of_mission3)
{
    static sides_t sides;
    int on[2], ships = 0, amiss = 0;
    ASSERT(team_mission(3, 8, &sides, on) == 0);
    ASSERT(on[0] == 4 && on[1] == 4);
    for (int i = 0; i < 256; i++) {
        const int species = sides.species[i];
        if (!species || !sides.side[i]) continue;
        const bool federation = species <= 5 || species == 15;
        ships++;
        amiss += federation != (sides.side[i] == 1) || species > 15;
    }
    ASSERT(ships == 8 && amiss == 0);
}

/* seen and lost: a bit a seat, of who made a ship and whose was destroyed */
typedef struct { const char *region; int ships, there; u32 seen, lost; } where_t;

static void hear_where(void *ctx, const u8 *msg, int len)
{
    where_t *w = ctx;
    if (len >= 9 && msg[0] == BC_MSG_SCORE_CHANGE) {
        i32 killer, victim;
        memcpy(&killer, msg + 1, 4);
        const int at = killer ? 13 : 5;         /* after the killer's kills and score */
        if (len < at + 4) return;
        memcpy(&victim, msg + at, 4);
        if (victim >= BC_FIRST_PLAYER_ID && victim <= BC_LAST_PLAYER_ID)
            w->lost |= 1u << (victim - BC_FIRST_PLAYER_ID);
        return;
    }
    const int n = (int)strlen(w->region);
    if (len < 11 || msg[0] != BC_OP_OBJ_CREATE_TEAM) return;
    w->ships++;
    if (msg[1] < 32) w->seen |= 1u << msg[1];
    for (int i = 11; i + 1 + n <= len; i++)      /* a name comes after its length */
        if (msg[i] == n && memcmp(msg + i + 1, w->region, (size_t)n) == 0) { w->there++; break; }
}

/* A game shows a ship only in a region it has, and the region of map 8 has not the name the
 * map has in the menu. Players did not see the captains there. */
TEST(captains_are_in_the_region_of_the_map)
{
    static bc_test_client_t a;
    static where_t where = { .region = "Albirea3" };
    bc_test_server_t srv;
    bool srv_ok = false, net_ok = false, a_ok = false;
    int fail = 0;

    CHECK(bc_net_init());
    net_ok = true;
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    g_test_server_args[0] = "--system";
    g_test_server_args[1] = "8";
    g_test_server_args[2] = "--captains";
    g_test_server_args[3] = "3";
    CHECK(test_server_start(&srv, PORT, MANIFEST));
    srv_ok = true;
    CHECK(in_game_within(3, 30000));
    Sleep(3000);                             /* they make their ships */
    CHECK(test_client_connect_observed(&a, PORT, "Ann", 14, GAME_DIR, hear_where, &where));
    a_ok = true;
    test_client_drain(&a, 2000);
    printf("(%d of %d ships) ", where.there, where.ships);
    CHECK(where.ships >= 3 && where.there == where.ships);

cleanup:
    if (a_ok) test_client_disconnect(&a);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);
}

/* With every map at once the captains start where people are, near them, and who joins
 * later is told of them there. */
TEST(captains_start_where_people_are)
{
    static bc_test_client_t a, b;
    static where_t early = { .region = "Multi2" }, late = { .region = "Multi2" };
    bc_test_server_t srv;
    bool srv_ok = false, net_ok = false, a_ok = false, b_ok = false;
    int fail = 0;

    CHECK(bc_net_init());
    net_ok = true;
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    g_test_server_args[0] = "--system";
    g_test_server_args[1] = "3";
    g_test_server_args[2] = "--all-maps";
    g_test_server_args[3] = "--captains";
    g_test_server_args[4] = "3";
    CHECK(test_server_start(&srv, PORT, MANIFEST));
    srv_ok = true;
    CHECK(in_game_within(3, 30000));
    Sleep(3000);
    CHECK(test_client_connect_observed(&a, PORT, "Ann", 14, GAME_DIR, hear_where, &early));
    a_ok = true;
    test_client_drain(&a, 1500);
    CHECK(early.ships >= 3 && early.there == 0);          /* nobody is anywhere: at the start */

    /* A new round, and Ann is in another place before the captains have ships. They get
     * theirs 2 s after the restart, so Ann's is made ready beforehand: reading the ship
     * data on a busy machine has taken longer than that. */
    const u8 restart[1] = { BC_MSG_RESTART };
    u8 blob[256], body[256], msg[320];
    const i32 cls = 0x00008008, id = bc_make_ship_id(a.slot);
    memset(blob, 0, sizeof(blob));
    memcpy(blob, &cls, 4);
    memcpy(blob + 4, &id, 4);
    blob[8] = 3;
    const int len = test_ship_systems(blob, (int)sizeof(blob));
    CHECK(len > 46 && len + 6 <= (int)sizeof(body));
    memcpy(body, blob, 45);
    body[45] = 6;
    memcpy(body + 46, "Multi2", 6);
    memcpy(body + 52, blob + 46, (size_t)(len - 46));
    const int n = bc_build_object_create_team(msg, sizeof(msg), a.slot, 0, body, len + 6);
    CHECK(n > 0 && test_client_send_reliable(&a, restart, 1));
    int back = 0;
    CHECK(test_client_expect_opcode(&a, BC_MSG_RESTART, &back, 30000) != NULL);
    early.ships = early.there = 0;
    early.seen = early.lost = 0;
    CHECK(test_client_send_reliable(&a, msg, n));
    for (int waited = 0; waited < 30000 && early.ships < 3; waited += 200)
        test_client_drain(&a, 200);
    printf("(%d of %d ships) ", early.there, early.ships);
    CHECK(early.ships == 3 && early.there == 3);

    CHECK(test_client_connect_observed(&b, PORT, "Ben", 15, GAME_DIR, hear_where, &late));
    b_ok = true;
    for (int waited = 0; waited < 30000 && (late.seen | early.lost) != 0xF; waited += 200) {
        test_client_drain(&b, 200);
        test_client_drain(&a, 20);
    }
    /* The three, and Ann; but captains fight, and one shot down meanwhile has no ship to tell of. */
    printf("(%d ships, seats %x, destroyed %x) ", late.ships, late.seen, early.lost);
    CHECK(late.there == late.ships && (late.seen | early.lost) == 0xF &&
          (late.seen & 1u << (a.slot)));

cleanup:
    if (b_ok) test_client_disconnect(&b);
    if (a_ok) test_client_disconnect(&a);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);
}

/* How long the captains' log, which each server adds to, is now. */
static long captains_log_size(void)
{
    FILE *f = fopen("openbc-captains.log", "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fclose(f);
    return size;
}

/* A captain starts where and how a player would: anywhere within 100 of the middle,
 * turned any way, and not in another ship. */
TEST(captains_start_at_random_places)
{
    bc_test_server_t srv;
    bool srv_ok = false, net_ok = false;
    int fail = 0, ships = 0, within = 0, off_the_row = 0, turned = 0;
    f32 at[64][3], nearest = 1.0e9f;
    const long before = captains_log_size();
    FILE *log = NULL;
    char line[512];

    CHECK(bc_net_init());
    net_ok = true;
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    g_test_server_args[0] = "--system";
    g_test_server_args[1] = "1";
    g_test_server_args[2] = "--captains";
    g_test_server_args[3] = "8";
    CHECK(test_server_start(&srv, PORT, MANIFEST));
    srv_ok = true;
    CHECK(in_game_within(8, 30000));
    Sleep(3000);                             /* they make their ships */

    log = fopen("openbc-captains.log", "rb");
    CHECK(log != NULL && fseek(log, before, SEEK_SET) == 0);
    while (ships < 8 && fgets(line, sizeof(line), log)) {
        const char *where = strstr(line, " at (");
        const char *way = strstr(line, ", facing (");
        float fx, fy, fz;
        if (!where || !way ||
            sscanf(where, " at (%f, %f, %f)", &at[ships][0], &at[ships][1], &at[ships][2]) != 3 ||
            sscanf(way, ", facing (%f, %f, %f)", &fx, &fy, &fz) != 3) continue;
        const f32 *p = at[ships];
        within += p[0] >= -100 && p[0] <= 100 && p[1] >= -100 && p[1] <= 100 &&
                  p[2] >= -100 && p[2] <= 100;
        off_the_row += p[1] < -5 || p[1] > 5 || p[2] < -5 || p[2] > 5;
        turned += fy < 0.999f;
        for (int j = 0; j < ships; j++) {
            const f32 dx = p[0] - at[j][0], dy = p[1] - at[j][1], dz = p[2] - at[j][2];
            const f32 d = dx * dx + dy * dy + dz * dz;
            if (d < nearest) nearest = d;
        }
        ships++;
    }
    printf("(%d ships, %d within, %d off the row, %d turned) ", ships, within,
           off_the_row, turned);
    /* By the original's own drawing about one ship in six faces straight along +Y. */
    CHECK(ships == 8 && within == 8 && off_the_row >= 6 && turned >= 2);
    CHECK(nearest > 5.0f * 5.0f);     /* the room a new ship keeps */

cleanup:
    if (log) fclose(log);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);
}

/* [server].captain_ships: they fly those and no others, more captains than ships. */
TEST(captains_fly_only_the_ships_named)
{
    static const char FILE_NAME[] = "test_captain_ships.toml";
    bc_test_server_t srv;
    bool srv_ok = false, net_ok = false;
    int fail = 0, named = 0, others = 0;
    const long before = captains_log_size();
    FILE *f = fopen(FILE_NAME, "w");
    char line[512];

    CHECK(f != NULL);
    fputs("[server]\ncaptains = 3\ncaptain_ships = [\"Akira\", \"Galor\"]\n", f);
    fclose(f);
    f = NULL;
    CHECK(bc_net_init());
    net_ok = true;
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    g_test_server_args[0] = "--config";
    g_test_server_args[1] = FILE_NAME;
    CHECK(test_server_start(&srv, PORT, MANIFEST));
    srv_ok = true;
    CHECK(in_game_within(3, 30000));
    Sleep(3000);                             /* they make their ships */

    f = fopen("openbc-captains.log", "rb");
    CHECK(f != NULL && fseek(f, before, SEEK_SET) == 0);
    while (fgets(line, sizeof(line), f)) {
        if (!strstr(line, ", facing (")) continue;
        if (strstr(line, ": Akira 0x") || strstr(line, ": Galor 0x")) named++;
        else others++;
    }
    printf("(%d of the ships named, %d others) ", named, others);
    CHECK(named >= 3 && others == 0);

cleanup:
    if (f) fclose(f);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    remove(FILE_NAME);
    ASSERT(fail == 0);
}

TEST_MAIN_BEGIN()
    RUN(captains_fill_the_game_and_leave_the_seats_to_people);
    RUN(captains_take_both_sides_of_a_team_mission);
    RUN(captains_are_in_the_region_of_the_map);
    RUN(captains_start_where_people_are);
    RUN(captains_fly_their_side_of_mission3);
    RUN(captains_start_at_random_places);
    RUN(captains_fly_only_the_ships_named);
TEST_MAIN_END()
