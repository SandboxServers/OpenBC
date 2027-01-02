/* ports: 29965-29968 */
#define HEARD_BYTES (4 * 1024 * 1024)
#include "test_util.h"
#include "memory_net.h"
#include "openbc/game_builders.h"
#include "openbc/movement.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/tractor.h"
#include "openbc/transport.h"
#include "wire_guests.h"
#include "event_message.h"

#include <math.h>

/*
 * What a server without a mod sends, whole: three games through its own main loop, on a clock
 * and a network of the test (see test_telemetry_ticks.c), told as one stream of bytes.
 *
 *   fight     two ships shoot and move, one is lost and comes back, a third joins late,
 *             one leaves
 *   starbase  the starbase of the fifth mission fires, somebody joins late, it is lost,
 *             the round ends, and the next begins with a new one
 *   travel    on a map of three places: a tractor beam holds a ship, that ship cloaks and
 *             comes out again, warps away and back, and somebody joins while it is gone
 *
 * Here each is played twice and must be the same both times. That makes the bytes fit for
 * comparing two versions of the server: `test_stock_wire fight out.bin` writes them, and a
 * change that is not to be noticed without a mod leaves them as they are.
 */

#define WIRE_PORT 29965
#define GUESTS    3
#define STEP_MS   5
#define AT(sec)   ((long)((sec) * 1000 / STEP_MS))

int server_main(int argc, char **argv);
void test_loop_wait(void);

static u32 g_clock = 1000000;          /* milliseconds */
u32 bc_ms_now(void) { return g_clock; }
u64 bc_us_now(void) { return (u64)g_clock * 1000u; }

static struct {
    guest_t line;
    u16 seq;
    bool here, flying;
    bc_ship_state_t ship, told;
    const bc_ship_class_t *cls;
    int lives;
} g_guest[GUESTS];
static heard_t g_heard;
static int g_count[256];                /* of each message, all guests together */
static bool g_base;                     /* the game with the starbase */
static bool g_travel;                   /* the one with warp, cloak and tractor beam */
static bool g_room;                     /* all slots for ships of no player are in use, and empty */
static long g_step;

static void say_game(int who, const u8 *payload, int len)
{
    if (len > 0 && g_guest[who].here)
        tell(&g_guest[who].line, WIRE_PORT, g_guest[who].seq++, payload, len);
}

static void to_server(int who, u8 *pkt, int len)
{
    const bc_addr_t server = { htonl(0x7F000001), htons(WIRE_PORT) };
    if (len <= 0) return;
    alby_cipher_encrypt(pkt, (size_t)len);
    bc_socket_send(&g_guest[who].line.sock, &server, pkt, len);
}

/* One file of a made-up sum: the server is told not to look at the players' files. */
static void answer_files(int who, u8 round)
{
    static const bc_client_file_hash_t file = { 3, 4 };
    u8 buf[64];
    const int n = round == 0xFF ? bc_client_build_checksum_final(buf, (int)sizeof(buf), 0)
                                : bc_client_build_checksum_resp(buf, (int)sizeof(buf), round, 1, 2, &file, 1);
    say_game(who, buf, n);
}

static void ready(int who)
{
    static const u8 msg[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    say_game(who, msg, (int)sizeof(msg));
}

/* Takes what came, and acknowledges it, or the server would give the guest up. */
static void listen_guests(void)
{
    static bc_packet_t pkt;
    u8 buf[2048];
    bc_addr_t from;
    int len;
    for (int who = 0; who < GUESTS; who++) {
        if (!g_guest[who].here) continue;
        while ((len = bc_socket_recv(&g_guest[who].line.sock, &from, buf, sizeof(buf))) > 0) {
            alby_cipher_decrypt(buf, (size_t)len);
            hear(&g_heard, who, buf, len);
            g_guest[who].line.dir = (u8)(who + 2);
            if (!bc_transport_parse(buf, len, &pkt)) continue;
            for (int i = 0; i < pkt.msg_count; i++) {
                const u8 *said = pkt.msgs[i].payload;
                const int n = pkt.msgs[i].payload_len;
                if (pkt.msgs[i].type != 0x32 || n < 1) continue;
                g_count[said[0]]++;
                if (!(pkt.msgs[i].flags & 0x80)) continue;
                u8 ack[16];
                to_server(who, ack, bc_client_build_ack(ack, (int)sizeof(ack), (u8)who,
                                                        pkt.msgs[i].seq, 0x80));
                if (said[0] == BC_OP_CHECKSUM_REQ && n > 1) answer_files(who, said[1]);
                if (said[0] == BC_OP_GAME_INIT) ready(who);
            }
        }
    }
}

static void join(int who)
{
    u8 ask[] = { 0x03, 15, 0xC0, 0, 0, 127, 0, 0, 1, (u8)(who + 1), 1, 1, 1, 0, 0 };
    g_guest[who].line.dir = BC_DIR_INIT;
    if (!bc_socket_open_at(&g_guest[who].line.sock, htonl(0x7F000001),
                           (u16)(WIRE_PORT + 1 + who))) return;
    g_guest[who].here = true;
    say(&g_guest[who].line, WIRE_PORT, ask, (int)sizeof(ask), 1);
}

static u8 number_of(int who) { return (u8)bc_player_id_of(&g_player_ids, who + 1); }

static void spawn(int who, bc_vec3_t at)
{
    u8 buf[1200];
    bc_ship_state_t *ship = &g_guest[who].ship;
    const int idx = bc_registry_find_ship_index(&g_registry, g_travel && who == 1 ? 8 : 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    const u8 team = g_base ? (u8)(who & 1) : number_of(who);
    g_guest[who].cls = cls;
    if (g_base) say_game(who, buf, bc_build_team_message(buf, (int)sizeof(buf), number_of(who), team));
    /* the seat's first number is the starbase's, where there is one */
    bc_ship_init(ship, cls, idx, bc_make_ship_id(who) + 0x100 * ++g_guest[who].lives,
                 (u8)who, team);
    bc_ship_assign_subsystem_ids(ship, cls);
    bc_ship_place(ship, at.x, at.y, at.z);
    g_guest[who].told = *ship;
    g_guest[who].flying = true;
    say_game(who, buf, bc_ship_build_create(ship, cls, NULL, true, "Guest",
                                            g_system_table[g_system_index].key,
                                            buf, (int)sizeof(buf)));
}

static void fly(int who)
{
    u8 buf[256], pkt[300];
    bc_ship_state_t *ship = &g_guest[who].ship;
    if (!g_guest[who].flying) return;
    ship->pos.x += 0.1f;
    ship->speed = 1.0f;
    const int n = bc_ship_build_state_update(ship, &g_guest[who].told, g_game_time,
                                             buf, (int)sizeof(buf));
    if (n > 0) to_server(who, pkt, bc_client_build_unreliable(pkt, (int)sizeof(pkt), (u8)who, buf, n));
    g_guest[who].told = *ship;
}

/* Every tube and every beam of one ship at another. */
static void shoot(int who, i32 at, bc_vec3_t there)
{
    u8 buf[128];
    if (!g_guest[who].flying) return;
    const bc_ship_class_t *cls = g_guest[who].cls;
    const bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(there, g_guest[who].ship.pos));
    for (int k = 0; k < cls->subsystem_count; k++) {
        const i32 id = g_guest[who].ship.subsys_obj_id[k];
        if (!strcmp(cls->subsystems[k].type, "torpedo_tube"))
            say_game(who, buf, bc_build_torpedo_fire(buf, (int)sizeof(buf), id, number_of(who),
                     way.x, way.y, way.z, true, at, (bc_hull_point_t){ 0, 0, 0, 20 }));
        else if (!strcmp(cls->subsystems[k].type, "phaser"))
            say_game(who, buf, bc_build_start_firing(buf, (int)sizeof(buf), id, at));
    }
}

static void cease(int who)
{
    u8 buf[64];
    if (!g_guest[who].flying) return;
    for (int k = 0; k < g_guest[who].cls->subsystem_count; k++)
        if (!strcmp(g_guest[who].cls->subsystems[k].type, "phaser"))
            say_game(who, buf, bc_build_stop_firing(buf, (int)sizeof(buf),
                                                    g_guest[who].ship.subsys_obj_id[k]));
}

/* One more hit is its end. */
static void nearly_lost(int slot)
{
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship->shield_hp[i] = 0.0f;
    bc_ship_set_hull_hp(ship, bc_registry_get_ship(&g_registry, g_peers.peers[slot].class_index), 1.0f);
}

static void at_each_other(void)
{
    const int who = (int)(g_step / AT(4)) & 1;
    shoot(who, g_guest[!who].ship.object_id, g_guest[!who].ship.pos);
}

static void fight(void)
{
    if (g_step == AT(1)) spawn(0, (bc_vec3_t){ 0, 0, 0 });
    if (g_step == AT(2)) spawn(1, (bc_vec3_t){ 0, 25, 0 });
    if (g_step >= AT(4) && g_step % AT(4) == 0) at_each_other();
    if (g_step % AT(4) == AT(2)) { cease(0); cease(1); }
    if (g_step == AT(30)) join(2);
    if (g_step == AT(33)) spawn(2, (bc_vec3_t){ 30, 0, 30 });
    if (g_step == AT(39.5)) nearly_lost(2);                 /* the second, by the first */
    if (g_peers.peers[2].has_ship == false && g_step > AT(39.5)) g_guest[1].flying = false;
    if (g_step == AT(60)) spawn(1, (bc_vec3_t){ 0, 25, 10 });
    if (g_step == AT(80)) bc_handle_peer_disconnect(1, false);
    if (g_step >= AT(80)) g_guest[0].here = g_guest[0].flying = false;
    if (g_step == AT(95)) g_running = false;
}

static void starbase(void)
{
    const bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    const bc_vec3_t by = { base->ship.pos.x, base->ship.pos.y - 60.0f, base->ship.pos.z };
    static bool lost;
    if (g_step == AT(1) || g_step == AT(70)) spawn(0, by);
    if (g_step == AT(2)) spawn(1, (bc_vec3_t){ by.x + 25.0f, by.y, by.z });
    if (g_step == AT(20)) join(2);
    if (g_step == AT(23)) spawn(2, (bc_vec3_t){ by.x - 25.0f, by.y, by.z });
    if (g_step >= AT(4) && g_step % AT(4) == 0 && base->has_ship)
        shoot(0, base->ship.object_id, base->ship.pos);
    if (g_step % AT(4) == AT(2)) cease(0);
    if (g_step == AT(35.5)) nearly_lost(BC_BASE_SLOT);
    if (g_step > AT(35.5) && !base->has_ship && !lost) {
        lost = true;                    /* and with the new round the guests' ships go */
        for (int i = 0; i < GUESTS; i++) g_guest[i].flying = false;
    }
    if (g_step == AT(90)) g_running = false;
}

/* [10][class][event][0][ship] the region's script, where to come out, seconds of warp */
static void warp(int who, const char *region)
{
    u8 msg[96];
    const f32 to[4] = { 0.0f, 300.0f, 0.0f, 5.0f };
    const int n = test_event_message(msg, BC_OP_START_WARP, (unsigned)g_guest[who].ship.object_id);
    const int name = (int)strlen(region);
    static const u8 event[] = { 0xed, 0, 0x80, 0 };
    memcpy(msg + 5, event, sizeof(event));
    msg[17] = (u8)name;
    memcpy(msg + 18, region, (size_t)name);
    memcpy(msg + 18 + name, to, sizeof(to));
    say_game(who, msg, n + name);
}

static void travel(void)
{
    u8 buf[64];
    bc_ship_state_t *held = &g_guest[1].ship, *holder = &g_guest[0].ship;
    if (g_step == AT(1)) spawn(0, (bc_vec3_t){ 0, 0, 0 });
    if (g_step == AT(2)) spawn(1, (bc_vec3_t){ 0, 20, 0 });
    const i32 beam = g_step > AT(1) ? bc_tractor_system_id(holder, g_guest[0].cls) : 0;
    if (g_step == AT(4))
        say_game(0, buf, bc_build_start_firing(buf, (int)sizeof(buf), beam, held->object_id));
    if (g_step == AT(12)) say_game(0, buf, bc_build_stop_firing(buf, (int)sizeof(buf), beam));
    if (g_step == AT(14)) held->cloak_state = BC_CLOAK_CLOAKED;
    if (g_step == AT(15)) shoot(0, held->object_id, held->pos);
    if (g_step == AT(17)) cease(0);
    if (g_step == AT(24)) held->cloak_state = BC_CLOAK_DECLOAKED;
    if (g_step == AT(30)) { warp(1, "Systems.Albirea.Albirea1"); g_guest[1].flying = false; }
    if (g_step == AT(32)) join(2);
    if (g_step == AT(42)) { held->pos = (bc_vec3_t){ 0, 300, 0 }; g_guest[1].flying = true; }
    if (g_step == AT(45)) spawn(2, (bc_vec3_t){ 30, 0, 30 });
    if (g_step == AT(48)) shoot(0, g_guest[2].ship.object_id, g_guest[2].ship.pos);
    if (g_step == AT(50)) cease(0);
    if (g_step == AT(55)) { warp(1, "Systems.Albirea.Albirea3"); g_guest[1].flying = false; }
    if (g_step == AT(67)) { held->pos = (bc_vec3_t){ 0, 300, 0 }; g_guest[1].flying = true; }
    if (g_step == AT(80)) g_running = false;
}

/* In place of the loop's sleep: a step of the clock, and the guests' turn. */
void test_loop_wait(void)
{
    g_clock += STEP_MS;
    g_step++;
    if (g_room) g_peers.more_ships = BC_MORE_SHIPS;
    for (int i = 0; i < 2; i++)
        if (g_step == 10 + 40 * i) join(i);
    if (g_travel) travel();
    else if (g_base) starbase();
    else fight();
    if (g_step % 20 == 0)
        for (int i = 0; i < GUESTS; i++) fly(i);
    listen_guests();
}

/* One game in a process of its own, what the guests heard written to `out`. */
static int run_session(const char *out)
{
    char port[8];
    snprintf(port, sizeof(port), "%d", WIRE_PORT);
    char *args[] = { "openbc-server", "--no-master", "--no-checksum", "-p", port, "-q",
                     "--no-log-file", "--no-lan", "--restart-after", "5", "--system",
                     g_travel ? "8" : "1", "-m",
                     g_base ? "Multiplayer.Episode.Mission5.Mission5"
                            : "Multiplayer.Episode.Mission1.Mission1" };
    if (!bc_net_init()) return 2;
    const int rc = server_main((int)(sizeof(args) / sizeof(args[0])), args);
    FILE *f = fopen(out, "wb");
    if (rc || !f) return 5;
    const bool wrote = fwrite(g_heard.data, 1, (size_t)g_heard.len, f) == (size_t)g_heard.len;
    if (fclose(f) != 0 || !wrote) return 6;
    u64 sum = 14695981039346656037ull;
    for (int i = 0; i < g_heard.len; i++) sum = (sum ^ g_heard.data[i]) * 1099511628211ull;
    printf("    %d packets, %d bytes, %016llx:", g_heard.packets, g_heard.len,
           (unsigned long long)sum);
    for (int i = 0; i < 256; i++)
        if (g_count[i]) printf(" %02X x%d", (unsigned)i, g_count[i]);
    printf("\n");
    /* the game did happen, so the comparison means something */
    static const u8 fought[] = { BC_OP_OBJ_CREATE_TEAM, BC_OP_STATE_UPDATE, BC_OP_START_FIRING,
                                 BC_OP_STOP_FIRING, BC_OP_TORPEDO_FIRE, BC_OP_HULL_HOLE,
                                 BC_MSG_SCORE_CHANGE };
    static const u8 ended[] = { BC_OP_OBJ_CREATE_TEAM, BC_OP_STATE_UPDATE, BC_OP_START_FIRING,
                                BC_OP_TORPEDO_FIRE, BC_OP_HULL_HOLE, BC_MSG_END_GAME, BC_MSG_RESTART };
    static const u8 went[] = { BC_OP_OBJ_CREATE_TEAM, BC_OP_STATE_UPDATE, BC_OP_START_FIRING,
                               BC_OP_STOP_FIRING, BC_OP_TORPEDO_FIRE, BC_OP_START_WARP,
                               BC_OP_ENTER_SET };
    for (size_t i = 0; i < sizeof(fought); i++) {
        const u8 op = g_travel ? went[i] : g_base ? ended[i] : fought[i];
        if (g_count[op]) continue;
        printf("    nobody was told %s\n", bc_opcode_name(op));
        return 7;
    }
    if (g_heard.len + 2048 > (int)sizeof(g_heard.data)) return 8;      /* some went unheard */
    return 0;
}

static bool the_same_twice(const char *game, const char *again)
{
    static u8 first[HEARD_BYTES], second[HEARD_BYTES];
    const bool ran = in_a_process(game, "stock_wire_1.bin") == 0 &&
                     in_a_process(again, "stock_wire_2.bin") == 0;
    const long n = contents("stock_wire_1.bin", first, HEARD_BYTES);
    const long m = contents("stock_wire_2.bin", second, HEARD_BYTES);
    remove("stock_wire_1.bin");
    remove("stock_wire_2.bin");
    return ran && n > 20000 && same_bytes(first, n, second, m);
}

TEST(a_fight_is_told_the_same_twice) { ASSERT(the_same_twice("fight", "fight")); }
TEST(a_starbase_round_is_told_the_same_twice) { ASSERT(the_same_twice("starbase", "starbase")); }
TEST(warp_cloak_and_tractor_are_told_the_same_twice) { ASSERT(the_same_twice("travel", "travel+")); }
TEST(room_for_more_ships_is_not_noticed_in_a_fight) { ASSERT(the_same_twice("fight", "fight+")); }
TEST(nor_beside_a_starbase) { ASSERT(the_same_twice("starbase", "starbase+")); }

int main(int argc, char **argv)
{
    if (argc == 3) {
        g_base = !strncmp(argv[1], "starbase", 8);
        g_travel = !strncmp(argv[1], "travel", 6);
        g_room = strchr(argv[1], '+') != NULL;
        return run_session(argv[2]);
    }
    g_self = argv[0];
    printf("Running %s\n", __FILE__);
    RUN(a_fight_is_told_the_same_twice);
    RUN(a_starbase_round_is_told_the_same_twice);
    RUN(warp_cloak_and_tractor_are_told_the_same_twice);
    RUN(room_for_more_ships_is_not_noticed_in_a_fight);
    RUN(nor_beside_a_starbase);
    printf("%d/%d tests passed\n", test_pass, test_pass + test_fail);
    /* a filter that chose nothing has tested nothing */
    return test_fail || !(test_pass + test_fail) ? 1 : 0;
}
