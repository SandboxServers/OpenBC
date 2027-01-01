#include "test_util.h"
#include "openbc/module_loader.h"
#include "openbc/event_bus.h"
#include "openbc/config.h"
#include "openbc/server_state.h"
#include "openbc/server_send.h"
#include "openbc/client_transport.h"
#include "openbc/transport.h"
#include "openbc/cipher.h"
#include "openbc/log.h"

#include <string.h>

/*
 * test_module_loader.c -- unit tests for the module loader (A2 / issue #122).
 *
 * Links with: LIB_OBJ + module_loader.o + server_state.o
 * server_state.o provides all server globals (g_peers, g_registry, etc.).
 * Stub functions are provided for server_send.c symbols that module_loader.c
 * references through its wrapper functions.
 */

/* -------------------------------------------------------------------------
 * Stub server_send functions (not linked; module_loader wrappers reference them)
 * ---------------------------------------------------------------------- */

void bc_queue_reliable(int peer_slot, const u8 *payload, int payload_len)
{
    (void)peer_slot; (void)payload; (void)payload_len;
}

void bc_queue_unreliable(int peer_slot, const u8 *payload, int payload_len)
{
    (void)peer_slot; (void)payload; (void)payload_len;
}

void bc_send_to_all(const u8 *payload, int payload_len, bool reliable)
{
    (void)payload; (void)payload_len; (void)reliable;
}

void bc_relay_to_others(int sender_slot, const u8 *payload, int payload_len,
                        bool reliable)
{
    (void)sender_slot; (void)payload; (void)payload_len; (void)reliable;
}

void bc_flush_peer(int slot)
{
    (void)slot;
}

static int s_connect_boots;

void bc_send_unreliable_direct(const bc_addr_t *to,
                               const u8 *payload, int payload_len)
{
    (void)to;
    (void)payload;
    (void)payload_len;
    s_connect_boots++;
}

/* Exercise the real packet and handshake handlers without opening a socket. */
static u8 s_connect_packet[BC_MAX_PACKET_SIZE];
static int s_connect_len;
static int s_connect_sends;
static u32 s_connect_time;

static int capture_connect_send(bc_socket_t *sock, const bc_addr_t *to,
                                const u8 *data, int len)
{
    (void)sock;
    (void)to;
    if (len <= 0 || len > (int)sizeof(s_connect_packet)) return -1;
    memcpy(s_connect_packet, data, (size_t)len);
    s_connect_len = len;
    s_connect_sends++;
    return len;
}

#define bc_socket_send capture_connect_send
#define bc_ms_now() (s_connect_time)
#include "../src/server/server_handshake.c"
#include "../src/server/server_dispatch.c"
#undef bc_ms_now
#undef bc_socket_send

/* -------------------------------------------------------------------------
 * Section 1: Path validation tests
 * ---------------------------------------------------------------------- */

TEST(path_validate_null_rejected)
{
    ASSERT_EQ_INT(-1, obc_module_path_validate(NULL));
}

TEST(path_validate_empty_rejected)
{
    ASSERT_EQ_INT(-1, obc_module_path_validate(""));
}

TEST(path_validate_traversal_prefix)
{
#ifdef _WIN32
    ASSERT_EQ_INT(-1, obc_module_path_validate("../evil.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(-1, obc_module_path_validate("../evil.dylib"));
#else
    ASSERT_EQ_INT(-1, obc_module_path_validate("../evil.so"));
#endif
}

TEST(path_validate_traversal_backslash)
{
#ifdef _WIN32
    ASSERT_EQ_INT(-1, obc_module_path_validate("..\\evil.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(-1, obc_module_path_validate("..\\evil.dylib"));
#else
    ASSERT_EQ_INT(-1, obc_module_path_validate("..\\evil.so"));
#endif
}

TEST(path_validate_traversal_mid)
{
#ifdef _WIN32
    ASSERT_EQ_INT(-1, obc_module_path_validate("foo/../bar.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(-1, obc_module_path_validate("foo/../bar.dylib"));
#else
    ASSERT_EQ_INT(-1, obc_module_path_validate("foo/../bar.so"));
#endif
}

TEST(path_validate_traversal_end)
{
    /* Just ".." with no extension -- rejected for traversal */
    ASSERT_EQ_INT(-1, obc_module_path_validate("foo/.."));
}

TEST(path_validate_absolute_unix)
{
#ifdef _WIN32
    ASSERT_EQ_INT(-1, obc_module_path_validate("/usr/lib/evil.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(-1, obc_module_path_validate("/usr/lib/evil.dylib"));
#else
    ASSERT_EQ_INT(-1, obc_module_path_validate("/usr/lib/evil.so"));
#endif
}

TEST(path_validate_absolute_win_drive)
{
#ifdef _WIN32
    ASSERT_EQ_INT(-1, obc_module_path_validate("C:\\mods\\evil.dll"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("D:/mods/evil.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(-1, obc_module_path_validate("C:\\mods\\evil.dylib"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("D:/mods/evil.dylib"));
#else
    ASSERT_EQ_INT(-1, obc_module_path_validate("C:\\mods\\evil.so"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("D:/mods/evil.so"));
#endif
}

TEST(path_validate_wrong_extension)
{
#ifdef _WIN32
    /* .so / .dylib wrong on Windows */
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.so"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.dylib"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.exe"));
#elif defined(__APPLE__)
    /* .dll / .so wrong on macOS */
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.dll"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.so"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.exe"));
#else
    /* .dll / .dylib wrong on Linux */
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.dll"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.dylib"));
    ASSERT_EQ_INT(-1, obc_module_path_validate("mymod.exe"));
#endif
}

TEST(path_validate_valid_simple)
{
#ifdef _WIN32
    ASSERT_EQ_INT(0, obc_module_path_validate("mymod.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(0, obc_module_path_validate("mymod.dylib"));
#else
    ASSERT_EQ_INT(0, obc_module_path_validate("mymod.so"));
#endif
}

TEST(path_validate_valid_subdir)
{
#ifdef _WIN32
    ASSERT_EQ_INT(0, obc_module_path_validate("mods/mymod.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(0, obc_module_path_validate("mods/mymod.dylib"));
#else
    ASSERT_EQ_INT(0, obc_module_path_validate("mods/mymod.so"));
#endif
}

TEST(path_validate_dotdot_in_filename_ok)
{
    /* ".." inside a filename is not a traversal */
#ifdef _WIN32
    ASSERT_EQ_INT(0, obc_module_path_validate("my..mod.dll"));
#elif defined(__APPLE__)
    ASSERT_EQ_INT(0, obc_module_path_validate("my..mod.dylib"));
#else
    ASSERT_EQ_INT(0, obc_module_path_validate("my..mod.so"));
#endif
}

/* -------------------------------------------------------------------------
 * Section 2: API table build tests
 * ---------------------------------------------------------------------- */

TEST(api_build_version)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT_EQ_INT(1, api.api_version);
}

TEST(api_build_event_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.event_subscribe   != NULL);
    ASSERT(api.event_unsubscribe != NULL);
    ASSERT(api.event_fire        != NULL);
}

TEST(api_build_config_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.config_string != NULL);
    ASSERT(api.config_int    != NULL);
    ASSERT(api.config_float  != NULL);
    ASSERT(api.config_bool   != NULL);
}

TEST(api_build_log_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.log_info  != NULL);
    ASSERT(api.log_warn  != NULL);
    ASSERT(api.log_debug != NULL);
    ASSERT(api.log_error != NULL);
}

TEST(api_build_peer_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.peer_count       != NULL);
    ASSERT(api.peer_max         != NULL);
    ASSERT(api.peer_slot_active != NULL);
    ASSERT(api.peer_name        != NULL);
    ASSERT(api.peer_team        != NULL);
}

TEST(api_build_ship_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.ship_get         != NULL);
    ASSERT(api.ship_hull        != NULL);
    ASSERT(api.ship_hull_max    != NULL);
    ASSERT(api.ship_alive       != NULL);
    ASSERT(api.ship_species     != NULL);
    ASSERT(api.subsystem_hp     != NULL);
    ASSERT(api.subsystem_hp_max != NULL);
    ASSERT(api.subsystem_count  != NULL);

    ASSERT(api.ship_apply_damage           != NULL);
    ASSERT(api.ship_apply_damage_at        != NULL);
    ASSERT(api.ship_apply_subsystem_damage != NULL);
    ASSERT(api.ship_kill                   != NULL);
    ASSERT(api.ship_respawn                != NULL);
    ASSERT(api.ship_set_position           != NULL);
    ASSERT(api.ship_set_orientation        != NULL);
}

TEST(api_build_score_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.score_add       != NULL);
    ASSERT(api.score_kills     != NULL);
    ASSERT(api.score_deaths    != NULL);
    ASSERT(api.score_points    != NULL);
    ASSERT(api.score_reset_all != NULL);
}

TEST(api_build_messaging_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.send_reliable    != NULL);
    ASSERT(api.send_unreliable  != NULL);
    ASSERT(api.send_to_all      != NULL);
    ASSERT(api.send_to_others   != NULL);
    ASSERT(api.relay_to_others  != NULL);
}

TEST(api_build_game_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.game_time        != NULL);
    ASSERT(api.game_map         != NULL);
    ASSERT(api.game_mode_id     != NULL);
    ASSERT(api.game_in_progress != NULL);
}

TEST(api_build_registry_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.ship_class_by_species != NULL);
    ASSERT(api.ship_class_count      != NULL);
    ASSERT(api.ship_class_by_index   != NULL);
}

TEST(api_build_shield_ptrs_non_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    ASSERT(api.ship_shield_hp     != NULL);
    ASSERT(api.ship_shield_hp_max != NULL);
}

TEST(api_build_timer_ptrs_null)
{
    obc_engine_api_t api;
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    obc_module_api_build(&api, &cfg);

    /* No timer subsystem exists yet */
    ASSERT(api.timer_add    == NULL);
    ASSERT(api.timer_remove == NULL);
}

/* -------------------------------------------------------------------------
 * Section 3: Loader lifecycle tests
 * ---------------------------------------------------------------------- */

TEST(loader_zero_modules_succeeds)
{
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    cfg.module_count = 0;

    obc_event_bus_init();

    obc_module_loader_t loader;
    int ret = obc_module_loader_init(&loader, &cfg);
    ASSERT_EQ_INT(0, ret);
    ASSERT_EQ_INT(0, loader.count);

    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();
}

TEST(loader_lua_only_skipped)
{
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    cfg.module_count = 1;
    snprintf(cfg.modules[0].name, sizeof(cfg.modules[0].name), "luamod");
    cfg.modules[0].dll[0] = '\0';
    snprintf(cfg.modules[0].lua, sizeof(cfg.modules[0].lua), "mymod.lua");

    obc_event_bus_init();

    obc_module_loader_t loader;
    int ret = obc_module_loader_init(&loader, &cfg);
    ASSERT_EQ_INT(0, ret);
    ASSERT_EQ_INT(0, loader.count);

    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();
}

TEST(loader_invalid_path_fails)
{
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    cfg.module_count = 1;
    snprintf(cfg.modules[0].name, sizeof(cfg.modules[0].name), "badmod");
#ifdef _WIN32
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll),
             "../traversal.dll");
#elif defined(__APPLE__)
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll),
             "../traversal.dylib");
#else
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll),
             "../traversal.so");
#endif
    cfg.modules[0].lua[0] = '\0';

    obc_event_bus_init();

    obc_module_loader_t loader;
    int ret = obc_module_loader_init(&loader, &cfg);
    ASSERT_EQ_INT(-1, ret);
    ASSERT_EQ_INT(0, loader.count);

    obc_event_bus_shutdown();
}

TEST(loader_missing_dll_fails)
{
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    cfg.module_count = 1;
    snprintf(cfg.modules[0].name, sizeof(cfg.modules[0].name), "noexist");
#ifdef _WIN32
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll),
             "nonexistent_module.dll");
#elif defined(__APPLE__)
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll),
             "nonexistent_module.dylib");
#else
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll),
             "nonexistent_module.so");
#endif
    cfg.modules[0].lua[0] = '\0';

    obc_event_bus_init();

    obc_module_loader_t loader;
    int ret = obc_module_loader_init(&loader, &cfg);
    ASSERT_EQ_INT(-1, ret);
    ASSERT_EQ_INT(0, loader.count);

    obc_event_bus_shutdown();
}

TEST(loader_shutdown_empty_safe)
{
    /* Shutting down a zero-initialized loader must not crash */
    obc_module_loader_t loader;
    memset(&loader, 0, sizeof(loader));
    obc_module_loader_shutdown(&loader);
    ASSERT_EQ_INT(0, loader.count);
}

TEST(loader_empty_dll_and_lua_fails)
{
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    cfg.module_count = 1;
    snprintf(cfg.modules[0].name, sizeof(cfg.modules[0].name), "emptymod");
    cfg.modules[0].dll[0] = '\0';
    cfg.modules[0].lua[0] = '\0';

    obc_event_bus_init();

    obc_module_loader_t loader;
    int ret = obc_module_loader_init(&loader, &cfg);
    ASSERT_EQ_INT(-1, ret);
    ASSERT_EQ_INT(0, loader.count);

    obc_event_bus_shutdown();
}

/* -------------------------------------------------------------------------
 * Section 4: Event bus interaction tests
 * ---------------------------------------------------------------------- */

static int s_handler_called;

static void test_handler(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api; (void)ctx;
    s_handler_called++;
}

TEST(loader_event_bus_fires_after_init)
{
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    cfg.module_count = 0;

    obc_event_bus_init();

    obc_module_loader_t loader;
    int ret = obc_module_loader_init(&loader, &cfg);
    ASSERT_EQ_INT(0, ret);

    /* Subscribe and fire an event -- must work after loader init */
    s_handler_called = 0;
    int sub = obc_event_subscribe("test_event", test_handler, 100);
    ASSERT_EQ_INT(0, sub);

    obc_event_fire(NULL, "test_event", -1, NULL);
    ASSERT_EQ_INT(1, s_handler_called);

    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();
}

TEST(loader_shutdown_clears_cleanly)
{
    obc_server_cfg_t cfg;
    obc_config_defaults(&cfg);
    cfg.module_count = 0;

    obc_event_bus_init();

    obc_module_loader_t loader;
    int ret = obc_module_loader_init(&loader, &cfg);
    ASSERT_EQ_INT(0, ret);

    s_handler_called = 0;
    obc_event_subscribe("cleanup_test", test_handler, 100);

    obc_module_loader_shutdown(&loader);
    obc_event_bus_shutdown();

    /* No crash -- success */
    ASSERT_EQ_INT(0, s_handler_called);
}

static obc_module_loader_t s_connect_loader;
static const bc_addr_t s_join_addr = { 0x0100007Fu, 12345 };
static int s_connect_events;

static void observe_new_peer(const obc_engine_api_t *api,
                             obc_event_ctx_t *ctx)
{
    const obc_new_peer_connected_t *event = ctx->event_data;
    s_connect_events++;
    ASSERT(api == &s_connect_loader.api);
    ASSERT(strcmp(ctx->event_name, "new_peer_connected") == 0);
    ASSERT_EQ_INT(ctx->sender_slot, 1);
    ASSERT(event != NULL);
    ASSERT_EQ_INT(event->slot, 1);
    ASSERT_EQ_INT(event->wire_slot, 2);
    ASSERT(api->peer_slot_active(1));
    ASSERT_EQ_INT(api->peer_count(), 1);
    ASSERT_EQ_INT(bc_peers_find(&g_peers, &s_join_addr), 1);

    const bc_peer_t *peer = &g_peers.peers[1];
    ASSERT_EQ_INT(peer->state, PEER_CONNECTING);
    ASSERT_EQ(peer->connect_time, s_connect_time);
    ASSERT_EQ(peer->last_recv_time, s_connect_time);
    ASSERT_EQ_INT(g_player_scores[1], 0);
    ASSERT_EQ_INT(peer->reliable_out.count, 0);
    ASSERT_EQ_INT(peer->reliable_seq_out, 0);
    ASSERT_EQ_INT(s_connect_sends, 0);

    /* An accepted connection must still receive its bundled reply. */
    ctx->cancelled = true;
    ctx->suppress_relay = true;
}

static void submit_test_connect(const bc_addr_t *addr)
{
    u8 request[BC_MAX_PACKET_SIZE];
    int len = bc_client_build_connect(request, sizeof(request), addr->ip);
    ASSERT(len > 0);
    alby_cipher_encrypt(request, (size_t)len);
    bc_handle_packet(addr, request, len);
}

TEST(new_peer_connected_before_checksum)
{
    obc_config_defaults(&g_server_cfg);
    g_server_cfg.module_count = 0;
    obc_event_bus_init();
    ASSERT(obc_module_loader_init(&s_connect_loader, &g_server_cfg) == 0);
    ASSERT(s_connect_loader.api.event_subscribe("new_peer_connected",
                                               observe_new_peer, 100) == 0);

    bc_peers_init(&g_peers);
    g_peers.peers[0].state = PEER_LOBBY;
    g_peers.count = 1;
    g_masters.count = 0;
    g_accept_new_players = true;
    g_player_scores[1] = 99;
    s_connect_events = 0;
    s_connect_sends = 0;
    s_connect_boots = 0;
    s_connect_len = 0;
    s_connect_time = 10000;

    /* Neither an empty INIT nor a header-only Connect is a new peer. */
    u8 empty[] = { BC_DIR_INIT, 0 };
    alby_cipher_encrypt(empty, sizeof(empty));
    bc_handle_packet(&s_join_addr, empty, (int)sizeof(empty));
    u8 short_connect[] = { BC_DIR_INIT, 1, BC_TRANSPORT_CONNECT, 2 };
    alby_cipher_encrypt(short_connect, sizeof(short_connect));
    bc_handle_packet(&s_join_addr, short_connect, (int)sizeof(short_connect));
    ASSERT_EQ_INT(g_peers.count, 1);
    ASSERT_EQ_INT(s_connect_events, 0);
    ASSERT_EQ_INT(s_connect_sends, 0);

    g_accept_new_players = false;
    submit_test_connect(&s_join_addr);
    ASSERT_EQ_INT(s_connect_boots, 1);
    ASSERT_EQ_INT(g_peers.count, 1);
    ASSERT_EQ_INT(s_connect_events, 0);

    g_accept_new_players = true;
    submit_test_connect(&s_join_addr);
    ASSERT_EQ_INT(s_connect_events, 1);
    ASSERT_EQ_INT(g_peers.count, 2);
    ASSERT_EQ_INT(g_peers.peers[1].state, PEER_CHECKSUMMING);
    ASSERT_EQ_INT(g_peers.peers[1].checksum_round, 0);
    ASSERT_EQ_INT(g_peers.peers[1].reliable_out.count, 1);
    ASSERT_EQ_INT(s_connect_sends, 1);

    /* The local notification must leave the original two-message bundle intact. */
    bc_packet_t reply;
    alby_cipher_decrypt(s_connect_packet, (size_t)s_connect_len);
    ASSERT(bc_transport_parse(s_connect_packet, s_connect_len, &reply));
    ASSERT_EQ(reply.direction, BC_DIR_SERVER);
    ASSERT_EQ_INT(reply.msg_count, 2);
    ASSERT_EQ(reply.msgs[0].type, BC_TRANSPORT_CONNECT);
    ASSERT_EQ_INT(reply.msgs[0].payload_len, 4);
    ASSERT_EQ(reply.msgs[0].payload[3], 2);
    ASSERT_EQ(reply.msgs[1].type, BC_TRANSPORT_RELIABLE);
    ASSERT((reply.msgs[1].flags & 0x80) != 0);
    ASSERT_EQ(reply.msgs[1].seq, 0);
    ASSERT(reply.msgs[1].payload_len >= 2);
    ASSERT_EQ(reply.msgs[1].payload[0], BC_OP_CHECKSUM_REQ);
    ASSERT_EQ(reply.msgs[1].payload[1], 0);

    /* Transport retries resend the slot response without registering again. */
    submit_test_connect(&s_join_addr);
    ASSERT_EQ_INT(s_connect_sends, 2);
    ASSERT_EQ_INT(s_connect_events, 1);
    ASSERT_EQ_INT(g_peers.peers[1].reliable_out.count, 1);
    bc_handle_connect(&s_join_addr, 10);
    ASSERT_EQ_INT(s_connect_events, 1);

    /* A rapid reconnect is rejected. A later genuine join reuses the slot
     * and must produce a fresh notification. */
    bc_handle_peer_disconnect(1);
    s_connect_sends = 0;
    submit_test_connect(&s_join_addr);
    ASSERT_EQ_INT(g_peers.count, 1);
    ASSERT_EQ_INT(s_connect_events, 1);
    ASSERT_EQ_INT(s_connect_sends, 0);
    s_connect_time += BC_CONNECT_RATE_LIMIT_MS;
    submit_test_connect(&s_join_addr);
    ASSERT_EQ_INT(s_connect_events, 2);
    ASSERT_EQ_INT(s_connect_sends, 1);

    /* A full server must reject the next address without an event. */
    for (int i = 2; i < BC_MAX_PLAYERS; i++) {
        bc_addr_t filler = { 0x0100007Fu, (u16)(13000 + i) };
        ASSERT(bc_peers_add(&g_peers, &filler) == i);
    }
    const bc_addr_t extra = { 0x0200007Fu, 14000 };
    submit_test_connect(&extra);
    ASSERT_EQ_INT(s_connect_boots, 2);
    ASSERT_EQ_INT(s_connect_events, 2);
    ASSERT_EQ_INT(g_peers.count, BC_MAX_PLAYERS);
    ASSERT_EQ_INT(s_connect_sends, 1);

    obc_module_loader_shutdown(&s_connect_loader);
    obc_event_bus_shutdown();
}

/* -------------------------------------------------------------------------
 * Runner
 * ---------------------------------------------------------------------- */

int main(void)
{
    /* Path validation */
    RUN(path_validate_null_rejected);
    RUN(path_validate_empty_rejected);
    RUN(path_validate_traversal_prefix);
    RUN(path_validate_traversal_backslash);
    RUN(path_validate_traversal_mid);
    RUN(path_validate_traversal_end);
    RUN(path_validate_absolute_unix);
    RUN(path_validate_absolute_win_drive);
    RUN(path_validate_wrong_extension);
    RUN(path_validate_valid_simple);
    RUN(path_validate_valid_subdir);
    RUN(path_validate_dotdot_in_filename_ok);

    /* API table build */
    RUN(api_build_version);
    RUN(api_build_event_ptrs_non_null);
    RUN(api_build_config_ptrs_non_null);
    RUN(api_build_log_ptrs_non_null);
    RUN(api_build_peer_ptrs_non_null);
    RUN(api_build_ship_ptrs_non_null);
    RUN(api_build_score_ptrs_non_null);
    RUN(api_build_messaging_ptrs_non_null);
    RUN(api_build_game_ptrs_non_null);
    RUN(api_build_registry_ptrs_non_null);
    RUN(api_build_shield_ptrs_non_null);
    RUN(api_build_timer_ptrs_null);

    /* Loader lifecycle */
    RUN(loader_zero_modules_succeeds);
    RUN(loader_lua_only_skipped);
    RUN(loader_invalid_path_fails);
    RUN(loader_missing_dll_fails);
    RUN(loader_shutdown_empty_safe);
    RUN(loader_empty_dll_and_lua_fails);

    /* Event bus interaction */
    RUN(loader_event_bus_fires_after_init);
    RUN(loader_shutdown_clears_cleanly);
    RUN(new_peer_connected_before_checksum);

    printf("%d/%d tests passed\n", test_pass, test_count);
    return test_fail > 0 ? 1 : 0;
}
