#include "test_util.h"
#include "fixtures/module_path.h"
#include "openbc/module_loader.h"
#include "openbc/event_bus.h"
#include "openbc/config.h"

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

bool bc_queue_reliable(int peer_slot, const u8 *payload, int payload_len)
{
    (void)peer_slot; (void)payload; (void)payload_len;
    return true;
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

    ASSERT_EQ_INT(OBC_API_VERSION, api.api_version);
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

TEST(loader_binds_lua_before_native_and_rolls_back)
{
    static obc_server_cfg_t cfg;
    static obc_module_loader_t loader;
    obc_config_defaults(&cfg);
    cfg.module_count = 2;
    snprintf(cfg.modules[0].name, sizeof(cfg.modules[0].name), "native");
    snprintf(cfg.modules[0].dll, sizeof(cfg.modules[0].dll), "build/tests/binding" MODULE_EXT);
    snprintf(cfg.modules[1].name, sizeof(cfg.modules[1].name), "filter");
    snprintf(cfg.modules[1].lua, sizeof(cfg.modules[1].lua), "tests/fixtures/wave2.lua");
    snprintf(cfg.mode_file, sizeof(cfg.mode_file), "tests/fixtures/binding-mode.toml");
    snprintf(cfg.mission_file, sizeof(cfg.mission_file), "%s", cfg.mode_file);
    obc_event_bus_init();
    ASSERT_EQ_INT(-1, obc_module_loader_init(&loader, &cfg));
    ASSERT_EQ_INT(0, loader.binding_count);
    ASSERT(!obc_event_fire(NULL, "chat", 1, NULL).cancelled);

    snprintf(cfg.mission_file, sizeof(cfg.mission_file), "tests/fixtures/binding-mission.toml");
    ASSERT_EQ_INT(0, obc_module_loader_init(&loader, &cfg));
    obc_event_result_t r = obc_event_fire(&loader.api, "chat", 1, NULL);
    ASSERT(r.cancelled && r.suppress_relay);
    r = obc_event_fire(&loader.api, "chat", 2, NULL);
    ASSERT(!r.cancelled && !r.suppress_relay);
    obc_module_loader_shutdown(&loader);
    r = obc_event_fire(NULL, "chat", 1, NULL);
    ASSERT(!r.cancelled && !r.suppress_relay);
    obc_event_bus_shutdown();
}

TEST(loader_missing_lua_fails)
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
    ASSERT_EQ_INT(-1, ret);
    ASSERT_EQ_INT(0, loader.count);
    ASSERT(obc_module_api_current() == NULL);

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
    RUN(loader_binds_lua_before_native_and_rolls_back);
    RUN(loader_missing_lua_fails);
    RUN(loader_invalid_path_fails);
    RUN(loader_missing_dll_fails);
    RUN(loader_shutdown_empty_safe);
    RUN(loader_empty_dll_and_lua_fails);

    /* Event bus interaction */
    RUN(loader_event_bus_fires_after_init);
    RUN(loader_shutdown_clears_cleanly);

    printf("%d/%d tests passed\n", test_pass, test_count);
    return test_fail > 0 ? 1 : 0;
}
