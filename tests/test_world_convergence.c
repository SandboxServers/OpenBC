/* ports: 29970 */
/* Do all clients end up seeing the same game?
 *
 * Each client rebuilds its world from the bytes it receives (world_view.h).
 * The cases then compare those worlds with each other and with what the ship's
 * owner reported. Counting packets is not enough: a server can send plenty of
 * them and still show every player something different. */

#define TEST_CAN_SPLIT
#include "test_util.h"
#include "test_harness.h"
#include "bot/world_view.h"
#include "stock_packets.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/player_ids.h"
#include "openbc/ship_state.h"
#include "ship_systems.h"
#include <math.h>

#define WC_PORT      test_part_port(29970)
#define WC_MANIFEST  "tests/fixtures/manifest.json"
#define WC_GAME_DIR  "tests/fixtures/"
#define WC_CLIENTS   3
#define WC_POS_TOL   0.1f
#define WC_DIR_TOL   0.02f
#define WC_WAIT_MS   3000
/* A bank first hurts after 1.2 s, then takes about 1% off a system each half
 * second, and it can be two seconds until that is told. */
#define WC_PHASER_MS 7000
/* Longest gap between two visits of the same subsystem entry, with margin:
 * at most 16 entries, at least one per 100 ms broadcast. */
#define WC_HEALTH_CYCLE_MS 2000

/* 400 / mass 120 x 900 + 500: takes 3500 of a Galaxy's 15000 hull. */
#define WC_SURVIVABLE_HIT 400.0f
#define WC_HULL_AFTER_HIT 195       /* 11500 of 15000, as a byte */

#define SPECIES_GALAXY       3
#define SPECIES_NEBULA       4
#define SPECIES_BIRD_OF_PREY 6
#define SPECIES_VORCHA       7
#define SPECIES_MARAUDER     9
#define SPECIES_SHUTTLE      15

typedef struct {
    bool             net_up, srv_up;
    bc_test_server_t srv;
    bc_test_client_t c[WC_CLIENTS];
    bool             up[WC_CLIENTS];
    rc_world_t       w[WC_CLIENTS];
} lab_t;

static lab_t g_lab;   /* static: too large for a Win32 stack frame */

static const char *const k_names[WC_CLIENTS] = { "Ann", "Bob", "Cat" };

/* What each player was told about a death, in order: X exploding, S score,
 * R system lost, H health of ship 0. */
static struct { char seq[256]; int n; } g_story[WC_CLIENTS];

/* Ship 0's hull as Bob was told it, each new value from whole on as it came. A
 * burning hull holds a value for one step only, and one pump may take in two. */
static struct { int v[16], n; u32 at[16]; bool after_the_explosion; } g_burn;

/* The server's stamps on the updates of ship 0 Bob got: the last before the
 * explosion, and the first after it that gave the hull. A stalled server burns by
 * the time passed, and with those a burn step apart may never have told the first
 * value. */
static struct { f32 before, hull; bool turned; } g_death;
static u32 g_hit_at;

/* How late the server was with ship 0, from its own stamps on the updates each
 * player got of it, from the last before the explosion on: the longest gap, and how
 * many updates of a tenth of a second each the gaps have no room for. */
static struct { f32 last, longest; int missed; } g_gaps[WC_CLIENTS];

/* The stamps run on when the server leaves an update out, so they alone excuse
 * nothing.  That it stood still is what its own tick loop logged: how many tenths
 * of a second its late ticks took, and the longest of them in milliseconds. */
typedef struct { int tenths; unsigned longest; } late_t;

/* The server writes of a late tick after that tick's updates have gone out, so a
 * reading that does not explain what the updates show may be too early: it is read
 * once more when the record has had time to arrive. */
#define RECORD_WAIT_MS 500

static late_t late_ticks(const char *path, long from)
{
    late_t late = { 0, 0 };
    char line[512];
    FILE *f = fopen(path, "rb");
    if (!f) return late;
    if (from > 0 && fseek(f, from, SEEK_SET) != 0) from = 0;
    while (fgets(line, sizeof(line), f)) {
        const char *said = strstr(line, "Late tick: ");
        unsigned ms = 0;
        if (!said || sscanf(said, "Late tick: %u ms", &ms) != 1) continue;
        late.tenths += (int)(ms / 100u);
        if (ms > late.longest) late.longest = ms;
    }
    fclose(f);
    return late;
}

static void server_log_path(char *path, size_t size)
{
    snprintf(path, size, "server_test_%u%s.log", (unsigned)WC_PORT, test_part_tag());
}

static long size_of(const char *path)
{
    FILE *f = fopen(path, "rb");
    long size = 0;
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    fclose(f);
    return size;
}

/* What was lost is told however late the server was.  Holes in the stamps must be
 * time it stood still, with three to spare for hiccups too short to be logged: a
 * server that leaves updates out has far more.  Of the ten health updates, those it
 * had no time for are excused. */
static bool told_of_a_death(int lost, int health, int by_stamps, int by_ticks)
{
    int excused = by_stamps < by_ticks ? by_stamps : by_ticks;
    return lost >= 5 && health >= 1 && by_stamps <= by_ticks + 3 &&
           health + excused >= 10;
}

/* "Add to repair list" as each player was told: the damaged system and the
 * repair system whose list it goes on. A client drops it if either is wrong. */
static struct { i32 system[64], repair[64]; int n; } g_repairs[WC_CLIENTS];

/* The weapon each player was last told, by StopFiring, that somebody let go of. */
static i32 g_let_go[WC_CLIENTS];

/* Updates of ship 0 each player got, by how they gave its position. */
static struct { int all, whole, offset; } g_moves[WC_CLIENTS];
/* The server's time on the latest update of any ship that reached a viewer. */
static f32 g_server_at[WC_CLIENTS];

/* Switches of systems each player was told of, and whether an update showing ship 0
 * cloaked got there ahead of the first of them. */
static struct { i32 system[8]; u8 on[8]; int n; bool update_first; } g_switches[WC_CLIENTS];

static void on_message(void *ctx, const u8 *msg, int len)
{
    int i = (int)((rc_world_t *)ctx - g_lab.w);
    if (len == 17 && msg[0] == 0x08) memcpy(&g_let_go[i], msg + 13, 4);
    if (len == 17 && msg[0] == 0x06 && msg[5] == 0xDF && g_repairs[i].n < 64) {
        memcpy(&g_repairs[i].system[g_repairs[i].n], msg + 9, 4);
        memcpy(&g_repairs[i].repair[g_repairs[i].n++], msg + 13, 4);
    }
    char what = 0;
    if (len >= 9 && msg[0] == 0x06 && msg[7] == 0x80 && msg[8] == 0x00)
        what = msg[5] == 0x4E ? 'X' : msg[5] == 0xDF ? 'R' : 0;
    else if (len > 0 && msg[0] == 0x36)
        what = 'S';
    i32 zero = bc_make_ship_id(0);
    if (len > 9 && msg[0] == 0x1C) memcpy(&g_server_at[i], msg + 5, 4);
    if (len > 9 && msg[0] == 0x1C && memcmp(msg + 1, &zero, 4) == 0) {
        if (msg[9] & 0x20) what = 'H';
        f32 at, gap;
        memcpy(&at, msg + 5, 4);
        gap = at - g_gaps[i].last;
        if (g_gaps[i].last > 0.0f && strchr(g_story[i].seq, 'X')) {
            if (gap > g_gaps[i].longest) g_gaps[i].longest = gap;
            if (gap > 0.15f) g_gaps[i].missed += (int)(gap * 10.0f + 0.5f) - 1;
        }
        g_gaps[i].last = at;
        g_moves[i].all++;
        g_moves[i].whole += (msg[9] & 0x01) ? 1 : 0;
        g_moves[i].offset += (msg[9] & 0x02) ? 1 : 0;
    }
    if (what && g_story[i].n < (int)sizeof(g_story[i].seq) - 1)
        g_story[i].seq[g_story[i].n++] = what;
    if (len == 18 && msg[0] == 0x0A && g_switches[i].n < 8) {
        memcpy(&g_switches[i].system[g_switches[i].n], msg + 13, 4);
        g_switches[i].on[g_switches[i].n++] = msg[17];
    }
    /* entry_seen only ever turns on: off beforehand, it shows whether this message
     * gave the hull. */
    rc_ship_t *told = rc_find_ship(&g_lab.w[i], zero);
    bool seen_before = told && told->entry_seen[0];
    if (told) told->entry_seen[0] = false;
    rc_on_message(ctx, msg, len);
    rc_ship_t *first = rc_find_ship(&g_lab.w[i], zero);
    bool gave_hull = first && first->entry_seen[0];
    if (first && !gave_hull) first->entry_seen[0] = seen_before;
    if (i == 1 && first && len > 9 && msg[0] == 0x1C &&
        memcmp(msg + 1, &zero, 4) == 0) {
        f32 stamp;
        memcpy(&stamp, msg + 5, 4);
        if (!first->exploding) g_death.before = stamp;
        else if (gave_hull && !g_death.turned) {
            g_death.hull = stamp;
            g_death.turned = true;
        }
    }
    if (first && first->cloak_bit == 1 && g_switches[i].n == 0)
        g_switches[i].update_first = true;
    if (i == 1 && first && first->entry_seen[0] && g_burn.n < 16) {
        int hull = first->entry_cond[0][0];
        if (hull != (g_burn.n ? g_burn.v[g_burn.n - 1] : 255)) {
            if (g_burn.n == 0) g_burn.after_the_explosion = first->exploding;
            g_burn.at[g_burn.n] = bc_ms_now();
            g_burn.v[g_burn.n++] = hull;
        }
    }
}

/* --- Lab control --- */

static bool lab_start(void)
{
    memset(&g_lab, 0, sizeof(g_lab));
    memset(g_story, 0, sizeof(g_story));
    memset(&g_burn, 0, sizeof(g_burn));
    memset(&g_death, 0, sizeof(g_death));
    memset(g_gaps, 0, sizeof(g_gaps));
    memset(g_repairs, 0, sizeof(g_repairs));
    memset(g_let_go, 0, sizeof(g_let_go));
    memset(g_switches, 0, sizeof(g_switches));
    g_lab.net_up = bc_net_init();
    if (!g_lab.net_up) return false;
    g_lab.srv_up = test_server_start(&g_lab.srv, WC_PORT, WC_MANIFEST);
    return g_lab.srv_up;
}

static bool lab_join(int i)
{
    memset(&g_lab.w[i], 0, sizeof(g_lab.w[i]));
    g_lab.up[i] = test_client_connect_observed(&g_lab.c[i], WC_PORT, k_names[i],
                                               (u8)i, WC_GAME_DIR,
                                               on_message, &g_lab.w[i]);
    /* Players already here are known by introduction, not by a 0x17 */
    for (int p = 0; p < 16 && p < RC_MAX_PLAYERS; p++)
        if (g_lab.c[i].introductions[p] > 0) g_lab.w[i].player[p] = true;
    return g_lab.up[i];
}

static void lab_leave(int i)
{
    if (g_lab.up[i]) test_client_disconnect(&g_lab.c[i]);
    g_lab.up[i] = false;
}

static void lab_stop(void)
{
    for (int i = 0; i < WC_CLIENTS; i++) lab_leave(i);
    if (g_lab.srv_up) test_server_stop(&g_lab.srv);
    if (g_lab.net_up) bc_net_shutdown();
    g_lab.srv_up = g_lab.net_up = false;
}

/* Let every connected client receive for about ms milliseconds. */
static void lab_pump(int ms)
{
    u32 start = bc_ms_now();
    do {
        for (int i = 0; i < WC_CLIENTS; i++) {
            int len = 0;
            if (g_lab.up[i]) (void)test_client_recv_msg(&g_lab.c[i], &len, 5);
        }
    } while ((int)(bc_ms_now() - start) < ms);
}

/* Pump until cond holds or time runs out. Usable as an expression in CHECK. */
#define EVENTUALLY_IN(ms, cond) do { \
    u32 ev_start = bc_ms_now(); \
    while (!(cond) && (int)(bc_ms_now() - ev_start) < (ms)) lab_pump(20); \
    CHECK(cond); \
} while (0)
#define EVENTUALLY(cond) EVENTUALLY_IN(WC_WAIT_MS, cond)
/* The server's copy of a stopped ship slides to its place, two thirds of the way a second. */
#define SETTLES(cond) EVENTUALLY_IN(8000, cond)

/* Fail the case but still stop the server and free the port. */
#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failed = true; \
        goto cleanup; \
    } \
} while (0)

#define FINISH() do { \
    lab_stop(); \
    if (failed) { test_fail++; return; } \
} while (0)

/* --- What owners send --- */

/* The ship of the player on client i, who sits in that seat (from 0). */
static bool send_spawn_in(int i, int seat, u8 species, f32 x, f32 y, f32 z)
{
    u8 blob[256], msg[320];
    i32 cls = 0x00008008, id = bc_make_ship_id(seat);
    memset(blob, 0, sizeof(blob));
    memcpy(blob, &cls, 4);
    memcpy(blob + 4, &id, 4);
    blob[8] = species;
    memcpy(blob + 9, &x, 4);
    memcpy(blob + 13, &y, 4);
    memcpy(blob + 17, &z, 4);
    int len = bc_build_object_create_team(msg, sizeof(msg), (u8)seat,
                                          (u8)(BC_DIR_CLIENT + g_lab.c[i].slot),
                                          blob,
                                          test_ship_systems(blob, (int)sizeof(blob)));
    return len > 0 && test_client_send_reliable(&g_lab.c[i], msg, len);
}

static bool send_spawn(int i, u8 species, f32 x, f32 y, f32 z)
{
    return send_spawn_in(i, i, species, x, y, z);
}

/* A ship for somebody who only looks on: without one the server tells them nothing. It is
 * close enough to ships around the origin to hear of them ten times a second. */
static bool send_onlooker(int i)
{
    return send_spawn(i, SPECIES_GALAXY, 0.0f, -100.0f - 20.0f * (f32)i, 0.0f);
}

/* The game time of the next update: the server takes no old news. */
static f32 g_sent_at = 42.0f;

static bool send_update(int i, u8 dirty, const bc_buffer_t *fields)
{
    g_sent_at += 0.01f;
    u8 msg[128];
    int len = bc_build_state_update(msg, sizeof(msg), bc_make_ship_id(i), g_sent_at,
                                    dirty, fields->data, (int)fields->pos);
    return len > 0 && test_client_send_unreliable(&g_lab.c[i], msg, len);
}

/* Absolute transform at rest, so the server's own movement cannot shift it. */
static bool send_absolute(int i, f32 x, f32 y, f32 z)
{
    u8 raw[64];
    bc_buffer_t b;
    bc_buf_init(&b, raw, sizeof(raw));
    return bc_buf_write_f32(&b, x) && bc_buf_write_f32(&b, y) &&
           bc_buf_write_f32(&b, z) && bc_buf_write_bit(&b, false) &&
           bc_buf_write_cv3(&b, 0.0f, 0.6f, 0.8f) &&
           bc_buf_write_cv3(&b, 0.0f, -0.8f, 0.6f) &&
           bc_buf_write_cf16(&b, 0.0f) && send_update(i, 0x1D, &b);
}

/* Offset from the last absolute position, as the owner's client reports it. */
static bool send_delta_x(int i, f32 dx)
{
    u8 raw[16];
    bc_buffer_t b;
    bc_buf_init(&b, raw, sizeof(raw));
    return bc_buf_write_cv4(&b, dx, 0.0f, 0.0f) && send_update(i, 0x02, &b);
}

static bool send_cloak_bit(int i, bool bit)
{
    u8 raw[4];
    bc_buffer_t b;
    bc_buf_init(&b, raw, sizeof(raw));
    return bc_buf_write_bit(&b, bit) && send_update(i, 0x40, &b);
}

/* Collision reported by ship i's owner. other_id 0 is scenery. The contact is
 * from a captured packet: almost straight ahead. */
static bool send_collision(int i, i32 other_id, f32 force)
{
    u8 raw[40];
    bc_buffer_t b;
    bc_buf_init(&b, raw, sizeof(raw));
    bool ok = bc_buf_write_u8(&b, 0x15) && bc_buf_write_i32(&b, 0x00008124) &&
              bc_buf_write_i32(&b, 0x00800050) && bc_buf_write_i32(&b, other_id) &&
              bc_buf_write_i32(&b, bc_make_ship_id(i)) && bc_buf_write_u8(&b, 1) &&
              bc_buf_write_i32(&b, (i32)0xD9007E0Du) && bc_buf_write_f32(&b, force);
    return ok && test_client_send_reliable(&g_lab.c[i], raw, (int)b.pos);
}

/* Weapon messages as a stock client sent them, with the ids of ship i and its
 * target filled in. Part numbers are the Galaxy's. */
#define PART_TUBE     6
#define PART_PHASERS  12
#define PART_TRACTORS 28
#define PART_MARAUDER_TRACTORS 11
#define PART_SHUTTLE_TRACTORS 14

/* Where a stock client aims when it targets a Galaxy's hull */
typedef struct { u8 b[4]; } aim_t;
static const aim_t AIM_HULL   = { { 0x00, 0x88, 0xD8, 0x5C } };
/* 0.08 under where it aims for the bridge, which is 00 73 35 4D */
static const aim_t AIM_UNDER_BRIDGE = { { 0x00, 0x76, 0x2F, 0x4D } };

static bool send_start_firing(int i, int part, i32 target, aim_t aim)
{
    u8 msg[] = { 0x07, 0x28, 0x81, 0x00, 0x00, 0xD8, 0x00, 0x80, 0x00,
                 0x00, 0x00, 0x00, 0x00, 0, 0, 0, 0, 0, 0, 0, 0,
                 0, 0, 0, 0 };
    i32 weapon = bc_make_ship_id(i) + part;
    memcpy(msg + 13, &weapon, 4);
    memcpy(msg + 17, &target, 4);
    memcpy(msg + 21, aim.b, 4);
    /* It always comes twice. */
    return test_client_send_reliable(&g_lab.c[i], msg, (int)sizeof(msg)) &&
           test_client_send_reliable(&g_lab.c[i], msg, (int)sizeof(msg));
}

static bool send_stop_firing(int i, int part)
{
    u8 msg[] = { 0x08, 0x01, 0x01, 0x00, 0x00, 0xDA, 0x00, 0x80, 0x00,
                 0x00, 0x00, 0x00, 0x00, 0, 0, 0, 0 };
    i32 weapon = bc_make_ship_id(i) + part;
    memcpy(msg + 13, &weapon, 4);
    return test_client_send_reliable(&g_lab.c[i], msg, (int)sizeof(msg));
}

/* Launched along (0, 0.6, 0.8). */
/* The number of the shooter's torpedo tube, above its ship's */
static int g_tube_part = PART_TUBE;

static bool send_torpedo(int i, i32 target, aim_t aim)
{
    u8 msg[] = { 0x19, 0, 0, 0, 0, 0, 0x01, 0x00, 0x4C, 0x65,
                 0, 0, 0, 0, 0, 0, 0, 0 };
    i32 tube = bc_make_ship_id(i) + g_tube_part;
    memcpy(msg + 1, &tube, 4);
    msg[5] = (u8)(i + 2);               /* the player's number */
    memcpy(msg + 10, &target, 4);
    memcpy(msg + 14, aim.b, 4);
    return test_client_send_reliable(&g_lab.c[i], msg, (int)sizeof(msg));
}

/* --- Comparing worlds --- */

static rc_ship_t *seen(int viewer, int owner)
{
    return rc_find_ship(&g_lab.w[viewer], bc_make_ship_id(owner));
}

static bool near3(const f32 *a, const f32 *b, f32 slack)
{
    return fabsf(a[0] - b[0]) <= slack && fabsf(a[1] - b[1]) <= slack &&
           fabsf(a[2] - b[2]) <= slack;
}

static bool sees_ship_at(int viewer, int owner, f32 x, f32 y, f32 z)
{
    const rc_ship_t *s = seen(viewer, owner);
    return s && fabsf(s->pos[0] - x) < WC_POS_TOL &&
           fabsf(s->pos[1] - y) < WC_POS_TOL && fabsf(s->pos[2] - z) < WC_POS_TOL;
}

static bool same_dir(const f32 *a, const f32 *b)
{
    return fabsf(a[0] - b[0]) < WC_DIR_TOL && fabsf(a[1] - b[1]) < WC_DIR_TOL &&
           fabsf(a[2] - b[2]) < WC_DIR_TOL;
}

/* Lowest condition this viewer has seen on the ship; 255 = undamaged. */
static int worst_condition(int viewer, int owner)
{
    const rc_ship_t *s = seen(viewer, owner);
    int worst = 255;
    for (int e = 0; s && e < RC_MAX_ENTRIES; e++)
        for (int c = 0; s->entry_seen[e] && c <= RC_MAX_CHILDREN; c++) {
            const char *layout = rc_layout(s->species);
            if (c > layout[2 * e + 1] - '0') break;
            if (s->entry_cond[e][c] < worst) worst = s->entry_cond[e][c];
        }
    return worst;
}

/* Two viewers agree on every subsystem entry both have seen. */
static bool same_health(int va, int vb, int owner)
{
    const rc_ship_t *a = seen(va, owner), *b = seen(vb, owner);
    int shared = 0;
    if (!a || !b) return false;
    for (int e = 0; e < RC_MAX_ENTRIES; e++) {
        if (!a->entry_seen[e] || !b->entry_seen[e]) continue;
        shared++;
        /* Repair can move a value by one step between two broadcasts. */
        for (int c = 0; c <= RC_MAX_CHILDREN; c++)
            if (abs((int)a->entry_cond[e][c] - (int)b->entry_cond[e][c]) > 1)
                return false;
    }
    return shared > 0;
}

static bool clean_decode(void)
{
    bool clean = true;
    for (int i = 0; i < WC_CLIENTS; i++) {
        const rc_world_t *w = &g_lab.w[i];
        if (g_lab.c[i].strangers > 0) {
            printf("\n    client %d was told of a player it does not know", i);
            return false;
        }
        if (!w->malformed) continue;
        clean = false;
        printf("\n    %s could not decode %d message(s), first (%d bytes):",
               k_names[i], w->malformed, w->bad_len);
        for (int b = 0; b < w->bad_len && b < (int)sizeof(w->bad_msg); b++)
            printf(" %02X", w->bad_msg[b]);
        printf("\n    ");
    }
    return clean;
}

/* --- Cases --- */

TEST(observers_match_owner)
{
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    for (int i = 0; i < 3; i++)
        CHECK(send_spawn(i, SPECIES_GALAXY, 121.0f + 1000.0f * (f32)i, -77.0f, 19.0f));
    /* The owner made its own ship and is not sent a copy of it. */
    EVENTUALLY(seen(0, 1) && seen(0, 2) && seen(1, 0) && seen(1, 2) &&
               seen(2, 0) && seen(2, 1));

    CHECK(send_absolute(0, 123.0f, -77.0f, 19.0f));
    SETTLES(sees_ship_at(1, 0, 123.0f, -77.0f, 19.0f) &&
            sees_ship_at(2, 0, 123.0f, -77.0f, 19.0f));
    {
        const f32 fwd[3] = { 0.0f, 0.6f, 0.8f }, up[3] = { 0.0f, -0.8f, 0.6f };
        for (int v = 1; v < 3; v++) {
            const rc_ship_t *s = seen(v, 0);
            CHECK(same_dir(s->fwd, fwd) && same_dir(s->up, up));
            CHECK(s->owner == 0 && s->team == BC_DIR_CLIENT && s->species == SPECIES_GALAXY);
        }
    }
    CHECK(clean_decode());
cleanup:
    FINISH();
}

TEST(delta_offsets_from_last_absolute)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, 99.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    CHECK(send_absolute(0, 100.0f, 0.0f, 0.0f));
    SETTLES(sees_ship_at(1, 0, 100.0f, 0.0f, 0.0f));

    /* The ship moves one unit at a time: 101, 102, 103. */
    for (int step = 1; step <= 3; step++) {
        CHECK(send_delta_x(0, (f32)step));
        lab_pump(150);
    }
    SETTLES(sees_ship_at(1, 0, 103.0f, 0.0f, 0.0f));
    /* It must not have been drawn further along than it ever was. */
    CHECK(seen(1, 0)->max_x < 103.0f + WC_POS_TOL);

    /* A new absolute position moves the reference point. */
    CHECK(send_absolute(0, 105.0f, 0.0f, 0.0f));
    SETTLES(sees_ship_at(1, 0, 105.0f, 0.0f, 0.0f));
    CHECK(send_delta_x(0, 2.0f));
    SETTLES(sees_ship_at(1, 0, 107.0f, 0.0f, 0.0f));
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* Updates may arrive out of order. Each part of a late one counts only if nothing newer
 * was heard of that part. */
TEST(late_updates_do_not_undo_newer_ones)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));

    f32 now = g_sent_at + 5.0f;
    g_sent_at = now;
    CHECK(send_absolute(0, 6.0f, 0.0f, 0.0f));
    SETTLES(sees_ship_at(1, 0, 6.0f, 0.0f, 0.0f));
    g_sent_at = now - 1.0f;
    CHECK(send_absolute(0, 0.0f, 0.0f, 0.0f));
    g_sent_at = now - 0.5f;
    CHECK(send_delta_x(0, 3.0f));
    lab_pump(1500);
    CHECK(sees_ship_at(1, 0, 6.0f, 0.0f, 0.0f));

    /* The newest word on the position says nothing of the heading: a heading from
     * before it is still news if it is the newest of its kind. */
    g_sent_at = now + 1.0f;
    CHECK(send_delta_x(0, 1.0f));
    g_sent_at = now + 0.5f;
    {
        u8 raw[16];
        bc_buffer_t b;
        const f32 aft[3] = { 0.0f, -1.0f, 0.0f };
        bc_buf_init(&b, raw, sizeof(raw));
        CHECK(bc_buf_write_cv3(&b, 0.0f, -1.0f, 0.0f) &&
              bc_buf_write_cv3(&b, 0.0f, 0.0f, 1.0f) && send_update(0, 0x0C, &b));
        EVENTUALLY(same_dir(seen(1, 0)->fwd, aft));
    }
    SETTLES(sees_ship_at(1, 0, 7.0f, 0.0f, 0.0f));
    g_sent_at = now + 2.0f;
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* As in the original: the later of two players with one name gets a number. */
TEST(two_players_do_not_share_a_name)
{
    static const char *const asked[WC_CLIENTS] = { "Rook", "rook", "Rook" };
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < WC_CLIENTS; i++) {
        g_lab.up[i] = test_client_connect(&g_lab.c[i], WC_PORT, asked[i], (u8)i,
                                          WC_GAME_DIR);
        CHECK(g_lab.up[i]);
    }
    lab_pump(500);
    for (int i = 0; i < WC_CLIENTS; i++) {
        CHECK(strcmp(g_lab.c[i].known[2], "Rook") == 0);
        CHECK(strcmp(g_lab.c[i].known[3], "rook1") == 0);
        CHECK(strcmp(g_lab.c[i].known[4], "Rook2") == 0);
    }
cleanup:
    FINISH();
}

/* A game says up to 32 letters, the original passes all on, and a duplicate gets a
 * digit more. */
TEST(long_names_stay_apart_too)
{
    static const char LONG[] = "Abcdefghijklmnopqrstuvwxyz012345";
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 2; i++) {
        g_lab.up[i] = test_client_connect(&g_lab.c[i], WC_PORT, LONG, (u8)i, WC_GAME_DIR);
        CHECK(g_lab.up[i]);
    }
    lab_pump(500);
    for (int i = 0; i < 2; i++) {
        CHECK(strcmp(g_lab.c[i].known[2], LONG) == 0);
        CHECK(strcmp(g_lab.c[i].known[3], "Abcdefghijklmnopqrstuvwxyz0123451") == 0);
    }
cleanup:
    FINISH();
}

/* A ship made at a place that is no number is refused, and a proper one is not. */
TEST(a_ship_is_somewhere)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, NAN, 0.0f, 0.0f));
    lab_pump(500);
    CHECK(!seen(1, 0));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, INFINITY, 0.0f));
    lab_pump(500);
    CHECK(!seen(1, 0));
    CHECK(send_spawn(0, SPECIES_GALAXY, 5.0f, 0.0f, 0.0f));
    EVENTUALLY(sees_ship_at(1, 0, 5.0f, 0.0f, 0.0f));
cleanup:
    FINISH();
}

/* Before any absolute update, the spawn position is the reference point. */
TEST(delta_after_spawn_offsets_from_spawn)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, 50.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    CHECK(send_delta_x(0, 2.0f));
    lab_pump(150);
    CHECK(send_delta_x(0, 4.0f));
    lab_pump(150);
    SETTLES(sees_ship_at(1, 0, 54.0f, 0.0f, 0.0f));
cleanup:
    FINISH();
}

TEST(damage_looks_the_same_to_everyone)
{
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(1) && send_onlooker(2));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0) && seen(2, 0));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(worst_condition(1, 0) == 255 && worst_condition(2, 0) == 255);

    CHECK(send_collision(0, 0, WC_SURVIVABLE_HIT));
    EVENTUALLY(worst_condition(1, 0) < 255 && worst_condition(2, 0) < 255);
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(same_health(1, 2, 0));
    CHECK(seen(1, 0)->entry_cond[0][0] > 0);   /* the hull holds */
    CHECK(clean_decode());
cleanup:
    FINISH();
}

TEST(late_joiner_sees_the_same_world)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, -41.0f, 60.0f, 80.0f));
    CHECK(send_spawn(1, SPECIES_BIRD_OF_PREY, 90.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(0, 1) && seen(1, 0));
    CHECK(send_absolute(0, -40.0f, 60.0f, 80.0f));
    CHECK(send_collision(0, 0, WC_SURVIVABLE_HIT));
    SETTLES(sees_ship_at(1, 0, -40.0f, 60.0f, 80.0f) &&
               worst_condition(1, 0) < 255);

    CHECK(lab_join(2));
    CHECK(send_onlooker(2));
    EVENTUALLY(seen(2, 0) && seen(2, 1));
    CHECK(rc_ship_count(&g_lab.w[2]) == 2);
    CHECK(seen(2, 0)->species == SPECIES_GALAXY);
    CHECK(seen(2, 1)->species == SPECIES_BIRD_OF_PREY);
    CHECK(seen(2, 1)->owner == 1 && seen(2, 1)->team == BC_DIR_CLIENT + 1);
    SETTLES(sees_ship_at(2, 0, -40.0f, 60.0f, 80.0f) &&
            sees_ship_at(2, 1, 90.0f, 0.0f, 0.0f));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(worst_condition(2, 0) < 255);
    CHECK(same_health(1, 2, 0));
    CHECK(clean_decode());
cleanup:
    FINISH();
}

TEST(leaving_ends_ship_and_player)
{
    bool failed = false;
    int before[WC_CLIENTS] = { 0, 0, 0 };
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(2));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f));
    CHECK(send_spawn(1, SPECIES_GALAXY, 500.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0) && seen(2, 0) && seen(2, 1));
    lab_pump(300);
    for (int v = 1; v < 3; v++) before[v] = rc_player_count(&g_lab.w[v]);

    lab_leave(0);
    /* As any lost ship it explodes. The client takes who left off its list at the
     * goodbye; no game message does that. */
    EVENTUALLY(seen(1, 0)->exploding && seen(2, 0)->exploding);
    EVENTUALLY(g_lab.c[1].goodbyes[2] == 1 && g_lab.c[2].goodbyes[2] == 1);
    CHECK(rc_player_count(&g_lab.w[1]) == before[1] &&
          rc_player_count(&g_lab.w[2]) == before[2]);
    CHECK(seen(2, 1) && !seen(2, 1)->exploding);        /* the other ship stays */

    /* As on a stock server the others go on being told of the wreck while it burns,
     * 5 to 14.9 s, and then nothing more is said of the ship. Judged by the server's
     * time on the updates: a busy machine can bring them late. */
    f32 left[WC_CLIENTS];
    for (int v = 1; v < 3; v++) left[v] = g_server_at[v];
    memset(g_moves, 0, sizeof(g_moves));
    EVENTUALLY(g_moves[1].all > 0 && g_moves[2].all > 0);  /* far ships come rarely */
    EVENTUALLY_IN(60000, g_server_at[1] > left[1] + 17.0f && g_server_at[2] > left[2] + 17.0f);
    if (g_gaps[1].last >= left[1] + 16.0f || g_gaps[2].last >= left[2] + 16.0f)
        printf("\n    the wreck was told %.1f and %.1f s after the leave\n    ",
               g_gaps[1].last - left[1], g_gaps[2].last - left[2]);
    CHECK(g_gaps[1].last < left[1] + 16.0f && g_gaps[2].last < left[2] + 16.0f);
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* A seat that was just left is passed over while another is free (SPAWN-08), so who
 * comes straight back sits elsewhere, and their ship has another number. */
TEST(rejoining_player_is_seen_once)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f));
    CHECK(send_spawn(1, SPECIES_GALAXY, 500.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0) && seen(0, 1));

    lab_leave(0);
    EVENTUALLY(!seen(1, 0) || seen(1, 0)->exploding);   /* it burns for a while */
    lab_pump(2200);                     /* server's per-address rejoin cooldown */
    CHECK(lab_join(0));
    f32 asked = g_server_at[1];
    CHECK(send_spawn_in(0, 2, SPECIES_BIRD_OF_PREY, 70.0f, 0.0f, 0.0f));
    /* 8 s of the server's time, which a busy machine can bring late. */
    EVENTUALLY_IN(60000, sees_ship_at(1, 2, 70.0f, 0.0f, 0.0f) || g_server_at[1] > asked + 8.0f);
    if (!sees_ship_at(1, 2, 70.0f, 0.0f, 0.0f)) {
        const rc_ship_t *got = seen(1, 2);
        printf("\n    %.1f s on, the new ship is %s at %.1f %.1f %.1f\n    ", g_server_at[1] - asked,
               got ? "seen" : "not seen", got ? got->pos[0] : 0.0f, got ? got->pos[1] : 0.0f,
               got ? got->pos[2] : 0.0f);
    }
    CHECK(sees_ship_at(1, 2, 70.0f, 0.0f, 0.0f));
    CHECK(!seen(1, 0) || seen(1, 0)->exploding);    /* at most the old wreck besides */
    CHECK(seen(1, 2)->species == SPECIES_BIRD_OF_PREY);
    EVENTUALLY(seen(0, 1));             /* and the returner sees who stayed */
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* Both clients report the same ship-to-ship collision, each for its own ship. A
 * report must hurt that ship and leave the other alone. */
TEST(a_report_hurts_only_its_own_ship)
{
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(2));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f));
    CHECK(send_spawn(1, SPECIES_GALAXY, 0.0f, 6.0f, 0.0f));
    EVENTUALLY(seen(2, 0) && seen(2, 1));

    CHECK(send_collision(0, bc_make_ship_id(1), WC_SURVIVABLE_HIT));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(worst_condition(2, 0) < 255 && worst_condition(2, 1) == 255);
    CHECK(send_collision(1, bc_make_ship_id(0), WC_SURVIVABLE_HIT));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(worst_condition(2, 0) < 255 && worst_condition(2, 1) < 255);
    for (int o = 0; o < 2; o++) {
        int hull = seen(2, o)->entry_cond[0][0];
        bool once = abs(hull - WC_HULL_AFTER_HIT) <= 1;
        if (!once) printf("\n    ship %d hull is %d of 255\n    ", o, hull);
        CHECK(seen(2, o)->entry_seen[0] && once);
    }
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* A ship grinding along something reports again and again. Stock takes them all. */
TEST(every_report_counts)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    for (int i = 0; i < 3; i++) CHECK(send_collision(0, 0, 24.0f));  /* 680 each */
    lab_pump(WC_HEALTH_CYCLE_MS);
    {
        int hull = seen(1, 0)->entry_cond[0][0];
        if (hull < 219 || hull > 222) printf("\n    hull is %d of 255\n    ", hull);
        CHECK(hull >= 219 && hull <= 222);      /* 12960 of 15000, being mended */
    }
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* A server that keeps time but tells of the ship only every second tick has the
 * same holes in its stamps as a late one, and is not excused. */
TEST(only_a_server_that_stood_still_is_excused)
{
    ASSERT(told_of_a_death(9, 12, 0, 0));
    ASSERT(told_of_a_death(9, 12, 3, 0));           /* short hiccups */
    ASSERT(!told_of_a_death(9, 13, 13, 0));         /* enough arrive, over twice the time */
    ASSERT(!told_of_a_death(9, 6, 6, 0));           /* every second update left out */
    ASSERT(!told_of_a_death(9, 6, 6, 1));
    ASSERT(!told_of_a_death(9, 6, 0, 13));          /* late, but it left nothing out */
    ASSERT(told_of_a_death(9, 8, 12, 13));          /* 1.3 s standing still */
    ASSERT(!told_of_a_death(4, 12, 0, 0));
    ASSERT(!told_of_a_death(9, 0, 13, 13));

    FILE *f = fopen("late_ticks_test.log", "wb");
    ASSERT(f != NULL);
    fputs("[x] [DEBUG] [tick] Late tick: 900 ms after the one before\n", f);
    long from = ftell(f);
    fputs("[x] [DEBUG] [tick] Late tick: 1330 ms after the one before\n"
          "[x] [INFO] [tick] Long tick: 1300000 us, 0 of them writing the log\n"
          "[x] [DEBUG] [tick] Late tick: 101 ms after the one before\n", f);
    fclose(f);
    late_t late = late_ticks("late_ticks_test.log", from);
    remove("late_ticks_test.log");
    ASSERT_EQ_INT(late.tenths, 14);
    ASSERT_EQ_INT((int)late.longest, 1330);
}

/* The captured hit that destroyed a Nebula through its bridge. Everyone is told
 * in the stock order, and then watches the rest of the hull burn away. */
TEST(collision_death_is_told_like_stock)
{
    static const u8 hit[] = {
        0x15, 0x24, 0x81, 0x00, 0x00, 0x50, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xFF, 0xFF, 0xFF, 0x3F, 0x01, 0xE9, 0x7C, 0x05, 0xAD, 0x78, 0xCE, 0x84, 0x44
    };
    bool failed = false;
    char server_log[64];
    long log_from = 0;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_NEBULA, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    lab_pump(WC_HEALTH_CYCLE_MS);
    memset(g_story, 0, sizeof(g_story));

    server_log_path(server_log, sizeof(server_log));
    log_from = size_of(server_log);
    g_hit_at = bc_ms_now();
    CHECK(test_client_send_reliable(&g_lab.c[0], hit, (int)sizeof(hit)));
    EVENTUALLY(g_burn.n > 0 && g_burn.v[g_burn.n - 1] == 0);
    {
        f32 gap = g_death.hull - g_death.before;
        /* A gap of a burn step between two updates a tenth of a second apart:
         * the server stood still for nearly the rest of it. */
        bool late = g_death.turned && gap > BC_DYING_STEP_SEC - 0.001f;
        if (late && late_ticks(server_log, log_from).longest < 450)
            lab_pump(RECORD_WAIT_MS);
        late = late && late_ticks(server_log, log_from).longest >= 450;
        bool skipped = late && (g_burn.v[0] == 0x0F || g_burn.v[0] == 0x02);
        if (skipped)
            printf("\n    late server, %.2f s without the hull: 0x1C never told, "
                   "first %d\n    ", (double)gap, g_burn.v[0]);
        else if (!g_burn.after_the_explosion || g_burn.v[0] != 0x1C) {
            printf("\n    after the explosion %d, %.2f s without the hull; "
                   "hull, ms after the hit:",
                   (int)g_burn.after_the_explosion, (double)gap);
            for (int i = 0; i < g_burn.n; i++)
                printf(" %d@%u", g_burn.v[i], (unsigned)(g_burn.at[i] - g_hit_at));
            printf("\n    ");
        }
        CHECK(g_burn.after_the_explosion && (g_burn.v[0] == 0x1C || skipped));
    }
    for (int i = 1; i < g_burn.n; i++) CHECK(g_burn.v[i] < g_burn.v[i - 1]);
    CHECK(seen(1, 0)->exploding && seen(1, 0)->present);

    /* Both clients' stories as they are now: waiting for the log adds to them. */
    static char story[2][sizeof(g_story[0].seq)];
    int missed[2];
    f32 longest[2];
    for (int i = 0; i < 2; i++) {
        memcpy(story[i], g_story[i].seq, sizeof(story[i]));
        missed[i] = g_gaps[i].missed;
        longest[i] = g_gaps[i].longest;
    }

    for (int i = 0; i < 2; i++) {
        const char *s = strchr(story[i], 'X');
        int lost = 0, health = 0;
        if (!s || s[1] != 'S' || s[2] != 'R' || strchr(s + 1, 'X') ||
            strchr(s + 2, 'S') || (s > story[i] && strchr("RS", s[-1])))
            printf("\n    %s was told: %s\n    ", k_names[i], story[i]);
        CHECK(s && s[1] == 'S' && s[2] == 'R' && !strchr(s + 1, 'X'));
        CHECK(!strchr(s + 2, 'S'));
        for (const char *q = story[i]; q < s; q++) CHECK(*q == 'H');
        for (s += 2; *s; s++) {
            if (*s == 'R') lost++; else health++;
        }
        /* The hull is gone little more than a second after the hit, and a server
         * that stood still in that time told of it less often. */
        late_t stood = late_ticks(server_log, log_from);
        bool told = told_of_a_death(lost, health, missed[i], stood.tenths);
        if (!told) {
            lab_pump(RECORD_WAIT_MS);
            stood = late_ticks(server_log, log_from);
            told = told_of_a_death(lost, health, missed[i], stood.tenths);
        }
        if (!told || health < 10 || missed[i] > 0)
            printf("\n    %s: %d systems lost, %d health updates; its stamps leave room "
                   "for %d more (longest gap %.2f s), it stood still for %d tenths (longest "
                   "tick %u ms), told: %s\n    ", k_names[i], lost, health,
                   missed[i], (double)longest[i], stood.tenths,
                   stood.longest, story[i]);
        CHECK(told);
    }
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* The engineering menu (F5) lists what these events name, so it has to name
 * every system the damage display shows as hurt, once, and the hull is one. (A
 * captured Nebula got no event for its hull, but that ship was already dying.) */
static bool repair_list_matches_damage(int species, int repair_part, f32 force)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, (u8)species, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(send_collision(0, 0, force));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(!seen(1, 0)->exploding && seen(1, 0)->entry_cond[0][0] < 255);

    const rc_ship_t *s = seen(1, 0);
    int hurt = 0;
    for (int e = 0; e < RC_MAX_ENTRIES; e++) {
        if (!s->entry_seen[e]) continue;
        int children = rc_layout(s->species)[2 * e + 1] - '0';
        for (int c = 0; c <= children; c++) hurt += s->entry_cond[e][c] < 255;
    }
    CHECK(hurt > 1);
    for (int i = 0; i < 2; i++) {
        if (g_repairs[i].n != hurt)
            printf("\n    %s: %d on the list, %d hurt\n    ", k_names[i],
                   g_repairs[i].n, hurt);
        CHECK(g_repairs[i].n == hurt);
        for (int a = 0; a < hurt; a++) {
            CHECK(g_repairs[i].repair[a] == bc_make_ship_id(0) + repair_part);
            for (int b = 0; b < a; b++)
                CHECK(g_repairs[i].system[a] != g_repairs[i].system[b]);
        }
    }
    CHECK(clean_decode());
cleanup:
    lab_stop();
    return !failed;
}

TEST(damaged_systems_go_on_the_repair_list)
{
    bool failed = false;
    CHECK(repair_list_matches_damage(SPECIES_GALAXY, 32, WC_SURVIVABLE_HIT));
    CHECK(repair_list_matches_damage(SPECIES_NEBULA, 27, 700.0f));
cleanup:
    FINISH();
}

/* Ship 0 has ship 1 straight ahead, 30 units away and showing its stern. */
static bool line_up_for_a_shot(void)
{
    return send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f) &&
           send_spawn(1, SPECIES_GALAXY, 0.0f, 18.0f, 24.0f) &&
           send_absolute(0, 0.0f, 0.0f, 0.0f) &&
           send_absolute(1, 0.0f, 18.0f, 24.0f);
}

/* Only the stern shield (facing 1) of ship 1 has been hit, and by how much. */
static int stern_loss(int viewer)
{
    const rc_ship_t *s = seen(viewer, 1);
    if (!s || !s->shields_seen) return 0;
    for (int f = 0; f < 6; f++)
        if (f != 1 && s->shields[f] < 255) return -1;
    return 255 - s->shields[1];
}

/* A stock client says when it starts and stops holding its phasers on someone,
 * and nothing in between. */
TEST(held_phasers_hurt_until_released)
{
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(2));
    CHECK(line_up_for_a_shot());
    EVENTUALLY(seen(0, 1) && seen(2, 1) && seen(2, 1)->shields_seen);
    CHECK(stern_loss(2) == 0);

    /* The tractor beam is fired with the same message but does no harm. */
    CHECK(send_start_firing(0, PART_TRACTORS, bc_make_ship_id(1), AIM_HULL));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(stern_loss(2) == 0);
    CHECK(send_stop_firing(0, PART_TRACTORS));

    CHECK(send_start_firing(0, PART_PHASERS, bc_make_ship_id(1), AIM_HULL));
    EVENTUALLY_IN(WC_PHASER_MS, stern_loss(0) > 10 && stern_loss(2) > 10);
    {
        int early = stern_loss(2);
        EVENTUALLY_IN(WC_PHASER_MS, stern_loss(2) > early + 10);
    }
    /* Until the host says so it goes on hurting. */
    g_let_go[2] = 0;
    CHECK(send_stop_firing(0, PART_PHASERS));
    EVENTUALLY(g_let_go[2] != 0);
    lab_pump(WC_HEALTH_CYCLE_MS);
    {
        int after = stern_loss(2);
        CHECK(after > 0 && after < 255);
        lab_pump(WC_HEALTH_CYCLE_MS);
        if (stern_loss(2) <= 0 || stern_loss(2) > after)
            printf("\n    stern loss %d, then %d\n    ", after, stern_loss(2));
        CHECK(stern_loss(2) > 0 && stern_loss(2) <= after);
    }
    CHECK(same_health(0, 2, 1));
    CHECK(worst_condition(2, 0) == 255);
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* A client leaves its batteries to the host: without this a beam costs nothing and
 * never ends. A ship between the two breaks the beam while it is there. */
TEST(tractor_beam_drains_the_battery)
{
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_spawn(0, SPECIES_MARAUDER, 0.0f, 0.0f, 0.0f) &&
          send_spawn(1, SPECIES_GALAXY, 0.0f, 36.0f, 48.0f) &&
          send_spawn(2, SPECIES_GALAXY, 0.0f, 18.0f, 24.0f) &&
          send_absolute(0, 0.0f, 0.0f, 0.0f) &&
          send_absolute(1, 0.0f, 36.0f, 48.0f) &&
          send_absolute(2, 0.0f, 18.0f, 24.0f));
    EVENTUALLY(seen(1, 0) && seen(1, 0)->batteries[0] > 0 && sees_ship_at(1, 2, 0, 18, 24));

    CHECK(send_start_firing(0, PART_MARAUDER_TRACTORS, bc_make_ship_id(1), AIM_HULL));
    lab_pump(4000);
    CHECK(seen(1, 0)->batteries[0] >= 253);

    CHECK(send_absolute(2, 200.0f, 18.0f, 24.0f));
    lab_pump(6000);
    {
        int left = seen(1, 0)->batteries[0];
        CHECK(left < 249 && left > 200);        /* 2000 a second out of 140000 */
        CHECK(seen(1, 0)->batteries[1] >= 253);
        CHECK(send_stop_firing(0, PART_MARAUDER_TRACTORS));
        lab_pump(3000);
        CHECK(seen(1, 0)->batteries[0] >= left - 6);
    }
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* A bump breaks a shuttle's only projector. The host tells everyone, the player with
 * the beam included. */
TEST(tractor_beam_ends_for_everyone_with_its_system)
{
    bool failed = false;
    i32 tractors = bc_make_ship_id(0) + PART_SHUTTLE_TRACTORS;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_spawn(0, SPECIES_SHUTTLE, 0.0f, 0.0f, 0.0f) &&
          send_spawn(1, SPECIES_GALAXY, 0.0f, 36.0f, 48.0f));
    EVENTUALLY(seen(1, 0) && seen(2, 0));
    CHECK(send_start_firing(0, PART_SHUTTLE_TRACTORS, bc_make_ship_id(1), AIM_HULL));
    lab_pump(500);
    for (int i = 0; i < 3; i++) CHECK(g_let_go[i] == 0);
    u8 off[24];             /* its only projector cannot be hit, but switched off */
    bc_buffer_t b;
    bc_buf_init(&b, off, sizeof(off));
    CHECK(bc_buf_write_u8(&b, BC_OP_SUBSYS_STATUS) && bc_buf_write_i32(&b, 0x104) &&
          bc_buf_write_i32(&b, BC_EVENT_SUBSYS_STATUS) && bc_buf_write_i32(&b, 0) &&
          bc_buf_write_i32(&b, tractors) && bc_buf_write_u8(&b, 0) &&
          test_client_send_reliable(&g_lab.c[0], off, (int)b.pos));
    EVENTUALLY(g_let_go[0] == tractors && g_let_go[1] == tractors &&
               g_let_go[2] == tractors);
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* 500 damage out of a Galaxy's 4000 stern shield is 32 of 255, whoever fires. */
TEST(torpedo_hits_its_target)
{
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(2));
    CHECK(line_up_for_a_shot());
    EVENTUALLY(seen(0, 1) && seen(2, 1) && seen(2, 1)->shields_seen);

    CHECK(send_torpedo(0, bc_make_ship_id(1), AIM_HULL));
    lab_pump(1000);
    CHECK(stern_loss(2) == 0);          /* still on its way */
    EVENTUALLY(stern_loss(0) > 0 && stern_loss(2) > 0);
    CHECK(stern_loss(2) >= 28 && stern_loss(2) <= 33);
    CHECK(worst_condition(2, 1) == 255 && worst_condition(2, 0) == 255);
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* Two shots that were held up on the way arrive together; both count. */
TEST(torpedoes_that_arrive_together_all_hit)
{
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(2));
    CHECK(line_up_for_a_shot());
    EVENTUALLY(seen(0, 1) && seen(2, 1) && seen(2, 1)->shields_seen);

    CHECK(send_torpedo(0, bc_make_ship_id(1), AIM_HULL));
    CHECK(send_torpedo(0, bc_make_ship_id(1), AIM_HULL));
    EVENTUALLY(stern_loss(2) >= 56);
    CHECK(stern_loss(2) <= 66);
cleanup:
    FINISH();
}

/* A Vor'cha's two cannons fire at the same moment. Each bolt takes its time, and does
 * half of a Disruptor's 400: together 25.5 of 255. */
TEST(both_pulses_of_a_pair_hit)
{
    enum { PART_CANNON = 7 };
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(2));
    CHECK(send_spawn(0, SPECIES_VORCHA, 0.0f, 0.0f, 0.0f));
    CHECK(send_spawn(1, SPECIES_GALAXY, 0.0f, 18.0f, 24.0f));
    CHECK(send_absolute(0, 0.0f, 0.0f, 0.0f) && send_absolute(1, 0.0f, 18.0f, 24.0f));
    EVENTUALLY(seen(0, 1) && seen(2, 1) && seen(2, 1)->shields_seen);

    for (int i = 0; i < 2; i++) {
        u8 msg[] = { 0x1A, 0, 0, 0, 0, 0x02, 0x00, 0x4C, 0x65, 0x03, 0, 0, 0, 0 };
        i32 cannon = bc_make_ship_id(0) + PART_CANNON + i, target = bc_make_ship_id(1);
        memcpy(msg + 1, &cannon, 4);
        memcpy(msg + 10, &target, 4);
        CHECK(test_client_send_reliable(&g_lab.c[0], msg, (int)sizeof(msg)));
    }
    lab_pump(300);
    CHECK(stern_loss(2) == 0);
    EVENTUALLY(stern_loss(2) >= 23);
    CHECK(stern_loss(2) <= 27);
cleanup:
    FINISH();
}

/* Condition of one of ship 1's top-level systems as viewer sees it. The entry
 * numbers are the Galaxy's. */
enum { GAL_HULL = 0, GAL_CORE = 1, GAL_SHIELDS = 2, GAL_SENSORS = 3, GAL_BRIDGE = 9 };

static int condition(int viewer, int entry)
{
    const rc_ship_t *s = seen(viewer, 1);
    return s && s->entry_seen[entry] ? s->entry_cond[entry][0] : -1;
}

static bool fire_torpedoes(int n, aim_t aim)
{
    for (int i = 0; i < n; i++) {
        if (!send_torpedo(0, bc_make_ship_id(1), aim)) return false;
        lab_pump(400);
    }
    return true;
}

static int times_announced(int viewer, i32 system)
{
    int n = 0;
    for (int i = 0; i < g_repairs[viewer].n; i++)
        n += g_repairs[viewer].system[i] == system;
    return n;
}

/* Once the shield facing the shooter is gone, a shot stops at the hull. There it hurts
 * the hull and what is close behind, not what it was aimed at deep inside. */
TEST(shots_hurt_what_is_behind_the_hull_they_meet)
{
    enum { CORE_PART = 2, BRIDGE_PART = 31 };
    bool failed = false;
    CHECK(lab_start());
    for (int i = 0; i < 3; i++) CHECK(lab_join(i));
    CHECK(send_onlooker(2));
    CHECK(line_up_for_a_shot());
    EVENTUALLY(seen(0, 1) && seen(2, 1) && seen(2, 1)->shields_seen);

    /* 5000 damage at a 4000 stern shield. From dead astern the hull is met at its stern
     * end, a ship's width behind the warp core it is aimed at. */
    CHECK(fire_torpedoes(10, AIM_HULL));
    lab_pump(WC_HEALTH_CYCLE_MS + 1000);
    CHECK(condition(2, GAL_HULL) < 255 && condition(2, GAL_HULL) > 200);
    CHECK(condition(2, GAL_CORE) == 255 && condition(2, GAL_BRIDGE) == 255);
    CHECK(condition(2, GAL_SENSORS) == 255 && condition(2, GAL_SHIELDS) == 255);

    /* On its way to the bridge a beam from astern meets the back of the saucer, with the
     * shield generator right behind. One bank fires at a time, and chance says which is
     * first: from some of them the generator is just out of reach, and it takes the next
     * one, 6 s later. */
    int hull = condition(2, GAL_HULL);
    CHECK(send_start_firing(0, PART_PHASERS, bc_make_ship_id(1), AIM_UNDER_BRIDGE));
    EVENTUALLY(condition(2, GAL_HULL) < hull);
    EVENTUALLY_IN(2 * WC_PHASER_MS, condition(0, GAL_SHIELDS) < 250 &&
                                condition(2, GAL_SHIELDS) < 250);
    CHECK(send_stop_firing(0, PART_PHASERS));
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(condition(2, GAL_BRIDGE) == 255 && condition(2, GAL_SENSORS) == 255);
    CHECK(same_health(0, 2, 1));
    CHECK(times_announced(1, bc_make_ship_id(1) + CORE_PART) == 0);
    CHECK(times_announced(1, bc_make_ship_id(1) + BRIDGE_PART) == 0);

    /* So the ship is lost with its hull. */
    for (int i = 0; i < 40 && !seen(2, 1)->exploding; i++)
        CHECK(fire_torpedoes(1, AIM_HULL));
    EVENTUALLY(seen(2, 1)->exploding);
    lab_pump(WC_HEALTH_CYCLE_MS);
    CHECK(condition(2, GAL_HULL) == 0 && condition(2, GAL_CORE) == 255);
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* The bit, in both directions, for someone who is there and someone who joins
 * later. Owners repeat it in every full update. */
TEST(cloak_reaches_observers)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_BIRD_OF_PREY, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    CHECK(send_cloak_bit(0, true));
    EVENTUALLY(seen(1, 0)->cloak_bit == 1);

    CHECK(lab_join(2));
    CHECK(send_onlooker(2));
    EVENTUALLY(seen(2, 0));
    CHECK(send_cloak_bit(0, true));
    EVENTUALLY(seen(2, 0)->cloak_bit == 1);

    CHECK(send_cloak_bit(0, false));
    EVENTUALLY(seen(1, 0)->cloak_bit == 0 && seen(2, 0)->cloak_bit == 0);
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* The original's host tells everybody, the owner too, that the cloaking device switched
 * and the shields went off with it, ahead of the update that shows the ship so; the
 * shields come on again a second after the decloak is over. The Vor'cha's are systems
 * 0x40000012 and 0x40000001 of the first ship, as caught from the original. Power running
 * out and damage reach the server as the owner's bit dropping, the same way. */
TEST(a_cloak_switching_is_announced)
{
    bool failed = false;
    i32 device = 0x40000012, shields = 0x40000001;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_VORCHA, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    CHECK(send_cloak_bit(0, true));
    EVENTUALLY(seen(1, 0)->cloak_bit == 1);
    EVENTUALLY(g_switches[0].n == 2 && g_switches[1].n == 2);
    CHECK(!g_switches[1].update_first);
    for (int i = 0; i < 2; i++) {
        CHECK(g_switches[i].system[0] == device && g_switches[i].on[0] == 1);
        CHECK(g_switches[i].system[1] == shields && g_switches[i].on[1] == 0);
    }

    CHECK(send_cloak_bit(0, true));             /* said again, as owners do */
    lab_pump(5200);                             /* the cloak is fully up */
    CHECK(g_switches[0].n == 2 && g_switches[1].n == 2);

    CHECK(send_cloak_bit(0, false));
    EVENTUALLY(g_switches[0].n == 3 && g_switches[1].n == 3);
    lab_pump(4000);                             /* still coming out */
    CHECK(g_switches[0].n == 3 && g_switches[1].n == 3);
    SETTLES(g_switches[0].n == 4 && g_switches[1].n == 4);
    for (int i = 0; i < 2; i++) {
        CHECK(g_switches[i].system[2] == device && g_switches[i].on[2] == 0);
        CHECK(g_switches[i].system[3] == shields && g_switches[i].on[3] == 1);
    }

    /* A ship with no such device: nothing to tell. */
    CHECK(send_cloak_bit(1, true));
    lab_pump(600);
    CHECK(g_switches[0].n == 4 && g_switches[1].n == 4);
    CHECK(clean_decode());
cleanup:
    FINISH();
}

/* Whoever shoots is seen, also when its client goes on saying that it is cloaked. */
TEST(a_shot_ends_the_cloak_for_everyone)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_BIRD_OF_PREY, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    CHECK(send_cloak_bit(0, true));
    EVENTUALLY(seen(1, 0)->cloak_bit == 1);
    lab_pump((int)(BC_CLOAK_TRANSITION_TIME * 1000.0f) + 500);
    g_tube_part = 8;                            /* a Bird of Prey's */
    CHECK(send_torpedo(0, bc_make_ship_id(1), AIM_HULL));
    g_tube_part = PART_TUBE;
    EVENTUALLY(seen(1, 0)->cloak_bit == 0);
    for (int i = 0; i < 5; i++) {
        CHECK(send_cloak_bit(0, true));
        lab_pump(200);
        CHECK(seen(1, 0)->cloak_bit == 0);
    }
    /* The server's cloak is over, but the shields wait for the owner's word. */
    lab_pump((int)((BC_CLOAK_TRANSITION_TIME + BC_CLOAK_SHIELD_DELAY) * 1000.0f));
    CHECK(g_switches[1].n == 2);
    /* A proper new cloak is one again. */
    CHECK(send_cloak_bit(0, false));
    EVENTUALLY(g_switches[1].n == 4);
    CHECK(g_switches[1].on[2] == 0 && g_switches[1].on[3] == 1);
    CHECK(send_cloak_bit(0, true));
    EVENTUALLY(seen(1, 0)->cloak_bit == 1);
cleanup:
    FINISH();
}

TEST(ship_without_a_cloak_stays_visible)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, 0.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0));
    CHECK(send_cloak_bit(0, true));
    lab_pump(300);
    CHECK(seen(1, 0)->cloak_bit != 1);
cleanup:
    FINISH();
}

/* A real session, sent again by a test client. At several points an onlooker
 * must see the ship where the real client had it. */
TEST(replayed_stock_flight_looks_right)
{
    bool failed = false, bad = false;
    static rc_world_t truth;
    sp_packet_t p;
    int sent = 0;
    FILE *fp = fopen(SP_FILE, "r");
    memset(&truth, 0, sizeof(truth));
    CHECK(fp != NULL);
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    while (sp_next(fp, &p, &bad)) {
        if (p.session != 2) continue;
        if (p.data[0] == 0x03) {
            rc_on_message(&truth, p.data, p.len);
            const rc_ship_t *s = rc_find_ship(&truth, bc_make_ship_id(0));
            CHECK(s != NULL);
            CHECK(send_spawn(0, s->species, s->pos[0], s->pos[1], s->pos[2]));
            EVENTUALLY(seen(1, 0));
        }
        if (p.data[0] != 0x1C) continue;
        rc_on_message(&truth, p.data, p.len);
        CHECK(test_client_send_unreliable(&g_lab.c[0], p.data, p.len));
        if (++sent % 60 != 0) continue;

        /* What the onlooker sees is the server's copy, which trails the ship and
         * needs a while to catch up on 60 updates sent at once. From here on the
         * ship flies straight, so that is a line to end up on. */
        const rc_ship_t *want = rc_find_ship(&truth, bc_make_ship_id(0));
        bool matched = false;
        for (int tries = 0; tries < 500 && !matched; tries++) {
            lab_pump(20);
            const rc_ship_t *copy = seen(1, 0);
            f32 along = 0.0f, line[3];
            for (int k = 0; k < 3; k++)
                along += (copy->pos[k] - want->pos[k]) * want->fwd[k];
            for (int k = 0; k < 3; k++)
                line[k] = want->pos[k] + want->fwd[k] * along;
            matched = near3(copy->pos, line, 1.0f) &&
                      near3(copy->fwd, want->fwd, 0.05f) &&
                      near3(copy->up, want->up, 0.05f);
        }
        if (!matched) printf("\n    after %d updates: x %.1f, want %.1f\n    ",
                             sent, seen(1, 0)->pos[0], want->pos[0]);
        CHECK(matched);
    }
    CHECK(!bad && sent == 337);
    CHECK(clean_decode());
cleanup:
    if (fp) fclose(fp);
    FINISH();
}

/* As a stock host sends it: the whole position once a second, and an offset from
 * that one in between, if the ship moved. */
TEST(positions_go_whole_once_a_second)
{
    bool failed = false;
    CHECK(lab_start());
    CHECK(lab_join(0) && lab_join(1));
    CHECK(send_onlooker(1));
    CHECK(send_spawn(0, SPECIES_GALAXY, 10.0f, 0.0f, 0.0f));
    EVENTUALLY(seen(1, 0) != NULL);
    CHECK(send_absolute(0, 10.0f, 0.0f, 0.0f));
    SETTLES(sees_ship_at(1, 0, 10.0f, 0.0f, 0.0f));

    memset(g_moves, 0, sizeof(g_moves));
    lab_pump(3000);                             /* at rest */
    CHECK(g_moves[1].whole >= 2 && g_moves[1].whole <= 4);
    CHECK(g_moves[1].offset <= 1);

    memset(g_moves, 0, sizeof(g_moves));
    for (int step = 1; step <= 20; step++) {
        CHECK(send_delta_x(0, 0.5f * (f32)step));
        lab_pump(100);
    }
    CHECK(g_moves[1].whole >= 1 && g_moves[1].whole <= 3);
    CHECK(g_moves[1].offset >= 12);
    SETTLES(sees_ship_at(1, 0, 20.0f, 0.0f, 0.0f));

    /* Someone who joins now is shown the right place at once. */
    CHECK(lab_join(2));
    CHECK(send_onlooker(2));
    EVENTUALLY(seen(2, 0) != NULL);
    lab_pump(300);
    CHECK(sees_ship_at(2, 0, 20.0f, 0.0f, 0.0f));
    CHECK(clean_decode());
cleanup:
    FINISH();
}

TEST_MAIN_BEGIN()
    RUN(observers_match_owner);
    RUN(delta_offsets_from_last_absolute);
    RUN(delta_after_spawn_offsets_from_spawn);
    RUN(damage_looks_the_same_to_everyone);
    RUN(late_joiner_sees_the_same_world);
    RUN(leaving_ends_ship_and_player);
    RUN(rejoining_player_is_seen_once);
    RUN(a_report_hurts_only_its_own_ship);
    RUN(every_report_counts);
    RUN(only_a_server_that_stood_still_is_excused);
    RUN(collision_death_is_told_like_stock);
    RUN(damaged_systems_go_on_the_repair_list);
    RUN(held_phasers_hurt_until_released);
    RUN(tractor_beam_drains_the_battery);
    RUN(tractor_beam_ends_for_everyone_with_its_system);
    RUN(torpedo_hits_its_target);
    RUN(torpedoes_that_arrive_together_all_hit);
    RUN(both_pulses_of_a_pair_hit);
    RUN(shots_hurt_what_is_behind_the_hull_they_meet);
    RUN(cloak_reaches_observers);
    RUN(ship_without_a_cloak_stays_visible);
    RUN(a_cloak_switching_is_announced);
    RUN(a_shot_ends_the_cloak_for_everyone);
    RUN(replayed_stock_flight_looks_right);
    RUN(positions_go_whole_once_a_second);
    RUN(late_updates_do_not_undo_newer_ones);
    RUN(two_players_do_not_share_a_name);
    RUN(long_names_stay_apart_too);
    RUN(a_ship_is_somewhere);
TEST_MAIN_END()
