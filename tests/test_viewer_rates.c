/* ports: 29988 */
/* How often is a player told of a ship, and is what the player then sees right?
 *
 * As on the original server: ten times a second for one's own ship and for ships within
 * 170 units, then every 0.2 s to 228, every 0.5 s to 343 and once a second beyond. An
 * offset counts from the last whole position that player was sent. The first cases run
 * the records on a made-up clock, the last ones a real server. */

#include "test_util.h"
#include "test_harness.h"
#include "bot/world_view.h"
#include "openbc/game_builders.h"
#include "openbc/movement.h"
#include "openbc/player_ids.h"
#include "openbc/ship_data.h"
#include "openbc/ship_power.h"
#include "openbc/viewer_update.h"
#include <math.h>

#define VR_PORT      29988
#define VR_MANIFEST  "tests/fixtures/manifest.json"
#define VR_GAME_DIR  "tests/fixtures/"
#define VR_CLIENTS   5
#define VR_WATCHERS  3          /* of them, those the distance case uses */
#define VR_TICK      0.033f     /* the server's */
#define VR_GALAXY    3
#define VR_PREY      6
/* An offset's direction has one byte for each axis, so it is off by up to 1 in 127. */
#define VR_OFFSET_ERROR 0.02f

static bc_game_registry_t g_ships;
static rc_world_t g_seen;               /* static: too large for a Win32 stack frame */

static const bc_ship_class_t *ship_class(int species)
{
    if (!g_ships.loaded &&
        !bc_registry_load_dir(&g_ships, "data/vanilla-1.1")) return NULL;
    return bc_registry_get_ship(&g_ships, bc_registry_find_ship_index(&g_ships, species));
}

/* The message that shows the ship to a client. */
static int spawn_message(u8 *msg, int size, int player, int species, f32 x,
                         const char *star_system)
{
    u8 blob[256];
    bc_buffer_t b;
    bc_buf_init(&b, blob, sizeof(blob));
    bool ok = bc_buf_write_i32(&b, 0x8008) && bc_buf_write_i32(&b, bc_make_ship_id(player)) &&
              bc_buf_write_u8(&b, (u8)species) && bc_buf_write_f32(&b, x) &&
              bc_buf_write_f32(&b, 0.0f) && bc_buf_write_f32(&b, 0.0f) &&
              bc_buf_write_f32(&b, 1.0f);
    for (int i = 0; i < 3; i++) ok = ok && bc_buf_write_f32(&b, 0.0f);  /* turn */
    for (int i = 0; i < 3; i++) ok = ok && bc_buf_write_u8(&b, 0);      /* heading */
    ok = ok && bc_buf_write_f32(&b, 0.0f) && bc_buf_write_u8(&b, 1) &&
         bc_buf_write_u8(&b, 'A') && bc_buf_write_u8(&b, (u8)strlen(star_system)) &&
         bc_buf_write_bytes(&b, (const u8 *)star_system, strlen(star_system));
    const bc_ship_class_t *cls = ship_class(species);
    int systems = ok && cls ? bc_ship_build_spawn_health(NULL, cls, blob + b.pos,
                                                         (int)(sizeof(blob) - b.pos)) : -1;
    return systems > 0 ? bc_build_object_create_team(msg, size, (u8)player, (u8)player, blob,
                                            (int)b.pos + systems) : -1;
}

static bool new_ship(bc_ship_state_t *ship, int species, f32 x)
{
    u8 msg[320];
    const bc_ship_class_t *cls = ship_class(species);
    if (!cls) return false;
    bc_ship_init(ship, cls, 0, bc_make_ship_id(0), 1, 0);
    bc_ship_place(ship, x, 0.0f, 0.0f);
    memset(&g_seen, 0, sizeof(g_seen));
    int len = spawn_message(msg, sizeof(msg), 0, species, x, "Multi1");
    if (len > 0) rc_on_message(&g_seen, msg, len);
    return rc_find_ship(&g_seen, ship->object_id) != NULL;
}

/* --- On a made-up clock --- */

static int updates_in_ten_seconds(f32 base, f32 distance)
{
    bc_viewer_record_t rec;
    int n = 0;
    memset(&rec, 0, sizeof(rec));
    f32 interval = bc_viewer_interval(base, distance);
    for (int i = 0; i * VR_TICK < 10.0f; i++)
        if (bc_viewer_due(&rec, 100.0f + (f32)i * VR_TICK, base, interval)) {
            rec.told = true;
            n++;
        }
    return n;
}

TEST(far_ships_come_less_often)
{
    f32 base = bc_viewer_base_interval(3, false);
    ASSERT(abs(updates_in_ten_seconds(base, 80.0f) - 100) <= 1);
    ASSERT(abs(updates_in_ten_seconds(base, 200.0f) - 50) <= 1);
    ASSERT(abs(updates_in_ten_seconds(base, 280.0f) - 20) <= 1);
    ASSERT(abs(updates_in_ten_seconds(base, 400.0f) - 10) <= 1);
}

TEST(the_limits_are_170_228_and_343)
{
    static const struct { f32 distance, interval; } at[] = {
        { 0.0f, 0.1f }, { 169.9f, 0.1f }, { 170.0f, 0.2f }, { 227.9f, 0.2f },
        { 228.0f, 0.5f }, { 342.9f, 0.5f }, { 343.0f, 1.0f }, { 9000.0f, 1.0f },
    };
    for (size_t i = 0; i < sizeof(at) / sizeof(at[0]); i++)
        ASSERT(fabsf(bc_viewer_interval(0.1f, at[i].distance) - at[i].interval) < 1e-5f);
}

TEST(a_modem_in_a_full_game_gets_fewer)
{
    ASSERT(fabsf(bc_viewer_base_interval(4, true) - 0.1f) < 1e-6f);
    ASSERT(fabsf(bc_viewer_base_interval(5, true) - 0.125f) < 1e-6f);
    ASSERT(fabsf(bc_viewer_base_interval(5, false) - 0.1f) < 1e-6f);
    ASSERT(abs(updates_in_ten_seconds(0.125f, 80.0f) - 80) <= 1);
}

TEST(a_late_viewer_tick_keeps_the_base_phase)
{
    bc_viewer_record_t rec = {0};
    const f32 base = bc_viewer_base_interval(5, true);
    const f32 interval = bc_viewer_interval(base, 300.0f);

    ASSERT(bc_viewer_due(&rec, 10.0f, base, interval));
    rec.told = true;

    /* Miss 10.625 and 11.250. Send once on return, with no backlog. */
    ASSERT(bc_viewer_due(&rec, 11.46875f, base, interval));
    ASSERT(!bc_viewer_due(&rec, 11.46875f, base, interval));

    /* The last 125 ms boundary was 11.375. Five steps later is 12.0. */
    ASSERT(!bc_viewer_due(&rec, 11.96875f, base, interval));
    ASSERT(bc_viewer_due(&rec, 12.0f, base, interval));
    ASSERT(!bc_viewer_due(&rec, 12.59375f, base, interval));
    ASSERT(bc_viewer_due(&rec, 12.625f, base, interval));
}

/* The ship flies out from 80 units to 400 and back, past every limit both ways. lose:
 * every so many-th update is lost, 0 for none. Returns the longest time, in seconds,
 * the ship was drawn in a wrong place after an update; -1 if it went wrong otherwise. */
static f32 fly_out_and_back(int lose, int *whole, int *offsets)
{
    bc_viewer_record_t rec;
    static bc_ship_state_t ship;
    const f32 speed = 20.0f;
    f32 worst = 0.0f, last_right = 100.0f;
    int n = 0;

    *whole = *offsets = 0;
    memset(&rec, 0, sizeof(rec));
    if (!new_ship(&ship, VR_PREY, 80.0f)) return -1.0f;
    ship.speed = speed;
    for (int i = 0; i * VR_TICK < 32.0f; i++) {
        f32 t = (f32)i * VR_TICK, now = 100.0f + t;
        ship.pos.x = t < 16.0f ? 80.0f + speed * t : 400.0f - speed * (t - 16.0f);
        if (!bc_viewer_due(&rec, now, 0.1f, bc_viewer_interval(0.1f, ship.pos.x))) continue;

        u8 msg[256];
        int len = bc_viewer_build_update(&rec, &ship, ship_class(VR_PREY), false, now,
                                         msg, sizeof(msg));
        if (len < 10) return -1.0f;
        if (lose > 0 && ++n % lose == 0) continue;
        *whole += msg[9] & 1;
        *offsets += (msg[9] >> 1) & 1;
        rc_on_message(&g_seen, msg, len);
        const rc_ship_t *seen = rc_find_ship(&g_seen, ship.object_id);
        f32 off = fabsf(seen->pos[0] - ship.pos.x);
        if (off <= 0.05f + VR_OFFSET_ERROR * fabsf(ship.pos.x - rec.base.x)) last_right = now;
        else if (now - last_right > worst) worst = now - last_right;
    }
    return g_seen.malformed ? -1.0f : worst;
}

TEST(positions_stay_right_across_the_limits)
{
    int whole, offsets;
    f32 wrong = fly_out_and_back(0, &whole, &offsets);
    ASSERT(wrong == 0.0f);
    ASSERT(whole >= 20 && offsets > 80);
}

/* With losses, an offset may need a whole position the client never got: the original
 * sends it all the same. The next whole one puts it right. That is up to 1.5 s away, and
 * far out, where every other update is whole, two of them, or four if one more is lost. */
TEST(lost_updates_are_made_good)
{
    int whole, offsets;
    for (int lose = 2; lose <= 13; lose++) {
        f32 wrong = fly_out_and_back(lose, &whole, &offsets);
        if (wrong < 0.0f || wrong > 4.1f) printf("\n    every %dth lost: %.2f s\n    ", lose, wrong);
        ASSERT(wrong >= 0.0f && wrong <= 4.1f);
    }
}

/* A player who is told rarely still sees every system in turn, however many turns
 * somebody nearer has had in between. */
TEST(each_viewer_has_its_own_turn)
{
    static bc_ship_state_t ship;
    bc_viewer_record_t close, remote;
    const bc_ship_class_t *cls;
    u8 msg[256];

    ASSERT(new_ship(&ship, VR_GALAXY, 10.0f));
    cls = ship_class(VR_GALAXY);
    memset(&close, 0, sizeof(close));
    memset(&remote, 0, sizeof(remote));
    for (int i = 0; i * VR_TICK < 8.0f; i++) {
        f32 now = 100.0f + (f32)i * VR_TICK;
        if (bc_viewer_due(&close, now, 0.1f, 0.1f))
            ASSERT(bc_viewer_build_update(&close, &ship, cls, false, now, msg, sizeof(msg)) > 0);
        if (bc_viewer_due(&remote, now, 0.1f, 1.0f)) {
            int turn = remote.next_system;
            int len = bc_viewer_build_update(&remote, &ship, cls, false, now, msg, sizeof(msg));
            ASSERT(len > 0);
            rc_on_message(&g_seen, msg, len);
            ASSERT(rc_find_ship(&g_seen, ship.object_id)->entry_seen[turn]);
        }
    }
    for (int e = 0; e < cls->ser_list.count; e++)
        ASSERT(rc_find_ship(&g_seen, ship.object_id)->entry_seen[e]);
    ASSERT(g_seen.malformed == 0);
}

/* The owner is told of every system within a second, and of nothing else. */
TEST(own_damage_shows_within_a_second)
{
    static const int all_species[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    for (size_t k = 0; k < sizeof(all_species) / sizeof(all_species[0]); k++) {
        static bc_ship_state_t ship;
        bc_viewer_record_t rec;
        const bc_ship_class_t *cls = ship_class(all_species[k]);
        if (!cls) continue;
        ASSERT(new_ship(&ship, all_species[k], 0.0f));
        memset(&rec, 0, sizeof(rec));
        rec.next_system = (u8)(1 % cls->ser_list.count);        /* the hull just had its turn */
        for (int i = 0; i < cls->ser_list.count; i++) {
            const bc_ss_entry_t *e = &cls->ser_list.entries[i];
            ship.subsystem_hp[e->hp_index] = 0.5f * e->max_condition;
        }
        for (int i = 0; i * VR_TICK < 1.0f; i++) {
            u8 msg[256];
            f32 now = 100.0f + (f32)i * VR_TICK;
            if (!bc_viewer_due(&rec, now, 0.1f, 0.1f)) continue;
            int len = bc_viewer_build_update(&rec, &ship, cls, true, now, msg, sizeof(msg));
            ASSERT(len > 10 && msg[9] == 0x20);
            rc_on_message(&g_seen, msg, len);
        }
        ASSERT(g_seen.malformed == 0);
        for (int i = 0; i < cls->ser_list.count; i++)
            ASSERT(rc_find_ship(&g_seen, ship.object_id)->entry_cond[i][0] == 127);
    }
}

TEST(cloak_is_told_again_each_second)
{
    static bc_ship_state_t ship;
    bc_viewer_record_t rec;
    const rc_ship_t *seen;
    u8 msg[256];
    int told = 0;
    ASSERT(new_ship(&ship, VR_PREY, 0.0f));
    seen = rc_find_ship(&g_seen, ship.object_id);
    memset(&rec, 0, sizeof(rec));
    for (int i = 0; i * VR_TICK < 5.0f; i++) {
        f32 now = 100.0f + (f32)i * VR_TICK;
        if (i == 50) ship.cloak_requested = true;
        if (!bc_viewer_due(&rec, now, 0.1f, 0.1f)) continue;
        int len = bc_viewer_build_update(&rec, &ship, ship_class(VR_PREY), false, now, msg,
                                         sizeof(msg));
        ASSERT(len > 0);
        told += (msg[9] & 0x40) != 0;
        rc_on_message(&g_seen, msg, len);
        ASSERT(seen->cloak_bit == (ship.cloak_requested ? 1 : 0));
    }
    ASSERT(told >= 5 && told <= 7);
    ASSERT(g_seen.malformed == 0);
}

/* As in the original a burning ship has no engines, but keeps its way. */
TEST(a_burning_ship_drifts_on)
{
    static bc_ship_state_t ship;
    const bc_ship_class_t *cls;
    ASSERT(new_ship(&ship, VR_GALAXY, 0.0f));
    cls = ship_class(VR_GALAXY);
    ship.vel = (bc_vec3_t){ 0.0f, 4.0f, 0.0f };
    ship.told.speed = 4.0f;
    bc_ship_start_dying(&ship, cls, 5.0f);
    ship.alive = false;
    for (int i = 0; i < 60; i++) bc_ship_follow_tick(&ship, cls, 1.0f, 0.05f);
    ASSERT(fabsf(ship.pos.y - 12.0f) < 0.5f);
    ASSERT(fabsf(ship.speed - 4.0f) < 0.01f);
    ship.dying_time = 0.0f;
    bc_ship_follow_tick(&ship, cls, 1.0f, 0.05f);
    ASSERT(fabsf(ship.pos.y - 12.0f) < 0.5f);
}

/* --- On a real server --- */

static struct {
    bool             net_up, srv_up, up[VR_CLIENTS];
    bc_test_server_t srv;
    bc_test_client_t c[VR_CLIENTS];
    rc_world_t       w[VR_CLIENTS];
    int              updates[VR_CLIENTS][VR_CLIENTS];   /* [viewer][ship] */
    int              health[VR_CLIENTS][VR_CLIENTS];    /* of those, with health */
} g_lab;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failed = true; \
        goto cleanup; \
    } \
} while (0)

/* A server makes a ship once, so each new one of a player takes a new number, as a
 * game's does. */
static int g_lives[VR_CLIENTS];

static i32 ship_of(int i)
{
    return bc_make_ship_id(i) + (g_lives[i] > 0 ? g_lives[i] - 1 : 0) * 64;
}

static void on_message(void *ctx, const u8 *msg, int len)
{
    int viewer = (int)((rc_world_t *)ctx - g_lab.w);
    for (int s = 0; len > 9 && msg[0] == 0x1C && s < VR_CLIENTS; s++) {
        i32 id = ship_of(s);
        if (memcmp(msg + 1, &id, 4) != 0) continue;
        g_lab.updates[viewer][s]++;
        g_lab.health[viewer][s] += msg[9] & 0x20 ? 1 : 0;
    }
    rc_on_message(ctx, msg, len);
}

static void pump(int ms)
{
    u32 start = bc_ms_now();
    do {
        for (int i = 0; i < VR_CLIENTS; i++) {
            int len = 0;
            if (g_lab.up[i]) (void)test_client_recv_msg(&g_lab.c[i], &len, 2);
        }
    } while ((int)(bc_ms_now() - start) < ms);
}

static bool spawn(int i, int species, f32 x, const char *star_system)
{
    u8 msg[128];
    int len = spawn_message(msg, sizeof(msg), i, species, x, star_system);
    g_lives[i]++;
    if (len > 10) {
        const i32 id = ship_of(i);
        for (int n = 0; n < 4; n++) msg[7 + n] = (u8)((u32)id >> (8 * n));
    }
    return len > 0 && test_client_send_reliable(&g_lab.c[i], msg, len);
}

/* Ten seconds of updates, as the server could send them: a busy build machine stands
 * still for part of them, and what the server missed it does not send afterwards. Only
 * its own log excuses that, by the ticks it says came late; ticks under 100 ms apart
 * miss no tenth of a second. */
#define VR_WINDOW_MS    10000
#define VR_STOOD_MOST   (VR_WINDOW_MS / 2)  /* more, and nothing has been measured */
#define VR_RECORD_MS    500                 /* the server writes of a late tick after it */
#define VR_TRIES        3

static struct {
    int  stood_ms;
    int  updates[VR_CLIENTS][VR_CLIENTS], health[VR_CLIENTS][VR_CLIENTS];
} g_window;

static long log_length(const char *path)
{
    FILE *f = fopen(path, "rb");
    long size = 0;
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    fclose(f);
    return size;
}

/* A line's time on the server's clock, ms since its log began; -1 if it has none. */
static long stamp_ms(const char *line)
{
    unsigned h, m, s, ms;
    if (sscanf(line, "[%u:%u:%u.%u]", &h, &m, &s, &ms) != 4) return -1;
    return (long)(((h * 60u + m) * 60u + s) * 1000u + ms);
}

/* How far this program's clock is ahead of the server's: now, less the last time in its
 * log. Lines are written a little after their time, so the least seen is the nearest. */
static long clock_ahead(const char *path)
{
    char line[512];
    long last = -1;
    FILE *f = fopen(path, "rb");
    if (!f) return 0x7FFFFFFF;
    if (fseek(f, -65536L, SEEK_END) != 0) fseek(f, 0, SEEK_SET);
    while (fgets(line, sizeof(line), f))
        if (stamp_ms(line) >= 0) last = stamp_ms(line);
    fclose(f);
    return last < 0 ? 0x7FFFFFFF : (long)bc_ms_now() - last;
}

/* How long the server says it stood still between two times of its clock: of each late
 * tick, the part that lies between them. Read from after: the file holds earlier servers'
 * lines too, whose clocks began at nothing as well. */
static int stood_still_ms(const char *path, long after, long from, long to)
{
    char line[512];
    int stood = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (after > 0) fseek(f, after, SEEK_SET);
    while (fgets(line, sizeof(line), f)) {
        const char *said = strstr(line, "Late tick: ");
        long at = stamp_ms(line);
        unsigned ms = 0, ago = 0;
        if (!said || at < 0 ||
            sscanf(said, "Late tick: %u ms after the one before, begun %u ms ago", &ms, &ago) < 1)
            continue;
        at -= (long)ago;    /* the line is written when the tick's work is done */
        const long began = at - (long)ms > from ? at - (long)ms : from;
        const long within = (at < to ? at : to) - began - (long)(VR_TICK * 1000.0f);
        if (within > 0) stood += (int)within;
    }
    fclose(f);
    return stood;
}

/* Counts ten seconds into g_window, and again if the server stood still for too much
 * of them to say anything: a burst on a build machine passes. False if none of the
 * tries says anything. */
static bool count_ten_seconds(void)
{
    char log[64];
    snprintf(log, sizeof(log), "server_test_%u%s.log", (unsigned)VR_PORT, test_part_tag());
    for (int try = 0; try < VR_TRIES; try++) {
        long ahead = clock_ahead(log), seen;
        memset(g_lab.updates, 0, sizeof(g_lab.updates));
        memset(g_lab.health, 0, sizeof(g_lab.health));
        const long after = log_length(log);
        const long from = (long)bc_ms_now();
        pump(VR_WINDOW_MS);
        const long to = (long)bc_ms_now();
        memcpy(g_window.updates, g_lab.updates, sizeof(g_window.updates));
        memcpy(g_window.health, g_lab.health, sizeof(g_window.health));
        if ((seen = clock_ahead(log)) < ahead) ahead = seen;
        pump(VR_RECORD_MS);             /* a late tick at the end is written after it */
        if ((seen = clock_ahead(log)) < ahead) ahead = seen;
        g_window.stood_ms = stood_still_ms(log, after, from - ahead, to - ahead);
        if (g_window.stood_ms <= VR_STOOD_MOST) return true;
        printf("\n    the server stood still %d ms of %d\n    ", g_window.stood_ms,
               VR_WINDOW_MS);
    }
    return false;
}

static bool about(int count, int want)
{
    int slack = want / 10 + 2;
    int ran = VR_WINDOW_MS - (g_window.stood_ms < VR_WINDOW_MS ? g_window.stood_ms
                                                              : VR_WINDOW_MS);
    int fewest = want * ran / VR_WINDOW_MS - slack;
    bool ok = count >= fewest && count <= want + slack;
    if (!ok)
        printf("\n    %d updates, want %d to %d (the server stood still %d ms)\n    ",
               count, fewest, want + slack, g_window.stood_ms);
    return ok;
}

/* What excuses a count is only the standing still that lies inside it. */
TEST(only_the_stalls_inside_the_count_are_excused)
{
    static const char log[] = "vr_late_ticks_test.log";
    FILE *f = fopen(log, "wb");
    ASSERT(f != NULL);
    fputs("[00:00:01.000] [DEBUG] [tick] Late tick: 533 ms after the one before\n"  /* before */
          "[00:00:02.200] [DEBUG] [tick] Late tick: 433 ms after the one before\n"  /* 200 in */
          "[00:00:06.000] [DEBUG] [tick] Late tick: 1033 ms after the one before, begun 900 ms ago\n" /* all in */
          "[01:00:00.000] [INFO ] [tick] Long tick: 900000 us\n"
          "[00:00:12.100] [DEBUG] [tick] Late tick: 333 ms after the one before\n"  /* 233 in */
          "[00:00:12.600] [DEBUG] [tick] Late tick: 433 ms after the one before\n" /* after */
          "[00:00:12.600] [DEBUG] [tick] Late tick: 1033 ms after the one before, begun 900 ms ago\n", /* all in, told late */
          f);
    fclose(f);
    const int stood = stood_still_ms(log, 0, 2000, 12000);
    remove(log);
    ASSERT_EQ_INT(stood, (200 - 33) + 1000 + (233 - 33) + 1000);
}

TEST(a_server_keeps_these_rates)
{
    static const char *const names[VR_WATCHERS] = { "Ann", "Bob", "Cat" };
    static const f32 away[2][2] = { { 80.0f, 200.0f }, { 280.0f, 400.0f } };
    static const int want[2][2] = { { 100, 50 }, { 20, 10 } };
    bool failed = false;

    memset(&g_lab, 0, sizeof(g_lab));
    CHECK(g_lab.net_up = bc_net_init());
    CHECK(g_lab.srv_up = test_server_start(&g_lab.srv, VR_PORT, VR_MANIFEST));
    for (int i = 0; i < VR_WATCHERS; i++)
        CHECK(g_lab.up[i] = test_client_connect_observed(
            &g_lab.c[i], VR_PORT, names[i], (u8)i, VR_GAME_DIR, on_message, &g_lab.w[i]));

    /* Who has no ship yet is told nothing of the others. */
    CHECK(spawn(1, VR_GALAXY, away[0][0], "Multi1") && spawn(2, VR_GALAXY, away[0][1], "Multi1"));
    pump(1500);
    CHECK(rc_ship_count(&g_lab.w[0]) == 2);
    CHECK(g_lab.updates[0][1] == 0 && g_lab.updates[0][2] == 0);
    CHECK(g_lab.updates[1][2] > 0 && g_lab.updates[2][1] > 0);

    CHECK(spawn(0, VR_GALAXY, 0.0f, "Multi1"));
    for (int round = 0; round < 2; round++) {
        for (int s = 1; round > 0 && s < 3; s++)
            CHECK(spawn(s, VR_GALAXY, away[round][s - 1], "Multi1"));
        pump(500);
        CHECK(count_ten_seconds());
        CHECK(about(g_window.updates[0][0], 100));
        CHECK(about(g_window.updates[0][1], want[round][0]));
        CHECK(about(g_window.updates[0][2], want[round][1]));
        /* As the original's host: health has no pace of its own, another's ship
         * brings it with every update, near or far. */
        CHECK(memcmp(g_window.health, g_window.updates, sizeof(g_window.health)) == 0);
        /* Bob and Cat are 120 units apart: each hears of the other at the full rate. */
        CHECK(about(g_window.updates[1][2], 100) && about(g_window.updates[2][1], 100));
        CHECK(fabsf(rc_find_ship(&g_lab.w[0], ship_of(2))->pos[0] -
                    away[round][1]) < 0.1f);
    }

    /* In another star system nobody hears of the others. */
    CHECK(spawn(2, VR_GALAXY, 10.0f, "Multi2"));
    pump(500);
    memset(g_lab.updates, 0, sizeof(g_lab.updates));
    pump(1500);
    CHECK(g_lab.updates[0][2] == 0 && g_lab.updates[2][0] == 0);
    CHECK(g_lab.updates[2][2] > 0 && g_lab.updates[0][1] > 0);
    for (int i = 0; i < VR_WATCHERS; i++) CHECK(g_lab.w[i].malformed == 0);
cleanup:
    for (int i = 0; i < VR_WATCHERS; i++)
        if (g_lab.up[i]) test_client_disconnect(&g_lab.c[i]);
    if (g_lab.srv_up) test_server_stop(&g_lab.srv);
    if (g_lab.net_up) bc_net_shutdown();
    if (failed) { test_fail++; return; }
}

/* A player whose game says it is on a modem is told less often once more than four
 * play: the server has to pass on what the game said. */
TEST(a_server_tells_a_modem_player_less_often)
{
    static const char *const names[VR_CLIENTS] = { "Ann", "Bob", "Cat", "Dee", "Eve" };
    const int modem = VR_CLIENTS - 1;
    bool failed = false;

    memset(&g_lab, 0, sizeof(g_lab));
    memset(g_lives, 0, sizeof(g_lives));
    CHECK(g_lab.net_up = bc_net_init());
    CHECK(g_lab.srv_up = test_server_start(&g_lab.srv, VR_PORT, VR_MANIFEST));
    for (int i = 0; i < VR_CLIENTS; i++) {
        tc_new_player_bits = i == modem ? 0x21 : 0x20;
        CHECK(g_lab.up[i] = test_client_connect_observed(
            &g_lab.c[i], VR_PORT, names[i], (u8)i, VR_GAME_DIR, on_message, &g_lab.w[i]));
    }
    for (int i = 0; i < VR_CLIENTS; i++)
        CHECK(spawn(i, VR_GALAXY, 20.0f * (f32)i, "Multi1"));
    pump(500);
    CHECK(count_ten_seconds());
    CHECK(about(g_window.updates[0][1], 100));
    CHECK(about(g_window.updates[modem][1], 80));

    /* As the original's host takes it from every "ready", not the first alone. */
    for (int again = 0; again < 2; again++) {
        u8 ready[2] = { BC_OP_NEW_PLAYER_IN_GAME, again ? 0x21 : 0x20 };
        CHECK(test_client_send_reliable(&g_lab.c[modem], ready, 2));
        pump(500);
        CHECK(count_ten_seconds());
        CHECK(about(g_window.updates[0][1], 100));
        CHECK(about(g_window.updates[modem][1], again ? 80 : 100));
    }
cleanup:
    tc_new_player_bits = 0x20;
    for (int i = 0; i < VR_CLIENTS; i++)
        if (g_lab.up[i]) test_client_disconnect(&g_lab.c[i]);
    if (g_lab.srv_up) test_server_stop(&g_lab.srv);
    if (g_lab.net_up) bc_net_shutdown();
    if (failed) { test_fail++; return; }
}

TEST_MAIN_BEGIN()
    RUN(far_ships_come_less_often);
    RUN(the_limits_are_170_228_and_343);
    RUN(a_modem_in_a_full_game_gets_fewer);
    RUN(a_late_viewer_tick_keeps_the_base_phase);
    RUN(positions_stay_right_across_the_limits);
    RUN(lost_updates_are_made_good);
    RUN(each_viewer_has_its_own_turn);
    RUN(own_damage_shows_within_a_second);
    RUN(cloak_is_told_again_each_second);
    RUN(a_burning_ship_drifts_on);
    RUN(only_the_stalls_inside_the_count_are_excused);
    RUN(a_server_keeps_these_rates);
    RUN(a_server_tells_a_modem_player_less_often);
TEST_MAIN_END()
