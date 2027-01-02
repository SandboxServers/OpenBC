/* ports: 29995-29996 */
#include "test_util.h"
#include "memory_net.h"
#include "openbc/game_builders.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/telemetry.h"
#include "openbc/transport.h"
#include "wire_guests.h"

/*
 * Telemetry off and on, through the server's own main loop: two ships in a game, shooting,
 * for sixty seconds of game time, on a clock the test turns. What the server sends must be
 * the same byte for byte. src/server/main.c and src/server/log.c are built again for this
 * (see the Makefile): the loop's waits come here, and the clock is ours. So is the network
 * (memory_net.h): what is compared is what the game says, not how a loopback delivers it.
 * One more game is flown with --record: the same bytes again, and what the two sent is in
 * the recording.
 */

#define TICK_PORT 29995
#define OUT_FILE  "telemetry_ticks_test.jsonl"
#define REC_FILE  "telemetry_ticks_record.tsv"
#define OUT_BYTES ((long)sizeof(((heard_t *)0)->data))

int server_main(int argc, char **argv);
void test_loop_wait(void);

static u32 g_clock = 1000000;          /* milliseconds */
u32 bc_ms_now(void) { return g_clock; }
u64 bc_us_now(void) { return (u64)g_clock * 1000u; }

static guest_t g_guest[2];
static bc_ship_state_t g_ship[2];
static const bc_ship_class_t *g_cls;
static heard_t g_heard;
static u16 g_seq[2];
static long g_step;
static int g_lost_ships;

static void say_game(int who, const u8 *payload, int len)
{
    if (len > 0) tell(&g_guest[who], TICK_PORT, g_seq[who]++, payload, len);
}

/* Takes what came, and acknowledges it, or the server would give the guest up. */
static void listen_guests(void)
{
    static bc_packet_t pkt;
    u8 buf[2048];
    bc_addr_t from;
    int len;
    for (int who = 0; who < 2; who++) {
        while ((len = bc_socket_recv(&g_guest[who].sock, &from, buf, sizeof(buf))) > 0) {
            alby_cipher_decrypt(buf, (size_t)len);
            hear(&g_heard, who, buf, len);
            if (!bc_transport_parse(buf, len, &pkt)) continue;
            for (int i = 0; i < pkt.msg_count; i++) {
                if (pkt.msgs[i].type != 0x32 || !(pkt.msgs[i].flags & 0x80)) continue;
                u8 ack[16];
                int n = bc_client_build_ack(ack, (int)sizeof(ack), (u8)who, pkt.msgs[i].seq, 0x80);
                if (n <= 0) continue;
                const bc_addr_t server = { htonl(0x7F000001), htons(TICK_PORT) };
                alby_cipher_encrypt(ack, (size_t)n);
                bc_socket_send(&g_guest[who].sock, &server, ack, n);
            }
        }
    }
}

static void join(int who)
{
    static const u8 connect[] = { 0x03, 15, 0xC0, 0, 0, 127, 0, 0, 1, 1, 1, 1, 1, 0, 0 };
    u8 ask[sizeof(connect)];
    memcpy(ask, connect, sizeof(ask));
    ask[9] = (u8)(who + 1);
    g_guest[who].dir = BC_DIR_INIT;
    if (bc_socket_open_at(&g_guest[who].sock, htonl(0x7F000001), (u16)(TICK_PORT + 1 + who)))
        say(&g_guest[who], TICK_PORT, ask, (int)sizeof(ask), 1);
}

static void spawn(int who)
{
    u8 buf[1200];
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    g_cls = bc_registry_get_ship(&g_registry, idx);
    bc_player_id_take(&g_player_ids, who + 1, 0);    /* done at the checksums' end */
    bc_ship_init(&g_ship[who], g_cls, idx, bc_make_ship_id(who), (u8)who,
                 (u8)bc_player_id_of(&g_player_ids, who + 1));
    bc_ship_assign_subsystem_ids(&g_ship[who], g_cls);
    bc_ship_place(&g_ship[who], 0.0f, 25.0f * (f32)who, 0.0f);
    say_game(who, buf, bc_ship_build_create(&g_ship[who], g_cls, NULL, true, "Guest",
                                            g_system_table[g_system_index].key,
                                            buf, (int)sizeof(buf)));
}

/* Every tube and every beam of one ship at the other. */
static void shoot(int who)
{
    u8 buf[128];
    for (int k = 0; k < g_cls->subsystem_count; k++) {
        const i32 id = g_ship[who].subsys_obj_id[k];
        const i32 at = g_ship[!who].object_id;
        if (!strcmp(g_cls->subsystems[k].type, "torpedo_tube"))
            say_game(who, buf, bc_build_torpedo_fire(buf, (int)sizeof(buf), id,
                     (u8)bc_player_id_of(&g_player_ids, who + 1), 0.0f, who ? -1.0f : 1.0f, 0.0f,
                     true, at, (bc_hull_point_t){ 0, 0, 0, 20 }));
        else if (!strcmp(g_cls->subsystems[k].type, "phaser"))
            say_game(who, buf, bc_build_start_firing(buf, (int)sizeof(buf), id, at));
    }
}

/* In place of the loop's sleep: a step of the clock, and the guests' turn. */
void test_loop_wait(void)
{
    g_clock += 5;
    g_step++;
    if (g_step == 10) join(0);
    if (g_step == 20) g_guest[0].dir = 2;
    if (g_step == 30) join(1);
    if (g_step == 40) {
        g_guest[1].dir = 3;
        for (int i = 1; i <= 2; i++) g_peers.peers[i].state = PEER_IN_GAME;
    }
    if (g_step == 60) spawn(0);
    if (g_step == 80) spawn(1);
    if (g_step >= 400 && g_step % 800 == 0) shoot((int)(g_step / 800) & 1);
    listen_guests();
    if (g_step == 12000) {
        for (int i = 1; i <= 2; i++)
            if (g_peers.peers[i].has_ship) g_lost_ships += !g_peers.peers[i].ship.alive;
        g_running = false;
    }
}

/* One game in a process of its own, what the guests heard written to `out`. */
static int run_session(const char *mode, const char *out)
{
    const bool modded = !strcmp(mode, "modded");
    const bool telemetry = modded || !strcmp(mode, "on");
    char port[8];
    snprintf(port, sizeof(port), "%d", TICK_PORT);
    char *args[24] = { "openbc-server", "--no-master", "--no-checksum", "-p", port, "-q", "--no-log-file",
                       "--no-lan" };
    int n = 8;
    if (telemetry) {
        args[n++] = "--telemetry";
        args[n++] = "file:" OUT_FILE;
        args[n++] = "--telemetry-personal";
    }
    if (modded) {
        args[n++] = "--telemetry-tag";
        args[n++] = "mod=A Mod 1.0";
    }
    if (!strcmp(mode, "record")) {
        args[n++] = "--record";
        args[n++] = REC_FILE;
    }
    if (!bc_net_init()) return 2;
    const int rc = server_main(n, args);
    FILE *f = fopen(out, "wb");
    if (rc || !f) return 5;
    const bool wrote = fwrite(g_heard.data, 1, (size_t)g_heard.len, f) == (size_t)g_heard.len;
    printf("    %d packets, %d bytes, %ld steps, %d ships lost\n", g_heard.packets,
           g_heard.len, g_step, g_lost_ships);
    return fclose(f) == 0 && wrote && g_step >= 12000 ? 0 : 6;
}

TEST(the_game_sends_the_same_with_telemetry_on)
{
    static u8 off[sizeof(((heard_t *)0)->data)], on[sizeof(off)], again[sizeof(off)];
    static char told[8 * 1024 * 1024], modded[sizeof(told)];
    remove(OUT_FILE);
    ASSERT_EQ_INT(in_a_process("off", "ticks_off.bin"), 0);
    ASSERT_EQ_INT((int)contents(OUT_FILE, (u8 *)told, 16), -1);       /* off writes nothing */
    /* a second game with it off: if these two differ, the game is not the same twice and
     * telemetry is not what made it so */
    ASSERT_EQ_INT(in_a_process("off", "ticks_again.bin"), 0);
    ASSERT_EQ_INT(in_a_process("on", "ticks_on.bin"), 0);
    const long n_told = contents(OUT_FILE, (u8 *)told, sizeof(told) - 1);
    ASSERT(n_told > 0);
    told[n_told] = '\0';
    /* the game did happen, ticks and fire and all, so the comparison means something */
    ASSERT(strstr(told, "\"event\":\"tick\"") != NULL);
    ASSERT(strstr(told, "\"event\":\"ship.") != NULL);
    /* a ship's number names it where a mod has other ships */
    ASSERT(strstr(told, "\"species\":5") != NULL);
    /* of a mod, its systems are told by number, and none by the name in its data */
    remove(OUT_FILE);           /* the sink adds to what is there */
    ASSERT_EQ_INT(in_a_process("modded", "ticks_modded.bin"), 0);
    const long n_mod = contents(OUT_FILE, (u8 *)modded, sizeof(modded) - 1);
    ASSERT(n_mod > 0);
    modded[n_mod] = '\0';
    ASSERT(strstr(modded, "\"system0\":") != NULL);
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    for (int i = 0; i < g_registry.ship_count; i++)
        for (int k = 0; k < g_registry.ships[i].subsystem_count; k++) {
            char key[80];
            if (!g_registry.ships[i].subsystems[k].name[0]) continue;
            snprintf(key, sizeof(key), "\"%s\":", g_registry.ships[i].subsystems[k].name);
            ASSERT(strstr(modded, key) == NULL);
        }

    /* --record: nothing else in the game, and what both guests sent is written down */
    static char rec[1024 * 1024];
    remove(REC_FILE);
    ASSERT_EQ_INT(in_a_process("record", "ticks_record.bin"), 0);
    const long n_rec = contents(REC_FILE, (u8 *)rec, sizeof(rec) - 1);
    ASSERT(n_rec > 0);
    rec[n_rec] = '\0';
    ASSERT(rec[n_rec - 1] == '\n');                                  /* whole to the end */
    ASSERT(strstr(rec, "\tC>S\t0\t") != NULL);
    ASSERT(strstr(rec, "\tC>S\t1\t") != NULL);

    const long n_off = contents("ticks_off.bin", off, OUT_BYTES);
    const long n_on = contents("ticks_on.bin", on, OUT_BYTES);
    const long n_again = contents("ticks_again.bin", again, OUT_BYTES);
    static u8 recorded[sizeof(off)];
    const long n_recorded = contents("ticks_record.bin", recorded, OUT_BYTES);
    remove(OUT_FILE);
    remove("ticks_modded.bin");
    remove("ticks_off.bin");
    remove("ticks_on.bin");
    remove("ticks_again.bin");
    remove("ticks_record.bin");
    remove(REC_FILE);
    ASSERT(n_off > 20000);
    printf("    off against off\n");
    const bool itself = same_bytes(off, n_off, again, n_again);
    printf("    off against on\n");
    const bool told_or_not = same_bytes(off, n_off, on, n_on);
    printf("    off against recording\n");
    const bool kept_or_not = same_bytes(off, n_off, recorded, n_recorded);
    ASSERT(itself);
    ASSERT(told_or_not);
    ASSERT(kept_or_not);
}

int main(int argc, char **argv)
{
    if (argc == 3) return run_session(argv[1], argv[2]);
    g_self = argv[0];
    printf("Running %s\n", __FILE__);
    RUN(the_game_sends_the_same_with_telemetry_on);
    printf("%d/%d tests passed\n", test_pass, test_pass + test_fail);
    /* a filter that chose nothing has tested nothing */
    return test_fail || !(test_pass + test_fail) ? 1 : 0;
}
