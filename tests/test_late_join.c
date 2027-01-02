#include "test_util.h"
#include "event_message.h"
#include "openbc/script_order.h"
#include "openbc/tick.h"
#include "openbc/opcodes.h"
#include "openbc/hull.h"
#include "openbc/log.h"
#include <math.h>
#include "openbc/game_builders.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_dock.h"
#include "openbc/server_door.h"
#include "openbc/server_handshake.h"
#include "openbc/server_mode.h"
#include "openbc/ship_power.h"
#include "openbc/server_state.h"
#include "openbc/client_transport.h"
#include "openbc/client_fix.h"
#include "openbc/checksum.h"
#include "openbc/server_send.h"
#include "openbc/log.h"
#include "server_captains.h"
#include "server_rotation.h"
#include "server_console.h"
#include "server_gunnery.h"
#include "server_ships.h"
#include "server_updates.h"
#include <string.h>
#include <stdio.h>
#include "openbc/telemetry.h"

#ifdef _WIN32
#  include <direct.h>
#  define make_dir(path) _mkdir(path)
#else
#  include <sys/stat.h>
#  define make_dir(path) mkdir(path, 0755)
#endif

/*
 * What a player who joins is told of the holes in the hulls, with the server's own
 * code in this process.
 */

/* One player with a ship, and one who joins. */
static void one_ship(void)
{
    for (int i = 0; i < BC_MAX_PLAYERS; i++) {
        bc_reliable_clear(&g_peers.peers[i].reliable_out);
        bc_reliable_clear(&g_peers.peers[i].system_out);
    }
    bc_forget_ship_numbers();
    memset(&g_peers, 0, sizeof(g_peers));
    memset(g_holes, 0, sizeof(g_holes));
    for (int i = 0; i < BC_MAX_PLAYERS; i++) bc_forget_seat_wrecks(i);  /* of earlier tests */
    bc_torpedo_mgr_init(&g_torpedoes);
    g_base_lost = false;
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[1].has_ship = true;
    g_peers.peers[1].ship.alive = true;
    g_peers.peers[1].ship.object_id = 0x3fffffff;
    g_peers.peers[2].state = PEER_IN_GAME;
}

static void mission1(void);     /* below */

/* Two ships at the same spot bump only when they are in one place of the map. */
TEST(ships_in_different_places_do_not_bump)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    for (int i = 1; i <= 2; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        p->class_index = 0;
        bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0,
                     0x3fffffff + i, (u8)i, 0);
        p->has_ship = true;
    }
    g_peers.peers[2].ship.pos.x = 0.1f;
    g_peers.peers[1].ship.speed = 5.0f;     /* not both at rest */
    g_peers.peers[1].ship.vel.y = 5.0f;
    g_collision_dmg = true;

    g_peers.peers[2].ship.place = 2;
    const bc_vec3_t before = g_peers.peers[1].ship.vel;
    bc_updates_bounce(0.033f);
    ASSERT(memcmp(&g_peers.peers[1].ship.vel, &before, sizeof(before)) == 0);

    g_peers.peers[2].ship.place = 0;
    bc_updates_bounce(0.033f);
    ASSERT(memcmp(&g_peers.peers[1].ship.vel, &before, sizeof(before)) != 0);

    /* Touching, then apart by place, then together again at rest: they are not still
     * taken to be touching. */
    g_peers.peers[2].ship.place = 2;
    bc_updates_bounce(0.033f);
    for (int i = 1; i <= 2; i++) {
        bc_ship_state_t *ship = &g_peers.peers[i].ship;
        ship->speed = 0.0f;
        ship->vel = ship->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    }
    g_peers.peers[2].ship.place = 0;
    bc_updates_bounce(0.033f);
    ASSERT(memcmp(&g_peers.peers[1].ship.vel, &(bc_vec3_t){ 0.0f, 0.0f, 0.0f },
                  sizeof(bc_vec3_t)) == 0);
}

/* A warp changes a ship's place, never the region named in the message it was made
 * with: who warps meets a ship made where they arrive. */
TEST(a_ship_made_here_and_one_warped_here_meet)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    bool damaged;
    ASSERT(bc_world_load(&g_world, "data/vanilla-1.1", 8, &damaged));
    ASSERT(g_world.place_count > 1);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    /* 1 was made in the place the map starts in and has warped; 2 was made there. */
    for (int i = 1; i <= 2; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        bc_player_id_take(&g_player_ids, i, 0);
        p->class_index = 0;
        bc_ship_init(&p->ship, cls, 0, bc_make_ship_id(i - 1), (u8)i, 0);
        p->has_ship = true;
        p->ship.place = (u8)(i - 1);        /* the region its create names */
        u8 create[512];
        int len = bc_ship_build_create(&p->ship, cls, NULL, true, "Mine",
                                       g_world.places[i - 1], create, sizeof(create));
        ASSERT(len > 0);
        memcpy(p->spawn_payload, create, (size_t)len);
        p->spawn_len = len;
        p->ship.place = 1;
    }
    for (int i = 1; i <= 2; i++) {
        bc_updates_new_ship(i);
        bc_outbox_init(&g_peers.peers[i].outbox);
    }
    const int empty = g_peers.peers[1].outbox.pos;

    /* Each is told of its own ship and of the other: more than of its own alone. */
    g_game_time += 10.0f;
    bc_updates_tick();
    const int both[2] = { g_peers.peers[1].outbox.pos, g_peers.peers[2].outbox.pos };
    for (int i = 1; i <= 2; i++) {
        bc_peer_t *other = &g_peers.peers[3 - i];
        bc_updates_new_ship(1);
        bc_updates_new_ship(2);
        bc_outbox_init(&g_peers.peers[i].outbox);
        other->has_ship = false;
        g_game_time += 10.0f;
        bc_updates_tick();
        const int alone = g_peers.peers[i].outbox.pos;
        other->has_ship = true;
        ASSERT(alone > empty);
        ASSERT(both[i - 1] > alone);
    }

    /* They run into each other. */
    g_peers.peers[2].ship.pos = g_peers.peers[1].ship.pos;
    g_peers.peers[2].ship.pos.x += 0.1f;
    g_peers.peers[1].ship.speed = 5.0f;
    g_peers.peers[1].ship.vel.y = 5.0f;
    g_collision_dmg = true;
    const bc_vec3_t before = g_peers.peers[1].ship.vel;
    bc_updates_bounce(0.033f);
    ASSERT(memcmp(&g_peers.peers[1].ship.vel, &before, sizeof(before)) != 0);

    /* A torpedo of the one that warped is named where it flies. */
    bc_torpedo_mgr_init(&g_torpedoes);
    g_torpedoes.torpedoes[0].active = true;
    bc_torpedo_launched(0, 1);
    ASSERT_EQ_INT((int)strlen(g_world.places[1]), g_torpedoes.torpedoes[0].system_len);

    /* The wreck of either is still seen burning by the other. */
    for (int gone = 1; gone <= 2; gone++) {
        bc_peer_t *p = &g_peers.peers[gone], *viewer = &g_peers.peers[3 - gone];
        const bc_ship_state_t kept = p->ship;
        p->has_ship = false;
        p->ship.alive = false;
        bc_outbox_init(&viewer->outbox);
        g_game_time += 10.0f;
        bc_updates_tick();
        const int alone = viewer->outbox.pos;
        p->ship.dying_time = 5.0f;
        bc_updates_keep_wreck(gone);
        p->ship.dying_time = 0.0f;
        bc_updates_new_ship(3 - gone);
        bc_outbox_init(&viewer->outbox);
        g_game_time += 10.0f;
        bc_updates_tick();
        ASSERT(viewer->outbox.pos > alone);
        bc_updates_drop_wreck(-1);
        p->ship = kept;
        p->has_ship = true;
    }
}

static f32 wreck_shields(void)
{
    int class_index;
    const bc_ship_state_t *s = bc_updates_left_wreck(0, &class_index);
    f32 sum = 0.0f;
    for (int i = 0; s && i < 6; i++) sum += s->shield_hp[i];
    return sum;
}

/* The wreck of somebody who has left stays in the way, as on the original: torpedoes,
 * pulse and beams meet it and wear it down, though the seat is empty. */
TEST(shots_meet_the_wreck_somebody_left)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    memset(&g_world, 0, sizeof(g_world));
    bc_updates_drop_wreck(-1);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    for (int i = 1; i <= 2; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        p->class_index = 0;
        bc_ship_init(&p->ship, cls, 0, bc_make_ship_id(i - 1), (u8)i, 0);
        p->has_ship = true;
    }
    bc_peer_t *leaver = &g_peers.peers[2];
    bc_ship_place(&leaver->ship, 0.0f, 30.0f, 0.0f);
    const i32 id = leaver->ship.object_id;
    leaver->has_ship = false;
    leaver->ship.alive = false;
    leaver->ship.dying_time = 60.0f;
    bc_updates_keep_wreck(2);
    memset(leaver, 0, sizeof(*leaver));         /* gone, the seat empty */

    const bc_vec3_t from = { 0.0f, 0.0f, 0.0f }, to = { 0.0f, 100.0f, 0.0f };
    i32 met = 0;
    bc_vec3_t point;
    ASSERT(bc_torpedo_meet(1, -1, 0, from, to, &met, &point, NULL));
    ASSERT_EQ_INT(id, met);
    ASSERT(!bc_torpedo_meet(1, id, 0, from, to, &met, &point, NULL));  /* not its own */
    /* Who left it, back with a new ship, shoots it like any other. */
    ASSERT(bc_torpedo_meet(2, id + 1, 0, (bc_vec3_t){ 0.0f, 100.0f, 0.0f }, from, &met, &point,
                           NULL));
    ASSERT_EQ_INT(id, met);
    bc_torpedo_target_t target;
    ASSERT(bc_torpedo_target(id, from, &target, NULL));

    const f32 fresh = wreck_shields();
    bc_torpedo_t torpedo;
    memset(&torpedo, 0, sizeof(torpedo));
    torpedo.shooter_slot = 1;
    torpedo.target_id = id;
    torpedo.damage = 500.0f;
    torpedo.damage_radius = 0.2f;
    torpedo.pos = (bc_vec3_t){ 0.0f, 40.0f, 0.0f };
    torpedo.from = (bc_vec3_t){ 0.0f, 10.0f, 0.0f };
    bc_torpedo_hit(&torpedo, id, point, NULL);
    const f32 struck = wreck_shields();
    ASSERT(struck < fresh);

    bc_ship_state_t *shooter = &g_peers.peers[1].ship;
    shooter->phaser_target_id = id;
    for (int i = 0; i < 30; i++) bc_phaser_hold_step(1, 0.1f);
    ASSERT(shooter->phaser_target_id == id);    /* not let go of */
    ASSERT(wreck_shields() < struck);

    bc_updates_drop_wreck(-1);
    ASSERT(!bc_torpedo_meet(1, -1, 0, from, to, &met, &point, NULL));
    ASSERT(!bc_torpedo_target(id, from, &target, NULL));
}

/* A docked ship meets nothing, and a contact it had is forgotten whichever of the two
 * has the lower slot. */
TEST(docking_forgets_a_contact_in_either_slot_order)
{
    for (int docked = 1; docked <= 2; docked++) {
        const int other = 3 - docked;
        one_ship();
        g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
        ASSERT(g_registry_loaded);
        for (int i = 1; i <= 2; i++) {
            bc_peer_t *p = &g_peers.peers[i];
            p->class_index = 0;
            bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0,
                         0x3fffffff + i, (u8)i, 0);
            p->has_ship = true;
        }
        bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
        base->has_ship = true;
        base->ship.alive = true;
        base->ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
        base->ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
        snprintf(base->name, sizeof(base->name), "%s", BC_DOCK_STATION);
        g_stations = true;
        bc_dock_reset();
        bc_vec3_t at;
        u8 place;
        ASSERT(bc_dock_point(&at, &place));
        g_collision_dmg = true;

        bc_ship_state_t *a = &g_peers.peers[docked].ship, *b = &g_peers.peers[other].ship;
        a->pos = b->pos = at;
        a->pos.x += BC_DOCK_REACH + 1.0f;       /* they touch beside the dock */
        b->pos = a->pos;
        b->pos.x += 0.1f;
        a->speed = 5.0f;
        a->vel.y = 5.0f;
        const bc_ship_state_t met_a = *a, met_b = *b;
        a->place = b->place + 1;                /* nothing left from the test before */
        bc_updates_bounce(0.033f);
        *a = met_a;
        bc_updates_bounce(0.033f);              /* a first meeting */
        const bc_vec3_t anew = a->vel;
        a->pos = at;                            /* one is at the dock */
        ASSERT(bc_dock_inside(docked) && !bc_dock_inside(other));
        bc_updates_bounce(0.033f);
        *a = met_a;                             /* out again, and they meet as before */
        *b = met_b;
        bc_updates_bounce(0.033f);
        ASSERT(memcmp(&a->vel, &anew, sizeof(anew)) == 0);
        g_stations = false;
        base->has_ship = false;
    }
}

/* The original's ship is still there to be shot until its host moves it to the warp set,
 * 3.5 s after the warp begins; a beam is not, see stop_beams_of_warp(). */
TEST(shots_reach_a_ship_for_the_first_seconds_of_its_warp)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = 0;
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0, bc_make_ship_id(0), 1, 0);
    p->has_ship = true;
    const bc_vec3_t from = { 0.0f, -50.0f, 0.0f }, to = { 0.0f, 50.0f, 0.0f };
    i32 met = -1;
    bc_vec3_t point;

    bc_ship_warp(&p->ship, 1, 5.0f);
    ASSERT(bc_torpedo_meet(2, -1, 0, from, to, &met, &point, NULL));
    ASSERT_EQ_INT(p->ship.object_id, met);
    bc_ship_warp_tick(&p->ship, BC_WARP_GONE_AFTER - 0.1f);
    ASSERT(bc_torpedo_meet(2, -1, 0, from, to, &met, &point, NULL));
    bc_ship_warp(&p->ship, 1, 5.0f);                /* said again: no fresh time */
    bc_ship_warp_tick(&p->ship, 0.2f);
    ASSERT(!bc_torpedo_meet(2, -1, 0, from, to, &met, &point, NULL));
}

/* The original's tractor beam takes the nearest ship on its line in the set
 * (TractorBeamProjector::FindHitObject), and a warping ship is still there until it
 * flies off: until then it stands in another's beam. */
TEST(a_warping_ship_stands_in_a_tractor_beam_for_its_first_seconds)
{
    one_ship();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    int species = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, species);
    for (int slot = 1; slot <= 3; slot++) {
        bc_peer_t *p = &g_peers.peers[slot];
        p->class_index = species;
        bc_ship_init(&p->ship, cls, species, 0x3fffffff + (slot - 1) * 0x40000, (u8)slot, 0);
        p->state = PEER_IN_GAME;
        p->has_ship = true;
    }
    bc_ship_state_t *holder = &g_peers.peers[1].ship, *held = &g_peers.peers[3].ship;
    bc_ship_place(&g_peers.peers[2].ship, 0.0f, 20.0f, 0.0f);   /* the warper, between */
    bc_ship_place(held, 0.0f, 40.0f, 0.0f);
    holder->tractor_target_id = held->object_id;

    bc_ship_warp(&g_peers.peers[2].ship, 1, 5.0f);
    held->speed = 5.0f;
    held->vel = (bc_vec3_t){ 5.0f, 0.0f, 0.0f };
    bc_tractor_hold_step(1, 0.1f);
    ASSERT(held->speed == 5.0f);
    bc_ship_warp_tick(&g_peers.peers[2].ship, BC_WARP_GONE_AFTER + 0.1f);
    bc_tractor_hold_step(1, 0.1f);
    ASSERT(held->speed < 5.0f);
    one_ship();
}

/* A warp as a stock client sends it: its own ship, the region's script, where to arrive
 * and the warp time. Until it is there the ship meets nothing; then it is in the other
 * place, where the planet of the place it left is not. */
TEST(a_warp_takes_the_ship_to_another_place)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    bool damaged;
    ASSERT(bc_world_load(&g_world, "data/vanilla-1.1", 8, &damaged));
    bc_player_id_take(&g_player_ids, 1, 0);
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = 0;
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0, bc_make_ship_id(0), 1, 0);
    p->has_ship = true;

    static const char name[] = "Systems.Albirea.Albirea1";
    const int n = (int)sizeof(name) - 1;
    u8 msg[64] = { BC_OP_START_WARP, 0x2a, 0x81, 0, 0, 0xed, 0, 0x80, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 4; i++) msg[13 + i] = (u8)((u32)p->ship.object_id >> (8 * i));
    msg[17] = (u8)n;
    memcpy(msg + 18, name, (size_t)n);
    const f32 warp_time = 5.0f;
    memcpy(msg + 18 + n + 12, &warp_time, 4);
    bc_handle_payload(1, msg, 34 + n);
    ASSERT_EQ_INT(BC_PLACE_WARPING, p->ship.place);

    /* Said again on the way, it arrives no later. */
    const f32 left = p->ship.warp_left;
    ASSERT(bc_world_step(1, 3.0f));
    bc_handle_payload(1, msg, 34 + n);
    ASSERT(p->ship.warp_left < left - 2.0f);
    p->ship.warp_left = left;

    /* Whoever joins on the way is not told of it, nor of anything that names it. */
    u8 create[512];
    int len = bc_ship_build_create(&p->ship, bc_registry_get_ship(&g_registry, 0), NULL, true,
                                   "Mine", "Albirea3", create, sizeof(create));
    ASSERT(len > 0);
    memcpy(p->spawn_payload, create, (size_t)len);
    p->spawn_len = len;
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    bc_reliable_clear(heard);
    ASSERT(!bc_send_ship_as_it_is(2, 1));
    u8 about[5] = { BC_OP_DESTROY_OBJ };
    memcpy(about + 1, &p->ship.object_id, 4);
    bc_queue_reliable(2, about, sizeof(about));
    ASSERT(heard->first == NULL);

    /* The game says where it arrives while the warp is still on: on the planet of the
     * place it left. */
    const bc_body_t *planet = NULL;
    for (int i = 0; i < g_world.body_count; i++)
        if (g_world.bodies[i].place == 0 && g_world.bodies[i].kind == BC_BODY_PLANET)
            planet = &g_world.bodies[i];
    ASSERT(planet != NULL);
    p->ship.told.pos = planet->pos;
    p->ship.pos = planet->pos;
    ASSERT(bc_world_step(1, 8.0f));
    ASSERT_EQ_INT(BC_PLACE_WARPING, p->ship.place);
    bc_reliable_clear(heard);
    ASSERT(bc_world_step(1, 1.0f));
    ASSERT_EQ_INT(1, p->ship.place);
    ASSERT(p->ship.alive);
    /* Who joined on the way gets the ship now, by name, in place of the notice. */
    int named = 0;
    for (int i = 0; heard->first && i + 5 <= heard->first->len; i++)
        if (memcmp(heard->first->data + i, "\x04" "Mine", 5) == 0) named = i;
    ASSERT(named > 0);
    for (const bc_reliable_entry_t *e = heard->first; e; e = e->next)
        ASSERT(e->len < 6 || e->data[5] != BC_OP_ENTER_SET);
    bc_forget_unseen(2);
    bc_reliable_clear(heard);
    p->ship.place = BC_PLACE_WARPING;
    p->ship.warp_left = 0.5f;
    ASSERT(bc_world_step(1, 1.0f));
    /* Everybody is told, as the original's host says it. */
    static const u8 arrival[] = { 0x1f, 0xff, 0xff, 0xff, 0x3f, 9, 0, 0, 0,
                                  'A', 'l', 'b', 'i', 'r', 'e', 'a', '1', 0 };
    ASSERT(heard->first != NULL);
    ASSERT_EQ_INT((int)sizeof(arrival) + 5, heard->first->len);    /* after the header */
    ASSERT(memcmp(heard->first->data + 5, arrival, sizeof(arrival)) == 0);

    /* Whoever joins now is told the ship where it is, not where it began. */
    len = bc_ship_build_create(&p->ship, bc_registry_get_ship(&g_registry, 0), NULL, true,
                               "Mine", "Albirea3", create, sizeof(create));
    ASSERT(len > 0);
    memcpy(p->spawn_payload, create, (size_t)len);
    p->spawn_len = len;
    bc_reliable_clear(heard);
    ASSERT(bc_send_ship_as_it_is(2, 1));
    ASSERT(heard->first != NULL);
    int at = 0;
    for (int i = 0; i + 9 <= heard->first->len; i++)
        if (memcmp(heard->first->data + i, "\x08" "Albirea1", 9) == 0) at = i;
    ASSERT(at > 0);

    /* Whoever asks or joins while its game still says (0,0,0) is given it on its way
     * in, and then where it was to arrive. */
    p->ship.told.pos = p->ship.pos_ref = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    const bc_vec3_t exit = { -51.0f, -86.0f, -30.0f };
    memcpy(msg + 18 + n, &exit, sizeof(exit));
    bc_handle_payload(1, msg, 34 + n);
    ASSERT(bc_world_step(1, 9.0f));
    ASSERT_EQ_INT(1, p->ship.place);
    ASSERT(p->ship.pos.x == exit.x);
    ASSERT(p->ship.pos.y < exit.y - 600.0f);
    ASSERT(p->ship.speed > 300.0f);
    /* A newcomer is not told that speed: its game would run the ship far on. */
    bc_reliable_clear(heard);
    bc_send_ship_as_it_is(2, 1);
    ASSERT(heard->first != NULL);
    f32 said_speed;
    memcpy(&said_speed, heard->first->data + 5 + 43, 4);    /* header, then the speed */
    ASSERT(said_speed == 0.0f);
    ASSERT(bc_world_step(1, 1.0f));
    ASSERT(p->ship.pos.y > exit.y - 400.0f && p->ship.pos.y < exit.y - 300.0f);
    ASSERT(bc_world_step(1, 2.0f));
    ASSERT(p->ship.pos.y == exit.y);
    ASSERT(p->ship.told.pos.y == exit.y);
    /* A position of (0,0,0), or one far from the fly-in as of a game still where it
     * was, or one of a game still on its way in, is not taken. The first at the end of
     * the fly-in is, and the server flies it no longer. */
    u8 update[] = { BC_OP_STATE_UPDATE, 0, 0, 0, 0, 0, 0, 0, 0, 0x01,
                    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    memcpy(update + 1, &p->ship.object_id, 4);
    f32 when = 100.0f;
    const bc_vec3_t said[] = { { 0.0f, 0.0f, 0.0f }, { 5000.0f, 4000.0f, 0.0f },
                               { -51.0f, -500.0f, -30.0f }, { -51.0f, -90.0f, -30.0f } };
    for (int i = 0; i < 4; i++) {
        when += 1.0f;
        memcpy(update + 5, &when, 4);
        memcpy(update + 10, &said[i], sizeof(said[i]));
        bc_handle_payload(1, update, sizeof(update));
        ASSERT((p->ship.fly_left > 0.0f) == (i < 3));
        ASSERT(p->ship.pos.y == (i < 3 ? exit.y : -90.0f));
    }
    /* Off the line, it is taken wherever it has got to. */
    p->ship.fly_left = 5.0f;
    when += 1.0f;
    memcpy(update + 5, &when, 4);
    const bc_vec3_t off = { 250.0f, -500.0f, -30.0f };
    memcpy(update + 10, &off, sizeof(off));
    bc_handle_payload(1, update, sizeof(update));
    ASSERT(p->ship.fly_left == 0.0f && p->ship.pos.x == off.x);

    /* A ship that leaves or dies in warp is never shown, and nothing that names it
     * arrives. A new ship of the seat's under the same number is seen. */
    p->ship.place = BC_PLACE_WARPING;
    bc_reliable_clear(heard);
    ASSERT(!bc_send_ship_as_it_is(2, 1));
    bc_queue_reliable(2, about, sizeof(about));
    ASSERT(heard->first == NULL);
    p->has_ship = false;                        /* its player is gone */
    p->spawn_len = 0;
    bc_ship_state_t next;
    bc_ship_init(&next, bc_registry_get_ship(&g_registry, 0), 0, p->ship.object_id, 0, 0);
    len = bc_ship_build_create(&next, bc_registry_get_ship(&g_registry, 0), NULL, true,
                               "Next", "Albirea3", create, sizeof(create));
    ASSERT(len > 0);
    bc_handle_payload(1, create, len);
    bc_queue_reliable(2, about, sizeof(about));
    ASSERT(heard->first != NULL);

    /* Gone to a map of an earlier round, it is not sent to a game that joins now. */
    p->ship.place = BC_MAX_PLACES;
    bc_reliable_clear(heard);
    bc_send_ship_as_it_is(2, 1);
    ASSERT(heard->first == NULL);
    memset(&g_world, 0, sizeof(g_world));
}

/* A ship taken in mid-warp stops its player's game, so every new round waits. */
static void warper(int slot, u8 place)
{
    bc_peer_t *p = &g_peers.peers[slot];
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    p->ship.alive = true;
    p->ship.place = place;
}

static void seconds(int n)
{
    for (int i = 0; i < n; i++) bc_next_round_tick(1.0f);
}

TEST(a_new_round_waits_for_a_ship_in_warp)
{
    one_ship();
    mission1();
    char why[128];
    bc_rotation_data("data/vanilla-1.1");
    bool damaged;
    ASSERT(bc_world_load(&g_world, "data/vanilla-1.1", 8, &damaged));
    g_system_index = 8;
    ASSERT(bc_rotation_set("8,1,9", false, why, sizeof(why)));

    warper(1, 0);                               /* nobody warps: at once */
    ASSERT(!bc_restart_round("test"));
    ASSERT_EQ_INT(1, g_system_index);
    g_system_index = 8;
    ASSERT(bc_rotation_set("8,1,9", false, why, sizeof(why)));

    warper(1, BC_PLACE_WARPING);
    ASSERT(bc_restart_round("test"));
    seconds(8);
    ASSERT_EQ_INT(8, g_system_index);
    warper(1, 1);                               /* out of warp */
    seconds(9);
    ASSERT_EQ_INT(8, g_system_index);           /* its game is given a while */
    seconds(2);
    ASSERT_EQ_INT(1, g_system_index);
    ASSERT(!g_game_ended);

    ASSERT(bc_rotation_set("", false, why, sizeof(why)));
    warper(1, BC_PLACE_WARPING);                /* the same map waits as well */
    ASSERT(bc_restart_round("test"));
    ASSERT(g_game_ended);
    seconds(30);
    warper(1, 0);
    seconds(9);
    ASSERT(g_game_ended);                       /* however long it has waited */
    seconds(2);
    ASSERT(!g_game_ended);
    memset(&g_world, 0, sizeof(g_world));
    g_system_index = 1;
}

static void teams(void);
static void leavers_torpedo(int victim, f32 damage);
static int told_of(int slot, u8 opcode);

/* How many "game over" (0x38) wait in a seat's game messages. */
static int ends(int to)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[to].reliable_out.first; e; e = e->next)
        if (e->data[5] == BC_MSG_END_GAME) n++;
    return n;
}

/* One of the server's own captains in warp has no game that could stop: the round goes
 * on at once, and is over at once for the people. */
TEST(a_captain_in_warp_holds_up_no_round)
{
    one_ship();
    mission1();
    warper(1, 0);
    warper(3, BC_PLACE_WARPING);
    g_peers.peers[3].captain = true;
    warper(4, BC_PLACE_WARPING);
    g_peers.peers[4].captain = true;
    seconds(1);
    ASSERT(!bc_restart_round("test"));          /* does not wait */
    ASSERT(!g_game_ended);
    warper(1, 0);
    warper(3, BC_PLACE_WARPING);
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    bc_end_round(BC_END_REASON_OVER, "test");
    ASSERT_EQ_INT(1, ends(1));
    ASSERT(!bc_restart_round("test"));
    ASSERT(!g_game_ended);
    for (int i = 3; i <= 4; i++) {
        bc_reliable_clear(&g_peers.peers[i].reliable_out);
        bc_reliable_clear(&g_peers.peers[i].system_out);
        memset(&g_peers.peers[i], 0, sizeof(g_peers.peers[i]));
    }
}

TEST(who_is_in_warp_hears_of_the_end_afterwards)
{
    one_ship();
    mission1();
    warper(1, BC_PLACE_WARPING);
    warper(2, 0);
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    bc_end_round(BC_END_REASON_OVER, "test");
    ASSERT(g_game_ended);
    ASSERT_EQ(ends(1), 0);
    ASSERT_EQ(ends(2), 1);
    seconds(3);
    warper(1, 0);
    seconds(9);
    ASSERT_EQ(ends(1), 0);
    seconds(2);
    ASSERT_EQ(ends(1), 1);
    ASSERT_EQ(ends(2), 1);
    ASSERT(!bc_restart_round("test"));
}

/* Where the first message of a kind waits in a seat's game messages, -1 if none does. */
static int place_of(int to, u8 op)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[to].reliable_out.first; e; e = e->next, n++)
        if (e->data[5] == op) return n;
    return -1;
}

static void end_on_a_warper(void)
{
    one_ship();
    mission1();
    bc_player_id_take(&g_player_ids, 1, 0);
    warper(1, BC_PLACE_WARPING);
    warper(2, 0);
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
}

TEST(a_held_end_goes_ahead_of_the_new_round)
{
    end_on_a_warper();
    ASSERT(bc_restart_round("test"));
    warper(1, 0);
    seconds(11);                                /* both fall due in the same tick */
    ASSERT(!g_game_ended);
    ASSERT_EQ(ends(1), 1);
    ASSERT(place_of(1, BC_MSG_END_GAME) >= 0);
    ASSERT(place_of(1, BC_MSG_END_GAME) < place_of(1, BC_MSG_RESTART));
}

TEST(a_held_end_waits_out_another_warp_and_is_nobody_elses)
{
    end_on_a_warper();
    bc_end_round(BC_END_REASON_OVER, "test");
    warper(1, 0);
    seconds(8);
    warper(1, BC_PLACE_WARPING);                /* again, before they heard */
    seconds(5);
    ASSERT_EQ(ends(1), 0);
    warper(1, 0);
    seconds(11);
    ASSERT_EQ(ends(1), 1);
    ASSERT(!bc_restart_round("test"));

    end_on_a_warper();
    bc_end_round(BC_END_REASON_OVER, "test");
    bc_player_id_take(&g_player_ids, 1, 0);     /* the seat changes hands */
    warper(1, 0);
    seconds(20);
    ASSERT_EQ(ends(1), 0);
    ASSERT(!bc_restart_round("test"));
}

TEST(what_happens_before_a_held_end_arrives_counts_for_nothing)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    end_on_a_warper();
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                 p->class_index, 0x4000000e, 1, 0);
    teams();
    g_team_mode = false;
    g_player_deaths[1] = 0;
    p->ship.place = BC_PLACE_WARPING;
    bc_end_round(BC_END_REASON_OVER, "test");
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    leavers_torpedo(1, 1000000.0f);
    const int deaths = g_player_deaths[1], told = told_of(2, BC_MSG_SCORE_CHANGE);
    seconds(11);
    const int heard = ends(1);
    ASSERT(!bc_restart_round("test"));
    ASSERT_EQ(deaths, 0);
    ASSERT_EQ(told, 0);
    ASSERT_EQ(heard, 1);
    ASSERT(!p->has_ship);                       /* nothing left for the next round */
}

/* In warp from one second of the wait to another. */
static bool from_to(int s, int from, int to) { return s >= from && s < to; }

TEST(who_warps_on_after_being_asked_not_to_is_removed)
{
    one_ship();
    mission1();
    for (int i = 1; i <= 4; i++) warper(i, 0);
    warper(1, BC_PLACE_WARPING);
    ASSERT(bc_restart_round("test"));
    /* The line comes at 45 s. 1 and 2 take turns before it, and 1 warps once more
     * just after; 3 begins as it is said and is long on the way; 4 begins 25 s after. */
    for (int s = 1; s < 90; s++) {
        warper(1, from_to(s, 1, 9) || from_to(s, 17, 25) || from_to(s, 33, 41) ||
                  from_to(s, 50, 54) ? BC_PLACE_WARPING : 0);
        warper(2, from_to(s, 9, 17) || from_to(s, 25, 33) || from_to(s, 41, 45)
                  ? BC_PLACE_WARPING : 0);
        warper(3, s >= 45 ? BC_PLACE_WARPING : 0);
        warper(4, from_to(s, 70, 78) ? BC_PLACE_WARPING : 0);
        seconds(1);
        ASSERT(g_game_ended);
        ASSERT(g_peers.peers[4].state >= PEER_IN_GAME);
    }
    seconds(2);
    ASSERT(g_peers.peers[4].state < PEER_IN_GAME);
    for (int i = 1; i <= 3; i++) ASSERT(g_peers.peers[i].state >= PEER_IN_GAME);
    seconds(60);
    ASSERT(g_game_ended);                       /* 3 is waited for, however long */
    ASSERT(g_peers.peers[3].state >= PEER_IN_GAME);
    warper(3, 0);
    seconds(11);
    ASSERT(!g_game_ended);
}

/* Who was not there when the others were asked, or could not be sent the line. */
TEST(only_who_was_asked_can_be_removed)
{
    one_ship();
    mission1();
    for (int i = 1; i <= 2; i++) warper(i, 0);
    warper(1, BC_PLACE_WARPING);                /* never out of it: the round waits */
    ASSERT(bc_restart_round("test"));
    static const u8 filler[200] = { BC_MSG_CHAT };
    while (bc_queue_reliable(2, filler, sizeof(filler))) {}    /* no room for the line */
    /* 3 and 4 come in at 50 s: 3 warps 5 s later, 4 warps 20 s later, as does 2. */
    for (int s = 1; s < 92; s++) {
        if (s >= 50) {
            warper(3, from_to(s, 55, 63) ? BC_PLACE_WARPING : 0);
            warper(4, from_to(s, 70, 78) ? BC_PLACE_WARPING : 0);
        }
        warper(2, from_to(s, 70, 78) ? BC_PLACE_WARPING : 0);
        seconds(1);
    }
    ASSERT(g_game_ended);
    ASSERT(g_peers.peers[4].state < PEER_IN_GAME);
    for (int i = 1; i <= 3; i++) ASSERT(g_peers.peers[i].state >= PEER_IN_GAME);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);          /* room again */
    seconds(11);
    warper(2, BC_PLACE_WARPING);
    seconds(1);
    ASSERT(g_peers.peers[2].state < PEER_IN_GAME);
    warper(1, 0);
    seconds(11);
    ASSERT(!g_game_ended);
}

/* How many announcements (0x17) of the player with that number wait in a seat's
 * game messages. */
static int announcements(int to, i32 number)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[to].reliable_out.first; e; e = e->next)
        if (e->data[5] == BC_OP_PLAYER_JOINED && e->data[e->len - 1] == (u8)number) n++;
    return n;
}

static void acknowledge_introductions(int slot)
{
    bc_reliable_queue_t *q = &g_peers.peers[slot].system_out;
    while (q->first) bc_reliable_ack(q, q->first->seq, -1);
    bc_announce_release(slot);
}

/* Seat 3 is introduced to the others, and then says it is ready. */
static i32 newcomer_in_seat_3(bool seen_by_1)
{
    one_ship();
    for (int i = 1; i <= 3; i++) {
        g_peers.peers[i].state = i < 3 ? PEER_IN_GAME : PEER_LOBBY;
        g_peers.peers[i].keepalive_len = 0;
        g_peers.peers[i].addr.ip = 0x0100007F;
        bc_player_id_take(&g_player_ids, i, 0);
    }
    const i32 number = bc_player_id_of(&g_player_ids, 3);
    for (int i = 1; i <= 3; i++) {                  /* each gives its name in turn */
        const u8 says[12] = { 0xC0, 0x01, 0, (u8)bc_player_id_of(&g_player_ids, i),
                              127, 0, 0, 1, (u8)('A' + i), 0, 0, 0 };
        bc_learn_identity(i, says, (int)sizeof(says));
        if (i < 3) acknowledge_introductions(1);
    }
    if (seen_by_1) acknowledge_introductions(1);
    acknowledge_introductions(3);
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, sizeof(ready));
    return number;
}

/* A client that reads of a player it has not been introduced to crashes, and the two
 * go in separate queues: a lost introduction must hold the announcement back. */
TEST(a_player_is_announced_only_after_the_introduction)
{
    i32 number = newcomer_in_seat_3(true);
    ASSERT_EQ(announcements(1, number), 1);             /* nothing lost: at once */
    ASSERT_EQ(announcements(3, number), 1);

    number = newcomer_in_seat_3(false);                 /* 1's introduction is lost */
    ASSERT_EQ(announcements(1, number), 0);
    ASSERT_EQ(announcements(3, number), 1);             /* nobody else waits */
    acknowledge_introductions(1);                       /* it got there after all */
    ASSERT_EQ(announcements(1, number), 1);
    bc_announce_release(1);
    ASSERT_EQ(announcements(1, number), 1);             /* once */

    number = newcomer_in_seat_3(false);
    bc_handle_peer_disconnect(3, false);                /* gone meanwhile */
    acknowledge_introductions(1);
    ASSERT_EQ(announcements(1, number), 0);

    number = newcomer_in_seat_3(false);                 /* never acknowledged, given up */
    ASSERT(g_peers.peers[1].system_out.first != NULL);
    bc_resend_overdue(1, g_peers.peers[1].system_out.first->first_ms +
                         BC_RELIABLE_GIVE_UP_MS + 1000);
    ASSERT(g_peers.peers[1].system_out.first == NULL);
    bc_announce_release(1);                             /* 1 answers something else */
    ASSERT_EQ(announcements(1, number), 0);
}

/* Notices in `to`'s queue that the player of this number has left or was thrown out. */
static int leaver_notices(int to, i32 number)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[to].system_out.first; e; e = e->next)
        n += (e->data[0] == BC_TRANSPORT_CONNECT_ACK && e->data[5] == (u8)number) ||
             (e->data[0] == BC_TRANSPORT_BOOT && e->data[6] == (u8)number);
    return n;
}

/* The player in seat `slot` acknowledges every game message. */
static void acknowledge_game(int slot)
{
    bc_reliable_queue_t *q = &g_peers.peers[slot].reliable_out;
    while (q->first) bc_reliable_ack(q, q->first->seq, q->first->part);
    bc_announce_release(slot);
}

/* Seat 3 loads while the others play; 1 and 2 are who they are to it. */
static void seat_3_loading_seen(bool by_1)
{
    one_ship();
    for (int i = 1; i <= 3; i++) {
        g_peers.peers[i].state = i < 3 ? PEER_IN_GAME : PEER_LOBBY;
        g_peers.peers[i].keepalive_len = 0;
        g_peers.peers[i].addr.ip = 0x0100007F;
        bc_player_id_take(&g_player_ids, i, 0);
    }
    for (int i = 1; i <= 3; i++) {
        const u8 says[12] = { 0xC0, 0x01, 0, (u8)bc_player_id_of(&g_player_ids, i),
                              127, 0, 0, 1, (u8)('A' + i), 0, 0, 0 };
        bc_learn_identity(i, says, (int)sizeof(says));
    }
    for (int i = by_1 ? 1 : 2; i <= 3; i++) acknowledge_introductions(i);
}

static void seat_3_loading(void)
{
    seat_3_loading_seen(true);
}

/* A leaver's notice stops a loading stock client in a window for good, as a ship does;
 * it is told once the client has acknowledged MissionInit. */
TEST(a_leaver_is_told_to_a_loading_player_after_mission_init)
{
    const u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    for (int thrown = 0; thrown < 2; thrown++) {
        seat_3_loading();
        const i32 number = bc_player_id_of(&g_player_ids, 1);
        if (thrown) bc_throw_out(1);
        bc_handle_peer_disconnect(1, false);
        ASSERT_EQ_INT(leaver_notices(2, number), 1 + thrown);   /* in game: at once */
        ASSERT_EQ_INT(leaver_notices(3, number), 0);
        bc_announce_release(3);
        ASSERT_EQ_INT(leaver_notices(3, number), 0);            /* in the lobby */
        bc_handle_payload(3, (u8 *)ready, (int)sizeof(ready));
        bc_announce_release(3);
        ASSERT_EQ_INT(leaver_notices(3, number), 0);            /* MissionInit on its way */
        acknowledge_game(3);
        ASSERT_EQ_INT(leaver_notices(3, number), 1);
        acknowledge_game(3);
        ASSERT_EQ_INT(leaver_notices(3, number), 1);            /* once */
    }
}

/* Its number names nobody else while the notice waits: it would take that one away. */
TEST(a_number_with_a_notice_waiting_is_not_given_out)
{
    seat_3_loading();
    const i32 number = bc_player_id_of(&g_player_ids, 1);
    bc_handle_peer_disconnect(1, false);
    g_player_ids.last = (u8)(number - 1);                       /* its turn again */
    g_player_ids.scored[number] = false;
    g_player_ids.left_ms[number] = bc_ms_now() - 2 * BC_PLAYER_ID_REST_MS;
    g_accept_new_players = true;
    const bc_addr_t from = { .ip = 0x0200007F, .port = 9 };
    bc_handle_connect(&from, 77);
    const int seat = bc_peers_find(&g_peers, &from);
    ASSERT(seat > 0);
    ASSERT(bc_player_id_of(&g_player_ids, seat) != number);
}

/* A client takes a leaver off its list some seconds after the notice, by the number. */
TEST(a_number_rests_from_when_its_notice_went)
{
    seat_3_loading();
    const i32 number = bc_player_id_of(&g_player_ids, 1);
    bc_handle_peer_disconnect(1, false);
    g_player_ids.left_ms[number] = bc_ms_now() - 2 * BC_PLAYER_ID_REST_MS;  /* long ago */
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, (int)sizeof(ready));
    acknowledge_game(3);
    ASSERT_EQ_INT(leaver_notices(3, number), 1);
    g_player_ids.last = (u8)(number - 1);                       /* its turn again */
    g_player_ids.scored[number] = false;
    g_accept_new_players = true;
    const bc_addr_t from = { .ip = 0x0200007F, .port = 9 };
    bc_handle_connect(&from, 77);
    const int seat = bc_peers_find(&g_peers, &from);
    ASSERT(seat > 0);
    ASSERT(bc_player_id_of(&g_player_ids, seat) != number);
}

/* Who leaves while notices wait for them takes them along; who was never introduced
 * needs none. */
TEST(waiting_leaver_notices_are_forgotten_and_strangers_need_none)
{
    seat_3_loading();
    i32 number = bc_player_id_of(&g_player_ids, 1);
    bc_handle_peer_disconnect(1, false);
    bc_handle_peer_disconnect(3, false);
    g_peers.peers[3].state = PEER_IN_GAME;                      /* another, there */
    bc_announce_release(3);
    ASSERT_EQ_INT(leaver_notices(3, number), 0);

    seat_3_loading();
    g_peers.peers[2].keepalive_len = 0;
    g_peers.peers[4].state = PEER_IN_GAME;                      /* never gave a name */
    number = bc_player_id_take(&g_player_ids, 4, 0);
    bc_handle_peer_disconnect(4, false);
    g_peers.peers[3].state = PEER_IN_GAME;
    bc_announce_release(3);
    ASSERT_EQ_INT(leaver_notices(3, number), 0);
}

/* An introduction given up before any announcement waits is not taken for received. */
TEST(a_given_up_introduction_is_made_again_before_the_announcement)
{
    seat_3_loading_seen(false);                             /* 1 answers nothing */
    const i32 number = bc_player_id_of(&g_player_ids, 3);
    bc_resend_overdue(1, g_peers.peers[1].system_out.first->first_ms +
                         BC_RELIABLE_GIVE_UP_MS + 1000);
    ASSERT(g_peers.peers[1].system_out.first == NULL);
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, (int)sizeof(ready));
    ASSERT(g_peers.peers[1].system_out.first != NULL);      /* introduced again */
    ASSERT_EQ(announcements(1, number), 0);
    acknowledge_introductions(1);
    ASSERT_EQ(announcements(1, number), 1);
}

/* Given up is not acknowledged: a game that never had MissionInit gets no notice. */
TEST(a_lost_mission_init_keeps_leaver_notices_back)
{
    seat_3_loading();
    const i32 number = bc_player_id_of(&g_player_ids, 1);
    bc_handle_peer_disconnect(1, false);
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, (int)sizeof(ready));
    bc_resend_overdue(3, g_peers.peers[3].reliable_out.first->first_ms +
                         BC_RELIABLE_GIVE_UP_MS + 1000);
    ASSERT(g_peers.peers[3].reliable_out.first == NULL);
    bc_announce_release(3);                                 /* 3 answers something else */
    ASSERT_EQ_INT(leaver_notices(3, number), 0);
}

/* The time limit of the last MissionInit queued for a seat; -1 none queued. */
static int limit_queued(int slot)
{
    int limit = -1;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next)
        if (e->len >= 9 && e->data[5] == BC_MSG_MISSION_INIT) limit = e->data[8];
    return limit;
}

/* Where the map stays, a "ready" that found no room leaves the clock for the next one;
 * after that one, none starts it again. */
TEST(the_clock_is_kept_for_a_ready_that_finds_room)
{
    const u8 word[2] = { 0x2C, 0 };
    const int before = g_time_limit;
    seat_3_loading();
    g_time_limit = 20;
    bc_peer_t *p = &g_peers.peers[3];
    while (bc_reliable_add(&p->reliable_out, BC_TRANSPORT_RELIABLE, word, 2, bc_ms_now())) {}
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, (int)sizeof(ready));            /* finds no room */
    bc_reliable_clear(&p->reliable_out);
    bc_handle_payload(3, ready, (int)sizeof(ready));
    ASSERT_EQ_INT(limit_queued(3), 20);
    bc_reliable_clear(&p->reliable_out);
    bc_handle_payload(3, ready, (int)sizeof(ready));
    ASSERT_EQ_INT(limit_queued(3), 255);
    g_time_limit = before;
}

/* Whether a chat line with this text waits for a seat. */
static bool line_queued(int slot, const char *text)
{
    const int n = (int)strlen(text);
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next)
        for (int at = 0; at + n <= e->len; at++)
            if (!memcmp(e->data + at, text, (size_t)n)) return true;
    return false;
}

/* The minutes left are told in the chat only to who has no clock: a repeated "ready"
 * takes nobody's clock away. */
TEST(a_repeated_ready_leaves_the_clock_shown)
{
    const int before = g_time_limit;
    const f32 end = g_round_end_time;
    seat_3_loading();
    g_time_limit = 20;
    bc_peer_t *p = &g_peers.peers[3];
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, (int)sizeof(ready));
    bc_handle_payload(3, ready, (int)sizeof(ready));
    bool told[2];
    for (int i = 0; i < 2; i++) {
        if (i == 1) bc_rotation_clock(3, false);
        bc_reliable_clear(&p->reliable_out);
        g_round_end_time = g_game_time + 301.0f;
        bc_rotation_tick();
        g_round_end_time = g_game_time + 299.0f;
        bc_rotation_tick();
        told[i] = line_queued(3, "5 minutes left");
    }
    bc_reliable_clear(&p->reliable_out);
    g_time_limit = before;
    g_round_end_time = end;
    ASSERT(!told[0]);
    ASSERT(told[1]);
}

/* No room for MissionInit, or for the notice itself: the notice waits on. */
TEST(a_leaver_notice_waits_where_there_was_no_room)
{
    seat_3_loading();
    const i32 number = bc_player_id_of(&g_player_ids, 1);
    bc_handle_peer_disconnect(1, false);
    const u8 word[2] = { 0x2C, 0 };
    bc_peer_t *p = &g_peers.peers[3];
    while (bc_reliable_add(&p->reliable_out, BC_TRANSPORT_RELIABLE, word, 2, bc_ms_now())) {}
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, (int)sizeof(ready));            /* finds no room */
    bc_reliable_clear(&p->reliable_out);
    bc_announce_release(3);
    ASSERT_EQ_INT(leaver_notices(3, number), 0);

    bc_handle_payload(3, ready, (int)sizeof(ready));
    bc_reliable_clear(&p->reliable_out);
    while (bc_reliable_add(&p->system_out, BC_TRANSPORT_KEEPALIVE, word, 2, bc_ms_now())) {}
    bc_announce_release(3);                                     /* no room for it */
    ASSERT_EQ_INT(leaver_notices(3, number), 0);
    bc_reliable_clear(&p->system_out);
    bc_announce_release(3);
    ASSERT_EQ_INT(leaver_notices(3, number), 1);
}

/* Comings and goings while somebody loads use the numbers up: none is given twice, and
 * then the server is full. */
TEST(a_held_number_is_never_given_out_and_with_none_left_nobody_gets_in)
{
    seat_3_loading();
    g_accept_new_players = true;
    bool given[BC_LAST_PLAYER_ID + 1] = { false };
    for (int i = 1; i <= 3; i++) given[bc_player_id_of(&g_player_ids, i)] = true;
    bc_handle_peer_disconnect(1, false);
    bool twice = false;
    int in = 0;
    for (; in < 2 * BC_LAST_PLAYER_ID; in++) {
        const bc_addr_t from = { .ip = 0x0300007F + ((u32)in << 24), .port = 9 };
        bc_handle_connect(&from, 1000 + (u32)in);
        const int seat = bc_peers_find(&g_peers, &from);
        if (seat < 0) break;
        const i32 number = bc_player_id_of(&g_player_ids, seat);
        twice = twice || given[number];
        given[number] = true;
        const u8 says[12] = { 0xC0, 0x01, 0, (u8)number, 127, 0, 0, 1, 'N', 0, 0, 0 };
        bc_learn_identity(seat, says, (int)sizeof(says));
        acknowledge_introductions(3);
        g_peers.peers[seat].state = PEER_IN_GAME;
        bc_handle_peer_disconnect(seat, false);
    }
    ASSERT(!twice);
    ASSERT(in > 80 && in < BC_FIRST_CALLER_ID);
    for (int i = 0; i < BC_MAX_PLAYERS; i++) bc_reliable_clear(&g_peers.peers[i].system_out);
    bc_handle_peer_disconnect(3, false);                    /* the last to wait goes */
    const bc_addr_t late = { .ip = 0x0400007F, .port = 9 };
    bc_handle_connect(&late, 5);
    ASSERT(bc_peers_find(&g_peers, &late) > 0);
}

/* How many messages of this kind the joiner is sent; of holes, also the forward place
 * of the first. */
static int sent(u8 opcode, int *first_forward)
{
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    bc_reliable_clear(q);
    bc_send_late_join_state(2, false);

    int n = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next) {
        /* [type][length][flags][number:2] then the message */
        const u8 *msg = e->data + 5;
        if (msg[0] != opcode) continue;
        if (n++ == 0 && first_forward) *first_forward = (i8)msg[6];
    }
    bc_reliable_clear(q);
    return n;
}

static int holes_sent(int *first_forward)
{
    return sent(BC_OP_HULL_HOLE, first_forward);
}

static void hit(f32 y)
{
    bc_holes_add(1, (bc_vec3_t){ 0.0f, y, 0.0f }, 0.3f, 37.5f);
}

TEST(holes_are_sent_and_the_oldest_give_way)
{
    one_ship();
    ASSERT_EQ_INT(holes_sent(NULL), 0);
    hit(-1.0f);
    int forward = 0;
    ASSERT_EQ_INT(holes_sent(&forward), 1);
    ASSERT_EQ_INT(forward, -127);
    for (int i = 0; i < BC_MAX_HOLES; i++) hit(1.0f);
    ASSERT_EQ_INT(holes_sent(&forward), BC_MAX_HOLES);
    ASSERT_EQ_INT(forward, 127);        /* the first one has gone */
}

TEST(a_lost_ship_is_not_marked)
{
    one_ship();
    hit(1.0f);
    g_peers.peers[1].ship.alive = false;
    ASSERT_EQ_INT(holes_sent(NULL), 0);
}

TEST(a_new_ship_has_no_holes)
{
    one_ship();
    hit(1.0f);
    bc_updates_new_ship(1);
    ASSERT_EQ_INT(holes_sent(NULL), 0);
}

static int removals_queued(const bc_reliable_queue_t *q)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next)
        if (e->data[5] == BC_OP_DESTROY_OBJ) n++;
    return n;
}

/* A viewer with no room for the removal gets it once there is, with no new ship near. */
TEST(a_wreck_removal_waits_for_room_and_is_sent_once)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_clear_wrecks = true;
    g_peers.peers[1].class_index = 0;
    bc_ship_init(&g_peers.peers[1].ship, bc_registry_get_ship(&g_registry, 0), 0,
                 0x3fffffff, 1, 0);
    bc_lose_leaving_ship(1);

    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    const u8 other = 0;
    bc_reliable_clear(q);
    while (q->count < BC_RELIABLE_MAX_ENTRIES)
        if (!bc_reliable_add(q, 0x32, &other, 1, 0)) break;
    ASSERT_EQ_INT(q->count, BC_RELIABLE_MAX_ENTRIES);
    bc_clear_seat_wreck(1);
    bc_wrecks_tick();
    const int while_full = removals_queued(q);
    bc_reliable_clear(q);
    bc_wrecks_tick();
    bc_wrecks_tick();
    const int after = removals_queued(q);
    bc_reliable_clear(q);
    g_clear_wrecks = true;
    g_registry_loaded = false;
    ASSERT_EQ_INT(while_full, 0);
    ASSERT_EQ_INT(after, 1);
}

static int told_of(int slot, u8 opcode);

/* A full queue holds up only its own player, who gets each event once. */
TEST(a_burnt_out_wrecks_repairs_wait_for_room)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_wrecks_burn_out(1000.0f);        /* what earlier tests left burning */
    bc_ship_init(&g_peers.peers[1].ship, cls, idx, bc_make_ship_id(0), 1, 0);
    bc_ship_assign_subsystem_ids(&g_peers.peers[1].ship, cls);
    g_peers.peers[1].class_index = idx;
    g_peers.peers[2].state = g_peers.peers[3].state = PEER_IN_GAME;
    bc_lose_leaving_ship(1);

    bc_reliable_queue_t *full = &g_peers.peers[2].reliable_out;
    bc_reliable_queue_t *other = &g_peers.peers[3].reliable_out;
    const u8 filler = 0;
    bc_reliable_clear(full);
    while (full->count < BC_RELIABLE_MAX_ENTRIES)
        if (!bc_reliable_add(full, 0x32, &filler, 1, 0)) break;
    bc_reliable_clear(other);
    bc_wrecks_burn_out(20.0f);
    const int first = told_of(3, BC_OP_PYTHON_EVENT);
    bc_reliable_clear(full);
    bc_reliable_clear(other);
    bc_wrecks_burn_out(0.1f);
    bc_wrecks_burn_out(0.1f);
    const int late = told_of(2, BC_OP_PYTHON_EVENT);
    const int again = told_of(3, BC_OP_PYTHON_EVENT);
    bc_reliable_clear(full);
    bc_reliable_clear(other);
    ASSERT_EQ_INT(first, 2);
    ASSERT_EQ_INT(late, 2);
    ASSERT_EQ_INT(again, 0);
}

/* Mission5: the server's own starbase, told to whoever joins as the original does. */
static bool mission5(void)
{
    one_ship();
    /* The first player's ship has the starbase's id in this file's setup. */
    g_peers.peers[1].ship.object_id = 0x4000000e;
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_map_name = "Multiplayer.Episode.Mission5.Mission5";
    g_system_index = 3;
    bc_server_ships_start();
    return g_registry_loaded;
}

static void mission1(void)
{
    g_map_name = "Multiplayer.Episode.Mission1.Mission1";
    g_registry_loaded = false;
}

/* The original's starbase points anywhere, up and down too. Its RandomOrientation turns
 * it by a random angle about an axis of three parts drawn from -1000 to 999, each made
 * unsigned: a part below zero comes out near 2^32 and outweighs those that are not. */
/* It sits in a seat that is not its owner's number: what is told of the seat must still
 * carry the starbase's ship. */
TEST(telemetry_knows_the_starbase_by_its_seat)
{
    const bc_tel_config_t c = { .sink = "file:late_join_tel.jsonl", .run = "r",
                                .source = "server" };
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_map_name = "Multiplayer.Episode.Mission5.Mission5";
    g_system_index = 3;
    remove("late_join_tel.jsonl");      /* one left by a broken run would be added to */
    ASSERT(bc_tel_start(&c));
    bc_server_ships_start();
    TEL("probe", BC_BASE_SLOT, TEL_N("x", 1));
    bc_tel_stop(60000);    /* returns when done; a full machine is slow */
    g_map_name = "Multiplayer.Episode.Mission1.Mission1";

    static char text[65536];
    FILE *f = fopen("late_join_tel.jsonl", "rb");
    ASSERT(f != NULL);
    text[fread(text, 1, sizeof(text) - 1, f)] = '\0';
    fclose(f);
    remove("late_join_tel.jsonl");
    char want[32];
    snprintf(want, sizeof(want), "\"ship\":%u,", (unsigned)g_peers.peers[BC_BASE_SLOT].ship.instance);
    const char *probe = strstr(text, "\"event\":\"probe\"");
    ASSERT(g_peers.peers[BC_BASE_SLOT].ship.instance != 0 && probe != NULL);
    const char *ship = strstr(probe, want);
    ASSERT(ship != NULL && ship < strchr(probe, '\n'));
}

/* A torpedo of a player who has left, of team 0, against the ship of a seat; its number
 * is one nobody has now. */
#define GONE_NUMBER 9

static void leavers_torpedo(int victim, f32 damage)
{
    g_gone_scores[GONE_NUMBER] = (bc_gone_score_t){ true, 0, 0, 0, 0, "Gone" };
    const bc_ship_state_t *ship = &g_peers.peers[victim].ship;
    bc_torpedo_t t = { .active = true, .shooter_slot = 0, .shooter_number = GONE_NUMBER,
                       .target_id = ship->object_id, .damage = damage,
                       .damage_radius = 0.1f, .pos = ship->pos,
                       .from = { ship->pos.x, ship->pos.y - 500.0f, ship->pos.z },
                       .dir = { 0.0f, 1.0f, 0.0f }, .speed = 100.0f };
    bc_torpedo_hit(&t, ship->object_id, ship->pos, NULL);
}

static void teams(void)
{
    g_team_mode = true;
    memset(g_team_kills, 0, sizeof(g_team_kills));
    memset(g_gone_damage, 0, sizeof(g_gone_damage));
    memset(g_player_teams, BC_TEAM_NONE, sizeof(g_player_teams));
    g_game_ended = false;
    g_frag_limit = 0;
}

/* A ship whose own game has lost its place (DIFF-32). */
static void flier(void)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    bc_player_id_take(&g_player_ids, 1, 0);
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = 0;
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0, 0x3fffffff, 1, 0);
    p->has_ship = true;
    g_team_mode = false;
    g_game_ended = false;
    g_player_deaths[1] = 0;
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    memset(g_gone_damage, 0, sizeof(g_gone_damage));
}

/* Its game says where it is, at a time: a number, or none. */
static void says_place(f32 x, f32 when)
{
    u8 where[16];
    bc_buffer_t b;
    bc_buf_init(&b, where, sizeof(where));
    bc_buf_write_f32(&b, x);
    bc_buf_write_f32(&b, x);
    bc_buf_write_f32(&b, x);
    bc_buf_write_bit(&b, false);
    u8 msg[64];
    int len = bc_build_state_update(msg, sizeof(msg), g_peers.peers[1].ship.object_id,
                                    when, 0x01, where, (int)b.pos);
    g_game_time = when;
    bc_handle_payload(1, msg, len);
}

/* Seconds of no number, one position each, from a time on. */
static void says_nothing(f32 from, int seconds)
{
    for (int s = 0; s < seconds; s++) says_place(NAN, from + (f32)s);
}

TEST(a_ship_whose_place_stays_no_number_is_told_then_taken_and_counts_for_nobody)
{
    flier();
    says_nothing(100.0f, 3);
    ASSERT_EQ_INT(told_of(1, BC_MSG_CHAT), 0);
    says_nothing(103.0f, 20);               /* told at 103; up to 122 */
    ASSERT_EQ_INT(told_of(1, BC_MSG_CHAT), 1);
    ASSERT_EQ_INT(told_of(2, BC_MSG_CHAT), 0);
    ASSERT(g_peers.peers[1].has_ship);
    says_place(NAN, 123.0f);
    ASSERT(!g_peers.peers[1].has_ship);
    ASSERT_EQ_INT(g_player_deaths[1], 0);
    ASSERT_EQ_INT(told_of(2, BC_MSG_SCORE_CHANGE), 0);
}

TEST(a_ship_that_was_hit_is_lost_as_any_other)
{
    flier();
    g_damage_ledger[1][2].hull_damage = 50.0f;
    g_last_hit_time[1] = 80.0f;             /* 20 s before the place goes */
    says_nothing(100.0f, 24);
    ASSERT(!g_peers.peers[1].has_ship);
    ASSERT_EQ_INT(g_player_deaths[1], 1);
}

TEST(a_ship_hit_long_before_counts_for_nobody)
{
    flier();
    g_damage_ledger[1][2].hull_damage = 50.0f;
    g_last_hit_time[1] = 60.0f;
    says_nothing(100.0f, 24);
    ASSERT(!g_peers.peers[1].has_ship);
    ASSERT_EQ_INT(g_player_deaths[1], 0);
}

/* The 30 seconds end where the place went, not at the warning some seconds later. */
TEST(a_hit_is_counted_from_where_the_place_went)
{
    flier();
    g_damage_ledger[1][2].hull_damage = 50.0f;
    g_last_hit_time[1] = 71.0f;
    says_nothing(100.0f, 24);
    ASSERT(!g_peers.peers[1].has_ship);
    ASSERT_EQ_INT(g_player_deaths[1], 1);
}

TEST(a_place_that_comes_back_or_a_warp_keeps_the_ship)
{
    flier();
    says_place(NAN, 100.0f);
    says_place(5.0f, 101.0f);
    says_place(NAN, 102.0f);
    says_place(NAN, 104.5f);
    ASSERT_EQ_INT(told_of(1, BC_MSG_CHAT), 0);      /* two since the good one */
    says_nothing(105.0f, 5);
    ASSERT_EQ_INT(told_of(1, BC_MSG_CHAT), 1);
    says_place(5.0f, 115.0f);                       /* it has its place again */
    says_nothing(116.0f, 20);                       /* told anew at 119 */
    ASSERT(g_peers.peers[1].has_ship);
    g_peers.peers[1].ship.place = BC_PLACE_WARPING;
    says_nothing(137.0f, 40);
    ASSERT(g_peers.peers[1].has_ship);
}

TEST(who_takes_the_seat_is_told_before_a_ship_without_a_place_is_taken)
{
    flier();
    says_nothing(100.0f, 5);                        /* told at 103, and leaves */
    bc_forget_seat_wrecks(1);
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    says_place(NAN, 130.0f);                        /* the next one, the same number */
    ASSERT(g_peers.peers[1].has_ship);
    says_nothing(131.0f, 3);
    ASSERT_EQ_INT(told_of(1, BC_MSG_CHAT), 1);
    ASSERT(g_peers.peers[1].has_ship);
}

TEST(no_ship_is_taken_from_a_player_who_could_not_be_told)
{
    flier();
    bc_reliable_queue_t *q = &g_peers.peers[1].reliable_out;
    const u8 filler[2] = { 0xFE, 0 };
    while (bc_reliable_add(q, BC_TRANSPORT_RELIABLE, filler, 2, 0)) {}
    says_nothing(100.0f, 30);
    ASSERT(g_peers.peers[1].has_ship);
    bc_reliable_clear(q);
    says_place(NAN, 130.0f);                        /* room again: told now */
    ASSERT_EQ_INT(told_of(1, BC_MSG_CHAT), 1);
    says_nothing(131.0f, 19);
    ASSERT(g_peers.peers[1].has_ship);
    says_place(NAN, 150.0f);
    ASSERT(!g_peers.peers[1].has_ship);
}

TEST(a_leavers_torpedo_scores_on_the_starbase)
{
    ASSERT(mission5());
    teams();
    leavers_torpedo(BC_BASE_SLOT, 500.0f);
    const f32 hurt = g_gone_damage[BC_BASE_SLOT][GONE_NUMBER];
    bc_ship_set_hull_hp(&g_peers.peers[BC_BASE_SLOT].ship,
                        bc_registry_get_ship(&g_registry,
                                             g_peers.peers[BC_BASE_SLOT].class_index), 1.0f);
    leavers_torpedo(BC_BASE_SLOT, 1000000.0f);
    const int kills = g_gone_scores[GONE_NUMBER].kills;
    const int score = g_gone_scores[GONE_NUMBER].score;
    const int team = g_team_kills[0];
    g_team_mode = false;
    mission1();
    ASSERT(hurt > 0.0f);
    ASSERT_EQ_INT(kills, 1);
    ASSERT_EQ_INT(team, 1);
    ASSERT(score > 0);
}

TEST(a_torpedo_still_in_the_air_at_the_end_kills_and_counts)
{
    one_ship();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    bc_peer_t *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                 p->class_index, 0x4000000e, 1, 0);
    teams();
    g_team_mode = false;
    g_player_deaths[1] = 0;
    g_game_ended = true;
    bc_reliable_clear(heard);
    leavers_torpedo(1, 1000000.0f);
    const int deaths = g_player_deaths[1], told = told_of(2, BC_MSG_SCORE_CHANGE);
    const int kills = g_gone_scores[GONE_NUMBER].kills;
    g_game_ended = false;
    g_player_deaths[1] = 0;
    bc_reliable_clear(heard);
    ASSERT_EQ_INT(deaths, 1);
    ASSERT_EQ_INT(kills, 1);
    ASSERT_EQ_INT(told, 1);
}

/* A second torpedo kill's worth of setup: player 1 alive, the round over. */
static void after_the_end(i32 reason)
{
    one_ship();
    bc_peer_t *p = &g_peers.peers[1];
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                 p->class_index, 0x4000000e, 1, 0);
    teams();
    g_team_mode = false;
    g_player_deaths[1] = 0;
    g_use_score_limit = false;
    g_frag_limit = 1;
    bc_end_round(reason, "test");
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    leavers_torpedo(1, 1000000.0f);
}

TEST(a_kill_after_the_end_that_reaches_the_limit_says_the_end_again)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    after_the_end(BC_END_REASON_TIME_UP);
    const int ends = told_of(2, BC_MSG_END_GAME), deaths = g_player_deaths[1];
    const bool over = g_game_ended;
    g_game_ended = false;
    g_frag_limit = 0;
    g_player_deaths[1] = 0;
    ASSERT_EQ_INT(deaths, 1);
    ASSERT_EQ_INT(ends, 1);
    ASSERT(over);
}

/* Two die and the first death reaches the limit: the second counts too, and the end is
 * said a second time, as the original's host does, which is not sent its own end. */
TEST(the_second_of_two_kills_at_the_limit_counts_and_says_the_end_again)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    one_ship();
    bc_peer_t *p = &g_peers.peers[1];
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                 p->class_index, 0x4000000e, 1, 0);
    teams();
    g_team_mode = false;
    g_player_deaths[1] = 0;
    g_use_score_limit = false;
    g_frag_limit = 1;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    leavers_torpedo(1, 1000000.0f);
    const int first = told_of(2, BC_MSG_END_GAME);
    p->has_ship = true;
    p->ship.alive = true;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    leavers_torpedo(1, 1000000.0f);
    const int second = told_of(2, BC_MSG_END_GAME), deaths = g_player_deaths[1];
    g_game_ended = false;
    g_frag_limit = 0;
    g_player_deaths[1] = 0;
    ASSERT_EQ_INT(first, 1);
    ASSERT_EQ_INT(second, 1);
    ASSERT_EQ_INT(deaths, 2);
}

/* The starbase dies after the clock has run out, of a torpedo still in the air: the end
 * is said again once it has burnt out, and no loss counts from its death on. */
TEST(nothing_counts_after_the_starbase_has_died)
{
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    one_ship();
    ASSERT(mission5());
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT], *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                 p->class_index, 0x4000000e, 1, 0);
    teams();
    g_team_mode = false;
    g_player_deaths[1] = 0;
    bc_end_round(BC_END_REASON_TIME_UP, "test");
    bc_ship_set_hull_hp(&base->ship,
                        bc_registry_get_ship(&g_registry, base->class_index), 1.0f);
    leavers_torpedo(BC_BASE_SLOT, 1000000.0f);
    const bool lost = g_base_lost;
    bc_reliable_clear(heard);
    leavers_torpedo(1, 1000000.0f);
    const int shot = g_player_deaths[1];
    p->has_ship = true;
    p->ship.alive = true;
    bc_lose_leaving_ship(1);
    const int left = g_player_deaths[1], told = told_of(2, BC_MSG_SCORE_CHANGE);
    base->ship.dying_time = 0.0f;
    bc_reliable_clear(heard);
    bc_server_ships_tick(0.1f);
    bc_server_ships_tick(0.1f);
    const int ends = told_of(2, BC_MSG_END_GAME);
    g_game_ended = false;
    g_base_lost = false;
    mission1();
    ASSERT(lost);
    ASSERT_EQ_INT(shot, 0);
    ASSERT_EQ_INT(left, 0);
    ASSERT_EQ_INT(told, 0);
    ASSERT_EQ_INT(ends, 1);
}

TEST(a_leavers_torpedo_on_a_team_mate_costs_and_counts_no_kill)
{
    ASSERT(mission5());
    teams();
    bc_peer_t *mate = &g_peers.peers[1];
    const int idx = bc_registry_find_ship_index(&g_registry, 15);    /* a Shuttle */
    ASSERT(idx >= 0);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_ship_init(&mate->ship, cls, idx, 0x4000000e, 1, 0);
    bc_ship_assign_subsystem_ids(&mate->ship, cls);
    mate->class_index = idx;
    g_player_teams[1] = 0;
    leavers_torpedo(1, 300.0f);
    const f32 hurt = g_gone_damage[1][GONE_NUMBER];
    bc_ship_set_hull_hp(&mate->ship, cls, 1.0f);
    g_peers.peers[2].state = PEER_IN_GAME;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    leavers_torpedo(1, 1000000.0f);
    int told[4], tells = 0;     /* the team of each team score, as sent */
    for (const bc_reliable_entry_t *e = g_peers.peers[2].reliable_out.first; e; e = e->next)
        if (e->data[5] == BC_MSG_TEAM_SCORE && tells < 4) told[tells++] = e->data[6];
    const bool lost = !mate->ship.alive;
    const int kills = g_gone_scores[GONE_NUMBER].kills;
    const int score = g_gone_scores[GONE_NUMBER].score;
    const int team = g_team_kills[0];
    g_team_mode = false;
    mission1();
    ASSERT(hurt < 0.0f);
    ASSERT(lost);
    ASSERT_EQ_INT(tells, 2);
    ASSERT_EQ_INT(told[0], 1);      /* as the original's script orders them */
    ASSERT_EQ_INT(told[1], 0);
    ASSERT_EQ_INT(kills, 0);
    ASSERT_EQ_INT(team, 0);
    ASSERT(score < 0);
}

/* The modes of friendly fire change what is said and when the round ends, not what a
 * team kill costs. */
TEST(friendly_fire_modes_leave_the_score_as_it_is)
{
    ASSERT(mission5());
    const int idx = bc_registry_find_ship_index(&g_registry, 15);    /* a Shuttle */
    ASSERT(idx >= 0);
    static const bc_ff_mode_t modes[3] = { BC_FF_MODE_PERMISSIVE, BC_FF_MODE_WARNING,
                                           BC_FF_MODE_STRICT };
    int score[3], team[3];
    bool over[3];
    for (int m = 0; m < 3; m++) {
        ASSERT(mission5());                     /* the mate of the last turn is gone */
        teams();
        memset(g_gone_scores, 0, sizeof(g_gone_scores));
        bc_ff_configure(modes[m], 500.0f, 100.0f);
        /* each mission5() loads the ship data anew */
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
        bc_peer_t *mate = &g_peers.peers[1];
        bc_ship_init(&mate->ship, cls, idx, 0x4000000e, 1, 0);
        bc_ship_assign_subsystem_ids(&mate->ship, cls);
        mate->class_index = idx;
        g_player_teams[1] = 0;
        bc_ship_set_hull_hp(&mate->ship, cls, 1.0f);
        leavers_torpedo(1, 1000000.0f);
        score[m] = g_gone_scores[GONE_NUMBER].score;
        team[m] = g_team_kills[0];
        over[m] = g_game_ended;
    }
    bc_ff_configure(BC_FF_MODE_PERMISSIVE, 0.0f, 0.0f);
    g_team_mode = false;
    g_game_ended = false;
    g_accept_new_players = true;
    mission1();
    ASSERT(score[0] < 0);
    ASSERT_EQ_INT(score[1], score[0]);
    ASSERT_EQ_INT(team[1], team[0]);
    ASSERT_EQ_INT(score[2], score[0]);
    ASSERT_EQ_INT(team[2], team[0]);
    ASSERT(!over[0]);
    ASSERT(!over[1]);
    ASSERT(over[2]);
}

TEST(the_starbase_is_turned_any_way)
{
    ASSERT(mission5());
    const bc_ship_state_t *s = &g_peers.peers[BC_BASE_SLOT].ship;
    int tilted = 0;
    for (int i = 0; i < 64; i++) {
        bc_server_ships_start();
        ASSERT(fabsf(bc_vec3_len(s->fwd) - 1.0f) < 0.001f);
        ASSERT(fabsf(bc_vec3_len(s->up) - 1.0f) < 0.001f);
        ASSERT(fabsf(bc_vec3_dot(s->fwd, s->up)) < 0.001f);
        tilted += fabsf(s->fwd.z) > 0.2f;
    }
    ASSERT(tilted > 8);
}

/* Ships made known to a seat: 0x03, or 0x02 of nobody's */
static int ships_told(int slot)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next)
        n += e->data[5] == BC_OP_OBJ_CREATE || e->data[5] == BC_OP_OBJ_CREATE_TEAM;
    return n;
}

/* A game's script fails on a ship that comes before its MissionInit. */
TEST(no_ship_goes_to_a_game_without_its_mission)
{
    const u8 word[2] = { 0x2C, 0 };
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    seat_3_loading();
    ASSERT(mission5());
    bc_peer_t *p = &g_peers.peers[3];
    p->state = PEER_LOBBY;
    bc_player_id_take(&g_player_ids, 3, 0);
    while (bc_reliable_add(&p->reliable_out, BC_TRANSPORT_RELIABLE, word, 2, bc_ms_now())) {}
    bc_handle_payload(3, ready, (int)sizeof(ready));            /* finds no room */
    ASSERT(bc_mission_init_missing(3));
    bc_reliable_clear(&p->reliable_out);
    bc_send_ship_as_it_is(3, BC_BASE_SLOT);                     /* one that is made meanwhile */
    ASSERT_EQ_INT(ships_told(3), 0);
    bc_handle_payload(3, ready, (int)sizeof(ready));            /* the next, at once */
    ASSERT(!bc_mission_init_missing(3));
    ASSERT_EQ_INT(ships_told(3), 1);
    ASSERT_EQ_INT(p->reliable_out.first->data[5], BC_MSG_MISSION_INIT);
    bc_handle_payload(3, ready, (int)sizeof(ready));            /* and then as seldom as ever */
    ASSERT_EQ_INT(ships_told(3), 1);
    one_ship();                                                 /* nothing waits any more */
    mission1();
}

/* A repeated MissionInit that is given up unanswered takes nothing either: the game has
 * said that it got the first. */
TEST(a_repeat_given_up_leaves_a_player_in_the_game)
{
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    seat_3_loading();
    const i32 number = bc_player_id_of(&g_player_ids, 1);
    bc_handle_payload(3, ready, (int)sizeof(ready));
    acknowledge_game(3);
    bc_handle_payload(3, ready, (int)sizeof(ready));
    const bc_peer_t *p = &g_peers.peers[3];
    ASSERT(p->reliable_out.first != NULL);
    bc_resend_overdue(3, p->reliable_out.first->first_ms + BC_RELIABLE_GIVE_UP_MS + 1000);
    ASSERT(p->reliable_out.first == NULL);
    ASSERT(!bc_mission_init_missing(3));
    bc_handle_peer_disconnect(1, false);
    ASSERT_EQ_INT(leaver_notices(3, number), 1);                /* told at once */
}

/* A "ready" of somebody long in the game that finds no room takes nothing from them. */
TEST(a_ready_without_room_leaves_a_player_in_the_game)
{
    const u8 word[2] = { 0x2C, 0 };
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    seat_3_loading();
    const i32 number = bc_player_id_of(&g_player_ids, 1);
    bc_handle_payload(3, ready, (int)sizeof(ready));
    acknowledge_game(3);
    bc_peer_t *p = &g_peers.peers[3];
    while (bc_reliable_add(&p->reliable_out, BC_TRANSPORT_RELIABLE, word, 2, bc_ms_now())) {}
    bc_handle_payload(3, ready, (int)sizeof(ready));
    ASSERT(!bc_mission_init_missing(3));
    bc_reliable_clear(&p->reliable_out);
    bc_handle_peer_disconnect(1, false);
    ASSERT_EQ_INT(leaver_notices(3, number), 1);                /* told at once */
}

TEST(a_joiner_is_told_of_the_starbase)
{
    ASSERT(mission5());
    const bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    ASSERT(base->has_ship);
    ASSERT_EQ(base->ship.object_id, 0x3fffffff);    /* the first of all */
    f32 off = bc_vec3_len(base->ship.pos);
    ASSERT(off > 381.0f && off < 421.0f);       /* one step past clear at most */
    ASSERT_EQ(bc_server_ship_slot(0x3fffffff), BC_BASE_SLOT);
    ASSERT_EQ(find_peer_by_object(0x3fffffff), BC_BASE_SLOT);
    ASSERT_EQ(sent(BC_OP_OBJ_CREATE, NULL), 1);
    ASSERT_EQ(base->spawn_payload[1], 0);           /* nobody's */
    int len = 0;
    const u8 *system = bc_star_system_of(base, &len);
    ASSERT(system != NULL && len == 6 && memcmp(system, "Multi3", 6) == 0);
    mission1();
}

/* The original's starbase stands mostly on the negative side of all three axes: 164 runs
 * of it gave a mean of -194 -186 -175 and 118 in that eighth; its walk, simulated,
 * -186 on each axis and three in four. */
TEST(the_starbase_walks_out_as_the_originals_does)
{
    enum { STARTS = 5000 };
    f64 sum[3] = { 0.0, 0.0, 0.0 }, outward = 0.0;
    int negative = 0;
    srand(1);
    for (int i = 0; i < STARTS; i++) {
        bc_vec3_t at = bc_server_starbase_place();
        f32 off = bc_vec3_len(at);
        ASSERT(off > 381.0f && off < 421.0f);
        sum[0] += at.x;
        sum[1] += at.y;
        sum[2] += at.z;
        outward += off;
        negative += at.x < 0.0f && at.y < 0.0f && at.z < 0.0f;
    }
    for (int k = 0; k < 3; k++) {
        ASSERT(sum[k] / STARTS > -200.0);
        ASSERT(sum[k] / STARTS < -170.0);
    }
    ASSERT(negative > STARTS * 70 / 100 && negative < STARTS * 80 / 100);
    ASSERT(outward / STARTS > 385.0 && outward / STARTS < 391.0);
}

TEST(other_missions_have_no_starbase)
{
    one_ship();
    mission1();
    bc_server_ships_start();
    ASSERT(!g_peers.peers[BC_BASE_SLOT].has_ship);
    ASSERT_EQ(sent(BC_OP_OBJ_CREATE, NULL), 0);
}

TEST(a_new_round_makes_the_starbase_again)
{
    ASSERT(mission5());
    g_peers.peers[BC_BASE_SLOT].ship.hull_hp = 1.0f;
    i32 before = g_peers.peers[BC_BASE_SLOT].ship.object_id;
    g_game_ended = true;
    bc_keep_empty_server_open();        /* starts a round */
    const bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    ASSERT(base->has_ship);
    ASSERT(base->ship.hull_hp > 200000.0f);
    ASSERT(base->ship.object_id != before);
    ASSERT_EQ(bc_server_ship_slot(before), -1);
    mission1();
}

/* Its death ends the round when it has burned out, not before. */
TEST(the_round_ends_with_the_starbase)
{
    ASSERT(mission5());
    g_game_ended = false;
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    bc_server_ships_tick(0.1f);
    ASSERT(!g_game_ended);
    base->has_ship = false;
    base->ship.dying_time = 1.0f;
    bc_server_ships_tick(0.1f);
    ASSERT(!g_game_ended);
    base->ship.dying_time = 0.0f;
    bc_server_ships_tick(0.1f);
    ASSERT(g_game_ended);
    g_game_ended = false;
    mission1();
}

/* To the original's script the starbase is player 0, on no team: whoever finishes it has
 * a kill and the points, a defender too. */
TEST(killing_the_starbase_scores)
{
    ASSERT(mission5());
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT], *p = &g_peers.peers[1];
    i32 id = bc_player_id_take(&g_player_ids, 1, 0);
    g_game_ended = false;
    g_team_mode = true;
    g_player_teams[1] = 1;
    g_player_kills[1] = g_player_scores[1] = 0;
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                 p->class_index, 0x4000000e, 1, 1);
    bc_ship_set_hull_hp(&base->ship,
                        bc_registry_get_ship(&g_registry, base->class_index), 100.0f);
    bc_reliable_queue_t *told = &g_peers.peers[2].reliable_out;
    bc_reliable_clear(told);

    /* A torpedo coming down on it, onto its skin. */
    const bc_hull_shape_t *h =
        &bc_registry_get_ship(&g_registry, base->class_index)->hull;
    bc_vec3_t above = { 0.0f, 0.0f, h->high.z + 50.0f };
    bc_vec3_t below = { 0.0f, 0.0f, h->low.z - 50.0f }, skin;
    ASSERT(bc_hull_trace(bc_registry_get_ship(&g_registry, base->class_index),
                         above, below, &skin));
    bc_torpedo_t torpedo = { .shooter_slot = 1, .damage = 500.0f,
                             .damage_radius = 0.2f, .target_id = base->ship.object_id,
                             .from = bc_combat_ship_to_world(&base->ship, above),
                             .pos = bc_combat_ship_to_world(&base->ship, below),
                             .dir = bc_vec3_scale(base->ship.up, -1.0f) };
    bc_torpedo_hit(&torpedo, base->ship.object_id,
                   bc_combat_ship_to_world(&base->ship, skin), NULL);

    ASSERT(!base->has_ship);
    ASSERT_EQ(g_player_kills[1], 1);
    ASSERT(g_player_scores[1] > 0);
    ASSERT(!g_game_ended);                          /* it still has to burn out */
    bool scored = false;
    for (const bc_reliable_entry_t *e = told->first; e; e = e->next) {
        const u8 *msg = e->data + 5;
        if (msg[0] != BC_MSG_SCORE_CHANGE) continue;
        i32 killer, victim;
        memcpy(&killer, msg + 1, 4);
        memcpy(&victim, msg + 13, 4);
        scored = killer == id && victim == 0;
    }
    ASSERT(scored);
    bc_reliable_clear(told);
    g_team_mode = false;
    g_player_teams[1] = BC_TEAM_NONE;
    mission1();
}

/* How many messages with this opcode wait for a player. */
static int told_of(int slot, u8 opcode)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e;
         e = e->next)
        n += e->data[5] == opcode;
    return n;
}

/* Whatever a game says its address is, and wherever it comes from, the others are told a
 * different one for each player, when they meet and when one of them goes. */
TEST(each_player_is_told_under_an_address_of_its_own)
{
    one_ship();
    for (int i = 1; i <= 3; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        p->state = PEER_IN_GAME;
        p->keepalive_len = 0;
        p->addr.ip = 0x0100007F;
        bc_player_id_take(&g_player_ids, i, 0);
    }
    for (int i = 1; i <= 3; i++) {
        /* [flags][flags][0][seat][127.0.0.1]["A"], each claiming the same */
        const u8 says[12] = { 0xC0, 0x01, 0, (u8)i, 127, 0, 0, 1, (u8)('A' + i), 0, 0, 0 };
        bc_learn_identity(i, says, (int)sizeof(says));
    }
    i32 number[4];
    for (int i = 1; i <= 3; i++) number[i] = bc_player_id_of(&g_player_ids, i);
    bc_handle_peer_disconnect(1, false);

    int told = 0, wrong = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[3].system_out.first; e; e = e->next) {
        /* [type][length][flags][number: 2], then [player][address: 4]; player n is in
         * seat n here */
        if (e->data[0] != BC_TRANSPORT_KEEPALIVE && e->data[0] != BC_TRANSPORT_CONNECT_ACK)
            continue;
        const u8 *player = e->data + 5;
        int seat = 0;
        for (int i = 1; i <= 3; i++)
            if (number[i] == player[0]) seat = i;
        const u8 own[4] = { 240, 0, 0, (u8)seat };
        wrong += memcmp(player + 1, own, 4) != 0;
        told++;
    }
    bc_reliable_clear(&g_peers.peers[3].system_out);
    ASSERT_EQ_INT(wrong, 0);
    ASSERT_EQ_INT(told, 4);     /* three players met, one goodbye */
}

/* The server's part of a few seconds: the starbase's rules, its weapons and theirs. */
static void seconds_of_defence(f32 seconds)
{
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, base->class_index);
    for (f32 t = 0.0f; t < seconds; t += 0.1f) {
        bc_server_ships_tick(0.1f);
        bc_combat_charge_tick(&base->ship, cls, 1.0f, 0.1f);
        bc_phaser_hold_step(BC_BASE_SLOT, 0.1f);
    }
}

/* It leaves the defenders alone, waits seven seconds, tells of each new target once and
 * hurts it; with its sensors gone it ceases fire. */
TEST(the_starbase_fires_on_attackers)
{
    ASSERT(mission5());
    g_game_ended = false;
    g_team_mode = true;
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT], *p = &g_peers.peers[1];
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_ship_init(&p->ship, cls, p->class_index, 0x4000000e, 1, 0);
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    bc_ship_place(&p->ship, base->ship.pos.x, base->ship.pos.y + 250.0f, base->ship.pos.z);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);

    g_player_teams[1] = 1;
    seconds_of_defence(8.0f);
    ASSERT_EQ(told_of(2, BC_OP_START_FIRING), 0);
    g_player_teams[1] = 0;
    seconds_of_defence(10.0f);
    ASSERT_EQ(told_of(2, BC_OP_START_FIRING), 1);
    f32 shields = 0.0f, full = 0.0f;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        shields += p->ship.shield_hp[i];
        full += cls->shield_hp[i];
    }
    ASSERT(shields < full);

    for (int i = 0; i < bc_registry_get_ship(&g_registry, base->class_index)
                            ->subsystem_count; i++)
        base->ship.subsystem_hp[i] = 0.0f;
    seconds_of_defence(1.0f);
    ASSERT_EQ(told_of(2, BC_OP_STOP_FIRING), 1);
    ASSERT_EQ(base->ship.phaser_target_id, -1);

    /* Its sensors back, it takes the attacker again at once. */
    const bc_ship_class_t *own = bc_registry_get_ship(&g_registry, base->class_index);
    for (int i = 0; i < own->subsystem_count; i++)
        base->ship.subsystem_hp[i] = own->subsystems[i].max_condition;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    seconds_of_defence(0.3f);
    ASSERT_EQ(told_of(2, BC_OP_START_FIRING), 1);

    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    p->has_ship = false;
    g_team_mode = false;
    g_player_teams[1] = BC_TEAM_NONE;
    mission1();
}

/* A client's message of one number after the usual event's head: factory, event,
 * nobody, then what it is addressed to. */
static void player_sends_event(u8 opcode, i32 addressed_to)
{
    u8 msg[64];
    int len = test_event_message(msg, opcode, (u32)addressed_to);
    bc_handle_payload(1, msg, len);
}

/* What the phasers slot 1 holds on slot 2 take off its shields and hull. */
static f32 phasers_do(int tenths)
{
    const bc_ship_state_t *t = &g_peers.peers[2].ship;
    f32 before = t->hull_hp, after;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) before += t->shield_hp[i];
    for (int i = 0; i < tenths; i++) bc_phaser_hold_step(1, 0.1f);
    after = t->hull_hp;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) after += t->shield_hp[i];
    return before - after;
}

/* Phasers a player holds hurt nothing while the own sensors are off, without power or
 * broken, and hurt again after it without another message. */
TEST(held_phasers_wait_for_the_sensors)
{
    one_ship();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    int species = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, species);
    for (int slot = 1; slot <= 2; slot++) {
        bc_peer_t *p = &g_peers.peers[slot];
        p->class_index = species;
        bc_ship_init(&p->ship, cls, species, 0x3fffffff + (slot - 1) * 0x40000, (u8)slot, 0);
        p->state = PEER_IN_GAME;
        p->has_ship = true;
        bc_ship_place(&p->ship, 0.0f, slot == 1 ? 0.0f : 40.0f, 0.0f);
    }
    bc_ship_state_t *s = &g_peers.peers[1].ship;
    int entry = -1;
    for (int i = 0; i < cls->ser_list.count; i++) {
        int hp = cls->ser_list.entries[i].hp_index;
        if (hp < cls->subsystem_count && strcmp(cls->subsystems[hp].type, "sensor") == 0)
            entry = i;
    }
    ASSERT(entry >= 0);
    f32 *health = &s->subsystem_hp[cls->ser_list.entries[entry].hp_index];
    const f32 whole = *health;

    s->phaser_target_id = g_peers.peers[2].ship.object_id;
    ASSERT(phasers_do(30) > 0.0f);
    for (int way = 0; way < 3; way++) {
        const u8 power = s->power_pct[entry];
        if (way == 0) s->subsys_enabled[entry] = false;
        if (way == 1) s->power_pct[entry] = 0;
        if (way == 2) *health = 0.0f;
        phasers_do(1);          /* what the beam still owed when it went out */
        ASSERT(phasers_do(30) == 0.0f);
        ASSERT_EQ(s->phaser_target_id, g_peers.peers[2].ship.object_id);
        s->subsys_enabled[entry] = true;
        s->power_pct[entry] = power;
        *health = whole;
        for (int i = 0; i < 100; i++) bc_combat_charge_tick(s, cls, 1.0f, 0.1f);
        ASSERT(phasers_do(30) > 0.0f);
    }
    one_ship();
}

/* Two Galaxys 40 apart, the second dead ahead of the first. */
static const bc_ship_class_t *two_galaxys(void)
{
    one_ship();
    if (!bc_registry_load_dir(&g_registry, "data/vanilla-1.1")) return NULL;
    g_registry_loaded = true;
    int species = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, species);
    for (int slot = 1; slot <= 2; slot++) {
        bc_peer_t *p = &g_peers.peers[slot];
        p->class_index = species;
        bc_ship_init(&p->ship, cls, species, 0x3fffffff + (slot - 1) * 0x40000, (u8)slot, 0);
        bc_ship_assign_subsystem_ids(&p->ship, cls);
        p->state = PEER_IN_GAME;
        p->has_ship = true;
        bc_ship_place(&p->ship, 0.0f, slot == 1 ? 0.0f : 40.0f, 0.0f);
        p->ship.told.pos = p->ship.pos;
    }
    return cls;
}

/* Where a ship has warped to another place of the map, or is on the way, its beams and
 * those on it are forgotten, as the original forgets a target that left its set. */
TEST(no_beam_reaches_into_another_place)
{
    const u8 places[][2] = { { 0, 1 }, { 1, 0 }, { 0, BC_PLACE_WARPING },
                             { BC_PLACE_WARPING, BC_PLACE_WARPING } };
    for (int way = 0; way < 4; way++) {
        ASSERT(two_galaxys() != NULL);
        bc_ship_state_t *s = &g_peers.peers[1].ship, *t = &g_peers.peers[2].ship;
        s->phaser_target_id = s->tractor_target_id = t->object_id;
        ASSERT(phasers_do(30) > 0.0f);
        s->place = places[way][0];
        t->place = places[way][1];
        ASSERT(phasers_do(30) == 0.0f);
        ASSERT_EQ_INT(s->phaser_target_id, -1);
        bc_tractor_hold_step(1, 0.1f);
        ASSERT_EQ_INT(s->tractor_target_id, -1);
    }
    /* Both in the same place elsewhere, it is as at the start. */
    ASSERT(two_galaxys() != NULL);
    g_peers.peers[1].ship.place = g_peers.peers[2].ship.place = 2;
    g_peers.peers[1].ship.phaser_target_id = g_peers.peers[2].ship.object_id;
    ASSERT(phasers_do(30) > 0.0f);
    one_ship();
}

/* A torpedo flies in the place it was fired in, and meets only what is there. */
TEST(no_torpedo_meets_a_ship_in_another_place)
{
    ASSERT(two_galaxys() != NULL);
    bc_vec3_t from = { 0.0f, 0.0f, 0.0f }, to = { 0.0f, 80.0f, 0.0f }, point;
    i32 id = 0;
    ASSERT(bc_torpedo_meet(1, -1, 0, from, to, &id, &point, NULL));
    g_peers.peers[2].ship.place = 1;
    ASSERT(!bc_torpedo_meet(1, -1, 0, from, to, &id, &point, NULL));
    ASSERT(bc_torpedo_meet(1, -1, 1, from, to, &id, &point, NULL));   /* fired there */
    ASSERT(!bc_torpedo_meet(1, -1, BC_PLACE_WARPING, from, to, &id, &point, NULL));

    /* It keeps the place when its shooter has gone on. */
    g_peers.peers[1].ship.place = 1;
    bc_projectile_def_t kind = { .damage = 500.0f, .lifetime = 30.0f };
    int i = bc_torpedo_spawn(&g_torpedoes, &kind, 1, -1, from, NULL, from,
                             (bc_vec3_t){ 0.0f, 1.0f, 0.0f }, 10.0f);
    bc_torpedo_launched(i, 1);
    g_peers.peers[1].ship.place = 0;
    ASSERT_EQ_INT(g_torpedoes.torpedoes[i].place, 1);
    one_ship();
}

/* A client that reports ramming a ship which is elsewhere hurts nobody. */
TEST(no_collision_reaches_into_another_place)
{
    ASSERT(two_galaxys() != NULL);
    bc_ship_state_t *own = &g_peers.peers[1].ship, *other = &g_peers.peers[2].ship;
    bc_ship_place(other, 0.0f, 5.0f, 0.0f);
    other->told.pos = other->pos;
    u8 hit[22] = { BC_OP_COLLISION_EFFECT };
    f32 force = 1000.0f;
    memcpy(hit + 9, &other->object_id, 4);
    memcpy(hit + 13, &own->object_id, 4);
    memcpy(hit + 18, &force, 4);
    const f32 whole = own->shield_hp[0] + own->hull_hp;
    other->place = 1;
    bc_handle_payload(1, hit, sizeof(hit));
    f32 now = own->hull_hp;
    ASSERT(own->shield_hp[0] + now == whole);
    other->place = 0;
    bc_handle_payload(1, hit, sizeof(hit));
    ASSERT(own->shield_hp[0] + own->hull_hp < whole);
    one_ship();
}

/* With collision damage off, neither a game's report of a ram nor the server's own
 * push does anything. */
TEST(collision_damage_off_hurts_nobody)
{
    ASSERT(two_galaxys() != NULL);
    bc_ship_state_t *own = &g_peers.peers[1].ship, *other = &g_peers.peers[2].ship;
    bc_ship_place(other, 0.0f, 5.0f, 0.0f);
    other->told.pos = other->pos;
    u8 hit[22] = { BC_OP_COLLISION_EFFECT };
    f32 force = 1000.0f;
    memcpy(hit + 9, &other->object_id, 4);
    memcpy(hit + 13, &own->object_id, 4);
    memcpy(hit + 18, &force, 4);
    const f32 whole = own->shield_hp[0] + own->hull_hp;
    g_collision_dmg = false;
    bc_handle_payload(1, hit, sizeof(hit));
    const f32 off = own->shield_hp[0] + own->hull_hp;
    g_collision_dmg = true;
    bc_handle_payload(1, hit, sizeof(hit));
    const f32 on = own->shield_hp[0] + own->hull_hp;
    one_ship();
    ASSERT(off == whole);
    ASSERT(on < whole);
}

/* A game that ignores being put out must not go on hurting others until it is gone. */
TEST(a_player_put_out_holds_no_beams)
{
    one_ship();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    int species = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, species);
    for (int slot = 1; slot <= 2; slot++) {
        bc_peer_t *p = &g_peers.peers[slot];
        p->class_index = species;
        bc_ship_init(&p->ship, cls, species, 0x3fffffff + (slot - 1) * 0x40000, (u8)slot, 0);
        p->state = PEER_IN_GAME;
        p->has_ship = true;
        bc_ship_place(&p->ship, 0.0f, slot == 1 ? 0.0f : 40.0f, 0.0f);
    }
    bc_ship_state_t *s = &g_peers.peers[1].ship;
    s->phaser_target_id = s->tractor_target_id = g_peers.peers[2].ship.object_id;
    ASSERT(phasers_do(30) > 0.0f);

    /* by the name the owner types, and nobody else by it */
    snprintf(g_peers.peers[1].name, sizeof(g_peers.peers[1].name), "Beta Two");
    snprintf(g_peers.peers[2].name, sizeof(g_peers.peers[2].name), "Beta");
    ASSERT(!bc_boot_by_name("Beta_Tw"));

    /* the exact name goes before one that can only be typed like it, whoever came first */
    g_peers.peers[4].state = g_peers.peers[5].state = PEER_LOBBY;
    snprintf(g_peers.peers[4].name, sizeof(g_peers.peers[4].name), "Del Ta");
    snprintf(g_peers.peers[5].name, sizeof(g_peers.peers[5].name), "Del_Ta");
    ASSERT(bc_boot_by_name("Del_Ta"));
    ASSERT(g_peers.peers[4].state == PEER_LOBBY && g_peers.peers[5].state == PEER_REFUSED);
    g_peers.peers[5].state = PEER_LOBBY;
    snprintf(g_peers.peers[5].name, sizeof(g_peers.peers[5].name), "Del\xe9Ta");
    snprintf(g_peers.peers[4].name, sizeof(g_peers.peers[4].name), "Del\xe8Ta");
    ASSERT(!bc_boot_by_name("Del?Ta"));        /* either: neither */
    ASSERT(g_peers.peers[4].state == PEER_LOBBY && g_peers.peers[5].state == PEER_LOBBY);
    g_peers.peers[4].state = g_peers.peers[5].state = PEER_EMPTY;
    ASSERT(!bc_boot_by_name("Gamma"));
    ASSERT(!bc_console_do("kick"));
    ASSERT(!bc_console_do("kick Gamma"));
    ASSERT(bc_console_do("players"));
    ASSERT(bc_console_do("  kick Beta Two \r"));
    ASSERT(!bc_boot_by_name("Beta_Two"));      /* already on the way out */

    /* a player still loading is put out as one who plays */
    const int loading[] = { PEER_WAITING, PEER_CHECKSUMMING, PEER_CHECKSUMMING_FINAL, PEER_LOBBY };
    for (int i = 0; i < 4; i++) {
        g_peers.peers[3].state = loading[i];
        snprintf(g_peers.peers[3].name, sizeof(g_peers.peers[3].name), "Gamma");
        ASSERT(bc_boot_by_name("Gamma"));
        ASSERT_EQ(g_peers.peers[3].state, PEER_REFUSED);
    }
    g_peers.peers[3].state = PEER_EMPTY;
    ASSERT_EQ(g_peers.peers[2].state, PEER_IN_GAME);
    ASSERT_EQ(g_peers.peers[1].state, PEER_REFUSED);
    ASSERT(phasers_do(30) == 0.0f);
    ASSERT_EQ(s->phaser_target_id, -1);
    ASSERT_EQ(s->tractor_target_id, -1);
    one_ship();
}

/* What no client may do to a ship of the server's. */
TEST(a_client_cannot_touch_the_starbase)
{
    ASSERT(mission5());
    g_game_ended = false;
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT], *p = &g_peers.peers[1];
    const i32 id = base->ship.object_id;
    const f32 hull = base->ship.hull_hp;
    const bc_vec3_t at = base->ship.pos;
    f32 before[BC_MAX_SUBSYSTEMS];
    memcpy(before, base->ship.subsystem_hp, sizeof(before));
    i32 system = base->ship.subsys_obj_id[0];
    int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_player_id_take(&g_player_ids, 1, 0);
    p->state = PEER_IN_GAME;
    p->has_ship = false;
    p->object_id = -1;

    /* A ship of its own under the starbase's number, or that of one of its parts. */
    for (int i = 0; i < 2; i++) {
        bc_ship_state_t mine;
        u8 msg[512];
        bc_ship_init(&mine, cls, idx, i ? system : id, 0, 0);
        int len = bc_ship_build_create(&mine, cls, NULL, true, "Mine",
                                       g_system_table[g_system_index].key,
                                       msg, sizeof(msg));
        ASSERT(len > 0);
        bc_handle_payload(1, msg, len);
        ASSERT(!p->has_ship);
        ASSERT_EQ(p->object_id, -1);
    }

    /* Moving it: a position for its number, with no ship and with one. */
    u8 update[] = { BC_OP_STATE_UPDATE, 0, 0, 0, 0, 0, 0, 0, 0, 0x01,
                    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    memcpy(update + 1, &id, 4);
    bc_handle_payload(1, update, sizeof(update));
    bc_ship_init(&p->ship, cls, idx, 0x4000000e, 1, 0);
    p->has_ship = true;
    bc_handle_payload(1, update, sizeof(update));
    ASSERT(base->ship.pos.x == at.x && base->ship.pos.y == at.y);

    /* Running it over: a report that the starbase was hit, from a ship beside it, and
     * one in which its own ship is the one hit. Only the latter is its sender's. */
    bc_ship_place(&p->ship, at.x, at.y + 190.0f, at.z);
    p->ship.told.pos = p->ship.pos;
    base->ship.told.pos = at;
    for (int i = 0; i < 2; i++) {
        u8 hit[22] = { BC_OP_COLLISION_EFFECT };
        i32 source = i ? id : p->ship.object_id, target = i ? p->ship.object_id : id;
        f32 force = 100000.0f;
        memcpy(hit + 9, &source, 4);
        memcpy(hit + 13, &target, 4);
        memcpy(hit + 18, &force, 4);
        bc_handle_payload(1, hit, sizeof(hit));
    }
    ASSERT(base->ship.hull_hp == hull);
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++)
        ASSERT(base->ship.subsystem_hp[i] == before[i]);

    /* Speaking for it: nobody else hears any of it. */
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    player_sends_event(BC_OP_START_FIRING, system);
    player_sends_event(BC_OP_STOP_FIRING, system);
    player_sends_event(BC_OP_SUBSYS_STATUS, system);
    u8 gone[5] = { BC_OP_DESTROY_OBJ };
    memcpy(gone + 1, &id, 4);
    bc_handle_payload(1, gone, sizeof(gone));
    u8 boom[14] = { BC_OP_HULL_HOLE };
    memcpy(boom + 1, &id, 4);
    bc_handle_payload(1, boom, sizeof(boom));
    u8 shot[24] = { BC_OP_TORPEDO_FIRE };
    memcpy(shot + 1, &system, 4);
    bc_handle_payload(1, shot, sizeof(shot));
    ASSERT(g_peers.peers[2].reliable_out.first == NULL);
    ASSERT(base->has_ship && base->ship.hull_hp == hull);

    /* Its own messages still go round. */
    player_sends_event(BC_OP_START_FIRING, p->ship.subsys_obj_id[0] ?
                                           p->ship.subsys_obj_id[0] : 0x4000000f);
    ASSERT_EQ(told_of(2, BC_OP_START_FIRING), 1);

    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    p->has_ship = false;
    mission1();
}

/* The server's ship has no connection: no newcomer is given its place, however full the
 * server, and no packet is taken for one of its. */
TEST(the_starbase_has_no_seat_to_take)
{
    ASSERT(mission5());
    static bc_peer_t before;            /* too large for the stack */
    before = g_peers.peers[BC_BASE_SLOT];
    static bc_peer_mgr_t full;
    full = g_peers;
    for (int i = 0; i < BC_MAX_PLAYERS; i++)
        bc_peers_add(&g_peers, &(bc_addr_t){ .ip = 100u + (u32)i, .port = 1 });
    ASSERT_EQ(bc_peers_add(&g_peers, &(bc_addr_t){ .ip = 200u, .port = 1 }), -1);
    ASSERT(bc_peers_find(&g_peers, &before.addr) != BC_BASE_SLOT);
    ASSERT_EQ(g_peers.peers[BC_BASE_SLOT].ship.object_id, before.ship.object_id);
    ASSERT(strcmp(g_peers.peers[BC_BASE_SLOT].name, "Starbase") == 0);
    g_peers = full;
    mission1();
}

/* What a stock client sends about its own, and only about its own: a new ship, a beam,
 * a torpedo, a pulse. A switch or a stop for another's ship is passed on, as stock
 * clients send those too. */
TEST(a_client_fires_only_what_is_its_own)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    bc_peer_t *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    const i32 mine = bc_make_ship_id(0), theirs = bc_make_ship_id(1);
    int idx = bc_registry_find_ship_index(&g_registry, 7);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_player_id_take(&g_player_ids, 1, 0);
    p->state = PEER_IN_GAME;

    for (int own = 0; own < 2; own++) {
        bc_ship_state_t ship;
        u8 msg[512];
        p->has_ship = false;
        p->object_id = -1;
        bc_ship_init(&ship, cls, idx, own ? mine : theirs, 0, 0);
        int len = bc_ship_build_create(&ship, cls, NULL, true, "Mine",
                                       g_system_table[g_system_index].key,
                                       msg, sizeof(msg));
        ASSERT(len > 0);
        bc_handle_payload(1, msg, len);
        ASSERT_EQ(p->has_ship, own != 0);
    }

    static const u8 KINDS[] = { BC_OP_START_FIRING, BC_OP_TORPEDO_FIRE,
                                BC_OP_PULSE_FIRE };
    for (int i = 0; i < 3; i++) {
        for (int own = 0; own < 2; own++) {
            u8 msg[64] = { KINDS[i] };
            /* a Vor'cha's beam system, its first torpedo tube and its first cannon */
            i32 id = (own ? mine : theirs) + (KINDS[i] == BC_OP_TORPEDO_FIRE ? 10 :
                                              KINDS[i] == BC_OP_PULSE_FIRE ? 7 : 4);
            int len = KINDS[i] == BC_OP_TORPEDO_FIRE ? 18 : 14;
            if (KINDS[i] == BC_OP_START_FIRING)
                len = test_event_message(msg, KINDS[i], (u32)id);
            else
                memcpy(msg + 1, &id, 4);
            bc_reliable_clear(heard);
            bc_handle_payload(1, msg, len);
            ASSERT_EQ(told_of(2, KINDS[i]), own);
        }
    }
    bc_reliable_clear(heard);
    g_peers.peers[2].object_id = theirs;        /* the other has a ship */
    player_sends_event(BC_OP_SUBSYS_STATUS, theirs + 1);
    player_sends_event(BC_OP_STOP_FIRING, theirs + 1);
    ASSERT_EQ(told_of(2, BC_OP_SUBSYS_STATUS), 1);
    ASSERT_EQ(told_of(2, BC_OP_STOP_FIRING), 1);

    bc_reliable_clear(heard);
    p->has_ship = false;
}

/* The room for a mod's ships lets a stock player claim no more than its ship has. */
TEST(a_client_fires_no_weapon_its_ship_does_not_have)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    g_game_ended = false;
    bc_peer_t *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    const i32 mine = bc_make_ship_id(0);
    int idx = bc_registry_find_ship_index(&g_registry, 7);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_player_id_take(&g_player_ids, 1, 0);
    p->state = PEER_IN_GAME;
    p->has_ship = false;
    p->object_id = -1;
    bc_ship_state_t ship;
    u8 create[512];
    bc_ship_init(&ship, cls, idx, mine, 0, 0);
    int len = bc_ship_build_create(&ship, cls, NULL, true, "Mine",
                                   g_system_table[g_system_index].key, create, sizeof(create));
    ASSERT(len > 0);
    bc_handle_payload(1, create, len);
    ASSERT(p->has_ship);

    /* A Vor'cha has three tubes and two cannons: every other number is refused. */
    for (int k = 0; k < 2; k++) {
        const char *type = k ? "pulse_weapon" : "torpedo_tube";
        int has = 0, passed = 0;
        for (int i = 0; i < cls->subsystem_count; i++)
            has += strcmp(cls->subsystems[i].type, type) == 0;
        for (i32 n = 0; n <= BC_MAX_SUBSYSTEMS + 1; n++) {
            u8 msg[64] = { k ? BC_OP_PULSE_FIRE : BC_OP_TORPEDO_FIRE };
            i32 id = mine + n;
            memcpy(msg + 1, &id, 4);
            bc_reliable_clear(heard);
            bc_handle_payload(1, msg, k ? 14 : 18);
            passed += told_of(2, msg[0]);
        }
        ASSERT(has > 0);
        ASSERT_EQ(passed, has);
    }

    /* With stock data a system is at most 63 above its ship. Only data with a ship of
     * more systems moves that. */
    bc_reliable_clear(heard);
    player_sends_event(BC_OP_SUBSYS_STATUS, mine + 0x3f);
    ASSERT_EQ(told_of(2, BC_OP_SUBSYS_STATUS), 1);
    player_sends_event(BC_OP_SUBSYS_STATUS, mine + 0x40);
    player_sends_event(BC_OP_SUBSYS_STATUS, mine + BC_MAX_SUBSYSTEMS);
    ASSERT_EQ(told_of(2, BC_OP_SUBSYS_STATUS), 1);
    int count = g_registry.ships[0].subsystem_count;
    g_registry.ships[0].subsystem_count = 0x40;
    player_sends_event(BC_OP_SUBSYS_STATUS, mine + 0x40);
    ASSERT_EQ(told_of(2, BC_OP_SUBSYS_STATUS), 2);
    player_sends_event(BC_OP_SUBSYS_STATUS, mine + 0x41);
    ASSERT_EQ(told_of(2, BC_OP_SUBSYS_STATUS), 2);
    /* A group of weapons is a system too, and the data may give any the last number. */
    bc_ss_entry_t *group = &g_registry.ships[0].ser_list.entries[0];
    u8 *numbered[] = { &group->part, &group->child_part[0] };
    int children = group->child_count;
    group->child_count = 1;
    for (int i = 0; i < 2; i++) {
        u8 was = *numbered[i];
        *numbered[i] = BC_MAX_SUBSYSTEMS;
        player_sends_event(BC_OP_SUBSYS_STATUS, mine + BC_MAX_SUBSYSTEMS);
        ASSERT_EQ(told_of(2, BC_OP_SUBSYS_STATUS), 3 + i);
        player_sends_event(BC_OP_SUBSYS_STATUS, mine + BC_MAX_SUBSYSTEMS + 1);
        ASSERT_EQ(told_of(2, BC_OP_SUBSYS_STATUS), 3 + i);
        *numbered[i] = was;
    }
    group->child_count = children;
    g_registry.ships[0].subsystem_count = count;

    bc_reliable_clear(heard);
    p->has_ship = false;
}

/* Shots that arrive together all count up to what the ship's own weapons can hold. */
TEST(a_salvo_counts_up_to_what_the_ship_can_fire)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    g_game_ended = false;
    bc_peer_t *p = &g_peers.peers[1];
    const i32 mine = bc_make_ship_id(0);
    int idx = bc_registry_find_ship_index(&g_registry, 7);
    bc_ship_class_t *cls = &g_registry.ships[idx];
    bc_player_id_take(&g_player_ids, 1, 0);
    p->state = PEER_IN_GAME;
    p->has_ship = false;
    p->object_id = -1;
    bc_ship_state_t ship;
    u8 create[512];
    bc_ship_init(&ship, cls, idx, mine, 0, 0);
    int len = bc_ship_build_create(&ship, cls, NULL, true, "Mine",
                                   g_system_table[g_system_index].key, create, sizeof(create));
    bc_handle_payload(1, create, len);
    ASSERT(p->has_ship);
    i32 tube = 0;
    for (int i = 0; i < cls->subsystem_count && !tube; i++)
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") == 0)
            tube = p->ship.subsys_obj_id[i];
    ASSERT(tube != 0);

    /* Eight, as always, from a stock ship; a mod's with 27 tubes fires them all. */
    static const int HOLDS[] = { 0, 27 };
    for (int k = 0; k < 2; k++) {
        if (HOLDS[k]) cls->torpedo_burst = HOLDS[k];
        bc_torpedo_mgr_init(&g_torpedoes);
        p->last_torpedo_time[0] = bc_ms_now() - 60000u;
        for (int i = 0; i < 40; i++) {
            u8 msg[18] = { BC_OP_TORPEDO_FIRE };
            memcpy(msg + 1, &tube, 4);
            msg[7] = 0x7f;                      /* ahead */
            bc_handle_payload(1, msg, sizeof(msg));
        }
        int flying = 0;
        for (int i = 0; i < BC_MAX_TORPEDOES; i++) flying += g_torpedoes.torpedoes[i].active;
        ASSERT(flying == (HOLDS[k] ? HOLDS[k] : 8));
    }
    bc_torpedo_mgr_init(&g_torpedoes);
    p->has_ship = false;
}

/* A mod's missions are what its data says they are, not what their names look like. */
TEST(a_mission_is_what_its_data_says)
{
    static const struct { const char *script; bool teams; int base; } OWN[] = {
        { "Multiplayer.Episode.Mission1.Mission1", false, 0 },
        { "Multiplayer.Episode.Mission2.Mission2", true, 0 },
        { "Multiplayer.Episode.Mission3.Mission3", true, 0 },
        { "Multiplayer.Episode.Mission5.Mission5", true, 30 },
        { "Multiplayer.Episode.Mission21.Mission21", false, 0 },
        { "Multiplayer.Episode.Mission51.Mission51", false, 0 },
    };
    const char *was = g_map_name;
    char why[700];
    for (size_t i = 0; i < sizeof(OWN) / sizeof(OWN[0]); i++) {
        g_map_name = OWN[i].script;
        ASSERT_EQ(bc_mode_load("data/vanilla-1.1", why, sizeof(why)), i < 4);
        ASSERT_EQ(bc_mode_load(NULL, why, sizeof(why)), i < 4);
        ASSERT(i < 4 || strstr(why, "says nothing about it"));
        ASSERT_EQ(bc_mode()->teams, OWN[i].teams);
        ASSERT_EQ(bc_mode()->starbase, OWN[i].base);
        ASSERT(!bc_mode()->spectators);
    }

    const char *path = "test_mode_data/gamemodes/mission51.json";
#ifdef _WIN32
    _mkdir("test_mode_data");
    _mkdir("test_mode_data/gamemodes");
#else
    mkdir("test_mode_data", 0755);
    mkdir("test_mode_data/gamemodes", 0755);
#endif
    FILE *f = fopen(path, "w");
    ASSERT(f != NULL);
    fputs("{\"script\":\"Multiplayer.Episode.Mission51.Mission51\",\"teams\":true,"
          "\"starbase\":7,\"spectators\":true,\"short_name\":\"MINE\"}", f);
    fclose(f);
    bool loaded = bc_mode_load("test_mode_data", why, sizeof(why));
    bc_mode_t mode = *bc_mode();

    /* Nobody finds a deathmatch in the place of a mission that cannot be read. */
#define ITS "{\"script\":\"Multiplayer.Episode.Mission51.Mission51\","
    static const struct { const char *text, *why; } WRONG[] = {
        { "", "it is damaged" },
        { ITS "\"teams\":true", "it is damaged" },
        { "[1, 2]", "it is damaged" },
        { "{\"teams\":true}", "which script" },
        { "{\"script\":\"Multiplayer.Episode.Mission5.Mission5\",\"teams\":true}", "another script" },
        { ITS "\"unsupported\":\"it starts with a message nobody knows\"}", "a message nobody knows" },
        { ITS "\"starbase\":12}", "teams" },
        { ITS "\"teams\":\"yes\"}", "teams" },
        { ITS "\"teams\":true,\"starbase\":\"Heron\"}", "starbase" },
        { ITS "\"teams\":true,\"starbase\":999}", "no number of a ship" },
        { ITS "\"teams\":true,\"starbase\":7.9}", "no number of a ship" },
        { ITS "\"teams\":true,\"starbase\":-0.5}", "no number of a ship" },
        { ITS "\"teams\":true,\"starbase\":250}", "not among the ships" },
        { ITS "\"teams\":true,\"spectators\":2}", "spectators" },
    };
#undef ITS
    size_t refused = 0;
    for (size_t i = 0; i < sizeof(WRONG) / sizeof(WRONG[0]); i++) {
        f = fopen(path, "w");
        ASSERT(f != NULL);
        fputs(WRONG[i].text, f);
        fclose(f);
        bool ok = bc_mode_load("test_mode_data", why, sizeof(why));
        if (!ok && strstr(why, WRONG[i].why)) refused++;
        else printf("%s gave %d %s\n", WRONG[i].text, ok, why);
    }
    /* A mod's data has to say it of the original's names too: its rules may be others. */
    g_map_name = OWN[0].script;
    ASSERT(!bc_mode_load("test_mode_data", why, sizeof(why)));
    g_map_name = OWN[5].script;
    f = fopen(path, "w");
    ASSERT(f != NULL);
    fputs("{\"script\":\"Multiplayer.Episode.Mission51.Mission51\",\"teams\":true,"
          "\"spectators\":true}", f);
    fclose(f);
    ASSERT(bc_mode_load("test_mode_data", why, sizeof(why)));
    ASSERT_EQ(refused, sizeof(WRONG) / sizeof(WRONG[0]));

    /* The start message of such a mission ends in one more byte. */
    one_ship();
    bc_reliable_queue_t *out = &g_peers.peers[1].reliable_out;
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    int len[2] = { 0, 0 };
    for (int k = 0; k < 2; k++) {
        if (k) g_map_name = OWN[0].script;
        g_peers.peers[1].state = PEER_LOBBY;
        bc_reliable_clear(out);
        bc_handle_payload(1, ready, sizeof(ready));
        for (const bc_reliable_entry_t *e = out->first; e; e = e->next)
            if (e->data[5] == BC_MSG_MISSION_INIT) len[k] = e->len;
    }
    remove(path);
    g_map_name = was;
    ASSERT(loaded);
    ASSERT(mode.teams && mode.starbase == 7 && mode.spectators);
    ASSERT(strcmp(mode.short_name, "MINE") == 0);
    ASSERT(len[1] > 0);
    ASSERT_EQ(len[0], len[1] + 1);
}

/* The single-player systems are told as system 0, only on a server that has them on and
 * only to who can load them. Without it nothing a player is sent changes. */
TEST(the_single_player_systems_are_told_only_to_who_can_load_them)
{
    one_ship();
    bc_reliable_queue_t *out = &g_peers.peers[1].reliable_out;
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    /* all maps alone; with the systems, a player without the file; a captain */
    int told[3] = { 0 }, zeros[3] = { 0 }, first[3] = { -1, -1, -1 };
    g_all_maps = true;
    for (int k = 0; k < 3; k++) {
        g_all_systems = k > 0;
        g_peers.peers[1].captain = k == 2;
        g_peers.peers[1].state = PEER_LOBBY;
        bc_reliable_clear(out);
        bc_handle_payload(1, ready, sizeof(ready));
        for (const bc_reliable_entry_t *e = out->first; e; e = e->next) {
            if (e->data[5] != BC_MSG_MISSION_INIT) continue;
            if (!told[k]++) first[k] = e->data[7];
            zeros[k] += e->data[7] == 0;
        }
    }
    g_peers.peers[1].captain = false;
    g_all_maps = g_all_systems = false;
    ASSERT_EQ_INT(9, told[0]);
    ASSERT_EQ_INT(0, zeros[0]);
    ASSERT_EQ_INT(9, told[1]);
    ASSERT_EQ_INT(0, zeros[1]);
    ASSERT_EQ_INT(10, told[2]);
    ASSERT_EQ_INT(1, zeros[2]);
    ASSERT_EQ_INT(0, first[2]);
}

/* Create object 0x02, and a 0x03 too short to say what ship it is, are not passed on
 * and leave the sender's ship as it was. */
TEST(a_client_creates_nothing_but_its_ship)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    bc_peer_t *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_player_id_take(&g_player_ids, 1, 0);
    p->state = PEER_IN_GAME;
    p->has_ship = false;
    p->object_id = -1;

    bc_ship_state_t ship;
    u8 mine[512], other[512];
    bc_ship_init(&ship, cls, idx, bc_make_ship_id(0), 0,
                 (u8)bc_player_id_of(&g_player_ids, 1));
    int len = bc_ship_build_create(&ship, cls, NULL, true, "Mine",
                                   g_system_table[g_system_index].key,
                                   mine, sizeof(mine));
    ASSERT(len > 3);
    bc_handle_payload(1, mine, len);
    ASSERT(p->has_ship);
    const i32 kept = p->object_id;
    const int kept_len = p->spawn_len;

    memcpy(other, mine, (size_t)len);
    other[0] = BC_OP_OBJ_CREATE;
    for (int i = 0; i < 4; i++) other[6 + i] = 0x22;    /* any number at all */
    bc_reliable_clear(heard);
    bc_handle_payload(1, other, len - 1);
    ASSERT_EQ(told_of(2, BC_OP_OBJ_CREATE), 0);

    u8 cut[8] = { BC_OP_OBJ_CREATE_TEAM, 0, 2 };
    bc_handle_payload(1, cut, sizeof(cut));
    ASSERT_EQ(told_of(2, BC_OP_OBJ_CREATE_TEAM), 0);

    ASSERT_EQ(p->object_id, kept);
    ASSERT_EQ(p->spawn_len, kept_len);
    ASSERT(memcmp(p->spawn_payload, mine, (size_t)kept_len) == 0);
    p->has_ship = false;
}

/* Whatever a joiner is told of has a number of its own: a player's things, the starbase
 * of any round with its parts, and all the torpedoes there can be. */
TEST(the_servers_own_numbers_never_meet)
{
    ASSERT(mission5());
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    i32 last = 0;
    for (int round = 0; round < 40; round++) {      /* they come round after 32 */
        bc_server_ships_start();
        ASSERT(base->has_ship && base->ship.object_id != last);
        last = base->ship.object_id;
        int parts = 0;
        for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
            i32 part = base->ship.subsys_obj_id[i];
            if (part == 0) continue;
            parts++;
            ASSERT(part > last && part < BC_LATE_TORPEDO_IDS);
        }
        ASSERT_EQ(parts, 14);
        for (int i = 0; i < BC_MAX_TORPEDOES; i++)
            ASSERT(!bc_server_ships_owns(BC_LATE_TORPEDO_IDS + i));
    }
    /* They are in the last seat's range, where nobody sits on a server of 15. */
    for (int i = 0; i < BC_MAX_TORPEDOES; i++)
        ASSERT_EQ(bc_object_id_to_slot(BC_LATE_TORPEDO_IDS + i), BC_CLIENT_SEATS - 1);
    base->has_ship = false;
    mission1();
}

/* The starbase keeps the way it was turned when it was made. */
TEST(the_starbase_stays_as_it_was_turned)
{
    ASSERT(mission5());
    bc_ship_state_t *ship = &g_peers.peers[BC_BASE_SLOT].ship;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, ship->class_index);
    const bc_vec3_t fwd = ship->fwd, up = ship->up;
    for (int i = 0; i < 30; i++)
        bc_ship_follow_tick(ship, cls, bc_ship_engine_power(ship, cls), 0.1f);
    ASSERT(bc_vec3_dist(fwd, ship->fwd) < 0.001f);
    ASSERT(bc_vec3_dist(up, ship->up) < 0.001f);
    g_peers.peers[BC_BASE_SLOT].has_ship = false;
    mission1();
}

/* The original can give a new round's starbase the number a player's new ship gets, and
 * then nobody else sees that ship. Ours takes a new block of the first player's range
 * each time; that player's game, told of the starbase, numbers on from there. */
TEST(each_new_starbase_takes_a_number_of_its_own)
{
    ASSERT(mission5());
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    i32 before = base->ship.object_id;
    for (int round = 0; round < 40; round++) {
        base->has_ship = false;
        bc_server_ships_start();
        i32 now = base->ship.object_id;
        ASSERT_EQ(bc_object_id_to_slot(now), 0);
        /* the next block, or back to the first after the thirty-second */
        ASSERT(now - before == 0x1000 || before - now == 31 * 0x1000);
        before = now;
    }
    mission1();
}

/* A restart says 0x39 and then takes the starbase away, living or burning, and no
 * player's ship. A starbase that has burnt out is not there to take away. */
TEST(a_restart_takes_the_starbase_away)
{
    one_ship();
    for (int burnt = 0; burnt < 3; burnt++) {
        ASSERT(mission5());
        g_game_ended = false;
        bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT], *p = &g_peers.peers[1];
        bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
        p->state = g_peers.peers[2].state = PEER_IN_GAME;
        p->has_ship = true;
        const i32 old = base->ship.object_id;
        if (burnt) {
            base->has_ship = false;
            base->ship.alive = false;
            base->ship.dying_time = burnt == 1 ? 3.0f : 0.0f;
        }
        bc_reliable_clear(heard);
        u8 restart[1] = { BC_MSG_RESTART };
        bc_handle_payload(1, restart, 1);

        int said = 0, gone = 0;
        bool after = false;
        for (const bc_reliable_entry_t *e = heard->first; e; e = e->next) {
            if (e->data[5] == BC_MSG_RESTART) said++;
            if (e->data[5] != BC_OP_DESTROY_OBJ) continue;
            i32 id;
            memcpy(&id, e->data + 6, 4);
            ASSERT_EQ(id, old);
            after = said == 1;
            gone++;
        }
        ASSERT_EQ(said, 1);
        ASSERT_EQ(gone, burnt < 2);
        ASSERT_EQ(after, burnt < 2);
        p->has_ship = false;
    }
    g_peers.peers[BC_BASE_SLOT].has_ship = false;
    mission1();
}

/* As on the original: while the attacker is cloaked the starbase says at every look that
 * it fires on it, never that it stops, and no beam reaches it. */
TEST(the_starbase_keeps_calling_a_cloaked_attacker)
{
    one_ship();
    ASSERT(mission5());
    g_game_ended = false;
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT], *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    p->ship.alive = true;
    p->ship.cloak_state = BC_CLOAK_CLOAKED;
    p->ship.pos = bc_vec3_add(base->ship.pos, (bc_vec3_t){ 250.0f, 0.0f, 0.0f });
    g_team_mode = true;
    g_player_teams[1] = 0;
    seconds_of_defence(7.5f);
    bc_reliable_clear(heard);
    seconds_of_defence(9.0f);
    ASSERT_EQ(told_of(2, BC_OP_START_FIRING), 3);
    ASSERT_EQ(told_of(2, BC_OP_STOP_FIRING), 0);
    ASSERT_EQ(base->ship.phaser_target_id, -1);
    bc_reliable_clear(heard);
    p->ship.cloak_state = BC_CLOAK_DECLOAKED;
    p->has_ship = false;
    g_team_mode = false;
    g_player_teams[1] = BC_TEAM_NONE;
}

/* While the starbase burns the round is over to the original's script: an attacker lost
 * then is not scored, and the clock cannot end it before the starbase does. */
TEST(nothing_counts_while_the_starbase_burns)
{
    one_ship();
    ASSERT(mission5());
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT], *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_ship_init(&p->ship, cls, p->class_index, 0x4000000e, 1, 1);
    bc_ship_set_hull_hp(&p->ship, cls, 1.0f);
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    g_game_ended = false;
    g_player_deaths[1] = 0;
    base->has_ship = false;
    base->ship.dying_time = 1.0f;
    g_round_end_time = g_game_time;
    bc_check_time_limit();
    ASSERT(!g_game_ended);

    bc_vec3_t above = { 0.0f, 0.0f, cls->hull.high.z + 50.0f };
    bc_vec3_t below = { 0.0f, 0.0f, cls->hull.low.z - 50.0f }, skin;
    ASSERT(bc_hull_trace(cls, above, below, &skin));
    bc_torpedo_t torpedo = { .shooter_slot = 2, .damage = 5000.0f,
                             .damage_radius = 0.2f, .target_id = p->ship.object_id,
                             .from = bc_combat_ship_to_world(&p->ship,
                                 (bc_vec3_t){ skin.x, skin.y, skin.z + 0.05f }),
                             .pos = bc_combat_ship_to_world(&p->ship, below),
                             .dir = bc_vec3_scale(p->ship.up, -1.0f) };
    bc_reliable_clear(heard);
    bc_torpedo_hit(&torpedo, p->ship.object_id,
                   bc_combat_ship_to_world(&p->ship, skin), NULL);
    ASSERT(!p->has_ship);
    ASSERT_EQ(told_of(2, BC_MSG_SCORE_CHANGE), 0);
    ASSERT_EQ(g_player_deaths[1], 0);

    base->ship.dying_time = 0.0f;
    bc_server_ships_tick(0.1f);
    ASSERT(g_game_ended);
    g_game_ended = false;
    g_round_end_time = -1.0f;
    bc_reliable_clear(heard);
    mission1();
}

/* The original counts it, its dedicated host never hearing that the round is over. */
TEST(leaving_after_the_round_is_over_is_still_a_death)
{
    one_ship();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    bc_peer_t *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_ship_init(&p->ship, cls, p->class_index, 0x4000000e, 1, 0);
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    g_player_deaths[1] = 0;
    g_game_ended = true;
    bc_reliable_clear(heard);
    bc_lose_leaving_ship(1);
    ASSERT_EQ(g_player_deaths[1], 1);
    ASSERT_EQ(told_of(2, BC_MSG_SCORE_CHANGE), 1);
    g_game_ended = false;
    g_player_deaths[1] = 0;
    bc_reliable_clear(heard);
}

/* Whoever joins while the starbase burns gets no ship made for it, then the end. */
TEST(a_joiner_while_the_starbase_burns)
{
    one_ship();
    ASSERT(mission5());
    bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    g_game_ended = false;
    bc_reliable_clear(heard);
    bc_send_late_join_state(2, false);
    int living = told_of(2, BC_OP_OBJ_CREATE) + told_of(2, BC_OP_OBJ_CREATE_TEAM);
    base->has_ship = false;
    base->ship.dying_time = 1.0f;
    bc_reliable_clear(heard);
    bc_send_late_join_state(2, false);
    ASSERT_EQ(told_of(2, BC_OP_OBJ_CREATE) + told_of(2, BC_OP_OBJ_CREATE_TEAM), living - 1);
    base->ship.dying_time = 0.0f;
    bc_server_ships_tick(0.1f);
    ASSERT_EQ(told_of(2, BC_MSG_END_GAME), 1);
    g_game_ended = false;
    bc_reliable_clear(heard);
    mission1();
}

/* A ship's third byte is its player's number: the sender's own goes on untouched, any
 * other is replaced, and a late joiner gets the same bytes. */
TEST(a_ship_is_made_only_in_its_senders_name)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    bc_peer_t *p = &g_peers.peers[1];
    bc_reliable_queue_t *heard = &g_peers.peers[2].reliable_out;
    int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_player_id_take(&g_player_ids, 1, 0);
    bc_player_id_leave(&g_player_ids, 1, 0);      /* left, and back under another number */
    const u8 number = (u8)bc_player_id_take(&g_player_ids, 1, 0);
    p->state = PEER_IN_GAME;

    bc_ship_state_t ship;
    u8 mine[512], theirs[512];
    bc_ship_init(&ship, cls, idx, bc_make_ship_id(0), 0, number);
    int len = bc_ship_build_create(&ship, cls, NULL, true, "Mine",
                                   g_system_table[g_system_index].key,
                                   mine, sizeof(mine));
    ASSERT(len > 3);
    ASSERT_EQ(mine[2], number);
    for (int sent_as = 0; sent_as < 2; sent_as++) {
        memcpy(theirs, mine, (size_t)len);
        if (sent_as) theirs[2] = BC_HOST_PLAYER_ID;
        p->has_ship = false;
        p->object_id = -1;
        bc_reliable_clear(heard);
        bc_handle_payload(1, theirs, len);
        ASSERT(heard->first != NULL);
        ASSERT(memcmp(heard->first->data + 5, mine, (size_t)len) == 0 ||
               memcmp(heard->first->data, mine, (size_t)len) == 0);
        ASSERT_EQ(p->spawn_len, len);
        ASSERT(memcmp(p->spawn_payload, mine, (size_t)len) == 0);
    }
    p->has_ship = false;
    bc_reliable_clear(heard);
}

TEST(a_new_round_has_no_holes)
{
    one_ship();
    hit(1.0f);
    g_game_ended = true;
    bc_keep_empty_server_open();        /* starts a round */
    ASSERT_EQ_INT(g_holes[1].count, 0);
}

/* The original's host sends a torpedo with what it kept of the launch. */
/* A torpedo takes its share of a weak shield and flies on with the rest: it hurts
 * the hull when it gets there, not before. */
typedef enum { GOES_HOME, SLIPS_AWAY, TARGET_LEAVES } flight_t;

static void fly_through_a_weak_shield(flight_t flight, f32 *shields_at, f32 *hull_at,
                                      f32 *shields_lost, f32 *hull_lost)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);      /* also when this case is run alone */
    bc_peer_t *p = &g_peers.peers[2];
    p->class_index = bc_registry_find_ship_index(&g_registry, 3);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_ship_init(&p->ship, cls, p->class_index, 0x4003ffff, 2, 0);
    bc_ship_assign_subsystem_ids(&p->ship, cls);
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    f32 shields = 0.0f;
    for (int i = 0; i < 6; i++) shields += p->ship.shield_hp[i] = cls->shield_hp[i] * 0.3f;
    const f32 hull = p->ship.hull_hp;

    bc_projectile_def_t kind = { .damage = 1000.0f, .damage_radius_factor = 0.2f,
                                 .lifetime = 30.0f };
    bc_vec3_t from = { 0.0f, 0.0f, -40.0f }, way = { 0.0f, 0.0f, 1.0f };
    bc_torpedo_mgr_init(&g_torpedoes);
    bc_torpedo_spawn(&g_torpedoes, &kind, 1, -1, way, NULL,
                     bc_combat_ship_to_world(&p->ship, from),
                     bc_vec3_sub(bc_combat_ship_to_world(&p->ship, way), p->ship.pos),
                     3.8f);

    *shields_at = *hull_at = -1.0f;
    for (f32 t = 0.0f; t < 30.0f && g_torpedoes.count > 0; t += 0.033f) {
        bc_torpedo_tick(&g_torpedoes, 0.033f, bc_torpedo_target, bc_torpedo_meet,
                        bc_torpedo_hit, NULL);
        f32 now = 0.0f;
        for (int i = 0; i < 6; i++) now += p->ship.shield_hp[i];
        if (*shields_at < 0.0f && now < shields) {
            *shields_at = t;
            if (flight == TARGET_LEAVES) p->has_ship = false;
            if (flight == SLIPS_AWAY) p->ship.pos.x += 30.0f;
        }
        if (*hull_at < 0.0f && p->ship.hull_hp < hull) *hull_at = t;
    }
    *shields_lost = shields;
    for (int i = 0; i < 6; i++) *shields_lost -= p->ship.shield_hp[i];
    *hull_lost = hull - p->ship.hull_hp;
    p->has_ship = false;
    p->state = PEER_EMPTY;
}

TEST(a_torpedo_reaches_the_hull_after_the_shield)
{
    f32 shields_at, hull_at, shields, hull;
    fly_through_a_weak_shield(GOES_HOME, &shields_at, &hull_at, &shields, &hull);
    ASSERT(shields_at >= 0.0f);
    ASSERT(hull_at > shields_at + 0.1f);
    ASSERT(shields > 0.0f && hull > 0.0f);
}

TEST(a_torpedo_may_miss_the_hull_behind_a_shield)
{
    f32 shields_at, hull_at, shields, hull;
    fly_through_a_weak_shield(SLIPS_AWAY, &shields_at, &hull_at, &shields, &hull);
    ASSERT(shields_at >= 0.0f);
    ASSERT(hull_at < 0.0f && hull == 0.0f);
}

TEST(a_torpedo_past_a_shield_hurts_no_ship_that_has_left)
{
    f32 shields_at, hull_at, shields, hull;
    fly_through_a_weak_shield(TARGET_LEAVES, &shields_at, &hull_at, &shields, &hull);
    ASSERT(shields_at >= 0.0f);
    ASSERT(hull == 0.0f);
    ASSERT_EQ_INT(g_torpedoes.count, 0);
}

TEST(a_torpedo_outlives_its_shooter)
{
    one_ship();
    bc_torpedo_mgr_init(&g_torpedoes);
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    ASSERT(bc_player_id_take(&g_player_ids, 1, 1) > 0);
    /* a spawn with no name, in the system "abc" */
    bc_peer_t *shooter = &g_peers.peers[1];
    memcpy(shooter->spawn_payload + 48, "\003abc", 4);
    shooter->spawn_len = 52;

    bc_torpedo_t *t = &g_torpedoes.torpedoes[0];
    t->active = true;
    t->shooter_slot = 1;
    bc_torpedo_launched(0, 1);
    ASSERT_EQ_INT(t->system_len, 3);

    shooter->state = PEER_EMPTY;        /* gone, and its torpedo counts for nobody */
    shooter->has_ship = false;
    t->shooter_slot = 0;
    ASSERT_EQ_INT(sent(BC_OP_OBJ_CREATE, NULL), 1);
}

TEST(a_number_given_again_has_no_old_entry)
{
    memset(&g_peers, 0, sizeof(g_peers));
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
    bc_peers_add(&g_peers, &(bc_addr_t){ 0 });      /* the host's own seat */
    g_info.maxplayers = 9;
    g_gone_scores[BC_FIRST_PLAYER_ID].listed = true;

    const bc_addr_t from = { 0x0100007F, 0x0500 };
    bc_handle_connect(&from, 1);
    ASSERT(!g_gone_scores[BC_FIRST_PLAYER_ID].listed);
}

/* Seat 1 loses a ship of this number, which the player in seat 2 has seen. */
static void lose_seat_one(i32 number)
{
    bc_peer_t *p = &g_peers.peers[1];
    p->has_ship = true;
    p->class_index = 0;
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0, number, 1, 0);
    bc_lose_leaving_ship(1);
}

static void fill(bc_reliable_queue_t *q, int count)
{
    const u8 other = 0;
    bc_reliable_clear(q);
    while (q->count < count)
        if (!bc_reliable_add(q, 0x32, &other, 1, 0)) break;
}

static bc_reliable_queue_t *wreck_setup(void)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_clear_wrecks = true;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    return &g_peers.peers[2].reliable_out;
}

static void wreck_done(bc_reliable_queue_t *q)
{
    bc_reliable_clear(q);
    g_clear_wrecks = true;
    g_registry_loaded = false;
}

/* The seat's next loss does not take over a removal still owed. */
TEST(a_second_loss_keeps_the_owed_removal)
{
    bc_reliable_queue_t *q = wreck_setup();
    lose_seat_one(0x3fffffff);
    fill(q, BC_RELIABLE_MAX_ENTRIES);
    bc_clear_seat_wreck(1);
    lose_seat_one(0x3ffffff0);
    bc_reliable_clear(q);
    bc_wrecks_tick();
    const int sent_then = removals_queued(q);
    i32 number = 0;
    if (q->first) memcpy(&number, q->first->data + 6, 4);
    wreck_done(q);
    ASSERT_EQ_INT(sent_then, 1);
    ASSERT_EQ_INT(number, 0x3fffffff);
}

/* Due when the newcomer connected, so still sent when the checks end late. */
TEST(a_wreck_due_at_connect_is_removed_after_late_checks)
{
    bc_reliable_queue_t *q = wreck_setup();
    const f32 now = g_game_time;
    lose_seat_one(0x3fffffff);
    bc_forget_seat_wrecks(1);
    g_game_time = now + 60.0f;
    bc_clear_seat_wreck(1);
    const int sent_then = removals_queued(q);
    g_game_time = now;
    wreck_done(q);
    ASSERT_EQ_INT(sent_then, 1);
}

/* The last places of a queue are left to a ship's creation. */
TEST(a_wreck_removal_leaves_room_for_a_creation)
{
    bc_reliable_queue_t *q = wreck_setup();
    lose_seat_one(0x3fffffff);
    fill(q, BC_RELIABLE_MAX_ENTRIES - 2);
    bc_clear_seat_wreck(1);
    bc_wrecks_tick();
    const int sent_then = removals_queued(q);
    wreck_done(q);
    ASSERT_EQ_INT(sent_then, 0);
}

/* A removal still owed under a new ship's number would delete that ship. */
TEST(an_owed_removal_is_dropped_when_its_number_is_used_again)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    lose_seat_one(bc_make_ship_id(0));
    fill(q, BC_RELIABLE_MAX_ENTRIES);
    bc_clear_seat_wreck(1);

    bc_ship_state_t ship;
    u8 msg[512];
    const u8 number = (u8)bc_player_id_take(&g_player_ids, 1, 0);
    bc_ship_init(&ship, cls, idx, bc_make_ship_id(0), 0, number);
    int len = bc_ship_build_create(&ship, cls, NULL, true, "New",
                                   g_system_table[g_system_index].key, msg, sizeof(msg));
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[1].has_ship = false;
    g_peers.peers[1].object_id = -1;
    bc_reliable_clear(q);
    bc_handle_payload(1, msg, len);
    bc_wrecks_tick();
    const int sent_then = removals_queued(q);
    wreck_done(q);
    ASSERT(len > 3);
    ASSERT_EQ_INT(sent_then, 0);
}

/* A newcomer is given a seat whose wreck burns only when no other is free. */
TEST(a_burning_seat_is_the_last_one_given)
{
    static bc_peer_mgr_t mgr;
    memset(&mgr, 0, sizeof(mgr));
    const bc_addr_t from = { 0x0100007F, 0x0500 };
    bc_peers_add(&mgr, &from);                          /* the host's own seat */
    float burning[BC_MAX_PLAYERS] = { 0.0f };
    burning[1] = 9.0f;
    ASSERT_EQ_INT(bc_peers_add_player(&mgr, &from, 3, 0, burning), 2);
    burning[3] = 4.0f;                                  /* both left burn: the soonest */
    ASSERT_EQ_INT(bc_peers_add_player(&mgr, &from, 3, 0, burning), 3);
    ASSERT_EQ_INT(bc_peers_add_player(&mgr, &from, 3, 0, burning), 1);
}

/* The last file check of a newcomer to seat 1 comes in. */
static void last_check_passed(void)
{
    u8 resp[10] = { BC_OP_CHECKSUM_RESP, 0xFF };
    bc_transport_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.payload = resp;
    msg.payload_len = (int)sizeof(resp);
    bc_handle_checksum_response(1, &msg);
}

/* Started only once the seat's wreck is gone, since its ship would have the number. */
TEST(a_newcomer_waits_for_the_seats_wreck)
{
    bc_reliable_queue_t *q = wreck_setup();
    const f32 now = g_game_time;
    g_no_checksum = true;
    lose_seat_one(0x3fffffff);
    bc_forget_seat_wrecks(1);
    g_peers.peers[1].state = PEER_CHECKSUMMING_FINAL;
    last_check_passed();
    last_check_passed();                                /* asked again, it still waits */
    bc_seat_wait_tick();
    const int early = (int)g_peers.peers[1].state;
    g_game_time = now + 60.0f;
    bc_seat_wait_tick();
    const int late = (int)g_peers.peers[1].state;

    /* --keep-wrecks: started at once, as the original does */
    g_game_time = now;
    lose_seat_one(0x3ffffff0);
    g_clear_wrecks = false;
    g_peers.peers[1].state = PEER_CHECKSUMMING_FINAL;
    last_check_passed();
    const int kept = (int)g_peers.peers[1].state;

    g_no_checksum = false;
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    wreck_done(q);
    ASSERT_EQ_INT(early, PEER_CHECKSUMMING_FINAL);
    ASSERT_EQ_INT(late, PEER_LOBBY);
    ASSERT_EQ_INT(kept, PEER_LOBBY);
}

/* An empty server starts its clock over after an hour; a wreck burning then must hold
 * its seat for what is left of its burning, not for another hour. */
TEST(a_wreck_burning_as_the_clock_starts_over_still_burns_out)
{
    bc_reliable_queue_t *q = wreck_setup();
    const f32 now = g_game_time;
    bc_match_clock_t clock = { BC_MATCH_CLOCK_MAX_IDLE_MS - 1000u };
    g_game_time = bc_match_clock_advance(&clock, 0);
    lose_seat_one(0x3fffffff);
    g_game_time = bc_match_clock_advance(&clock, 2000);
    const f32 before = bc_seat_wreck_seconds(1);
    const f32 dropped = bc_match_clock_restart_if_idle(&clock, 0);
    bc_game_clock_restarted(dropped);
    g_game_time = bc_match_clock_advance(&clock, 0);
    const f32 after = bc_seat_wreck_seconds(1);
    g_game_time = bc_match_clock_advance(&clock, 60000);
    const f32 later = bc_seat_wreck_seconds(1);
    g_game_time = now;
    wreck_done(q);
    ASSERT(dropped > 3600.0f);
    ASSERT(before > 0.0f);
    ASSERT(after > before - 0.01f && after < before + 0.01f);
    ASSERT(later == 0.0f);
}

/* One who leaves while waiting is not started afterwards. */
TEST(a_newcomer_who_leaves_while_waiting_is_forgotten)
{
    bc_reliable_queue_t *q = wreck_setup();
    const f32 now = g_game_time;
    g_no_checksum = true;
    lose_seat_one(0x3fffffff);
    g_peers.peers[1].state = PEER_CHECKSUMMING_FINAL;
    last_check_passed();
    g_peers.peers[1].state = PEER_EMPTY;
    bc_seat_wait_tick();
    g_game_time = now + 60.0f;
    g_peers.peers[1].state = PEER_CHECKSUMMING_FINAL;   /* somebody else, still checking */
    bc_seat_wait_tick();
    const int then = (int)g_peers.peers[1].state;
    g_game_time = now;
    g_no_checksum = false;
    wreck_done(q);
    ASSERT_EQ_INT(then, PEER_CHECKSUMMING_FINAL);
}

/* Seat 1 announces its ship of this number. */
static void seat_one_flies(i32 number)
{
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_ship_state_t ship;
    u8 msg[512];
    bc_ship_init(&ship, cls, idx, number, 0, 0);
    int len = bc_ship_build_create(&ship, cls, NULL, true, "Old",
                                   g_system_table[g_system_index].key, msg, sizeof(msg));
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[1].has_ship = false;
    g_peers.peers[1].object_id = -1;
    bc_handle_payload(1, msg, len);
}

/* Given out, a seat's earlier ship numbers are deleted for the others, once each. */
TEST(a_seats_old_ships_are_removed_when_it_is_given_out)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    seat_one_flies(bc_make_ship_id(0));
    seat_one_flies(bc_make_ship_id(0) + 0x80);
    seat_one_flies(bc_make_ship_id(0) + 0x80);
    g_game_ended = true;
    bc_keep_empty_server_open();                        /* a round restart */
    g_peers.peers[2].state = PEER_IN_GAME;
    bc_reliable_clear(q);
    bc_forget_seat_wrecks(1);
    bc_clear_seat_wreck(1);
    bc_wrecks_tick();
    const int given = removals_queued(q);

    g_clear_wrecks = false;                             /* --keep-wrecks */
    bc_reliable_clear(q);
    bc_clear_seat_wreck(1);
    const int kept = removals_queued(q);
    wreck_done(q);
    ASSERT_EQ_INT(given, 2);                            /* also after a new round */
    ASSERT_EQ_INT(kept, 0);
}

/* One not yet sent is not sent after a new ship has taken the number. */
TEST(an_old_number_taken_again_is_no_longer_removed)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    seat_one_flies(bc_make_ship_id(0) + 0x100);
    fill(q, BC_RELIABLE_MAX_ENTRIES);
    bc_forget_seat_wrecks(1);
    bc_clear_seat_wreck(1);
    seat_one_flies(bc_make_ship_id(0) + 0x100);
    bc_reliable_clear(q);
    bc_wrecks_tick();
    bool named = false;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next) {
        i32 number = 0;
        memcpy(&number, e->data + 6, 4);
        if (e->data[5] == BC_OP_DESTROY_OBJ && number == bc_make_ship_id(0) + 0x100) named = true;
    }
    wreck_done(q);
    ASSERT(!named);
}

/* Player 2 is loading: in the lobby, with the mission and no panel for a ship yet. */
static bc_reliable_queue_t *a_player_loading(void)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    g_peers.peers[2].state = PEER_LOBBY;
    return q;
}

static void says_ready(int slot)
{
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(slot, ready, (int)sizeof(ready));
}

/* A round that ends while a player loads is told them after their MissionInit: sooner,
 * a stock game hangs. */
TEST(a_player_who_loaded_through_a_rounds_end_hears_of_it_after_mission_init)
{
    bc_reliable_queue_t *q = a_player_loading();
    bc_end_round(BC_END_REASON_TIME_UP, "test");
    const int loading = told_of(2, BC_MSG_END_GAME);
    says_ready(2);
    const int told = told_of(2, BC_MSG_END_GAME);
    const int init = place_of(2, BC_MSG_MISSION_INIT), end = place_of(2, BC_MSG_END_GAME);
    says_ready(2);
    const int again = told_of(2, BC_MSG_END_GAME);
    wreck_done(q);
    g_game_ended = false;
    ASSERT_EQ(loading, 0);
    ASSERT_EQ(told, 1);
    ASSERT(init >= 0 && end > init);
    ASSERT_EQ(again, 1);
}

/* With the next round begun before they are ready, the old one's end is not theirs. */
TEST(a_player_who_loaded_through_an_end_and_a_restart_hears_neither)
{
    bc_reliable_queue_t *q = a_player_loading();
    bc_restart_round("test");
    says_ready(2);
    const int ends_told = told_of(2, BC_MSG_END_GAME), inits = told_of(2, BC_MSG_MISSION_INIT);
    wreck_done(q);
    ASSERT_EQ(ends_told, 0);
    ASSERT(inits > 0);
}

/* A ship stops a loading stock client in a window for good, so none goes there. */
TEST(a_ship_that_appears_while_a_player_loads_reaches_them_once)
{
    bc_reliable_queue_t *q = a_player_loading();
    seat_one_flies(bc_make_ship_id(0));
    const int loading = told_of(2, BC_OP_OBJ_CREATE_TEAM);
    says_ready(2);
    const int joined = told_of(2, BC_OP_OBJ_CREATE_TEAM);
    seat_one_flies(bc_make_ship_id(0) + 0x80);          /* and one after that */
    const int later = told_of(2, BC_OP_OBJ_CREATE_TEAM);
    wreck_done(q);
    ASSERT_EQ_INT(loading, 0);
    ASSERT_EQ_INT(joined, 1);
    ASSERT_EQ_INT(later, 2);
}

/* Replaced before "ready": only the ship there is, and nothing to take away. */
TEST(a_ship_replaced_while_a_player_loads_is_not_told)
{
    bc_reliable_queue_t *q = a_player_loading();
    seat_one_flies(bc_make_ship_id(0));
    seat_one_flies(bc_make_ship_id(0) + 0x80);
    const int loading = told_of(2, BC_OP_OBJ_CREATE_TEAM) + removals_queued(q);
    says_ready(2);
    bc_wrecks_tick();
    const int joined = told_of(2, BC_OP_OBJ_CREATE_TEAM);
    const int removed = removals_queued(q);
    wreck_done(q);
    ASSERT_EQ_INT(loading, 0);
    ASSERT_EQ_INT(joined, 1);
    ASSERT_EQ_INT(removed, 0);
}

/* Come and gone before "ready": neither the ship nor its removal. */
TEST(a_ship_that_comes_and_goes_while_a_player_loads_leaves_nothing)
{
    bc_reliable_queue_t *q = a_player_loading();
    seat_one_flies(bc_make_ship_id(0));
    u8 destruct = BC_OP_SELF_DESTRUCT;
    bc_handle_payload(1, &destruct, 1);
    const bool gone = !g_peers.peers[1].has_ship;
    says_ready(2);
    bc_wrecks_tick();
    const int told = told_of(2, BC_OP_OBJ_CREATE_TEAM);
    const int removed = removals_queued(q);
    wreck_done(q);
    ASSERT(gone);
    ASSERT_EQ_INT(told, 0);
    ASSERT_EQ_INT(removed, 0);
}

/* Who may restart: the earliest player still here, whatever seat a later one got, and
 * never one of the server's captains. */
TEST(the_earliest_player_restarts_not_the_lowest_seat)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    g_peers.peers[1].state = g_peers.peers[2].state = g_peers.peers[3].state = PEER_IN_GAME;
    g_peers.peers[1].arrived = 3;                       /* back, in a low seat */
    g_peers.peers[2].arrived = 2;
    g_peers.peers[3].arrived = 1;
    g_peers.peers[3].captain = true;

    u8 restart = BC_MSG_RESTART;
    bc_reliable_clear(q);
    bc_handle_payload(1, &restart, 1);
    const int later = told_of(2, BC_MSG_RESTART);
    bc_handle_payload(3, &restart, 1);
    const int captain = told_of(2, BC_MSG_RESTART);
    bc_handle_payload(2, &restart, 1);
    const int earliest = told_of(2, BC_MSG_RESTART);
    g_peers.peers[3].captain = false;
    wreck_done(q);
    ASSERT_EQ_INT(later, 0);
    ASSERT_EQ_INT(captain, 0);
    ASSERT_EQ_INT(earliest, 1);
}

/* A seat that is free again goes to somebody who came later than those still here. */
TEST(a_seat_taken_again_counts_as_the_latest_arrival)
{
    static bc_peer_mgr_t mgr;
    bc_peers_init(&mgr);
    bc_addr_t a = { 1, 1 }, b = { 2, 2 }, c = { 3, 3 };
    bc_peers_add(&mgr, &a);                             /* seat 0 */
    const int first = bc_peers_add(&mgr, &b);
    const int second = bc_peers_add(&mgr, &c);
    bc_peers_remove(&mgr, first);
    const int back = bc_peers_add(&mgr, &b);
    ASSERT_EQ_INT(back, first);
    ASSERT(mgr.peers[back].arrived > mgr.peers[second].arrived);
}

/* A leaver's torpedo: the damage and the kill are under their number, and the server's
 * own seat gets nothing. */
TEST(a_leavers_torpedo_is_the_leavers_and_not_the_servers)
{
    one_ship();
    mission1();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    bc_peer_t *p = &g_peers.peers[1];
    bc_player_id_take(&g_player_ids, 1, 0);
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                 p->class_index, 0x4000000e, 1, 0);
    teams();
    g_team_mode = false;
    g_player_scores[0] = g_player_kills[0] = 0;
    g_player_deaths[1] = 0;

    leavers_torpedo(1, 500.0f);
    const f32 hurt = g_gone_damage[1][GONE_NUMBER];
    const f32 servers = g_damage_ledger[1][0].shield_damage + g_damage_ledger[1][0].hull_damage;
    const bool alive = p->ship.alive;
    leavers_torpedo(1, 1000000.0f);
    const int kills = g_gone_scores[GONE_NUMBER].kills;
    const int score = g_gone_scores[GONE_NUMBER].score;
    const int deaths = g_player_deaths[1];
    g_player_deaths[1] = 0;

    ASSERT(alive && hurt > 0.0f);
    ASSERT(servers == 0.0f);
    ASSERT_EQ_INT(kills, 1);
    ASSERT_EQ_INT(deaths, 1);
    ASSERT(score > 0);
    ASSERT_EQ_INT(g_player_kills[0], 0);
    ASSERT_EQ_INT(g_player_scores[0], 0);
}

/* A round restart deletes no player's ship, as the original's server does not: a stock
 * client can crash on that. */
TEST(a_restart_removes_no_ship)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    seat_one_flies(bc_make_ship_id(0));
    seat_one_flies(bc_make_ship_id(0) + 0x80);
    u8 restart = BC_MSG_RESTART;
    g_peers.peers[2].state = PEER_IN_GAME;
    bc_reliable_clear(q);
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    bc_handle_payload(1, &restart, 1);
    bc_wrecks_tick();
    const int watcher = removals_queued(q);
    const int own = removals_queued(&g_peers.peers[1].reliable_out);
    int restarts = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next)
        restarts += e->data[5] == BC_MSG_RESTART;
    wreck_done(q);
    ASSERT_EQ_INT(restarts, 1);
    ASSERT_EQ_INT(watcher, 0);
    ASSERT_EQ_INT(own, 0);
}

/* In the round after a restart a wreck still goes before a new ship appears in its place,
 * and a newcomer's seat is still cleared of the ships flown from it. */
TEST(wrecks_are_still_cleared_after_a_restart)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    seat_one_flies(bc_make_ship_id(0));
    u8 restart = BC_MSG_RESTART;
    g_peers.peers[2].state = PEER_IN_GAME;
    bc_handle_payload(1, &restart, 1);
    seat_one_flies(bc_make_ship_id(0) + 0x80);
    bc_lose_leaving_ship(1);                            /* lost where it appeared */
    bc_reliable_clear(q);
    seat_one_flies(bc_make_ship_id(0) + 0x100);
    const int respawn = removals_queued(q);

    bc_forget_seat_wrecks(1);                           /* seat 1 has a new player */
    bc_reliable_clear(q);
    bc_clear_seat_wreck(1);
    bc_wrecks_tick();
    const int newcomer = removals_queued(q);
    wreck_done(q);
    ASSERT_EQ_INT(respawn, 1);
    ASSERT(newcomer > 0);
}

/* After more lives than are kept, the number a new connection starts with still is; and
 * a watcher without room is sent the rest as room is made. */
TEST(a_seats_first_number_is_never_let_go)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    for (int i = 0; i < 70; i++) seat_one_flies(bc_make_ship_id(0) + i * 0x80);
    fill(q, BC_RELIABLE_MAX_ENTRIES);
    bc_forget_seat_wrecks(1);
    bc_clear_seat_wreck(1);
    bool first = false;
    int sent = 0;
    for (int tick = 0; tick < 20; tick++) {
        bc_reliable_clear(q);
        bc_wrecks_tick();
        sent += removals_queued(q);
        for (const bc_reliable_entry_t *e = q->first; e; e = e->next) {
            i32 number = 0;
            memcpy(&number, e->data + 6, 4);
            if (e->data[5] == BC_OP_DESTROY_OBJ && number == bc_make_ship_id(0)) first = true;
        }
    }
    wreck_done(q);
    ASSERT(first);
    ASSERT_EQ_INT(sent, 64);
}

/* A wreck of seat 1, which the player in seat 2 has seen go; then how many times that
 * player is told to delete it. */
static int wreck_removals(bool wanted, bool seat_was_free)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_clear_wrecks = wanted;
    g_peers.peers[1].class_index = 0;
    bc_ship_init(&g_peers.peers[1].ship, bc_registry_get_ship(&g_registry, 0), 0,
                 0x3fffffff, 1, 0);
    bc_lose_leaving_ship(1);
    if (seat_was_free) bc_forget_seat_wrecks(2);

    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    bc_reliable_clear(q);
    bc_clear_seat_wreck(1);
    bc_clear_seat_wreck(1);             /* once it is queued, not again */
    int n = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next)
        if (e->data[5] == BC_OP_DESTROY_OBJ) n++;
    bc_reliable_clear(q);
    g_clear_wrecks = true;
    g_registry_loaded = false;
    return n;
}

TEST(a_wreck_under_a_newcomers_number_is_removed_for_those_who_have_it)
{
    ASSERT_EQ_INT(wreck_removals(true, false), 1);
    ASSERT_EQ_INT(wreck_removals(true, true), 0);       /* never had the ship */
    ASSERT_EQ_INT(wreck_removals(false, false), 0);     /* --keep-wrecks */
}

/* The same when the wreck still burns where the new ship appears. */
TEST(a_wreck_without_room_is_not_removed_under_its_successor)
{
    bc_reliable_queue_t *q = wreck_setup();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    lose_seat_one(bc_make_ship_id(0));
    fill(q, BC_RELIABLE_MAX_ENTRIES - 2);

    bc_ship_state_t ship;
    u8 msg[512];
    const u8 number = (u8)bc_player_id_take(&g_player_ids, 1, 0);
    bc_ship_init(&ship, cls, idx, bc_make_ship_id(0), 0, number);
    int len = bc_ship_build_create(&ship, cls, NULL, true, "New",
                                   g_system_table[g_system_index].key, msg, sizeof(msg));
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[1].has_ship = false;
    g_peers.peers[1].object_id = -1;
    bc_handle_payload(1, msg, len);
    bc_reliable_clear(q);
    bc_wrecks_tick();
    const int sent_then = removals_queued(q);
    wreck_done(q);
    ASSERT(len > 3);
    ASSERT_EQ_INT(sent_then, 0);
}

/* --mend-first-switch. The system numbers the queue switches, 1 bit each way. */
static int switches_queued(const bc_reliable_queue_t *q, const bc_ship_state_t *ship,
                           const bc_ship_class_t *cls, const i8 *expected)
{
    bool seen[BC_SS_MAX_ENTRIES] = { false };
    int n = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next) {
        i32 id;
        bool on;
        if (e->data[5] != BC_OP_SUBSYS_STATUS ||
            !bc_parse_system_switch(e->data + 5, 18, &id, &on)) continue;
        for (int i = 0; i < cls->ser_list.count; i++)
            if (ship->subsys_obj_id[cls->ser_list.entries[i].hp_index] == id &&
                expected[i] == (on ? 1 : 0) && !seen[i]) {
                seen[i] = true;                 /* told twice, it counts once */
                n++;
            }
    }
    return n;
}

/* A new ship of this kind arrives from seat 1, with its shields off if asked. Returns
 * how many of the switches its owner is told are those of its own message. */
static int told_switches(int species, bool mend, bool shields_off, int *should, int *all)
{
    static bc_ship_state_t ship;
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_game_ended = false;
    const int idx = bc_registry_find_ship_index(&g_registry, species);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    u8 msg[512];
    const u8 number = (u8)bc_player_id_take(&g_player_ids, 1, 0);
    bc_ship_init(&ship, cls, idx, bc_make_ship_id(0), 0, number);
    bc_ship_assign_subsystem_ids(&ship, cls);
    for (int i = 0; shields_off && i < cls->ser_list.count; i++)
        ship.subsys_enabled[i] = false;
    const int len = bc_ship_build_create(&ship, cls, &ship, true, "New",
                                         g_system_table[g_system_index].key, msg,
                                         sizeof(msg));
    g_peers.peers[1].has_ship = false;
    g_peers.peers[1].object_id = -1;
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    g_mend_first_switch = mend;
    bc_handle_payload(1, msg, len);
    g_mend_first_switch = false;

    i8 expected[BC_SS_MAX_ENTRIES];
    memset(expected, -1, sizeof(expected));
    *should = 0;
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        const char *type = e->child_count ? "" : cls->subsystems[e->hp_index].type;
        if (e->format != BC_SS_FORMAT_POWERED && e->format != BC_SS_FORMAT_SHIELD) continue;
        if (strcmp(type, "cloak") == 0) continue;            /* never told */
        expected[i] = !shields_off;
        (*should)++;
    }
    const bc_reliable_queue_t *q = &g_peers.peers[1].reliable_out;
    *all = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next)
        if (e->data[5] == BC_OP_SUBSYS_STATUS) (*all)++;
    return switches_queued(q, &g_peers.peers[1].ship, cls, expected);
}

/* Every ship a player can fly: told only when asked, and each switch as it already is. */
TEST(a_new_ships_owner_is_told_its_switches_only_when_asked)
{
    int should, all, ships = 0;
    for (int species = 1; species <= 45; species++) {
        g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_registry, species);
        if (!cls || cls->server_only) continue;
        ships++;
        ASSERT_EQ_INT(told_switches(species, false, false, &should, &all), 0);
        ASSERT_EQ_INT(all, 0);
        for (int off = 0; off < 2; off++) {
            const int right = told_switches(species, true, off != 0, &should, &all);
            if (right != should || all != should || should == 0)
                printf("\n    species %d off %d: %d of %d right, %d told\n", species, off,
                       right, should, all);
            ASSERT(should > 0 && right == should && all == should);
        }
    }
    ASSERT(ships >= 15);
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    g_registry_loaded = false;
}

/* A switch its owner makes while ours are on the way is told back to it; another
 * ship's system is not, and nothing is without the option. */
TEST(an_early_switch_is_told_back)
{
    /* The cloak is not: it was never told, so ours cannot have undone it. A Bird of
     * Prey's (species 6). */
    int cloak_back = 0, told_should, told_all;
    told_switches(6, true, false, &told_should, &told_all);
    const bc_ship_class_t *bop = bc_registry_get_ship(&g_registry,
                                                      g_peers.peers[1].class_index);
    for (int i = 0; i < bop->subsystem_count; i++) {
        if (strcmp(bop->subsystems[i].type, "cloak") != 0) continue;
        bc_reliable_queue_t *q = &g_peers.peers[1].reliable_out;
        bc_reliable_clear(q);
        u8 msg[32];
        const int len = bc_build_system_switch(msg, sizeof(msg),
                                               g_peers.peers[1].ship.subsys_obj_id[i], true);
        bc_handle_payload(1, msg, len);
        for (const bc_reliable_entry_t *e = q->first; e; e = e->next)
            if (e->data[5] == BC_OP_SUBSYS_STATUS) cloak_back += 1;
        bc_reliable_clear(q);
        cloak_back += 100;
    }
    ASSERT_EQ_INT(cloak_back, 100);                     /* it has one, told nothing */
    int should, all, back[3] = { 0 };
    for (int k = 0; k < 3; k++) {
        told_switches(1, k < 2, false, &should, &all);
        bc_reliable_queue_t *q = &g_peers.peers[1].reliable_out;
        bc_reliable_clear(q);
        u8 msg[32];
        const int len = bc_build_system_switch(msg, sizeof(msg),
                                               g_peers.peers[1].ship.subsys_obj_id[0] +
                                                   (k == 1 ? 0x40000 : 0), false);
        bc_handle_payload(1, msg, len);
        for (const bc_reliable_entry_t *e = q->first; e; e = e->next)
            if (e->data[5] == BC_OP_SUBSYS_STATUS) back[k]++;
        bc_reliable_clear(q);
    }
    g_registry_loaded = false;
    ASSERT_EQ_INT(back[0], 1);
    ASSERT_EQ_INT(back[1], 0);
    ASSERT_EQ_INT(back[2], 0);
}

/* Damage done by a player who has left counts when the ship dies, as the original's
 * script has it. */
TEST(who_has_left_is_still_credited)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    memset(g_gone_damage, 0, sizeof(g_gone_damage));
    memset(g_player_scores, 0, sizeof(g_player_scores));
    g_game_ended = false;
    g_team_mode = false;
    bc_player_id_take(&g_player_ids, 1, 0);
    const i32 number = bc_player_id_take(&g_player_ids, 2, 0);
    ASSERT(number > 0);
    bc_player_id_take(&g_player_ids, 3, 0);
    g_peers.peers[3].state = PEER_IN_GAME;
    g_damage_ledger[1][2].hull_damage = 1000.0f;

    bc_handle_peer_disconnect(2, false);
    ASSERT_EQ(g_gone_scores[number].score, 0);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
    bc_lose_leaving_ship(1);
    ASSERT_EQ(g_gone_scores[number].score, 100);
    ASSERT_EQ(told_of(3, BC_MSG_SCORE_CHANGE), 1);

    /* Once only: the ship's account is closed with its death. */
    ASSERT(g_gone_damage[1][number] == 0.0f);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

/* A player who has left and one who stays to hear, the victim in seat 1. */
static i32 damage_and_leave(const char *name)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    memset(g_gone_damage, 0, sizeof(g_gone_damage));
    memset(g_reconnect_scores, 0, sizeof(g_reconnect_scores));
    memset(g_player_scores, 0, sizeof(g_player_scores));
    g_game_ended = false;
    g_team_mode = false;
    bc_player_id_take(&g_player_ids, 1, 0);
    const i32 number = bc_player_id_take(&g_player_ids, 2, 0);
    bc_player_id_take(&g_player_ids, 3, 0);
    g_peers.peers[3].state = PEER_IN_GAME;
    snprintf(g_peers.peers[2].name, sizeof(g_peers.peers[2].name), "%s", name);
    g_damage_ledger[1][2].hull_damage = 1000.0f;
    bc_handle_peer_disconnect(2, false);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
    return number;
}

TEST(who_comes_back_has_what_was_earned_meanwhile)
{
    /* before they are back: kept with what their name gets on return */
    i32 number = damage_and_leave("Gone");
    bc_lose_leaving_ship(1);
    g_peers.peers[2].state = PEER_IN_GAME;
    g_player_scores[2] = 0;
    bc_try_restore_reconnect_score(2, "Gone");
    ASSERT_EQ(g_player_scores[2], 100);

    /* back before the ship dies: on the number they have now */
    number = damage_and_leave("Gone");
    g_peers.peers[2].state = PEER_IN_GAME;
    snprintf(g_peers.peers[2].name, sizeof(g_peers.peers[2].name), "Gone");
    bc_player_id_take(&g_player_ids, 2, 0);
    bc_try_restore_reconnect_score(2, "Gone");
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
    bc_lose_leaving_ship(1);
    ASSERT_EQ(g_player_scores[2], 100);
    ASSERT_EQ(g_gone_scores[number].score, 0);
    ASSERT_EQ(told_of(3, BC_MSG_SCORE_CHANGE), 1);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

TEST(two_who_come_back_together_hear_of_each_other)
{
    (void)damage_and_leave("Gone");         /* seat 3 plays on */
    bc_player_id_take(&g_player_ids, 2, 0);
    g_peers.peers[2].state = PEER_CHECKSUMMING;
    g_peers.peers[3].state = PEER_CHECKSUMMING;
    memset(g_player_deaths, 0, sizeof(g_player_deaths));
    g_player_deaths[3] = 1;                 /* restored before either is in */

    g_peers.peers[2].state = PEER_IN_GAME;
    bc_send_late_join_state(2, false);      /* seat 3 is left out of this */
    bc_reliable_clear(&g_peers.peers[2].reliable_out);

    g_peers.peers[3].state = PEER_IN_GAME;
    bc_send_late_join_state(3, false);
    ASSERT_EQ(told_of(2, BC_MSG_SCORE), 1);

    /* one without a score says nothing to the others */
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
    memset(g_player_deaths, 0, sizeof(g_player_deaths));
    g_player_kills[2] = g_player_scores[2] = 0;
    bc_send_late_join_state(2, false);
    ASSERT_EQ(told_of(3, BC_MSG_SCORE), 0);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

/* A game that says it has died and names a killer (no stock one does): the named player
 * has the kill only with a hit of theirs on that ship in our own record. */
static int reported_kill(f32 hit)
{
    one_ship();
    teams();
    g_team_mode = false;
    bc_peer_t *p = &g_peers.peers[1];
    bc_player_id_take(&g_player_ids, 1, 0);
    const i32 other = bc_player_id_take(&g_player_ids, 2, 0);
    p->ship.object_id = bc_make_ship_id(0);
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    g_damage_ledger[1][2].hull_damage = hit;
    g_player_kills[2] = g_player_deaths[1] = 0;
    u8 msg[64];
    const int len = bc_build_python_exploding_event(msg, sizeof(msg), 0,
                                                    p->ship.object_id, other, 1.0f);
    bc_handle_payload(1, msg, len);
    return g_player_deaths[1] * 10 + g_player_kills[2];
}

TEST(a_reported_death_gives_a_kill_only_for_a_hit_we_saw)
{
    const int untouched = reported_kill(0.0f), hit = reported_kill(100.0f);
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    ASSERT_EQ_INT(untouched, 10);
    ASSERT_EQ_INT(hit, 11);
}

/* The same report, but naming ANOTHER player's ship as the victim: the guard that a
 * report may only be about the sender's own ship drops it, so that ship stays and no
 * death or kill is recorded -- even when the sender has a real hit of its own on it. */
TEST(a_reported_death_of_anothers_ship_is_ignored)
{
    one_ship();
    teams();
    g_team_mode = false;
    const i32 me = bc_player_id_take(&g_player_ids, 1, 0);
    bc_player_id_take(&g_player_ids, 2, 0);
    g_peers.peers[1].ship.object_id = bc_make_ship_id(0);   /* the sender's own ship */
    bc_peer_t *victim = &g_peers.peers[2];                  /* another player's ship */
    victim->state = PEER_IN_GAME;
    victim->has_ship = true;
    victim->ship.alive = true;
    victim->ship.object_id = bc_make_ship_id(1);
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    g_damage_ledger[2][1].hull_damage = 100.0f;    /* the sender even has a real hit on it */
    g_player_kills[1] = g_player_deaths[2] = 0;
    u8 msg[64];
    /* Sent as slot 1, but naming slot 2's ship as the victim and slot 1 as the killer. */
    const int len = bc_build_python_exploding_event(msg, sizeof(msg), 0,
                                                    victim->ship.object_id, me, 1.0f);
    bc_handle_payload(1, msg, len);
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    ASSERT(g_peers.peers[2].ship.alive);       /* the other ship is untouched */
    ASSERT(g_peers.peers[2].has_ship);
    ASSERT_EQ_INT(g_player_deaths[2], 0);      /* no death recorded for it */
    ASSERT_EQ_INT(g_player_kills[1], 0);       /* and no kill manufactured */
}

/* A score is kept under the name as it was written. Nothing else says who is back, so
 * other capitals are somebody else, who may come later though not at the same time. */
TEST(other_capitals_do_not_take_over_a_score)
{
    damage_and_leave("Gone");
    bc_lose_leaving_ship(1);
    g_peers.peers[2].state = PEER_IN_GAME;
    g_player_scores[2] = 0;
    bc_try_restore_reconnect_score(2, "gone");
    const int other = g_player_scores[2];
    bc_try_restore_reconnect_score(2, "Gone");
    ASSERT_EQ_INT(other, 0);
    ASSERT_EQ_INT(g_player_scores[2], 100);
}

TEST(more_contributors_than_one_message_takes_are_all_told)
{
    damage_and_leave("Gone");
    for (i32 id = 10; id < 50; id++) g_gone_damage[1][id] = 100.0f;
    bc_lose_leaving_ship(1);
    ASSERT_EQ(told_of(3, BC_MSG_SCORE_CHANGE), 1);
    ASSERT_EQ(told_of(3, BC_MSG_SCORE), 41 - 29);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

TEST(who_has_left_can_reach_the_score_limit)
{
    damage_and_leave("Gone");
    g_damage_ledger[1][3].hull_damage = 0.0f;
    g_frag_limit = 1;
    g_use_score_limit = true;
    g_gone_damage[1][bc_player_id_of(&g_player_ids, 3) + 20] = 100000.0f;
    g_gone_scores[bc_player_id_of(&g_player_ids, 3) + 20].listed = true;
    bc_lose_leaving_ship(1);
    ASSERT(g_game_ended);
    g_game_ended = false;
    g_frag_limit = -1;
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

/* The starbase fires at what its sensors show, and remembers nothing: an attacker
 * out of range is passed over, and dropped again once it is out. */
TEST(starbase_picks_only_targets_its_sensors_show)
{
    static bc_gunnery_t guns;
    memset(&g_peers, 0, sizeof(g_peers));
    memset(&guns, 0, sizeof(guns));
    memset(&g_world, 0, sizeof(g_world));
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    int base = bc_registry_find_ship_index(&g_registry, 30);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, base);
    ASSERT(cls && cls->sensor_range == 12000.0f);

    bc_peer_t *me = &g_peers.peers[BC_BASE_SLOT];
    bc_ship_init(&me->ship, cls, base, 0x3FFFFFFF, 0, 1);
    bc_ship_assign_subsystem_ids(&me->ship, cls);
    me->class_index = base;
    me->has_ship = true;
    int akira = bc_registry_find_ship_index(&g_registry, 1);
    for (int i = 1; i <= 2; i++) {
        bc_peer_t *t = &g_peers.peers[i];
        bc_ship_init(&t->ship, bc_registry_get_ship(&g_registry, akira), akira,
                     0x3FFFFFFF + i * 0x40000, (u8)i, 0);
        t->class_index = akira;
        t->has_ship = true;
    }
    g_peers.peers[1].ship.pos.y = 12001.0f;     /* just out */
    g_peers.peers[2].ship.pos.y = 12000.0f;     /* just in */
    bc_gunnery_add(&guns, BC_BASE_SLOT, g_peers.peers[1].ship.object_id);
    bc_gunnery_add(&guns, BC_BASE_SLOT, g_peers.peers[2].ship.object_id);

    bc_gunnery_tick(&guns, BC_BASE_SLOT, 0.1f);
    ASSERT_EQ(me->ship.phaser_target_id, g_peers.peers[2].ship.object_id);

    g_peers.peers[2].ship.pos.y = 12001.0f;     /* fired at, but not kept in sight */
    bc_gunnery_tick(&guns, BC_BASE_SLOT, 0.1f);
    ASSERT_EQ(me->ship.phaser_target_id, -1);

    g_peers.peers[1].ship.pos.y = 100.0f;
    bc_gunnery_tick(&guns, BC_BASE_SLOT, 0.1f);
    ASSERT_EQ(me->ship.phaser_target_id, g_peers.peers[1].ship.object_id);

    /* No bank reaches it for long: the next one's turn, but that one is not seen. */
    for (int i = 0; i < 20; i++) {
        bc_gunnery_tick(&guns, BC_BASE_SLOT, 0.1f);
        ASSERT_EQ(me->ship.phaser_target_id, g_peers.peers[1].ship.object_id);
    }
}

/* The score is back as soon as the name is read, while the player still loads. */
TEST(a_returner_who_is_still_loading_gets_the_points)
{
    const i32 number = damage_and_leave("Gone");
    g_peers.peers[2].state = PEER_LOBBY;
    snprintf(g_peers.peers[2].name, sizeof(g_peers.peers[2].name), "Gone");
    bc_player_id_take(&g_player_ids, 2, 0);
    bc_try_restore_reconnect_score(2, "Gone");
    bc_lose_leaving_ship(1);
    ASSERT_EQ(g_player_scores[2], 100);
    ASSERT_EQ(g_gone_scores[number].score, 0);
}

/* A seat's next wreck leaves the last one's repair events alone. */
TEST(two_wrecks_of_one_seat_each_end_with_their_repairs)
{
    damage_and_leave("Gone");
    bc_peer_t *p = &g_peers.peers[1];
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_wrecks_burn_out(1000.0f);      /* what earlier tests left burning */
    for (int ship = 0; ship < 2; ship++) {
        bc_ship_init(&p->ship, cls, idx, bc_make_ship_id(ship), 1, 0);
        bc_ship_assign_subsystem_ids(&p->ship, cls);
        p->class_index = idx;
        p->state = PEER_IN_GAME;
        p->has_ship = true;
        bc_lose_leaving_ship(1);
    }
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
    bc_wrecks_burn_out(20.0f);
    ASSERT_EQ(told_of(3, BC_OP_PYTHON_EVENT), 4);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

/* A newcomer's ship can have the number of the seat's wreck: what that one still had to
 * repair is not told of the new ship. */
TEST(a_ship_with_its_wrecks_number_gets_none_of_its_repairs)
{
    damage_and_leave("Gone");
    bc_peer_t *p = &g_peers.peers[1];
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_wrecks_burn_out(1000.0f);      /* what earlier tests left burning */
    bc_ship_init(&p->ship, cls, idx, bc_make_ship_id(0), 1, 0);
    bc_ship_assign_subsystem_ids(&p->ship, cls);
    p->class_index = idx;
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    bc_lose_leaving_ship(1);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, idx, bc_make_ship_id(0), 0,
                 (u8)bc_player_id_of(&g_player_ids, 1));
    u8 create[512];
    int len = bc_ship_build_create(&ship, cls, NULL, true, "Next",
                                   g_system_table[g_system_index].key,
                                   create, sizeof(create));
    ASSERT(len > 3);
    bc_handle_payload(1, create, len);
    ASSERT(p->has_ship);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
    bc_wrecks_burn_out(20.0f);
    ASSERT_EQ(told_of(3, BC_OP_PYTHON_EVENT), 0);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

/* Another ship on the seat is not the one that was hurt. */
TEST(damage_to_a_replaced_ship_counts_for_nobody)
{
    const i32 number = damage_and_leave("Gone");
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    bc_peer_t *p = &g_peers.peers[1];
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, idx, bc_make_ship_id(0) + 5, 0,
                 (u8)bc_player_id_of(&g_player_ids, 1));
    u8 create[512];
    int len = bc_ship_build_create(&ship, cls, NULL, true, "Next",
                                   g_system_table[g_system_index].key,
                                   create, sizeof(create));
    ASSERT(len > 3);
    p->state = PEER_IN_GAME;
    p->object_id = bc_make_ship_id(0);
    bc_handle_payload(1, create, len);
    ASSERT(g_gone_damage[1][number] == 0.0f);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

/* The reason of the end of the round as the watcher was told it, -1 if it was not. */
static int end_reason_told(int slot)
{
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e;
         e = e->next)
        if (e->data[5] == BC_MSG_END_GAME) return e->data[6];
    return -1;
}

/* One player of the given side is lost to nobody, watched by another. */
static int a_loss_at_the_limit(int limit, u8 side)
{
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_ship_init(&p->ship, cls, p->class_index, 0x3fffffff, 1, side);
    p->has_ship = true;
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
    bc_player_id_take(&g_player_ids, 1, 0);
    bc_player_id_take(&g_player_ids, 2, 0);
    g_player_teams[1] = side;
    g_team_mode = true;
    g_game_ended = false;
    g_frag_limit = limit;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    bc_lose_leaving_ship(1);
    const int reason = end_reason_told(2);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    g_game_ended = false;
    g_frag_limit = -1;
    g_team_mode = false;
    g_round_end_time = -1.0f;
    return reason;
}

TEST(mission5_ends_on_the_defenders_kills_only)
{
    g_use_score_limit = true;       /* the default, and nothing to this mission */

    /* An attacker lost to nobody is a defenders' kill, which reaches the limit. */
    one_ship();
    ASSERT(mission5());
    memset(g_team_kills, 0, sizeof(g_team_kills));
    memset(g_team_scores, 0, sizeof(g_team_scores));
    ASSERT_EQ_INT(a_loss_at_the_limit(1, 0), BC_END_REASON_FRAG_LIMIT);

    /* The attackers' kills and score are past it: the round goes on. */
    one_ship();
    ASSERT(mission5());
    g_team_kills[0] = 5;
    g_team_kills[1] = 0;
    g_team_scores[0] = 20000;
    ASSERT_EQ_INT(a_loss_at_the_limit(1, 1), -1);

    /* No limit. */
    one_ship();
    ASSERT(mission5());
    g_team_kills[1] = 50;
    ASSERT_EQ_INT(a_loss_at_the_limit(-1, 0), -1);

    /* The starbase is exploding: its end is the one that comes. */
    one_ship();
    ASSERT(mission5());
    g_team_kills[1] = 50;
    g_peers.peers[BC_BASE_SLOT].has_ship = false;
    g_peers.peers[BC_BASE_SLOT].ship.dying_time = 1.0f;
    ASSERT_EQ_INT(a_loss_at_the_limit(1, 0), -1);
    g_peers.peers[BC_BASE_SLOT].ship.dying_time = 0.0f;
    memset(g_team_kills, 0, sizeof(g_team_kills));
    memset(g_team_scores, 0, sizeof(g_team_scores));
    mission1();
}

/* Mission5 turns a score limit into one of kills, and so it is checked and advertised. */
TEST(mission5_has_no_score_limit)
{
    one_ship();
    mission1();
    g_use_score_limit = true;
    ASSERT(!bc_mission_limit_rules());
    ASSERT(g_use_score_limit);
    g_map_name = "Multiplayer.Episode.Mission5.Mission5";
    ASSERT(bc_mission_limit_rules());
    ASSERT(!g_use_score_limit);
    g_use_score_limit = true;
    mission1();
}

/* Time runs out one kill short: the end is the time's. A new round starts from nothing. */
TEST(mission5_time_and_restart_with_the_limit_almost_reached)
{
    one_ship();
    ASSERT(mission5());
    memset(g_team_kills, 0, sizeof(g_team_kills));
    g_team_kills[1] = 1;
    g_game_ended = false;
    g_frag_limit = 2;
    g_round_end_time = g_game_time;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    bc_check_time_limit();
    ASSERT_EQ_INT(end_reason_told(2), BC_END_REASON_TIME_UP);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    const int after = g_restart_after;
    g_restart_after = 1;                /* the round is over: the next comes by itself */
    bc_next_round_tick(2.0f);
    g_restart_after = after;
    ASSERT_EQ_INT(g_team_kills[1], 0);
    bc_reliable_clear(&g_peers.peers[1].reliable_out);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    g_game_ended = false;
    g_frag_limit = -1;
    g_round_end_time = -1.0f;
    mission1();
}

TEST(a_limit_of_kills_is_announced_as_the_score_limit)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    mission1();
    g_registry_loaded = true;
    memset(g_team_kills, 0, sizeof(g_team_kills));
    g_team_kills[0] = 1;
    g_use_score_limit = false;
    ASSERT_EQ_INT(a_loss_at_the_limit(1, 0), BC_END_REASON_SCORE_LIMIT);
    g_use_score_limit = true;
    memset(g_team_kills, 0, sizeof(g_team_kills));
    g_registry_loaded = false;
}

/* The others go on being told of a leaver's ship while it burns, and no longer. */
static int updates_for(int viewer)
{
    bc_outbox_init(&g_peers.peers[viewer].outbox);
    g_game_time += 1.0f;
    bc_updates_tick();
    return g_peers.peers[viewer].outbox.msg_count;
}

static void a_watcher_and_a_leaver(void)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    const int idx = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_updates_drop_wreck(-1);
    for (int i = 1; i <= 2; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        bc_ship_init(&p->ship, cls, idx, bc_make_ship_id(i - 1), (u8)i, 0);
        bc_ship_assign_subsystem_ids(&p->ship, cls);
        p->class_index = idx;
        p->state = PEER_IN_GAME;
        p->has_ship = true;
        p->spawn_len = 0;
        bc_updates_player_ready(i);
    }
    bc_handle_peer_disconnect(1, false);
}

TEST(a_leavers_wreck_is_told_of_until_it_has_burned_out)
{
    a_watcher_and_a_leaver();
    const int with_wreck = updates_for(2);
    bc_updates_wrecks_tick(1000.0f);
    const int without = updates_for(2);
    ASSERT_EQ(with_wreck, without + 1);
}

TEST(a_leavers_wreck_that_is_dropped_is_not_told_of)
{
    a_watcher_and_a_leaver();
    bc_updates_drop_wreck(bc_make_ship_id(0));
    const int dropped = updates_for(2);
    bc_updates_wrecks_tick(1000.0f);
    ASSERT_EQ(updates_for(2), dropped);
}

/* In a team game the points of who has left count for their side, once, and can end
 * the round; of who came back on the other side, for that side only. */
TEST(a_leavers_points_count_for_one_team)
{
    i32 number = damage_and_leave("Gone");      /* 100 points pending */
    g_gone_scores[number].team_id = 0;
    memset(g_team_scores, 0, sizeof(g_team_scores));
    g_damage_ledger[1][3].hull_damage = 0.0f;
    g_team_mode = true;
    g_team_scores[0] = 9900;
    g_frag_limit = 1;
    g_use_score_limit = true;
    bc_lose_leaving_ship(1);
    ASSERT_EQ(g_team_scores[0], 10000);
    ASSERT_EQ(g_team_scores[1], 0);
    ASSERT(g_game_ended);
    g_game_ended = false;

    number = damage_and_leave("Gone");
    g_gone_scores[number].team_id = 0;
    memset(g_team_scores, 0, sizeof(g_team_scores));
    g_damage_ledger[1][3].hull_damage = 0.0f;
    g_team_mode = true;
    g_peers.peers[2].state = PEER_IN_GAME;
    snprintf(g_peers.peers[2].name, sizeof(g_peers.peers[2].name), "Gone");
    bc_player_id_take(&g_player_ids, 2, 0);
    bc_try_restore_reconnect_score(2, "Gone");
    g_player_teams[2] = 1;                      /* comes back on the other side */
    bc_lose_leaving_ship(1);
    ASSERT_EQ(g_team_scores[0], 0);
    ASSERT_EQ(g_team_scores[1], 100);
    ASSERT_EQ(g_player_scores[2], 100);
    g_game_ended = false;
    g_frag_limit = -1;
    g_team_mode = false;
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    bc_reliable_clear(&g_peers.peers[3].reliable_out);
}

/* The name of the torpedo object queued to a seat; NULL if what it got is none. */
static i32 named_id;    /* and the number it went by */
static const char *named_object_to(int slot)
{
    static char name[256];
    const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.last;
    for (int at = 0; e && at + 47 < e->len; at++) {
        const u8 *m = e->data + at;
        if (m[0] != BC_OP_OBJ_CREATE || m[2] != 0x09 || m[3] != 0x80) continue;
        const int n = m[46];
        if (!n || at + 47 + n > e->len) return NULL;
        memcpy(name, m + 47, (size_t)n);
        name[n] = '\0';
        memcpy(&named_id, m + 6, 4);
        return name;
    }
    return NULL;
}

/* A shot the original's players hear: a torpedo of a group, or the first bolt. */
static void heard_shot(u8 opcode, const u8 *payload, int len)
{
    const bc_fired_t shot = { .bolt = opcode == BC_OP_PULSE_FIRE, .sounds = true,
                             .weapon = 7 };
    bc_shot_fired(1, &shot, payload, len);
}

/* A tracked launch: past the mark the object by name and no fire message, below it
 * and for a bot the fire message, for the shooter nothing. */
static void launch_past_below_bot_and_shooter(u8 opcode, u8 kind)
{
    one_ship();
    bc_torpedo_mgr_init(&g_torpedoes);
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    ASSERT(bc_player_id_take(&g_player_ids, 1, 1) > 0);
    bc_peer_t *shooter = &g_peers.peers[1];
    memcpy(shooter->spawn_payload + 48, "\003abc", 4);
    shooter->spawn_len = 52;
    for (int i = 1; i <= 4; i++) {
        g_peers.peers[i].state = PEER_IN_GAME;
        static u32 address = 0x0a000000;     /* one no earlier case has left */
        g_peers.peers[i].addr.ip = ++address;
        g_peers.peers[i].has_ship = true;
        g_peers.peers[i].ship.pos.x = 500.0f * (float)(i - 1);      /* out of earshot */
    }
    for (int i = 2; i <= 4; i++) bc_shots_join(i);
    g_peers.peers[4].not_the_game = true;

    /* Seat 2 has been in one shot, seat 3, which comes after it, in none. */
    const u8 fire[] = { opcode, 1, 2, 3, 4, 5 };
    g_named_shots_after = 1;
    g_peers.peers[3].state = PEER_EMPTY;
    heard_shot(opcode, fire, sizeof(fire));
    bc_shot_over(fire, sizeof(fire));
    g_peers.peers[3].state = PEER_IN_GAME;
    int before[5];
    for (int i = 1; i <= 4; i++) before[i] = g_peers.peers[i].reliable_out.count;

    bc_torpedo_t *torpedo = &g_torpedoes.torpedoes[0];
    torpedo->active = true;
    torpedo->shooter_slot = 1;
    torpedo->net_type = kind;
    heard_shot(opcode, fire, sizeof(fire));
    bc_torpedo_launched(0, 1);
    bc_shot_over(fire, sizeof(fire));
    g_named_shots_after = -1;

    ASSERT_EQ(g_peers.peers[1].reliable_out.count, before[1]);
    for (int i = 2; i <= 4; i++)
        ASSERT_EQ(g_peers.peers[i].reliable_out.count, before[i] + 1);
    const char *name = named_object_to(2);
    ASSERT(name != NULL);
    ASSERT(name[0] == '~' && name[1] != '\0');
    /* Numbered above a newcomer's torpedoes, in the seat's late range. */
    const i32 first = bc_late_torpedo_ids(
        1, g_info.maxplayers + bc_captains_seats() >= BC_CLIENT_SEATS);
    ASSERT(named_id >= first + 0x1000 && named_id < first + 0x9000);
    for (int i = 3; i <= 4; i++) {
        const bc_reliable_entry_t *e = g_peers.peers[i].reliable_out.last;
        ASSERT(e->len >= (int)sizeof(fire));
        ASSERT(memcmp(e->data + e->len - sizeof(fire), fire, sizeof(fire)) == 0);
    }
}

TEST(a_launched_torpedo_goes_by_name_past_the_mark)
{
    launch_past_below_bot_and_shooter(BC_OP_TORPEDO_FIRE, 6);
}

TEST(a_shot_without_room_for_its_name_goes_as_it_is)
{
    launch_past_below_bot_and_shooter(BC_OP_TORPEDO_FIRE, 6);
    const u8 fire[] = { BC_OP_TORPEDO_FIRE, 9, 8, 7 };
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    const int before = q->count, bytes = q->bytes;
    g_named_shots_after = 1;
    q->bytes = BC_RELIABLE_MAX_BYTES - 50;      /* the object takes more, the message less */
    heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
    bc_torpedo_launched(0, 1);
    ASSERT_EQ(q->count, before);
    bc_shot_over(fire, sizeof(fire));
    g_named_shots_after = -1;
    ASSERT_EQ(q->count, before + 1);
    ASSERT(memcmp(q->last->data + q->last->len - sizeof(fire), fire, sizeof(fire)) == 0);
    q->bytes -= BC_RELIABLE_MAX_BYTES - 50 - bytes;
}

TEST(a_launched_bolt_goes_by_name_past_the_mark)
{
    launch_past_below_bot_and_shooter(BC_OP_PULSE_FIRE, 12);
}

/* --named-shots-after: a game past the mark gets others' torpedoes as named objects
 * in place of the fire message, one before it the message, and the shooter nothing. */
TEST(named_shots_begin_for_each_game_at_the_mark)
{
    one_ship();
    g_peers.peers[3].state = PEER_IN_GAME;
    g_peers.peers[2].addr.ip = 0x0100007f;
    g_peers.peers[3].addr.ip = 0x0200007f;
    for (int i = 2; i <= 3; i++) {          /* flying, out of earshot */
        g_peers.peers[i].has_ship = true;
        g_peers.peers[i].ship.pos.x = 500.0f * (float)(i - 1);
    }
    bc_shots_join(2);
    bc_shots_join(3);
    g_named_shots_after = 2;
    const u8 fire[] = { BC_OP_TORPEDO_FIRE, 1, 2, 3 };

    for (int i = 0; i < 2; i++) {
        heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
        bc_shot_over(fire, sizeof(fire));
    }
    ASSERT_EQ(g_peers.peers[1].reliable_out.count, 0);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, 2);
    ASSERT_EQ(g_peers.peers[3].reliable_out.count, 2);

    /* Past the mark, with no launch: the message after all. */
    heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, 2);
    bc_shot_over(fire, sizeof(fire));
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, 3);

    /* A game that rejoins from the same address is where it was; a new one is not. */
    bc_shots_leave(2);
    bc_shots_join(2);
    g_peers.peers[3].addr.ip = 0x0300007f;
    bc_shots_leave(3);
    g_peers.peers[3].addr.ip = 0x0400007f;
    bc_shots_join(3);
    heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, 3);
    ASSERT_EQ(g_peers.peers[3].reliable_out.count, 4);
    bc_shot_over(fire, sizeof(fire));

    /* Two games at one address, gone and back: both are taken for the further. */
    g_peers.peers[3].addr.ip = 0x0100007f;
    bc_shots_leave(2);
    bc_shots_leave(3);
    bc_shots_join(3);
    bc_shots_join(2);
    heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, 4);
    ASSERT_EQ(g_peers.peers[3].reliable_out.count, 4);
    bc_shot_over(fire, sizeof(fire));
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, 5);
    ASSERT_EQ(g_peers.peers[3].reliable_out.count, 5);

    /* A captain and a bot get the message however far past the mark. */
    g_peers.peers[2].captain = true;
    g_peers.peers[3].not_the_game = true;
    heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, 6);
    ASSERT_EQ(g_peers.peers[3].reliable_out.count, 6);
    g_named_shots_after = -1;
}

/* The time heard_by_seat_2()'s shots are fired at, moved on by the tests. */
static u32 fired_at_ms = 5000;

/* Whether seat 2 is sent the fire message at once, so that it hears the launch. */
static bool heard_by_seat_2(bool bolt, bool sounds, i32 cannon, i32 target)
{
    const u8 fire[] = { bolt ? BC_OP_PULSE_FIRE : BC_OP_TORPEDO_FIRE, 1, 2, 3 };
    const bc_fired_t shot = { .bolt = bolt, .sounds = sounds, .weapon = cannon,
                             .target = target, .at_ms = fired_at_ms };
    const int before = g_peers.peers[2].reliable_out.count;
    bc_shot_fired(1, &shot, fire, sizeof(fire));
    const bool heard = g_peers.peers[2].reliable_out.count > before;
    bc_shot_over(fire, sizeof(fire));
    return heard;
}

/* Whether the last message queued for a seat holds these words. */
static bool last_says(int slot, const char *words)
{
    const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.last;
    const size_t n = strlen(words);
    for (size_t at = 0; e && at + n <= (size_t)e->len; at++)
        if (!memcmp(e->data + at, words, n)) return true;
    return false;
}

/* Docking, with --stations: stopped at the station's docking point a ship is made whole
 * at once, unless it was hit or fired in the last ten seconds, which it is told. Nothing
 * runs into it there. */
TEST(a_docked_ship_is_repaired)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    bc_peer_t *p = &g_peers.peers[1], *base = &g_peers.peers[BC_BASE_SLOT];
    bc_ship_init(&p->ship, cls, 0, 0x3fffffff, 1, 0);
    p->class_index = 0;
    base->has_ship = true;
    base->ship.alive = true;
    base->ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    base->ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    snprintf(base->name, sizeof(base->name), "%s", BC_DOCK_STATION);
    g_stations = true;
    g_game_ended = false;
    bc_dock_reset();

    bc_vec3_t at;
    u8 place;
    ASSERT(bc_dock_point(&at, &place));
    ASSERT(fabsf(at.x - BC_DOCK_RIGHT) < 0.001f && fabsf(at.y - BC_DOCK_FORWARD) < 0.001f &&
           fabsf(at.z - BC_DOCK_UP) < 0.001f);
    p->ship.pos = at;
    ASSERT(bc_dock_inside(1));

    const int hull = bc_ship_hull_index(cls);
    const f32 full = p->ship.subsystem_hp[hull];
    int sensor = 0;
    while (sensor == hull) sensor++;
    const f32 sensor_full = p->ship.subsystem_hp[sensor];
    bc_dock_tick(0.1f);
    p->ship.subsystem_hp[hull] = p->ship.hull_hp = 1.0f;     /* hit, then docked */
    p->ship.subsystem_hp[sensor] = 0.0f;
    p->ship.shield_hp[0] = 0.0f;
    bc_dock_tick(0.1f);
    ASSERT(p->ship.hull_hp == 1.0f);
    ASSERT(last_says(1, "no repairs while you are under fire"));
    for (int i = 0; i < 95; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.hull_hp == 1.0f);
    for (int i = 0; i < 6; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.hull_hp == full && p->ship.subsystem_hp[hull] == full);
    ASSERT(p->ship.subsystem_hp[sensor] == sensor_full);       /* destroyed: back */
    ASSERT(p->ship.shield_hp[0] == cls->shield_hp[0]);
    ASSERT(last_says(1, "your ship is repaired"));

    /* Hit again while it stays: said again, both times. */
    p->ship.shield_hp[0] = 0.0f;
    bc_dock_tick(0.1f);
    ASSERT(last_says(1, "no repairs while you are under fire"));
    for (int i = 0; i < 105; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.shield_hp[0] == cls->shield_hp[0]);
    ASSERT(last_says(1, "your ship is repaired"));

    /* A whole ship gets its batteries filled, once a visit. */
    bc_dock_reset();
    p->ship.main_battery = p->ship.backup_battery = 0.0f;
    bc_dock_tick(0.1f);
    ASSERT(p->ship.main_battery == cls->main_battery_limit &&
           p->ship.backup_battery == cls->backup_battery_limit);
    p->ship.main_battery = 1.0f;                /* in use again */
    for (int i = 0; i < 200; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.main_battery == 1.0f);
    p->ship.main_battery = cls->main_battery_limit;

    bc_dock_reset();
    p->ship.shield_hp[1] = 0.0f;
    p->ship.speed = 2.0f;                       /* flying through is not docking */
    for (int i = 0; i < 200; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.shield_hp[1] == 0.0f);
    p->ship.speed = 0.0f;
    p->ship.pos.x += BC_DOCK_REACH + 1.0f;      /* beside the station is not docked */
    ASSERT(!bc_dock_inside(1));
    for (int i = 0; i < 200; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.shield_hp[1] == 0.0f);
    p->ship.pos = at;
    base->ship.alive = false;                   /* a lost station repairs nobody */
    for (int i = 0; i < 200; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.shield_hp[1] == 0.0f && !bc_dock_inside(1));
    base->ship.alive = true;
    g_stations = false;                         /* and without the stations, nothing */
    for (int i = 0; i < 200; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.shield_hp[1] == 0.0f);
}

/* The last word the captain in that seat had about holding fire: 1, 0, or -1 for none. */
static int told_to_hold(int slot, i32 object)
{
    const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.last;
    i32 id;
    if (!e) return -1;
    for (int at = 0; at + 6 <= (int)e->len; at++) {
        if (e->data[at] != BC_MSG_CAPTAIN_HOLD) continue;
        memcpy(&id, e->data + at + 1, 4);
        if (id == object) return e->data[at + 5];
    }
    return -1;
}

/* A dock with our ship 1 at it, and a captain in seat 3. */
static void at_the_dock(const bc_ship_class_t *cls)
{
    bc_peer_t *p = &g_peers.peers[1], *base = &g_peers.peers[BC_BASE_SLOT];
    bc_ship_init(&p->ship, cls, 0, 0x3fffffff, 1, 0);
    p->class_index = 0;
    base->has_ship = true;
    base->ship.alive = true;
    base->ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    base->ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    snprintf(base->name, sizeof(base->name), "%s", BC_DOCK_STATION);
    g_stations = true;
    g_game_ended = false;
    bc_dock_reset();
    u8 place;
    bc_dock_point(&p->ship.pos, &place);
}

/* A hold the queue refused is said later, and a release too; a captain who comes while a
 * ship is docking hears of it. */
TEST(captains_hear_every_hold_and_release)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    at_the_dock(bc_registry_get_ship(&g_registry, 0));
    const i32 id = g_peers.peers[1].ship.object_id;
    bc_peer_t *c = &g_peers.peers[3];
    c->state = PEER_IN_GAME;
    c->captain = true;

    const int room = c->reliable_out.count;
    c->reliable_out.count = BC_RELIABLE_MAX_ENTRIES;        /* no room: refused */
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), -1);
    c->reliable_out.count = room;
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 1);

    const int held = c->reliable_out.count;
    c->reliable_out.count = BC_RELIABLE_MAX_ENTRIES;
    g_peers.peers[1].ship.pos.x += BC_DOCK_REACH + 1.0f;    /* out, and it cannot be told */
    bc_dock_tick(0.1f);
    c->reliable_out.count = held;
    ASSERT_EQ_INT(told_to_hold(3, id), 1);
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 0);

    c->captain = false;                                     /* not there yet */
    at_the_dock(bc_registry_get_ship(&g_registry, 0));
    bc_dock_tick(0.1f);
    c->captain = true;                                      /* comes while it docks */
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 1);
    g_stations = false;
}

/* What happened before the dock's next look at a ship counts all the same: a shield hit
 * that has recharged since, and a shot before the first look. */
TEST(the_dock_forgets_no_hit_and_no_shot)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    bc_peer_t *p = &g_peers.peers[1];
    const int hull = bc_ship_hull_index(cls);

    at_the_dock(cls);
    bc_dock_tick(0.1f);                             /* whole, its batteries full */
    bc_combat_apply_weapon(&p->ship, cls, 1.0f, 0.0f, (bc_vec3_t){ 0.0f, 1.0f, 0.0f },
                           (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
    for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++) p->ship.shield_hp[f] = cls->shield_hp[f];
    bc_dock_tick(0.1f);
    p->ship.subsystem_hp[hull] = p->ship.hull_hp = 1.0f;
    for (int i = 0; i < 95; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.hull_hp == 1.0f);                /* ten seconds from the hit first */
    for (int i = 0; i < 10; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.hull_hp > 1.0f);

    at_the_dock(cls);
    p->ship.subsystem_hp[hull] = p->ship.hull_hp = 1.0f;
    p->has_ship = true;
    bc_dock_shot(1);                                /* fires before the first look */
    for (int i = 0; i < 95; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.hull_hp == 1.0f);
    for (int i = 0; i < 10; i++) bc_dock_tick(0.1f);
    ASSERT(p->ship.hull_hp > 1.0f);
    g_stations = false;
}

/* Our captains are told to leave a docking ship alone until it is out, also when the
 * docking breaks off, and not for one that comes under fire, fires, or stays for good. */
TEST(captains_hold_fire_at_a_docking_ship)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    bc_peer_t *p = &g_peers.peers[1], *base = &g_peers.peers[BC_BASE_SLOT];
    bc_ship_init(&p->ship, cls, 0, 0x3fffffff, 1, 0);
    p->class_index = 0;
    g_peers.peers[3].state = PEER_IN_GAME;
    g_peers.peers[3].captain = true;
    base->has_ship = true;
    base->ship.alive = true;
    base->ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    base->ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    snprintf(base->name, sizeof(base->name), "%s", BC_DOCK_STATION);
    g_stations = true;
    g_game_ended = false;
    bc_dock_reset();

    bc_vec3_t at, away;
    u8 place;
    const i32 id = p->ship.object_id;
    ASSERT(bc_dock_point(&at, &place));
    away = at;
    away.x += BC_DOCK_REACH + 1.0f;
#define COMES_IN() do { p->ship.pos = away; for (int i = 0; i < 110; i++) bc_dock_tick(0.1f); \
                        p->ship.pos = at; bc_dock_tick(0.1f); } while (0)

    COMES_IN();
    ASSERT_EQ_INT(told_to_hold(3, id), 1);
    p->ship.shield_hp[0] = 0.0f;                /* hit by another: it stays */
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 1);
    p->ship.pos = away;                         /* and out again */
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 0);

    COMES_IN();
    base->ship.alive = false;                   /* the station dies */
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 0);
    base->ship.alive = true;

    COMES_IN();
    g_game_ended = true;                        /* the round ends */
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 0);
    g_game_ended = false;

    COMES_IN();
    bc_dock_shot(1);                            /* it fires */
    ASSERT_EQ_INT(told_to_hold(3, id), 0);
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 0);

    bc_dock_reset();
    COMES_IN();
    for (int i = 0; i < 890; i++) bc_dock_tick(0.1f);       /* parked there, 89 s */
    p->ship.pos = away;                                     /* out a tick and back */
    bc_dock_tick(0.1f);
    p->ship.pos = at;
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 1);
    for (int i = 0; i < 15; i++) bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 0);                  /* not begun anew */
    COMES_IN();                                             /* 11 s away: still not */
    ASSERT_EQ_INT(told_to_hold(3, id), 0);
    p->ship.pos = away;
    for (int i = 0; i < 610; i++) bc_dock_tick(0.1f);
    p->ship.pos = at;
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), 1);                  /* a minute away: anew */

    bc_dock_reset();
    COMES_IN();
    for (int i = 0; i < 1000; i++) {            /* rocking at the edge of the reach */
        p->ship.pos = at;
        p->ship.pos.x += BC_DOCK_REACH + 0.5f;
        bc_dock_tick(0.1f);
        p->ship.pos.x -= 1.0f;
        bc_dock_tick(0.1f);
    }
    ASSERT_EQ_INT(told_to_hold(3, id), 0);      /* its 90 s are spent all the same */

    bc_dock_reset();                            /* under fire ten seconds ago: no */
    p->ship.pos = away;
    bc_dock_tick(0.1f);
    bc_dock_shot(1);
    p->ship.pos = at;
    g_peers.peers[3].reliable_out.last = NULL;
    bc_dock_tick(0.1f);
    ASSERT_EQ_INT(told_to_hold(3, id), -1);
#undef COMES_IN
    g_stations = false;
    g_peers.peers[3].state = PEER_EMPTY;
    g_peers.peers[3].captain = false;
}

/* A player without the torpedo fix is warned on screen at 2,000 shots: the line three
 * times over, five seconds apart, and none of it while a kill's line is up. */
/* A game's answer about our file that says it has none. */
static void says_it_has_no_file(int slot)
{
    u8 resp[64];
    bc_client_file_hash_t none = { 0, 0 };
    bc_transport_msg_t msg = { 0 };
    int n = bc_client_build_checksum_resp(resp, sizeof(resp), BC_CLIENT_FIX_ROUND, 0, 0,
                                          &none, 0);
    msg.payload = resp;
    msg.payload_len = n;
    bc_handle_checksum_response(slot, &msg);
}

/* Where maps change, a game with our clock part has a clock all the same: it is not
 * also told the minutes left in the chat. */
TEST(a_holder_of_the_clock_part_is_not_told_the_time_in_chat)
{
    static u8 file[BC_CLIENT_FIX_MAX];
    const int len = bc_client_fix_text(BC_FIX_TORPEDO | BC_FIX_CLOCK, file, sizeof(file));
    const int before = g_time_limit;
    const f32 end = g_round_end_time;
    char why[64];
    ASSERT(len > 0);
    one_ship();
    g_clock_fix = true;
    g_peers.peers[3].state = PEER_CONNECTING;
    g_peers.peers[3].addr.ip = 0x0900007f;
    bc_start_checksums(3);
    u8 resp[64];
    bc_client_file_hash_t held = { string_hash(BC_CLIENT_FIX_NAME),
                                   file_hash(file, (size_t)len) };
    bc_transport_msg_t msg = { 0 };
    msg.payload = resp;
    msg.payload_len = bc_client_build_checksum_resp(resp, sizeof(resp), BC_CLIENT_FIX_ROUND,
                                                    0, 1, &held, 1);
    bc_handle_checksum_response(3, &msg);
    ASSERT(bc_client_has_part(3, BC_FIX_CLOCK));

    seat_3_loading();
    ASSERT(bc_rotation_set("8,1,9", false, why, sizeof(why)));
    g_time_limit = 20;
    bc_peer_t *p = &g_peers.peers[3];
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    bc_handle_payload(3, ready, (int)sizeof(ready));
    bc_reliable_clear(&p->reliable_out);
    g_round_end_time = g_game_time + 301.0f;
    bc_rotation_tick();
    g_round_end_time = g_game_time + 299.0f;
    bc_rotation_tick();
    const bool told = line_queued(3, "5 minutes left");
    bc_reliable_clear(&p->reliable_out);
    bc_rotation_set("", false, why, sizeof(why));
    g_clock_fix = false;
    g_time_limit = before;
    g_round_end_time = end;
    ASSERT(!told);
}

/* Where the server cannot do without a part (the single-player systems), who says no,
 * or cannot keep the file, is disconnected before a ship; and is offered it again. */
TEST(a_part_the_server_needs_is_a_condition)
{
    for (int join = 0; join < 2; join++) {
        one_ship();
        g_required_parts = BC_FIX_SYSTEMS;
        g_peers.peers[2].state = PEER_CONNECTING;
        g_peers.peers[2].addr.ip = 0x0600007f;
        bc_start_checksums(2);
        says_it_has_no_file(2);
        ASSERT(g_peers.peers[2].state == PEER_CHECKSUMMING);    /* sent, and waits */
        bc_handle_file_received(2);
        says_it_has_no_file(2);
        ASSERT(g_peers.peers[2].state != PEER_CHECKSUMMING &&
               g_peers.peers[2].state != PEER_IN_GAME);
    }
    g_required_parts = 0;
}

/* A game's answer that it has the file with these parts. */
static void says_it_has_file(int slot, u32 content)
{
    u8 resp[64];
    bc_transport_msg_t msg = { 0 };
    bc_client_file_hash_t file = { string_hash(BC_CLIENT_FIX_NAME), content };
    msg.payload = resp;
    msg.payload_len = bc_client_build_checksum_resp(resp, sizeof(resp), BC_CLIENT_FIX_ROUND,
                                                    0, 1, &file, 1);
    bc_handle_checksum_response(slot, &msg);
}

static void says_it_has_parts(int slot, u32 parts)
{
    static u8 text[BC_CLIENT_FIX_MAX];
    const int len = bc_client_fix_text(parts, text, (int)sizeof(text));
    says_it_has_file(slot, file_hash(text, (size_t)len));
}

/* A game that ran an older file keeps it until it is started anew: who comes with one
 * that lacks a needed part is told, once, with a ship; a game with no file is not. */
TEST(who_came_with_an_older_file_is_told_to_restart)
{
    /* 2: the file an earlier server sent, with a part whose text has changed since */
    /* 3: a stations file from before docking, every part of which the server asks for */
    for (int older = 3; older >= 0; older--) {
        one_ship();
        g_required_parts = older >= 2 ? BC_FIX_SYSTEMS | BC_FIX_STATIONS : BC_FIX_SYSTEMS;
        g_peers.peers[2].state = PEER_CONNECTING;
        g_peers.peers[2].addr.ip = 0x0600007f;
        bc_start_checksums(2);
        if (older == 3) says_it_has_file(2, 0xD2D52250u);
        else if (older == 2) says_it_has_file(2, 0xE6778D42u);
        else if (older) says_it_has_parts(2, BC_FIX_TORPEDO);
        else says_it_has_no_file(2);
        bc_handle_file_received(2);
        says_it_has_parts(2, BC_FIX_TORPEDO | g_required_parts);
        g_peers.peers[2].state = PEER_IN_GAME;
        /* As at a real join: a line still owed to the seat from an earlier test would
         * go out between the ticks below on a slow run. */
        bc_shots_join(2);
        bc_client_fix_tick(bc_ms_now());
        ASSERT(!last_says(2, "quit your game"));        /* no ship yet */
        g_peers.peers[2].has_ship = true;
        bc_client_fix_tick(bc_ms_now());
        ASSERT(last_says(2, "quit your game") == (older > 0));
        const int count = g_peers.peers[2].reliable_out.count;
        bc_client_fix_tick(bc_ms_now() + 1000);
        ASSERT_EQ(g_peers.peers[2].reliable_out.count, count);
    }
    g_required_parts = 0;
}

/* The station systems are told as their own number, to who can load them and to the
 * server's captains, which go after players there. */
TEST(the_station_systems_are_told_to_who_can_load_them_and_to_captains)
{
    one_ship();
    bc_reliable_queue_t *out = &g_peers.peers[1].reliable_out;
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    /* without the file; with it; a captain */
    int stations[3] = { 0 };
    g_all_maps = g_all_systems = true;
    g_required_parts = BC_FIX_SYSTEMS | BC_FIX_STATIONS;
    for (int k = 0; k < 3; k++) {
        bc_start_checksums(1);              /* forgets the file of the case before */
        if (k == 1) says_it_has_parts(1, BC_FIX_TORPEDO | g_required_parts);
        g_peers.peers[1].captain = k == 2;
        g_peers.peers[1].state = PEER_LOBBY;
        bc_reliable_clear(out);
        bc_handle_payload(1, ready, sizeof(ready));
        for (const bc_reliable_entry_t *e = out->first; e; e = e->next)
            if (e->data[5] == BC_MSG_MISSION_INIT) stations[k] += e->data[7] == BC_STATIONS_SYSTEM;
    }
    g_peers.peers[1].captain = false;
    g_all_maps = g_all_systems = false;
    g_required_parts = 0;
    ASSERT_EQ_INT(0, stations[0]);
    ASSERT_EQ_INT(1, stations[1]);
    ASSERT_EQ_INT(1, stations[2]);
}

/* Signs of life and no answer: the seat is taken back after the first answer's limit,
 * whatever the server is waiting to hear about its file, except at the box, which the
 * player answers and which has a limit of its own. */
TEST(only_the_file_box_rests_the_first_answer_limit)
{
    bc_peer_t *p = &g_peers.peers[2];
    one_ship();
    g_torpedo_fix = true;
    p->state = PEER_CONNECTING;
    p->addr.ip = 0x0700007f;
    bc_start_checksums(2);                                              /* asked */
    ASSERT(!bc_join_first_answer_overdue(2, p->join_start + BC_FIRST_ANSWER_MS - 1000));
    ASSERT(bc_join_first_answer_overdue(2, p->join_start + BC_FIRST_ANSWER_MS + 1000));

    says_it_has_no_file(2);                                             /* offered */
    ASSERT(!bc_join_first_answer_overdue(2, bc_ms_now() + BC_FIRST_ANSWER_MS + 1000));
    bc_client_fix_tick(bc_ms_now() + 119000);
    ASSERT(p->state == PEER_CHECKSUMMING);
    p->join_start = bc_ms_now() - 2 * BC_FIRST_ANSWER_MS;              /* a slow reader */
    bc_handle_file_received(2);                                         /* sent */
    ASSERT(!bc_join_first_answer_overdue(2, bc_ms_now() + BC_FIRST_ANSWER_MS - 1000));
    ASSERT(bc_join_first_answer_overdue(2, bc_ms_now() + BC_FIRST_ANSWER_MS + 1000));

    one_ship();                                         /* a box nobody answers */
    p->state = PEER_CONNECTING;
    p->addr.ip = 0x0800007f;
    bc_start_checksums(2);
    says_it_has_no_file(2);
    bc_client_fix_tick(bc_ms_now() + 121000);
    ASSERT(p->state != PEER_CHECKSUMMING);
    g_torpedo_fix = false;
}

TEST(warned_before_the_game_may_close)
{
    one_ship();
    g_torpedo_fix = true;
    g_peers.peers[2].addr.ip = 0x0500007f;
    g_peers.peers[2].has_ship = true;
    bc_shots_join(2);
    const u8 fire[] = { BC_OP_TORPEDO_FIRE, 1, 2, 3 };
    for (int i = 0; i < 2000; i++) {
        heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
        bc_shot_over(fire, sizeof(fire));
    }
    const int shots = g_peers.peers[2].reliable_out.count;
    ASSERT_EQ(shots, 2000);

    const u32 now = bc_ms_now() + 6000;
    bc_client_fix_tick(now);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, shots + 1);
    bc_client_fix_tick(now + 1000);                     /* not yet */
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, shots + 1);
    bc_note_kill(now + 4000);
    bc_client_fix_tick(now + 5000);                     /* a kill's line is up */
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, shots + 1);
    bc_client_fix_tick(now + 5000);
    bc_client_fix_tick(now + 10000);
    bc_client_fix_tick(now + 15000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, shots + 3);
    /* The line about the silent shots, due at the same mark, follows the warning. */
    bc_client_fix_tick(now + 16000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, shots + 3);
    bc_client_fix_tick(now + 20000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, shots + 4);
    ASSERT(last_says(2, "distant shots are now silent"));

    /* Kill after kill does not hold the next warning back for ever. */
    for (int i = 0; i < 600; i++) {
        heard_shot(BC_OP_TORPEDO_FIRE, fire, sizeof(fire));
        bc_shot_over(fire, sizeof(fire));
    }
    const int after = g_peers.peers[2].reliable_out.count;
    const u32 due = bc_ms_now();
    bc_note_kill(due + 1000);
    bc_client_fix_tick(due + 1000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, after);
    bc_note_kill(due + 15100);
    bc_client_fix_tick(due + 15100);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, after + 1);
    g_torpedo_fix = false;
}

/* The line about distant shots: at the mark, to that player alone, once, and not again
 * to somebody who rejoins with the count they had. */
TEST(told_once_that_distant_shots_are_silent)
{
    one_ship();
    g_peers.peers[3].state = PEER_IN_GAME;
    for (int i = 2; i <= 3; i++) {
        g_peers.peers[i].addr.ip = 0x0e000000u + (u32)i;
        g_peers.peers[i].has_ship = true;
        g_peers.peers[i].ship.object_id = 0x4003ffff + (i - 2) * 0x40000;
        g_peers.peers[i].ship.pos.x = 500.0f * (float)(i - 1);
        bc_shots_join(i);
    }
    g_peers.peers[3].not_the_game = true;
    g_named_shots_after = 3;
    const u32 later = bc_ms_now() + 60000;
    for (int i = 0; i < 2; i++) ASSERT(heard_by_seat_2(false, true, 1, 0));
    int count = g_peers.peers[2].reliable_out.count;
    bc_client_fix_tick(later);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, count);      /* below the mark */
    ASSERT(heard_by_seat_2(false, true, 1, 0));
    count = g_peers.peers[2].reliable_out.count;
    bc_client_fix_tick(later);
    bc_client_fix_tick(later + 60000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, count + 1);
    ASSERT(last_says(2, "distant shots are now silent"));

    bc_shots_leave(2);
    bc_shots_join(2);
    ASSERT(!heard_by_seat_2(false, true, 1, 0));                /* still silent */
    g_peers.peers[2].has_ship = true;
    ASSERT(heard_by_seat_2(false, true, 1, g_peers.peers[2].ship.object_id));
    count = g_peers.peers[2].reliable_out.count;
    bc_client_fix_tick(later + 120000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, count);
    g_named_shots_after = -1;
}

/* The line stays due until it is really queued: between rounds, and with the player's
 * queue full, it waits. */
TEST(the_quiet_line_waits_until_it_can_be_sent)
{
    one_ship();
    g_peers.peers[2].addr.ip = 0x0f000001;
    g_peers.peers[2].has_ship = true;
    g_peers.peers[2].ship.pos.x = 500.0f;
    bc_shots_join(2);
    g_named_shots_after = 1;
    const u32 later = bc_ms_now() + 60000;
    g_game_ended = true;
    ASSERT(heard_by_seat_2(false, true, 1, g_peers.peers[2].ship.object_id));
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    int count = q->count;
    bc_client_fix_tick(later);
    ASSERT_EQ(q->count, count);
    g_game_ended = false;

    const int bytes = q->bytes;
    q->bytes = BC_RELIABLE_MAX_BYTES;
    bc_client_fix_tick(later);
    ASSERT_EQ(q->count, count);
    q->bytes = bytes;
    bc_client_fix_tick(later);
    bc_client_fix_tick(later + 1000);
    ASSERT_EQ(q->count, count + 1);
    ASSERT(last_says(2, "distant shots are now silent"));
    g_named_shots_after = -1;
}

/* With the mark at 0 distant shots are silent from the first, and none is counted: the
 * line is said all the same. */
TEST(the_quiet_line_is_said_with_the_mark_at_nought)
{
    one_ship();
    g_peers.peers[2].addr.ip = 0x0f000002;
    g_peers.peers[2].has_ship = true;
    g_peers.peers[2].ship.pos.x = 500.0f;
    bc_shots_join(2);
    g_named_shots_after = 0;
    const u8 fire[] = { BC_OP_TORPEDO_FIRE, 1, 2, 3 };
    const bc_fired_t shot = { .sounds = true, .weapon = 1, .at_ms = 9000 };
    const int before = g_peers.peers[2].reliable_out.count;
    bc_shot_fired(1, &shot, fire, sizeof(fire));
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, before);     /* kept back */
    bc_client_fix_tick(bc_ms_now() + 60000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, before + 1);
    ASSERT(last_says(2, "distant shots are now silent"));
    bc_shot_over(fire, sizeof(fire));

    bc_shots_leave(2);                                          /* and not again on return */
    bc_shots_join(2);
    const int told = g_peers.peers[2].reliable_out.count;
    bc_shot_fired(1, &shot, fire, sizeof(fire));
    bc_client_fix_tick(bc_ms_now() + 60000);
    ASSERT_EQ(g_peers.peers[2].reliable_out.count, told);
    bc_shot_over(fire, sizeof(fire));
    g_named_shots_after = -1;
}

TEST(named_shots_are_the_ones_nobody_would_hear)
{
    one_ship();
    static u32 address = 0x0b000000;
    g_peers.peers[2].addr.ip = ++address;
    bc_shots_join(2);
    g_peers.peers[2].has_ship = true;
    g_peers.peers[2].ship.object_id = 0x4003ffff;
    g_peers.peers[2].ship.pos = (bc_vec3_t){ 500.0f, 0.0f, 0.0f };

    g_named_shots_after = 1000;
    ASSERT(!heard_by_seat_2(false, false, 1, 0));       /* a torpedo on its own */
    ASSERT(heard_by_seat_2(false, true, 1, 0));         /* one of a group */
    ASSERT(heard_by_seat_2(true, true, 11, 0));         /* a salvo's first bolt */
    ASSERT(!heard_by_seat_2(true, true, 12, 0));        /* and its second */
    ASSERT(heard_by_seat_2(true, true, 11, 0));         /* the next salvo */

    g_named_shots_after = 0;                            /* past the mark */
    ASSERT(!heard_by_seat_2(false, true, 1, 0));        /* far away */
    ASSERT(!heard_by_seat_2(true, true, 11, 0x3fffffff));
    ASSERT(heard_by_seat_2(false, true, 1, 0x4003ffff));    /* aimed at seat 2 */
    ASSERT(!heard_by_seat_2(false, false, 1, 0x4003ffff));  /* silent all the same */
    g_peers.peers[2].ship.pos.x = 50.0f;
    ASSERT(heard_by_seat_2(false, true, 1, 0));         /* close by */
    g_peers.peers[2].ship.pos.x = 70.0f;
    ASSERT(!heard_by_seat_2(false, true, 1, 0));
    g_peers.peers[2].has_ship = false;                  /* nothing is close to nobody */
    ASSERT(!heard_by_seat_2(false, true, 1, 0x4003ffff));
    /* However many it has been, an attack is heard, and so is one close by. */
    g_peers.peers[2].has_ship = true;
    g_peers.peers[2].ship.pos.x = 500.0f;
    for (int i = 0; i < 5000; i++) {
        ASSERT(heard_by_seat_2(false, true, 1, 0x4003ffff));
        bc_reliable_clear(&g_peers.peers[1].reliable_out);
        bc_reliable_clear(&g_peers.peers[2].reliable_out);
    }
    ASSERT(!heard_by_seat_2(false, true, 1, 0));
    g_peers.peers[2].ship.pos.x = 1.0f;
    ASSERT(heard_by_seat_2(false, true, 1, 0));
    g_named_shots_after = -1;
    ASSERT(heard_by_seat_2(false, false, 1, 0));        /* off: all as they are */
}

TEST(shots_cost_nothing_without_a_ship)
{
    one_ship();
    g_peers.peers[2].addr.ip = 0x0d000001;
    bc_shots_join(2);
    g_named_shots_after = 2;
    for (int i = 0; i < 5; i++) ASSERT(heard_by_seat_2(false, true, 1, 0x4003ffff));
    ASSERT(heard_by_seat_2(false, true, 1, 0));     /* still below the mark */
    g_peers.peers[2].ship.dying_time = 3.0f;        /* its ship burns: the first that counts */
    ASSERT(heard_by_seat_2(false, true, 1, 0));
    g_peers.peers[2].ship.dying_time = 0.0f;
    g_peers.peers[2].has_ship = true;
    g_peers.peers[2].ship.pos = (bc_vec3_t){ 500.0f, 0.0f, 0.0f };
    ASSERT(heard_by_seat_2(false, true, 1, 0));
    ASSERT(!heard_by_seat_2(false, true, 1, 0));    /* two have counted */
    g_named_shots_after = -1;
}

TEST(a_salvo_is_heard_once_however_many_cannons)
{
    one_ship();
    g_peers.peers[2].addr.ip = 0x0c000001;
    bc_shots_join(2);
    g_named_shots_after = 1000;

    /* A mod's ship with 52 cannons, all at once. */
    fired_at_ms += 1000;
    int heard = 0;
    for (int i = 0; i < 52; i++) {
        heard += heard_by_seat_2(true, true, 100 + i, 0);
        bc_reliable_clear(&g_peers.peers[2].reliable_out);
    }
    ASSERT_EQ(heard, 1);

    /* Other cannons belong to the salvo for 100 ms from its first bolt, no longer. */
    fired_at_ms += 1000;
    ASSERT(heard_by_seat_2(true, true, 11, 0));
    fired_at_ms += 100;
    ASSERT(!heard_by_seat_2(true, true, 12, 0));
    fired_at_ms += 1;
    ASSERT(heard_by_seat_2(true, true, 13, 0));
    g_named_shots_after = -1;
}

/* Only the server's captains, on the maps 8, 1 and 9, in rounds of a minute with five
 * seconds between them. */
#define ALONE_SEATS 2

static void seat_captains(void)
{
    for (int i = 1; i <= ALONE_SEATS; i++) {
        g_peers.peers[i].state = PEER_IN_GAME;
        g_peers.peers[i].captain = true;
    }
    g_peers.count = 1 + ALONE_SEATS;            /* and the server's own seat */
}

static bool captains_alone_on_maps(const char *maps)
{
    char why[128];
    one_ship();
    mission1();
    memset(&g_peers, 0, sizeof(g_peers));
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    bc_rotation_data("data/vanilla-1.1");
    bool damaged;
    if (!bc_world_load(&g_world, "data/vanilla-1.1", 8, &damaged)) return false;
    g_system_index = 8;
    if (!bc_rotation_set(maps, false, why, sizeof(why))) return false;
    if (!bc_captains_prepare(ALONE_SEATS)) return false;
    seat_captains();
    g_time_limit = 1;
    g_frag_limit = -1;
    g_restart_after = 5;
    g_game_time = 0.0f;
    g_round_end_time = 60.0f;
    g_game_ended = false;
    g_accept_new_players = true;
    return true;
}

static void nobody_there_any_more(void)
{
    char why[128];
    bc_rotation_set("", false, why, sizeof(why));
    bc_rotation_data("");
    bc_captains_prepare(0);
    memset(&g_world, 0, sizeof(g_world));
    g_system_index = 1;
    g_time_limit = -1;
    g_restart_after = 30;
    g_round_end_time = -1.0f;
    g_game_time = 0.0f;
    g_game_ended = false;
    g_accept_new_players = true;
}

/* Ticks a second at a time and says after how many a new round came; 0 for none. */
static int next_round_after(int seconds_)
{
    for (int i = 1; i <= seconds_; i++) {
        bc_next_round_tick(1.0f);
        if (!g_game_ended) return i;
    }
    return 0;
}

static void round_over(int restart_after)
{
    one_ship();
    mission1();
    g_game_ended = false;
    g_restart_after = restart_after;
    bc_end_round(BC_END_REASON_OVER, "test");
}

/* The next round comes by itself, after the time set; 0 means never. */
TEST(the_next_round_comes_after_the_set_time)
{
    const int usual = g_restart_after;
    round_over(30);
    const int by_default = next_round_after(100);
    round_over(5);
    const int custom = next_round_after(100);
    round_over(0);
    const int never = next_round_after(600);
    g_game_ended = false;
    g_accept_new_players = true;
    g_restart_after = usual;
    ASSERT_EQ_INT(usual, 30);
    ASSERT_EQ_INT(by_default, 30);
    ASSERT_EQ_INT(custom, 5);
    ASSERT_EQ_INT(never, 0);
}

/* Asked for early, or readied because everybody left, there is one new round: the
 * timer of the ended one does not bring a second. */
TEST(no_second_round_after_an_early_one)
{
    const int usual = g_restart_after;
    for (int left = 0; left <= 1; left++) {
        round_over(20);
        ASSERT_EQ_INT(next_round_after(5), 0);
        if (left) bc_keep_empty_server_open();
        else ASSERT(!bc_restart_round("test"));
        ASSERT(!g_game_ended);
        g_player_kills[1] = 7;                  /* another new round would wipe it */
        for (int i = 0; i < 60; i++) bc_next_round_tick(1.0f);
        ASSERT_EQ_INT(g_player_kills[1], 7);
        g_player_kills[1] = 0;
        /* and the round after is timed from its own end */
        bc_end_round(BC_END_REASON_OVER, "test");
        ASSERT_EQ_INT(next_round_after(100), 20);
    }
    g_restart_after = usual;
}

/* The clock ends the round when the set minutes are over, not before. */
TEST(the_time_limit_ends_the_round_on_time)
{
    one_ship();
    mission1();
    g_game_ended = false;
    g_time_limit = 1;
    g_game_time = 59.0f;
    g_round_end_time = 60.0f;
    bc_check_time_limit();
    const bool early = g_game_ended;
    g_game_time = 60.0f;
    bc_check_time_limit();
    const bool on_time = g_game_ended;
    g_time_limit = -1;
    g_round_end_time = -1.0f;
    g_game_time = 0.0f;
    g_game_ended = false;
    g_accept_new_players = true;
    ASSERT(!early);
    ASSERT(on_time);
}

/* The server's loop, a second at a time, as far as rounds and the clock go. */
static void server_runs(bc_match_clock_t *clock, int for_seconds)
{
    for (int i = 0; i < for_seconds; i++) {
        if (bc_tick_game_clock(clock, 1000) > 0.0f) {
            bc_restart_captains();
            seat_captains();                    /* they are back at once */
        }
        bc_next_round_tick(1.0f);
        bc_check_time_limit();
    }
}

TEST(captains_alone_rounds_and_maps_go_on)
{
    ASSERT(captains_alone_on_maps("8,1,9"));
    bc_match_clock_t clock = { 0 };
    const int maps[] = { 8, 1, 9, 8, 1 };
    for (int round = 0; round < 4; round++) {
        server_runs(&clock, 59);
        ASSERT(!g_game_ended);
        ASSERT_EQ_INT(maps[round], g_system_index);
        server_runs(&clock, 1);                 /* its time is up */
        ASSERT(g_game_ended);
        server_runs(&clock, 5);
        ASSERT(!g_game_ended);
        ASSERT_EQ_INT(maps[round + 1], g_system_index);
    }
    nobody_there_any_more();
}

/* With one map, or with no next round by itself, the round waits for a person. */
TEST(captains_alone_wait_where_rounds_cannot_go_on)
{
    for (int no_restart = 0; no_restart <= 1; no_restart++) {
        ASSERT(captains_alone_on_maps(no_restart ? "8,1,9" : ""));
        if (no_restart) g_restart_after = 0;
        bc_match_clock_t clock = { 0 };
        server_runs(&clock, 600);
        ASSERT(!g_game_ended);
        ASSERT_EQ_INT(8, g_system_index);
        ASSERT(g_round_end_time - g_game_time == 60.0f);
        nobody_there_any_more();
    }
}

/* Every map at once: the rounds go on, on no other map. */
TEST(a_rotation_goes_without_a_map_that_is_not_fit)
{
    char why[128];
    make_dir("test_rotation_data");
    make_dir("test_rotation_data/maps");
    for (int n = 1; n <= 3; n++) {
        char path[64];
        snprintf(path, sizeof(path), "test_rotation_data/maps/system-%d.json", n);
        FILE *f = fopen(path, "w");
        ASSERT(f != NULL);
        fprintf(f, "{\"name\":\"Multi%d\",%s\"bodies\":[],\"nebulae\":[]}", n,
                n == 2 ? "\"unfit\":\"another each time\"," : "");
        fclose(f);
    }
    bc_rotation_data("test_rotation_data");
    ASSERT(!bc_rotation_leaves_out(2));
    ASSERT(bc_rotation_set("1,2,3", false, why, sizeof(why)));
    ASSERT(bc_rotation_leaves_out(2) && !bc_rotation_leaves_out(1));
    g_system_index = 1;
    ASSERT_EQ_INT(3, bc_rotation_next());
    ASSERT(!bc_rotation_queue(2));
    ASSERT(bc_rotation_set("1,3,2", false, why, sizeof(why)) && bc_rotation_listed());
    ASSERT(!bc_rotation_set("2", false, why, sizeof(why)));
    ASSERT(strstr(why, "none of these maps is fit") && !bc_rotation_listed());
    bc_rotation_set("", false, why, sizeof(why));
    bc_rotation_data("");
}

TEST(captains_alone_with_every_map_end_rounds_too)
{
    ASSERT(captains_alone_on_maps(""));
    g_all_maps = true;
    bc_match_clock_t clock = { 0 };
    server_runs(&clock, 60);
    const bool over = g_game_ended;
    server_runs(&clock, 5);
    const bool again = !g_game_ended;
    g_all_maps = false;
    ASSERT(over);
    ASSERT(again);
    ASSERT_EQ_INT(8, g_system_index);
    nobody_there_any_more();
}

TEST(a_frag_limit_among_captains_ends_the_round_only_where_rounds_go_on)
{
    for (int goes_on = 0; goes_on <= 1; goes_on++) {
        ASSERT(captains_alone_on_maps(goes_on ? "8,1,9" : ""));
        ASSERT(mission5());
        seat_captains();
        memset(g_team_kills, 0, sizeof(g_team_kills));
        memset(g_team_scores, 0, sizeof(g_team_scores));
        /* An attacker lost to nobody is a defenders' kill, which reaches the limit. */
        const int reason = a_loss_at_the_limit(1, 0);
        mission1();
        ASSERT_EQ_INT(goes_on ? BC_END_REASON_FRAG_LIMIT : -1, reason);
        nobody_there_any_more();
    }
}

/* Ten hours of nobody: the time the clients are given stays small, and there is always
 * a round with its end within its length. */
TEST(many_empty_hours_leave_the_game_clock_small_and_rounds_on_time)
{
    ASSERT(captains_alone_on_maps("8,1,9"));
    bc_match_clock_t clock = { 0 };
    int rounds = 0, late = 0;
    f32 most = 0.0f;
    bool ended = false;
    for (int s = 0; s < 10 * 3600; s++) {
        server_runs(&clock, 1);
        if (g_game_time > most) most = g_game_time;
        if (g_game_ended && !ended) rounds++;
        ended = g_game_ended;
        const f32 left = g_round_end_time - g_game_time;
        if (!g_game_ended && !(left > 0.0f && left <= 60.0f)) late++;
    }
    ASSERT(most <= 3601.0f);
    ASSERT_EQ_INT(0, late);
    ASSERT(rounds >= 500);
    nobody_there_any_more();
}

/* The star system a seat was last told of, or -1. */
static int map_told(int slot)
{
    int system = -1;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e;
         e = e->next)
        if (e->data[5] == BC_MSG_MISSION_INIT) system = e->data[7];
    return system;
}

/* Who comes finds the round as it is; at its end they wait for the next as with people
 * on; one still loading when the map changes is told of the new one. */
TEST(somebody_joins_the_captains_at_any_point_of_a_round)
{
    ASSERT(captains_alone_on_maps("8,1,9"));
    g_info.maxplayers = 4;
    bc_match_clock_t clock = { 0 };
    bc_addr_t at = { 0x0100007f, 1000 };
    server_runs(&clock, 20);

    g_peers.peers[1].score = 700;
    bc_handle_connect(&at, 5);                                  /* in the middle */
    const int first = 3;
    ASSERT(g_peers.peers[first].state > PEER_WAITING);
    ASSERT_EQ_INT(700, g_peers.peers[1].score);
    ASSERT(g_round_end_time - g_game_time == 40.0f);
    bc_handle_peer_disconnect(first, false);

    server_runs(&clock, 40);
    ASSERT(g_game_ended);
    at.ip = 0x0200007f;                                         /* somebody else */
    at.port = 1001;
    bc_handle_connect(&at, 6);                                  /* at the end */
    int waiting = -1;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state == PEER_WAITING) waiting = i;
    ASSERT(waiting > 0);
    server_runs(&clock, 5);
    bc_waiting_tick(bc_ms_now());
    ASSERT(g_peers.peers[waiting].state > PEER_WAITING);
    ASSERT_EQ_INT(1, g_system_index);

    g_peers.peers[waiting].state = PEER_LOBBY;                  /* loading ... */
    server_runs(&clock, 65);                                    /* ... over a change */
    ASSERT_EQ_INT(9, g_system_index);
    ASSERT(g_peers.peers[waiting].state == PEER_LOBBY);
    says_ready(waiting);
    ASSERT_EQ_INT(9, map_told(waiting));
    nobody_there_any_more();
}

TEST(captains_alone_do_not_keep_the_match_clock_old)
{
    memset(&g_peers, 0, sizeof(g_peers));
    for (int i = 1; i <= 8; i++) {
        g_peers.peers[i].state = PEER_IN_GAME;
        g_peers.peers[i].captain = true;
    }
    bc_match_clock_t clock = { BC_MATCH_CLOCK_MAX_IDLE_MS };
    ASSERT(bc_match_clock_restart_if_idle(&clock, bc_people_present()) > 0.0f);
    ASSERT_EQ_INT(0, (int)clock.ms);

    g_peers.peers[9].state = PEER_IN_GAME;                      /* one person */
    clock.ms = BC_MATCH_CLOCK_MAX_IDLE_MS;
    ASSERT(bc_match_clock_restart_if_idle(&clock, bc_people_present()) == 0.0f);
    ASSERT(clock.ms == BC_MATCH_CLOCK_MAX_IDLE_MS);
}

TEST(a_captains_wreck_from_the_restart_burns_no_longer_than_any)
{
    one_ship();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    g_clear_wrecks = true;
    ASSERT(bc_captains_prepare(1));
    bc_peer_t *p = &g_peers.peers[1];
    p->captain = true;
    p->class_index = 0;
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0, bc_make_ship_id(0), 1, 0);
    g_peers.peers[2].state = PEER_EMPTY;

    bc_match_clock_t clock = { BC_MATCH_CLOCK_MAX_IDLE_MS };
    g_game_time = (f32)(BC_MATCH_CLOCK_MAX_IDLE_MS / 1000u);
    ASSERT(bc_tick_game_clock(&clock, 33) > 0.0f);
    ASSERT(g_game_time < 1.0f);
    bc_restart_captains();
    ASSERT(g_peers.peers[1].state == PEER_EMPTY);
    const f32 left = bc_seat_wreck_seconds(1);
    ASSERT(left > 0.0f && left < 60.0f);        /* not the hour the old clock was ahead */
    ASSERT(bc_captains_prepare(0));
}

/* A round whose time was up as the clock started over still has an end. */
TEST(a_limit_that_was_past_stays_one_when_the_clock_starts_over)
{
    const f32 was = g_round_end_time;
    g_game_ended = false;
    g_round_end_time = 3600.0f;
    bc_game_clock_restarted(3601.0f);
    ASSERT(g_round_end_time == 0.0f);
    g_round_end_time = -1.0f;                                   /* no limit stays none */
    bc_game_clock_restarted(3601.0f);
    ASSERT(g_round_end_time == -1.0f);
    g_round_end_time = was;
}

static void seat(int slot, const char *name, bool captain)
{
    bc_peer_t *p = &g_peers.peers[slot];
    p->state = PEER_IN_GAME;
    p->captain = captain;
    snprintf(p->name, sizeof(p->name), "%s", name);
    g_peers.count++;
    bc_player_id_take(&g_player_ids, slot, 0);
}

static void unseat(int slot)
{
    memset(&g_peers.peers[slot], 0, sizeof(g_peers.peers[slot]));
    g_peers.count--;
    bc_player_id_leave(&g_player_ids, slot, 0);
}

TEST(a_browser_is_told_of_people_only_numbered_from_nought)
{
    one_ship();
    memset(&g_peers, 0, sizeof(g_peers));
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(&g_info, 0, sizeof(g_info));
    g_peers.count = 1;                                  /* the server's own seat */
    g_dedi_listed = true;
    for (int i = 1; i <= 8; i++) seat(i, "Captain", true);

    bc_refresh_query_info();                            /* as an empty server */
    ASSERT_EQ_INT(0, g_info.numplayers);
    ASSERT_EQ_INT(1, g_info.player_count);
    ASSERT(strcmp(g_info.player_names[0], "Dedicated Server") == 0);

    g_dedi_listed = false;                              /* the first person got in */
    seat(9, "Alpha", false);
    bc_refresh_query_info();
    ASSERT_EQ_INT(1, g_info.numplayers);
    ASSERT_EQ_INT(1, g_info.player_count);
    ASSERT(strcmp(g_info.player_names[0], "Alpha") == 0);

    seat(10, "Bravo", false);
    seat(11, "Charlie", false);
    bc_refresh_query_info();
    ASSERT_EQ_INT(3, g_info.numplayers);
    ASSERT_EQ_INT(3, g_info.player_count);
    ASSERT(strcmp(g_info.player_names[2], "Charlie") == 0);

    unseat(10);                                         /* one from the middle */
    bc_refresh_query_info();
    ASSERT_EQ_INT(2, g_info.numplayers);
    ASSERT_EQ_INT(2, g_info.player_count);
    ASSERT(strcmp(g_info.player_names[0], "Alpha") == 0);
    ASSERT(strcmp(g_info.player_names[1], "Charlie") == 0);

    unseat(9);
    unseat(11);
    bc_refresh_query_info();                            /* and as the original then: */
    ASSERT_EQ_INT(0, g_info.numplayers);                /* nobody, not itself again */
    ASSERT_EQ_INT(0, g_info.player_count);
    memset(&g_peers, 0, sizeof(g_peers));
    g_dedi_listed = true;
}

/* The original's host destroys no ship before its arrival from warp is over, 2 s after it
 * lets it out: what it flies into or is hit by until then does not take it. A ship still
 * inside a body afterwards goes. */
TEST(a_ship_is_not_destroyed_while_it_arrives_from_warp)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    ASSERT(g_registry_loaded);
    bool damaged;
    ASSERT(bc_world_load(&g_world, "data/vanilla-1.1", 8, &damaged));
    bc_player_id_take(&g_player_ids, 1, 0);
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = 0;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    bc_ship_init(&p->ship, cls, 0, bc_make_ship_id(0), 1, 0);
    p->has_ship = true;

    const bc_body_t *body = NULL;
    for (int i = 0; i < g_world.body_count; i++)
        if (g_world.bodies[i].place == 1 && g_world.bodies[i].kind != BC_BODY_ASTEROID)
            body = &g_world.bodies[i];
    ASSERT(body != NULL);
    bc_ship_warp(&p->ship, 1, 5.0f);
    p->ship.told.pos = body->pos;
    ASSERT(bc_world_step(1, 9.0f));
    ASSERT_EQ_INT(1, p->ship.place);
    p->ship.pos = body->pos;
    ASSERT(bc_world_step(1, 1.9f));
    ASSERT(p->ship.alive);

    /* A hit that would take it leaves it a hundredth of its hull. */
    bc_ship_set_hull_hp(&p->ship, cls, 0.0f);
    bc_combat_check_lost(&p->ship, cls);
    ASSERT(p->ship.alive);
    ASSERT(p->ship.hull_hp > 0.0f && p->ship.hull_hp <= cls->hull_hp * 0.011f);

    p->ship.pos = body->pos;
    bc_world_step(1, 0.2f);
    p->ship.pos = body->pos;
    bc_world_step(1, 0.1f);
    ASSERT(!p->ship.alive);
    memset(&g_world, 0, sizeof(g_world));
}

/* DIFF-30: with every map at once no planet or star takes a ship until it has flown in
 * and is clear, up to a limit; without, only the original's 2 s hold. */
static bc_peer_t *warped_into_a_body(bool all_maps, const bc_body_t **body)
{
    one_ship();
    mission1();
    g_all_maps = all_maps;
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    bool damaged;
    if (!g_registry_loaded || !bc_world_load(&g_world, "data/vanilla-1.1", 8, &damaged))
        return NULL;
    bc_player_id_take(&g_player_ids, 1, 0);
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = 0;
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0, bc_make_ship_id(0), 1, 0);
    p->has_ship = true;
    for (int i = 0; i < g_world.body_count; i++)
        if (g_world.bodies[i].place == 1 && g_world.bodies[i].kind != BC_BODY_ASTEROID)
            *body = &g_world.bodies[i];
    bc_ship_warp(&p->ship, 1, 5.0f);
    p->ship.told.pos = (*body)->pos;
    bc_world_step(1, 9.0f);
    return p;
}

/* A step with the ship held where it is put. */
static bool step_at(bc_peer_t *p, bc_vec3_t pos, f32 dt)
{
    p->ship.pos = p->ship.told.pos = pos;
    bc_world_step(1, dt);
    return p->ship.alive;
}

TEST(with_every_map_a_body_takes_no_ship_still_flying_in)
{
    const bc_body_t *body = NULL;
    bc_peer_t *p = warped_into_a_body(true, &body);
    ASSERT(p != NULL && body != NULL && p->ship.alive);
    const f32 hull = p->ship.hull_hp;
    ASSERT(step_at(p, body->pos, 5.0f));
    ASSERT(step_at(p, body->pos, 2.9f));
    ASSERT(p->ship.hull_hp >= hull);
    ASSERT(step_at(p, body->pos, 11.0f));       /* still inside: up to the limit */
    ASSERT(!step_at(p, body->pos, 1.5f));

    /* Out of it after the fly-in, it is like any ship again. */
    p = warped_into_a_body(true, &body);
    const bc_vec3_t clear = { body->pos.x + 5000.0f, body->pos.y + 5000.0f, body->pos.z };
    ASSERT(step_at(p, body->pos, 3.0f));
    ASSERT(step_at(p, clear, 6.0f));
    ASSERT(!step_at(p, body->pos, 0.1f));
    g_all_maps = false;
    memset(&g_world, 0, sizeof(g_world));
}

TEST(without_every_map_only_the_originals_two_seconds_hold)
{
    const bc_body_t *body = NULL;
    bc_peer_t *p = warped_into_a_body(false, &body);
    ASSERT(p != NULL && body != NULL && p->ship.alive);
    ASSERT(step_at(p, body->pos, 1.0f));
    ASSERT(!step_at(p, body->pos, 1.5f));
    memset(&g_world, 0, sizeof(g_world));
}

/* The players' numbers in the score messages seat 2 is sent, in their order. */
static int scores_sent(i32 *numbers, int most)
{
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    bc_reliable_clear(q);
    bc_send_late_join_state(2, true);
    int n = 0;
    for (const bc_reliable_entry_t *e = q->first; e && n < most; e = e->next) {
        const u8 *msg = e->data + 5;
        if (msg[0] != BC_MSG_SCORE) continue;
        numbers[n++] = (i32)(msg[1] | msg[2] << 8 | msg[3] << 16 | (u32)msg[4] << 24);
    }
    bc_reliable_clear(q);
    return n;
}

/* The order the original's script walks its dictionary in (JOIN-08): not the order of
 * joining, and for players who left and came with higher numbers not simply backwards. */
TEST(the_scores_go_in_the_order_of_the_originals_script)
{
    one_ship();
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
    for (int i = 1; i <= 4; i++) {
        bc_player_id_take(&g_player_ids, i, 0);             /* 2, 3, 4, 5 */
        g_peers.peers[i].state = PEER_IN_GAME;
    }
    i32 got[8];
    ASSERT_EQ(scores_sent(got, 8), 4);
    ASSERT(got[0] == 5 && got[1] == 4 && got[2] == 3 && got[3] == 2);

    g_peers.peers[3].state = g_peers.peers[4].state = PEER_EMPTY;
    g_player_ids.of_slot[3] = g_player_ids.of_slot[4] = 0;
    g_gone_scores[9].listed = true;                         /* one who has left */
    ASSERT_EQ(scores_sent(got, 8), 3);
    ASSERT(got[0] == 3 && got[1] == 2 && got[2] == 9);
    memset(g_gone_scores, 0, sizeof(g_gone_scores));

    /* Sent so by original servers in recorded games. */
    i32 two[] = { 2, 4 };
    bc_script_score_order(two, 2);
    ASSERT(two[0] == 2 && two[1] == 4);
    i32 eight[] = { 2, 3, 4, 5, 6, 7, 8, 9 };
    bc_script_score_order(eight, 8);
    for (int i = 0; i < 8; i++) ASSERT_EQ(eight[i], 9 - i);
    i32 seven[] = { 0, 2, 3, 4, 5, 6, 8 };
    static const i32 walked[] = { 8, 6, 5, 4, 3, 2, 0 };
    bc_script_score_order(seven, 7);
    ASSERT(memcmp(seven, walked, sizeof(walked)) == 0);

    i32 teams[2] = { 0, 1 };
    bc_script_score_order(teams, 2);
    ASSERT(teams[0] == 1 && teams[1] == 0);
}

/* A stock game ends when a phaser beam gets going on a ship in the warp set, so no order
 * to fire from or at a warping ship is passed on, and what fires at one is told to stop. */
static int heard_op(int slot, u8 op)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next)
        n += e->data[5] == op;
    return n;
}

/* Slot 1 fires at slot 2's ship and slot 2 at slot 3's; slot 2 may then warp. */
static void three_in_a_fight(void)
{
    one_ship();
    mission1();
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    bool damaged;
    if (!bc_world_load(&g_world, "data/vanilla-1.1", 8, &damaged)) g_registry_loaded = false;
    for (int i = 1; i <= 3; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        p->state = PEER_IN_GAME;
        bc_player_id_take(&g_player_ids, i, 0);
        p->class_index = 0;
        bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, 0), 0,
                     bc_make_ship_id(i - 1), (u8)i, 0);
        p->has_ship = true;
    }
}

static void fires_at(int slot, int target)
{
    u8 msg[64];
    const int len = bc_build_start_firing(msg, sizeof(msg),
                                          g_peers.peers[slot].ship.object_id + 1,
                                          g_peers.peers[target].ship.object_id);
    bc_handle_payload(slot, msg, len);
}

static void warps(int slot)
{
    static const char name[] = "Systems.Albirea.Albirea1";
    const int n = (int)sizeof(name) - 1;
    const i32 id = g_peers.peers[slot].ship.object_id;
    u8 msg[64] = { BC_OP_START_WARP, 0x2a, 0x81, 0, 0, 0xed, 0, 0x80, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 4; i++) msg[13 + i] = (u8)((u32)id >> (8 * i));
    msg[17] = (u8)n;
    memcpy(msg + 18, name, (size_t)n);
    const f32 warp_time = 5.0f;
    memcpy(msg + 18 + n + 12, &warp_time, 4);
    bc_handle_payload(slot, msg, 34 + n);
}

static void forget_what_was_heard(void)
{
    for (int i = 1; i <= 3; i++) bc_reliable_clear(&g_peers.peers[i].reliable_out);
}

TEST(no_order_to_fire_from_or_at_a_warping_ship_goes_on)
{
    g_warp_beam_guard = true;
    three_in_a_fight();
    ASSERT(g_registry_loaded);
    fires_at(1, 2);
    ASSERT_EQ_INT(1, heard_op(2, BC_OP_START_FIRING));
    fires_at(2, 3);
    forget_what_was_heard();

    /* Both the warper's own beam and the one at it: everybody, its owner too. */
    warps(2);
    ASSERT_EQ_INT(BC_PLACE_WARPING, g_peers.peers[2].ship.place);
    for (int i = 1; i <= 3; i++) ASSERT_EQ_INT(2, heard_op(i, BC_OP_STOP_FIRING));
    forget_what_was_heard();

    fires_at(1, 2);                     /* at the warper */
    fires_at(2, 3);                     /* from it */
    warps(2);                           /* said again on the way: no second stop */
    for (int i = 1; i <= 3; i++) ASSERT_EQ_INT(0, heard_op(i, BC_OP_STOP_FIRING));
    ASSERT_EQ_INT(0, heard_op(2, BC_OP_START_FIRING));
    ASSERT_EQ_INT(0, heard_op(3, BC_OP_START_FIRING));
    fires_at(1, 3);                     /* nobody warps here: passed on */
    ASSERT_EQ_INT(1, heard_op(3, BC_OP_START_FIRING));

    g_peers.peers[2].ship.place = 1;    /* out of warp */
    forget_what_was_heard();
    fires_at(1, 2);
    ASSERT_EQ_INT(1, heard_op(2, BC_OP_START_FIRING));
    forget_what_was_heard();
    memset(&g_world, 0, sizeof(g_world));
}

TEST(without_the_guard_fire_orders_go_on_as_on_the_original)
{
    g_warp_beam_guard = false;
    three_in_a_fight();
    ASSERT(g_registry_loaded);
    fires_at(1, 2);
    forget_what_was_heard();
    warps(2);
    ASSERT_EQ_INT(0, heard_op(1, BC_OP_STOP_FIRING));
    fires_at(1, 2);
    ASSERT_EQ_INT(1, heard_op(2, BC_OP_START_FIRING));
    forget_what_was_heard();
    memset(&g_world, 0, sizeof(g_world));
    g_warp_beam_guard = true;
}

/* The original's ship is invincible from 1 s into a warp until the arrival is over. */
static f32 hundredth_of_hull(const bc_ship_class_t *cls)
{
    return cls->subsystems[bc_ship_hull_index(cls)].max_condition * 0.01f;
}

static void strike(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    bc_combat_apply_damage(ship, cls, 1.0e7f, 100.0f, ship->pos, true, 100.0f);
}

static void ram(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    const bc_vec3_t front = { 0.0f, 1.0f, 0.0f };
    bc_combat_apply_collision(ship, cls, 1.0e9f, &front, 1);
}

static void self_destructs(int slot)
{
    u8 msg[1] = { BC_OP_SELF_DESTRUCT };
    bc_handle_payload(slot, msg, 1);
}

static void goes_by(int slot, f32 seconds)
{
    for (f32 t = 0.0f; t < seconds - 0.001f; t += 0.5f) bc_world_step(slot, 0.5f);
}

TEST(a_warping_ship_is_not_destroyed_by_shots_or_a_collision)
{
    three_in_a_fight();
    ASSERT(g_registry_loaded);
    bc_ship_state_t *ship = &g_peers.peers[2].ship;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    warps(2);
    goes_by(2, 1.0f);
    strike(ship, cls);                          /* a shot that was on its way */
    ASSERT(ship->alive);
    ASSERT(fabsf(ship->hull_hp - hundredth_of_hull(cls)) < 0.01f);
    ram(ship, cls);
    ASSERT(ship->alive);
    ASSERT(ship->hull_hp > 0.0f);

    /* A hull already under a hundredth: a hit that would end it lifts it to one, as the
     * original's does (0.19% to 1.00%), and a smaller one takes it under again. */
    const f32 floor = hundredth_of_hull(cls);
    bc_ship_set_hull_hp(ship, cls, floor * 0.19f);
    strike(ship, cls);
    ASSERT(ship->alive);
    ASSERT(fabsf(ship->hull_hp - floor) < 0.01f);
    bc_combat_apply_burn(ship, cls, 1.0e7f, floor * 0.67f);
    ASSERT(ship->alive);
    ASSERT(fabsf(ship->hull_hp - floor * 0.33f) < 0.01f);

    /* It ends with our own warp: a repeated order does not make it longer. */
    for (int i = 0; i < 3; i++) {
        goes_by(2, 2.0f);
        warps(2);
    }
    goes_by(2, 4.0f);                           /* 11 s: warp and arrival are over */
    ASSERT(ship->place != BC_PLACE_WARPING);
    ASSERT(ship->arriving <= 0.0f);
    strike(ship, cls);
    ASSERT(!ship->alive);
    memset(&g_world, 0, sizeof(g_world));
}

/* One part of a ship's update, as its owner's game sends it at that game time. */
static void says(int slot, f32 time, u8 dirty, const bc_buffer_t *fields)
{
    u8 msg[128];
    const int n = bc_build_state_update(msg, sizeof(msg), g_peers.peers[slot].ship.object_id,
                                        time, dirty, fields->data, (int)fields->pos);
    if (n > 0) bc_handle_payload(slot, msg, n);
}

/* Speed and up have times of their own, as on the original. A whole position that is
 * lost leaves the offsets after it counting from where the ship was last said to be,
 * until the next one arrives. */
TEST(late_speed_and_up_and_a_lost_whole_position)
{
    one_ship();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    g_registry_loaded = true;
    int species = bc_registry_find_ship_index(&g_registry, 5);
    bc_peer_t *p = &g_peers.peers[1];
    p->class_index = species;
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, species), species,
                 0x3fffffff, 1, 0);
    p->state = PEER_IN_GAME;
    p->has_ship = true;
    u8 raw[32];
    bc_buffer_t b;

#define SAYS(time, dirty, fields) \
    do { bc_buf_init(&b, raw, sizeof(raw)); ASSERT(fields); says(1, time, dirty, &b); } while (0)
#define WHOLE(x) (bc_buf_write_f32(&b, x) && bc_buf_write_f32(&b, 0.0f) && \
                  bc_buf_write_f32(&b, 0.0f) && bc_buf_write_bit(&b, false))
    SAYS(10.0f, 0x01, WHOLE(6.0f));
    SAYS(10.0f, 0x10, bc_buf_write_cf16(&b, 4.0f));
    SAYS(10.0f, 0x08, bc_buf_write_cv3(&b, 1.0f, 0.0f, 0.0f));
    ASSERT(fabsf(p->ship.told.speed - 4.0f) < 0.1f);
    SAYS(9.0f, 0x10, bc_buf_write_cf16(&b, 1.0f));
    SAYS(9.0f, 0x08, bc_buf_write_cv3(&b, 0.0f, 0.0f, 1.0f));
    ASSERT(fabsf(p->ship.told.speed - 4.0f) < 0.1f);
    ASSERT(p->ship.told.up.x > 0.9f);

    SAYS(10.4f, 0x02, bc_buf_write_cv4(&b, 2.0f, 0.0f, 0.0f));
    ASSERT(fabsf(p->ship.told.pos.x - 8.0f) < 0.1f);
    /* The whole position due at 11 s never comes. */
    SAYS(12.5f, 0x02, bc_buf_write_cv4(&b, 1.0f, 0.0f, 0.0f));
    ASSERT(fabsf(p->ship.told.pos.x - 9.0f) < 0.1f);
    /* Offsets from one base, not added up. */
    SAYS(12.7f, 0x02, bc_buf_write_cv4(&b, 1.5f, 0.0f, 0.0f));
    ASSERT(fabsf(p->ship.told.pos.x - 9.5f) < 0.1f);
    SAYS(13.0f, 0x01, WHOLE(20.0f));
    ASSERT(fabsf(p->ship.told.pos.x - 20.0f) < 0.1f);
#undef SAYS
#undef WHOLE
    one_ship();
}

/* A ship that is lost is told to stop its phasers before its explosion, once, to
 * everybody; the dying game's own StopFiring after that goes no further. */
TEST(a_lost_ship_stops_firing_once)
{
    one_ship();
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    int species = bc_registry_find_ship_index(&g_registry, 5);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, species);
    for (int slot = 1; slot <= 2; slot++) {
        bc_peer_t *p = &g_peers.peers[slot];
        p->class_index = species;
        bc_ship_init(&p->ship, cls, species, 0x3fffffff + (slot - 1) * 0x40000, (u8)slot, 0);
        bc_ship_assign_subsystem_ids(&p->ship, cls);
        p->state = PEER_IN_GAME;
        p->has_ship = true;
        bc_reliable_clear(&p->reliable_out);
    }
    i32 group = -1;
    for (int i = 0; group < 0 && i < BC_MAX_SUBSYSTEMS; i++) {
        const i32 id = g_peers.peers[1].ship.subsys_obj_id[i];
        if (id > 0 && bc_combat_is_phaser_group(&g_peers.peers[1].ship, cls, id)) group = id;
    }
    ASSERT(group > 0);
    u8 start[64], stop[32];
    const int n = bc_build_start_firing(start, sizeof(start), group, 0x40040000);
    const int m = bc_build_stop_firing(stop, sizeof(stop), group);
    ASSERT(n > 0 && m > 0);
    bc_handle_payload(1, start, n);
    bc_reliable_clear(&g_peers.peers[2].reliable_out);
    self_destructs(1);
    ASSERT_EQ_INT(1, told_of(1, BC_OP_STOP_FIRING));
    ASSERT_EQ_INT(1, told_of(2, BC_OP_STOP_FIRING));
    bc_handle_payload(1, stop, m);              /* its own, which crossed ours */
    ASSERT_EQ_INT(1, told_of(2, BC_OP_STOP_FIRING));
    bc_handle_payload(1, stop, m);              /* any later one goes on as ever */
    ASSERT_EQ_INT(2, told_of(2, BC_OP_STOP_FIRING));
    for (int slot = 1; slot <= 2; slot++) bc_reliable_clear(&g_peers.peers[slot].reliable_out);
    one_ship();
}

TEST(self_destruct_in_a_warp_does_not_kill)
{
    three_in_a_fight();
    ASSERT(g_registry_loaded);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    bc_ship_state_t *ship = &g_peers.peers[2].ship;
    const f32 whole = ship->hull_hp;

    warps(2);                                   /* in the warp set: nothing */
    goes_by(2, 4.0f);
    self_destructs(2);
    ASSERT(ship->alive);
    ASSERT(g_peers.peers[2].has_ship);
    ASSERT(ship->hull_hp == whole);

    ship = &g_peers.peers[1].ship;              /* not yet in it: a hundredth */
    warps(1);
    goes_by(1, 1.5f);
    self_destructs(1);
    ASSERT(ship->alive);
    ASSERT(fabsf(ship->hull_hp - hundredth_of_hull(cls)) < 0.01f);

    ship = &g_peers.peers[3].ship;              /* just arrived: a hundredth */
    warps(3);
    goes_by(3, 9.0f);
    ASSERT(ship->place != BC_PLACE_WARPING);
    self_destructs(3);
    ASSERT(ship->alive);
    ASSERT(fabsf(ship->hull_hp - hundredth_of_hull(cls)) < 0.01f);

    goes_by(3, 3.0f);                           /* the warp is over: as ever */
    self_destructs(3);
    ASSERT(!g_peers.peers[3].ship.alive);
    memset(&g_world, 0, sizeof(g_world));
}

/* The first moment, in seconds from the order, at which a strike kills again: 0 if one
 * kills at once, which is then followed by the first moment after the protection. */
static f32 dies_again_after(bc_ship_state_t ship, const bc_ship_class_t *cls,
                            f32 warp_time, bool again_while_on_the_way)
{
    bc_ship_warp(&ship, 1, warp_time);
    bool was_safe = false;
    for (int step = 0; step < 2000; step++) {
        bc_ship_state_t struck = ship;
        strike(&struck, cls);
        if (!struck.alive && was_safe) return (f32)step * 0.05f;
        if (struck.alive) was_safe = true;
        bc_ship_warp_tick(&ship, 0.05f);
        if (again_while_on_the_way && step % 40 == 39 && ship.place == BC_PLACE_WARPING)
            bc_ship_warp(&ship, 1, warp_time);
    }
    return -1.0f;
}

TEST(a_ship_can_die_again_when_its_arrival_is_over)
{
    three_in_a_fight();
    ASSERT(g_registry_loaded);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    const bc_ship_state_t ship = g_peers.peers[2].ship;

    bc_ship_state_t early = ship;               /* the first second: as ever */
    bc_ship_warp(&early, 1, 5.0f);
    bc_ship_warp_tick(&early, 0.5f);
    strike(&early, cls);
    ASSERT(!early.alive);

    /* Warp time and 3.55 s on the way, then 2 s of arrival. */
    ASSERT(fabsf(dies_again_after(ship, cls, 0.0f, false) - 5.55f) < 0.15f);
    ASSERT(fabsf(dies_again_after(ship, cls, 5.0f, false) - 10.55f) < 0.15f);
    ASSERT(fabsf(dies_again_after(ship, cls, 30.0f, false) - 35.55f) < 0.15f);
    ASSERT(fabsf(dies_again_after(ship, cls, 5.0f, true) - 10.55f) < 0.15f);
    memset(&g_world, 0, sizeof(g_world));
}

TEST(who_leaves_in_a_warp_still_loses_the_ship)
{
    three_in_a_fight();
    ASSERT(g_registry_loaded);
    warps(2);
    bc_lose_leaving_ship(2);
    ASSERT(!g_peers.peers[2].ship.alive);
    memset(&g_world, 0, sizeof(g_world));
}

TEST(a_new_round_ends_a_warps_protection)
{
    three_in_a_fight();
    ASSERT(g_registry_loaded);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    bc_ship_state_t *ship = &g_peers.peers[2].ship;
    warps(2);
    goes_by(2, 2.0f);
    bc_ship_init(ship, cls, 0, bc_make_ship_id(1), 2, 0);   /* the next round's ship */
    strike(ship, cls);
    ASSERT(!ship->alive);
    memset(&g_world, 0, sizeof(g_world));
}

TEST_MAIN_BEGIN()
    RUN(the_scores_go_in_the_order_of_the_originals_script);
    RUN(a_new_round_waits_for_a_ship_in_warp);
    RUN(a_captain_in_warp_holds_up_no_round);
    RUN(who_is_in_warp_hears_of_the_end_afterwards);
    RUN(who_warps_on_after_being_asked_not_to_is_removed);
    RUN(only_who_was_asked_can_be_removed);
    RUN(a_held_end_goes_ahead_of_the_new_round);
    RUN(a_held_end_waits_out_another_warp_and_is_nobody_elses);
    RUN(what_happens_before_a_held_end_arrives_counts_for_nothing);
    RUN(the_second_of_two_kills_at_the_limit_counts_and_says_the_end_again);
    RUN(a_reported_death_gives_a_kill_only_for_a_hit_we_saw);
    RUN(a_reported_death_of_anothers_ship_is_ignored);
    RUN(other_capitals_do_not_take_over_a_score);
    RUN(holes_are_sent_and_the_oldest_give_way);
    RUN(starbase_picks_only_targets_its_sensors_show);
    RUN(a_lost_ship_is_not_marked);
    RUN(a_new_ship_has_no_holes);
    RUN(a_new_round_has_no_holes);
    RUN(a_torpedo_outlives_its_shooter);
    RUN(a_torpedo_reaches_the_hull_after_the_shield);
    RUN(a_torpedo_may_miss_the_hull_behind_a_shield);
    RUN(a_torpedo_past_a_shield_hurts_no_ship_that_has_left);
    RUN(a_number_given_again_has_no_old_entry);
    RUN(each_player_is_told_under_an_address_of_its_own);
    RUN(a_player_is_announced_only_after_the_introduction);
    RUN(ships_in_different_places_do_not_bump);
    RUN(a_ship_made_here_and_one_warped_here_meet);
    RUN(shots_meet_the_wreck_somebody_left);
    RUN(docking_forgets_a_contact_in_either_slot_order);
    RUN(a_warp_takes_the_ship_to_another_place);
    RUN(shots_reach_a_ship_for_the_first_seconds_of_its_warp);
    RUN(a_warping_ship_stands_in_a_tractor_beam_for_its_first_seconds);
    RUN(a_ship_is_not_destroyed_while_it_arrives_from_warp);
    RUN(with_every_map_a_body_takes_no_ship_still_flying_in);
    RUN(without_every_map_only_the_originals_two_seconds_hold);
    RUN(a_leaver_is_told_to_a_loading_player_after_mission_init);
    RUN(a_number_with_a_notice_waiting_is_not_given_out);
    RUN(a_number_rests_from_when_its_notice_went);
    RUN(waiting_leaver_notices_are_forgotten_and_strangers_need_none);
    RUN(a_given_up_introduction_is_made_again_before_the_announcement);
    RUN(a_lost_mission_init_keeps_leaver_notices_back);
    RUN(a_leaver_notice_waits_where_there_was_no_room);
    RUN(the_clock_is_kept_for_a_ready_that_finds_room);
    RUN(a_repeated_ready_leaves_the_clock_shown);
    RUN(a_held_number_is_never_given_out_and_with_none_left_nobody_gets_in);
    RUN(a_ready_without_room_leaves_a_player_in_the_game);
    RUN(a_repeat_given_up_leaves_a_player_in_the_game);
    RUN(a_joiner_is_told_of_the_starbase);
    RUN(the_starbase_walks_out_as_the_originals_does);
    RUN(other_missions_have_no_starbase);
    RUN(a_new_round_makes_the_starbase_again);
    RUN(the_round_ends_with_the_starbase);
    RUN(killing_the_starbase_scores);
    RUN(held_phasers_wait_for_the_sensors);
    RUN(a_player_put_out_holds_no_beams);
    RUN(no_beam_reaches_into_another_place);
    RUN(no_torpedo_meets_a_ship_in_another_place);
    RUN(no_collision_reaches_into_another_place);
    RUN(the_starbase_fires_on_attackers);
    RUN(a_client_cannot_touch_the_starbase);
    RUN(the_starbase_has_no_seat_to_take);
    RUN(telemetry_knows_the_starbase_by_its_seat);
    RUN(a_leavers_torpedo_scores_on_the_starbase);
    RUN(a_leavers_torpedo_is_the_leavers_and_not_the_servers);
    RUN(the_earliest_player_restarts_not_the_lowest_seat);
    RUN(a_seat_taken_again_counts_as_the_latest_arrival);
    RUN(a_torpedo_still_in_the_air_at_the_end_kills_and_counts);
    RUN(a_kill_after_the_end_that_reaches_the_limit_says_the_end_again);
    RUN(nothing_counts_after_the_starbase_has_died);
    RUN(a_leavers_torpedo_on_a_team_mate_costs_and_counts_no_kill);
    RUN(the_starbase_is_turned_any_way);
    RUN(a_client_fires_only_what_is_its_own);
    RUN(a_client_fires_no_weapon_its_ship_does_not_have);
    RUN(a_salvo_counts_up_to_what_the_ship_can_fire);
    RUN(a_mission_is_what_its_data_says);
    RUN(the_single_player_systems_are_told_only_to_who_can_load_them);
    RUN(the_station_systems_are_told_to_who_can_load_them_and_to_captains);
    RUN(a_client_creates_nothing_but_its_ship);
    RUN(the_servers_own_numbers_never_meet);
    RUN(the_starbase_stays_as_it_was_turned);
    RUN(each_new_starbase_takes_a_number_of_its_own);
    RUN(a_restart_takes_the_starbase_away);
    RUN(the_starbase_keeps_calling_a_cloaked_attacker);
    RUN(nothing_counts_while_the_starbase_burns);
    RUN(leaving_after_the_round_is_over_is_still_a_death);
    RUN(a_joiner_while_the_starbase_burns);
    RUN(a_ship_is_made_only_in_its_senders_name);
    RUN(a_wreck_removal_waits_for_room_and_is_sent_once);
    RUN(a_burnt_out_wrecks_repairs_wait_for_room);
    RUN(a_second_loss_keeps_the_owed_removal);
    RUN(a_wreck_due_at_connect_is_removed_after_late_checks);
    RUN(a_wreck_removal_leaves_room_for_a_creation);
    RUN(an_owed_removal_is_dropped_when_its_number_is_used_again);
    RUN(a_wreck_under_a_newcomers_number_is_removed_for_those_who_have_it);
    RUN(a_wreck_without_room_is_not_removed_under_its_successor);
    RUN(a_burning_seat_is_the_last_one_given);
    RUN(a_seats_old_ships_are_removed_when_it_is_given_out);
    RUN(an_old_number_taken_again_is_no_longer_removed);
    RUN(a_seats_first_number_is_never_let_go);
    RUN(a_ship_that_appears_while_a_player_loads_reaches_them_once);
    RUN(a_player_who_loaded_through_a_rounds_end_hears_of_it_after_mission_init);
    RUN(a_player_who_loaded_through_an_end_and_a_restart_hears_neither);
    RUN(a_ship_replaced_while_a_player_loads_is_not_told);
    RUN(a_ship_that_comes_and_goes_while_a_player_loads_leaves_nothing);
    RUN(a_restart_removes_no_ship);
    RUN(wrecks_are_still_cleared_after_a_restart);
    RUN(a_newcomer_waits_for_the_seats_wreck);
    RUN(a_wreck_burning_as_the_clock_starts_over_still_burns_out);
    RUN(a_newcomer_who_leaves_while_waiting_is_forgotten);
    RUN(a_ship_whose_place_stays_no_number_is_told_then_taken_and_counts_for_nobody);
    RUN(a_ship_that_was_hit_is_lost_as_any_other);
    RUN(a_ship_hit_long_before_counts_for_nobody);
    RUN(a_hit_is_counted_from_where_the_place_went);
    RUN(a_place_that_comes_back_or_a_warp_keeps_the_ship);
    RUN(who_takes_the_seat_is_told_before_a_ship_without_a_place_is_taken);
    RUN(no_ship_is_taken_from_a_player_who_could_not_be_told);
    RUN(who_has_left_is_still_credited);
    RUN(who_comes_back_has_what_was_earned_meanwhile);
    RUN(two_who_come_back_together_hear_of_each_other);
    RUN(more_contributors_than_one_message_takes_are_all_told);
    RUN(who_has_left_can_reach_the_score_limit);
    RUN(a_leavers_points_count_for_one_team);
    RUN(a_returner_who_is_still_loading_gets_the_points);
    RUN(two_wrecks_of_one_seat_each_end_with_their_repairs);
    RUN(a_ship_with_its_wrecks_number_gets_none_of_its_repairs);
    RUN(damage_to_a_replaced_ship_counts_for_nobody);
    RUN(mission5_ends_on_the_defenders_kills_only);
    RUN(a_limit_of_kills_is_announced_as_the_score_limit);
    RUN(mission5_has_no_score_limit);
    RUN(mission5_time_and_restart_with_the_limit_almost_reached);
    RUN(a_leavers_wreck_is_told_of_until_it_has_burned_out);
    RUN(a_leavers_wreck_that_is_dropped_is_not_told_of);
    RUN(named_shots_begin_for_each_game_at_the_mark);
    RUN(named_shots_are_the_ones_nobody_would_hear);
    RUN(told_once_that_distant_shots_are_silent);
    RUN(the_quiet_line_waits_until_it_can_be_sent);
    RUN(the_quiet_line_is_said_with_the_mark_at_nought);
    RUN(a_holder_of_the_clock_part_is_not_told_the_time_in_chat);
    RUN(a_part_the_server_needs_is_a_condition);
    RUN(only_the_file_box_rests_the_first_answer_limit);
    RUN(warned_before_the_game_may_close);
    RUN(shots_cost_nothing_without_a_ship);
    RUN(a_salvo_is_heard_once_however_many_cannons);
    RUN(a_launched_torpedo_goes_by_name_past_the_mark);
    RUN(a_shot_without_room_for_its_name_goes_as_it_is);
    RUN(a_launched_bolt_goes_by_name_past_the_mark);
    RUN(captains_alone_rounds_and_maps_go_on);
    RUN(captains_alone_wait_where_rounds_cannot_go_on);
    RUN(captains_alone_with_every_map_end_rounds_too);
    RUN(a_rotation_goes_without_a_map_that_is_not_fit);
    RUN(a_frag_limit_among_captains_ends_the_round_only_where_rounds_go_on);
    RUN(the_next_round_comes_after_the_set_time);
    RUN(no_second_round_after_an_early_one);
    RUN(the_time_limit_ends_the_round_on_time);
    RUN(collision_damage_off_hurts_nobody);
    RUN(friendly_fire_modes_leave_the_score_as_it_is);
    RUN(many_empty_hours_leave_the_game_clock_small_and_rounds_on_time);
    RUN(somebody_joins_the_captains_at_any_point_of_a_round);
    RUN(captains_alone_do_not_keep_the_match_clock_old);
    RUN(a_browser_is_told_of_people_only_numbered_from_nought);
    RUN(a_captains_wreck_from_the_restart_burns_no_longer_than_any);
    RUN(a_limit_that_was_past_stays_one_when_the_clock_starts_over);
    RUN(who_came_with_an_older_file_is_told_to_restart);
    RUN(a_docked_ship_is_repaired);
    RUN(captains_hold_fire_at_a_docking_ship);
    RUN(captains_hear_every_hold_and_release);
    RUN(the_dock_forgets_no_hit_and_no_shot);
    RUN(no_ship_goes_to_a_game_without_its_mission);     /* makes a starbase */
    RUN(a_new_ships_owner_is_told_its_switches_only_when_asked);
    RUN(an_early_switch_is_told_back);
    RUN(no_order_to_fire_from_or_at_a_warping_ship_goes_on);
    RUN(without_the_guard_fire_orders_go_on_as_on_the_original);
    RUN(a_warping_ship_is_not_destroyed_by_shots_or_a_collision);
    RUN(a_lost_ship_stops_firing_once);
    RUN(late_speed_and_up_and_a_lost_whole_position);
    RUN(self_destruct_in_a_warp_does_not_kill);
    RUN(a_ship_can_die_again_when_its_arrival_is_over);
    RUN(who_leaves_in_a_warp_still_loses_the_ship);
    RUN(a_new_round_ends_a_warps_protection);
TEST_MAIN_END()
