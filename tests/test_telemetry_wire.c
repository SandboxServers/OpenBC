/* ports: 29991-29992 */
#include "test_util.h"
#include "memory_net.h"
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

#include "wire_guests.h"

#ifndef _WIN32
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
            hear(heard, who, buf, len);
        }
    }
}

static bool session(heard_t *heard)
{
    static const u8 connect[] = { 0x03, 15, 0xC0, 0, 0, 127, 0, 0, 1, 1, 1, 1, 1, 0, 0 };
    guest_t g[2];
    u8 buf[1200];
    memset(heard, 0, sizeof(*heard));
    srand(1);
    if (!bc_net_init() || !bc_socket_open_at(&g_socket, htonl(0x7F000001), WIRE_PORT)) return false;
    bc_peers_init(&g_peers);
    g_peers.peers[0].state = PEER_LOBBY;
    g_peers.count = 1;
    g_info.maxplayers = 4;
    g_accept_new_players = true;
    g_no_checksum = true;
    g_game_time = 10.0f;
    g_system_index = 3;
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    /* both, before anything settles: that reads both */
    for (int i = 0; i < 2; i++)
        if (!bc_socket_open_at(&g[i].sock, htonl(0x7F000001), (u16)(WIRE_PORT + 1 + i))) return false;
    for (int i = 0; i < 2; i++) {
        u8 ask[sizeof(connect)];
        memcpy(ask, connect, sizeof(ask));
        ask[9] = (u8)(i + 1);
        g[i].dir = BC_DIR_INIT;
        say(&g[i], WIRE_PORT, ask, (int)sizeof(ask), 1);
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
        tell(&g[i], WIRE_PORT, 0, buf, n);
        settle(g, heard);
    }
    int n = bc_build_chat(buf, (int)sizeof(buf), (u8)bc_player_id_of(&g_player_ids, 1),
                          false, "hello");
    tell(&g[0], WIRE_PORT, 1, buf, n);
    settle(g, heard);
    i32 tube = 0;
    for (int k = 0; k < cls->subsystem_count && !tube; k++)
        if (!strcmp(cls->subsystems[k].type, "torpedo_tube")) tube = ship[0].subsys_obj_id[k];
    n = bc_build_torpedo_fire(buf, (int)sizeof(buf), tube,
                              (u8)bc_player_id_of(&g_player_ids, 1), 1.0f, 0.0f, 0.0f, true,
                              ship[1].object_id, (bc_hull_point_t){ 1, 0, 0, 20 });
    if (n > 0) tell(&g[0], WIRE_PORT, 2, buf, n);
    settle(g, heard);
    /* an explosion is the host's to say: a player's is dropped, the same off and on */
    n = bc_build_explosion(buf, (int)sizeof(buf), ship[1].object_id, 1.0f, 0.0f, 0.0f,
                           100.0f, 5.0f);
    if (n > 0) tell(&g[0], WIRE_PORT, 3, buf, n);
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
    if (bc_tel_senders() != (telemetry ? 1u : 0u)) return 7;
#ifdef __linux__
    if (telemetry && threads() != before + 1) return 7;
#endif
    const bool ran = session(&heard);
    if (!telemetry && (bc_tel_senders() || threads() != before)) return 4;
    if (telemetry) bc_tel_stop(60000);    /* returns when done; a full machine is slow */
    FILE *f = fopen(out, "wb");
    if (!ran || !f) return 5;
    const bool wrote = fwrite(heard.data, 1, (size_t)heard.len, f) == (size_t)heard.len;
    printf("    %d packets, %d bytes\n", heard.packets, heard.len);
    return fclose(f) == 0 && wrote ? 0 : 6;
}

TEST(off_starts_nothing)
{
    remove(OUT_FILE);
    const int before = threads();
    const bc_tel_config_t none = { .sink = "" };
    ASSERT(!bc_tel_start(&none));
    ASSERT(!bc_tel_on);
    ASSERT_EQ_INT((int)bc_tel_senders(), 0);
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
    ASSERT(same_bytes(off, n_off, on, n_on));
}

int main(int argc, char **argv)
{
    if (argc == 3) return run_session(!strcmp(argv[1], "on"), argv[2]);
    g_self = argv[0];
    printf("Running %s\n", __FILE__);
    RUN(off_starts_nothing);
    RUN(the_wire_is_the_same_with_telemetry_on);
    printf("%d/%d tests passed\n", test_pass, test_pass + test_fail);
    /* a filter that chose nothing has tested nothing */
    return test_fail || !(test_pass + test_fail) ? 1 : 0;
}
