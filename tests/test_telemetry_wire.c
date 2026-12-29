#include "test_util.h"
#include "openbc/server_handshake.h"
#include "openbc/cipher.h"
#include "openbc/client_transport.h"
#include "openbc/game_builders.h"
#include "openbc/log.h"
#include "openbc/net.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/telemetry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#  include <windows.h>
#  include <tlhelp32.h>
#else
#  include <arpa/inet.h>
#  include <unistd.h>
#  define Sleep(ms) usleep((ms) * 1000)
#endif

/*
 * Telemetry off and on: the same session against the server's own code must put the same
 * packets on the wire, and off must start no thread and write no file. The session is the
 * message path (join, spawn, chat, fire, explosion, leave); the main loop's ticks are not
 * in it.
 */

#define WIRE_PORT 29991
#define OUT_FILE  "telemetry_wire_test.jsonl"

typedef struct {
    bc_socket_t sock;
    u8 dir;
} guest_t;

/* Everything both guests were sent, in order: [guest][length:2][bytes] */
typedef struct {
    u8  data[256 * 1024];
    int len, packets;
} heard_t;

static int threads(void)
{
#ifdef _WIN32
    int n = 0;
    THREADENTRY32 e;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    e.dwSize = sizeof(e);
    for (BOOL more = Thread32First(snap, &e); more; more = Thread32Next(snap, &e))
        if (e.th32OwnerProcessID == GetCurrentProcessId()) n++;
    CloseHandle(snap);
    return n;
#elif defined(__linux__)
    int n = 0;
    char line[128];
    FILE *f = fopen("/proc/self/status", "r");
    while (f && fgets(line, sizeof(line), f))
        if (sscanf(line, "Threads: %d", &n) == 1) break;
    if (f) fclose(f);
    return n;
#else
    return 0;       /* not counted here; the two other systems do */
#endif
}

static void settle(guest_t *g, heard_t *heard)
{
    u8 buf[2048];
    bc_addr_t from;
    int len;
    Sleep(5);
    while ((len = bc_socket_recv(&g_socket, &from, buf, sizeof(buf))) > 0)
        bc_handle_packet(&from, buf, len);
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state != PEER_EMPTY) bc_flush_peer(i);
    Sleep(5);
    for (int who = 0; who < 2; who++) {
        while ((len = bc_socket_recv(&g[who].sock, &from, buf, sizeof(buf))) > 0) {
            alby_cipher_decrypt(buf, (size_t)len);
            if (heard->len + len + 3 > (int)sizeof(heard->data)) return;
            heard->data[heard->len++] = (u8)who;
            heard->data[heard->len++] = (u8)len;
            heard->data[heard->len++] = (u8)(len >> 8);
            memcpy(heard->data + heard->len, buf, (size_t)len);
            heard->len += len;
            heard->packets++;
        }
    }
}

static void say(const guest_t *g, const u8 *msgs, int len, int count)
{
    const bc_addr_t server = { htonl(0x7F000001), htons(WIRE_PORT) };
    u8 pkt[BC_MAX_PACKET_SIZE];
    pkt[0] = g->dir;
    pkt[1] = (u8)count;
    memcpy(pkt + 2, msgs, (size_t)len);
    alby_cipher_encrypt(pkt, (size_t)len + 2);
    bc_socket_send((bc_socket_t *)&g->sock, &server, pkt, len + 2);
}

/* One reliable game message from a guest. */
static void tell(const guest_t *g, u16 seq, const u8 *payload, int len)
{
    /* [0x32][length of the whole message][reliable][number, 0][payload] */
    u8 msg[256] = { 0x32, 0, 0x80, (u8)seq, 0 };
    if (len <= 0 || len > 250) return;
    msg[1] = (u8)(len + 5);
    memcpy(msg + 5, payload, (size_t)len);
    say(g, msg, len + 5, 1);
}

static bool session(heard_t *heard)
{
    static const u8 connect[] = { 0x03, 15, 0xC0, 0, 0, 127, 0, 0, 1, 1, 1, 1, 1, 0, 0 };
    guest_t g[2];
    u8 buf[1200];
    memset(heard, 0, sizeof(*heard));
    srand(1);
    if (!bc_net_init() || !bc_socket_open(&g_socket, WIRE_PORT)) return false;
    bc_peers_init(&g_peers);
    g_peers.peers[0].state = PEER_LOBBY;
    g_peers.count = 1;
    g_info.maxplayers = 4;
    g_accept_new_players = true;
    g_no_checksum = true;
    g_game_time = 10.0f;
    g_system_index = 3;
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    for (int i = 0; i < 2; i++) {
        u8 ask[sizeof(connect)];
        memcpy(ask, connect, sizeof(ask));
        ask[9] = (u8)(i + 1);
        g[i].dir = BC_DIR_INIT;
        if (!bc_socket_open(&g[i].sock, (u16)(WIRE_PORT + 1 + i))) return false;
        say(&g[i], ask, (int)sizeof(ask), 1);
        settle(g, heard);
        g[i].dir = (u8)(i + 2);
    }
    for (int i = 1; i <= 2; i++) g_peers.peers[i].state = PEER_IN_GAME;

    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    static bc_ship_state_t ship[2];
    for (int i = 0; i < 2; i++) {
        /* as a client announces its ship: the owner is the seat as the wire counts them */
        bc_player_id_take(&g_player_ids, i + 1, 0);    /* done at the checksums' end */
        bc_ship_init(&ship[i], cls, idx, bc_make_ship_id(i), (u8)i,
                     (u8)bc_player_id_of(&g_player_ids, i + 1));
        bc_ship_assign_subsystem_ids(&ship[i], cls);
        bc_ship_place(&ship[i], 20.0f * (f32)i, 0.0f, 0.0f);
        int n = bc_ship_build_create(&ship[i], cls, NULL, true, "Guest",
                                     g_system_table[g_system_index].key,
                                     buf, (int)sizeof(buf));
        if (n <= 0) return false;
        tell(&g[i], 0, buf, n);
        settle(g, heard);
    }
    int n = bc_build_chat(buf, (int)sizeof(buf), (u8)bc_player_id_of(&g_player_ids, 1),
                          false, "hello");
    tell(&g[0], 1, buf, n);
    settle(g, heard);
    i32 tube = 0;
    for (int k = 0; k < cls->subsystem_count && !tube; k++)
        if (!strcmp(cls->subsystems[k].type, "torpedo_tube")) tube = ship[0].subsys_obj_id[k];
    n = bc_build_torpedo_fire(buf, (int)sizeof(buf), tube,
                              (u8)bc_player_id_of(&g_player_ids, 1), 1.0f, 0.0f, 0.0f, true,
                              ship[1].object_id, (bc_hull_point_t){ 1, 0, 0, 20 });
    if (n > 0) tell(&g[0], 2, buf, n);
    settle(g, heard);
    /* an explosion is the host's to say: a player's is dropped, the same off and on */
    n = bc_build_explosion(buf, (int)sizeof(buf), ship[1].object_id, 1.0f, 0.0f, 0.0f,
                           100.0f, 5.0f);
    if (n > 0) tell(&g[0], 3, buf, n);
    settle(g, heard);
    bc_handle_peer_disconnect(2, false);
    for (int i = 0; i < 3; i++) settle(g, heard);

    for (int i = 1; i < BC_MAX_PLAYERS; i++) bc_peers_remove(&g_peers, i);
    for (int i = 0; i < 2; i++) bc_socket_close(&g[i].sock);
    bc_socket_close(&g_socket);
    bc_net_shutdown();
    return true;
}

/* One session in a process of its own, what it heard written to `out`: the server keeps
 * things from one session to the next. 0 when it ran and, with telemetry, told. */
static int run_session(bool telemetry, const char *out)
{
    static heard_t heard;
    bc_log_init(LOG_QUIET, NULL);
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    if (!g_registry_loaded) return 2;
    const bc_tel_config_t c = { .sink = "file:" OUT_FILE, .run = "wire", .source = "server",
                                .personal = true };
    const int before = threads();
    if (telemetry && !bc_tel_start(&c)) return 3;
    const bool ran = session(&heard);
    if (!telemetry && threads() != before) return 4;
    if (telemetry) bc_tel_stop(3000);
    FILE *f = fopen(out, "wb");
    if (!ran || !f) return 5;
    const bool wrote = fwrite(heard.data, 1, (size_t)heard.len, f) == (size_t)heard.len;
    printf("    %d packets, %d bytes\n", heard.packets, heard.len);
    return fclose(f) == 0 && wrote ? 0 : 6;
}

static const char *g_self;

/* The bytes of a file, -1 if there is none. */
static long contents(const char *path, u8 *into, long size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    const long n = (long)fread(into, 1, (size_t)size, f);
    fclose(f);
    return n;
}

static int in_a_process(const char *way, const char *out)
{
    char command[1024];
#ifdef _WIN32
    snprintf(command, sizeof(command), "\"\"%s\" %s %s\"", g_self, way, out);
#else
    snprintf(command, sizeof(command), "\"%s\" %s %s", g_self, way, out);
#endif
    fflush(stdout);
    return system(command);
}

TEST(off_starts_nothing)
{
    remove(OUT_FILE);
    const int before = threads();
    const bc_tel_config_t none = { .sink = "" };
    ASSERT(!bc_tel_start(&none));
    ASSERT(!bc_tel_on);
    ASSERT_EQ_INT(threads(), before);
}

TEST(the_wire_is_the_same_with_telemetry_on)
{
    static u8 off[sizeof(((heard_t *)0)->data)], on[sizeof(off)], told[2048];
    remove(OUT_FILE);
    ASSERT_EQ_INT(in_a_process("off", "wire_off.bin"), 0);
    ASSERT_EQ_INT((int)contents(OUT_FILE, told, sizeof(told)), -1);    /* off writes nothing */
    ASSERT_EQ_INT(in_a_process("on", "wire_on.bin"), 0);
    /* it did tell, so the comparison means something */
    ASSERT_EQ_INT((int)contents(OUT_FILE, told, sizeof(told)), (int)sizeof(told));

    const long n_off = contents("wire_off.bin", off, sizeof(off));
    const long n_on = contents("wire_on.bin", on, sizeof(on));
    remove(OUT_FILE);
    remove("wire_off.bin");
    remove("wire_on.bin");
    ASSERT(n_off > 500);                    /* the ships were passed on */
    ASSERT_EQ_INT((int)n_on, (int)n_off);
    for (long i = 0; i < n_off; i++) {
        if (off[i] != on[i]) {
            printf("    first difference at byte %ld: off %02X, on %02X\n", i, off[i], on[i]);
            ASSERT(off[i] == on[i]);
        }
    }
}

int main(int argc, char **argv)
{
    if (argc == 3) return run_session(!strcmp(argv[1], "on"), argv[2]);
    g_self = argv[0];
    printf("Running %s\n", __FILE__);
    RUN(off_starts_nothing);
    RUN(the_wire_is_the_same_with_telemetry_on);
    printf("%d/%d tests passed\n", test_pass, test_pass + test_fail);
    return test_fail ? 1 : 0;
}
