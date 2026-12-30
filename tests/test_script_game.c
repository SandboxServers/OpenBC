/* What a mod's hit script does to a ship, and what it cannot. The scripts here are ours. */
#include "test_util.h"
#include "script_compiler.h"
#include "openbc/server_dispatch.h"
#include "openbc/torpedo_tracker.h"

/* The server takes compiled scripts only; these come as they are written. */
static py_vm *new_with_compiler(const py_host *host)
{
    py_vm *vm = py_new(host);
    if (vm) vm->compile = pyi_compile;
    return vm;
}
#define py_new new_with_compiler
#include "../src/server/server_script_game.c"
#undef py_new

/* As a mod has it: by the damage, 15 takes 300 of every side, others are only heard. */
static const char HEAD[] =
    "import App\n"
    "kept = []\n"
    "def drain(ship, much):\n"
    "\tshields = ship.GetShields()\n"
    "\tfor side in range(App.ShieldClass.NUM_SHIELDS):\n"
    "\t\tleft = shields.GetCurShields(side)\n"
    "\t\tif left > much: shields.SetCurShields(side, left - much)\n"
    "\t\telse: shields.SetCurShields(side, 0)\n"
    "def TorpedoShieldHit(it, event):\n"
    "\tship = App.ShipClass_Cast(it)\n"
    "\tseq = App.TGSequence_Create()\n"
    "\tseq.AddAction(App.TGSoundAction_Create('bang', 0, ship.GetContainingSet().GetName()))\n"
    "\tseq.Play()\n"
    "\td = event.GetDamage()\n"
    "\tif d == 15.0: drain(ship, 300.0)\n"
    "\telif d == 30.0: shields = ship.GetShields(); shields.SetCurShields(0, 1e30 * 1e30 - 1e30 * 1e30)\n"
    "\telif d == 25.0:\n"
    "\t\tdrain(ship, 100.0)\n"
    "\t\tship.GetHull().SetCondition(0)\n"
    "\telif d == 40.0:\n"
    "\t\tkept.append(ship)\n"
    "\t\tkept[0].GetShields().SetCurShields(1, 5000)\n"
    "\telif d == 50.0:\n"
    "\t\tif ship.GetRadius() == 2.0:\n"               /* as none of the trial's ships */
    "\t\t\twhile 1: pass\n"
    "\telif d == 60.0:\n"
    "\t\tif ship.GetRadius() == 2.0:\n"
    "\t\t\tfor i in range(3000): pass\n"
    "\t\tship.GetShields().SetCurShields(2, 7)\n"
    "\telif d == 65.0:\n"                              /* starts, and never comes to its end */
    "\t\tdrain(ship, 100.0)\n"
    "\t\tif ship.GetRadius() == 2.0:\n"
    "\t\t\twhile 1: pass\n"
    "\telif d == 70.0:\n"                              /* these act on some hits only */
    "\t\tif App.g_kSystemWrapper.GetRandomNumber(1000) == 999: ship.GetShields().SetCurShields(2, 7)\n"
    "\telif d == 80.0:\n"
    "\t\tif event.GetRadius() < 0.1: ship.GetHull()\n"
    "\telif d == 90.0:\n"
    "\t\tif ship.GetShields().GetCurShields(4) == 0: ship.GetHull()\n"
    "\telif d == 95.0:\n"
    "\t\tif ship.GetShipProperty().GetSpecies() == 105: ship.GetHull()\n"
    "def TorpedoHullHit(it, event):\n"
    "\tif event.GetDamage() == 15.0: drain(App.ShipClass_Cast(it), 200.0)\n";
static const char *g_text;

static char *read_text(void *ctx, const char *path, size_t *len, u32 *when)
{
    (void)ctx;
    if (strcmp(path, "Effects.py")) return NULL;
    char *text = malloc(strlen(g_text) + 1);
    if (!text) return NULL;
    strcpy(text, g_text);
    *len = strlen(g_text);
    *when = 1;
    return text;
}

static bc_ship_class_t g_class;
enum { SHOTS = 12 };
static bc_projectile_def_t g_shots[SHOTS];

static bool begin(const char *text)
{
    static const f32 DAMAGE[SHOTS] = { 15, 25, 30, 40, 50, 60, 500, 70, 80, 90, 95, 65 };
    static char why[600];
    memset(&g_class, 0, sizeof(g_class));
    memset(g_shots, 0, sizeof(g_shots));
    g_class.radius = 2.0f;
    g_class.hull_hp = 4000.0f;
    for (int i = 0; i < 6; i++) g_class.shield_hp[i] = 1000.0f;
    for (int i = 0; i < SHOTS; i++) {
        g_shots[i].damage = DAMAGE[i];
        snprintf(g_shots[i].script, sizeof(g_shots[i].script), "Pebble%d", i);
    }
    g_registry.ships = &g_class;
    g_registry.ship_count = 1;
    g_registry.projectiles = g_shots;
    g_registry.projectile_count = SHOTS;
    for (int s = 1; s < 4; s++) {
        bc_peer_t *p = &g_peers.peers[s];
        memset(&p->ship, 0, sizeof(p->ship));
        p->class_index = 0;
        p->has_ship = p->ship.alive = true;
        p->ship.object_id = 1000 * s;
        p->ship.hull_hp = 4000.0f;
        p->ship.shields_seen = true;
        for (int i = 0; i < 6; i++) p->ship.shield_hp[i] = 1000.0f;
    }
    g_game_time = 1.0f;
    g_text = text;
    const py_host host = { .read = read_text };
    bool ok = bc_script_game_start(&host, why, sizeof(why));
    if (!ok) printf("[%s] ", why);
    return ok;
}
static void end(void)
{
    bc_script_game_stop();
    g_registry.ships = NULL;
    g_registry.projectiles = NULL;
    g_registry.ship_count = g_registry.projectile_count = 0;
    for (int s = 1; s < 4; s++) g_peers.peers[s].has_ship = false;
}
/* All sides of the ship in this seat, as one number each */
static bool sides(int slot, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f)
{
    const f32 want[6] = { a, b, c, d, e, f }, *have = g_peers.peers[slot].ship.shield_hp;
    if (!memcmp(want, have, sizeof(want))) return true;
    printf("[%g %g %g %g %g %g] ", (double)have[0], (double)have[1], (double)have[2], (double)have[3],
           (double)have[4], (double)have[5]);
    return false;
}

TEST(a_weapon_that_drains_all_sides_does)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 15.0f, 0.1f, false);
    ASSERT(sides(1, 700, 700, 700, 700, 700, 700) && sides(2, 1000, 1000, 1000, 1000, 1000, 1000));
    ASSERT(g_peers.peers[1].ship.shield_drained[3] == 300.0f);
    bc_scripts_torpedo_hit(1, 15.0f, 0.1f, true);
    ASSERT(sides(1, 500, 500, 500, 500, 500, 500));
    for (int i = 0; i < 3; i++) bc_scripts_torpedo_hit(1, 15.0f, 0.1f, false);
    ASSERT(sides(1, 0, 0, 0, 0, 0, 0) && g_peers.peers[1].ship.hull_hp == 4000.0f);
    end();
}

/* The hit itself, through the server's own way of doing one: the damage, then the script. */
TEST(a_torpedo_that_hits_does_its_damage_and_calls_the_script)
{
    for (int with = 0; with < 2; with++) {
        ASSERT(begin(HEAD));
        if (!with) bc_script_game_stop();       /* a server without --scripts */
        bc_torpedo_t t = { .active = true, .shooter_slot = 2, .target_id = 1000, .damage = 15.0f };
        bc_torpedo_hit(&t, 1000, (bc_vec3_t){ 0.0f, 2.0f, 0.0f }, NULL);
        const f32 *s = g_peers.peers[1].ship.shield_hp;
        const f32 off = with ? 300.0f : 0.0f;
        int hit = 0;
        for (int i = 0; i < 6; i++) {
            if (s[i] == 1000.0f - off - 15.0f) hit++;
            else ASSERT(s[i] == 1000.0f - off);
        }
        ASSERT_EQ_INT(hit, 1);
        end();
    }
}

TEST(a_plain_projectile_calls_nothing)
{
    ASSERT(begin(HEAD));
    ASSERT(g_run.kinds == 8);                   /* 15 twice, 30, 40, 50, 60, 65, 70 */
    const u32 before = g_run.tick_steps;
    bc_scripts_torpedo_hit(1, 500.0f, 0.1f, false);
    bc_scripts_torpedo_hit(1, 14.0f, 0.1f, false);
    ASSERT(g_run.tick_steps == before && sides(1, 1000, 1000, 1000, 1000, 1000, 1000));
    end();
}

static bool is_called(f32 damage)
{
    for (int i = 0; i < g_run.kinds; i++) if (g_run.kind[i].damage == damage) return true;
    return false;
}
static bool is_off(f32 damage)
{
    for (int i = 0; i < g_run.kinds; i++) if (g_run.kind[i].damage == damage) return g_run.kind[i].off;
    return false;
}
/* A script that lets most hits be is found out all the same: by the dice, by the blast, by
 * shields that are down, by what kind of ship it is. */
TEST(one_that_acts_on_some_hits_only_is_noticed_at_the_start)
{
    ASSERT(begin(HEAD));
    ASSERT(is_called(70.0f));
    ASSERT(!is_called(80.0f) && !is_called(90.0f) && !is_called(95.0f));
    end();
}

/* The drain before it is not done either: found out as the server starts. */
TEST(a_script_that_wants_what_there_is_not_leaves_the_hit_plain)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 25.0f, 0.1f, false);
    ASSERT(sides(1, 1000, 1000, 1000, 1000, 1000, 1000));
    end();
}

TEST(a_side_holds_from_nothing_to_all_it_can)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 30.0f, 0.1f, false);      /* not a number at all */
    ASSERT(sides(1, 0, 1000, 1000, 1000, 1000, 1000));
    end();
}

TEST(a_ship_kept_from_an_earlier_hit_is_out_of_reach)
{
    ASSERT(begin(HEAD));
    for (int i = 0; i < 6; i++) g_peers.peers[2].ship.shield_hp[i] = 10.0f;
    bc_scripts_torpedo_hit(1, 40.0f, 0.1f, false);      /* it keeps the trial's: fails */
    bc_scripts_torpedo_hit(2, 40.0f, 0.1f, false);
    ASSERT(sides(1, 1000, 1000, 1000, 1000, 1000, 1000) && sides(2, 10, 10, 10, 10, 10, 10));
    ASSERT(g_run.vm && !strncmp(py_error(g_run.vm), "RuntimeError: that is not the ship", 34));
    end();
}

TEST(one_that_never_ends_is_ended_once)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 50.0f, 0.1f, false);
    ASSERT(g_run.tick_steps >= CALL_STEPS && g_run.tick_steps < CALL_STEPS + 1000);
    const u32 after = g_run.tick_steps;
    bc_scripts_torpedo_hit(1, 50.0f, 0.1f, false);      /* not called again */
    ASSERT(g_run.tick_steps == after && is_off(50.0f));
    bc_scripts_torpedo_hit(1, 15.0f, 0.1f, false);      /* the others are */
    ASSERT(sides(1, 700, 700, 700, 700, 700, 700));
    end();
}

TEST(a_tick_has_only_so_much_time_for_scripts)
{
    ASSERT(begin(HEAD));
    int calls = 0;
    for (; calls < 100; calls++) {
        g_peers.peers[1].ship.shield_hp[2] = 1000.0f;
        bc_scripts_torpedo_hit(1, 60.0f, 0.1f, false);
        if (g_run.tick_said) break;
        ASSERT(g_peers.peers[1].ship.shield_hp[2] == 7.0f);
    }
    ASSERT(calls > 2 && calls < 100 && g_run.tick_steps <= TICK_STEPS);
    for (int i = 0; i < 3; i++) bc_scripts_torpedo_hit(3, 60.0f, 0.1f, false);
    ASSERT(g_run.tick_steps <= TICK_STEPS && !is_off(60.0f));   /* the tick is full, it is not at fault */
    ASSERT(sides(3, 1000, 1000, 1000, 1000, 1000, 1000));
    g_game_time += 0.033f;                              /* and the next tick again */
    bc_scripts_torpedo_hit(3, 60.0f, 0.1f, false);
    ASSERT(g_peers.peers[3].ship.shield_hp[2] == 7.0f);
    end();
}

/* Half of what a script was to do is worse than nothing of it. */
TEST(one_that_is_stopped_halfway_leaves_nothing)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 65.0f, 0.1f, false);      /* by its own limit */
    ASSERT(is_off(65.0f) && sides(1, 1000, 1000, 1000, 1000, 1000, 1000));
    ASSERT(g_peers.peers[1].ship.shield_drained[3] == 0.0f);
    end();
    ASSERT(begin(HEAD));
    g_run.tick = g_game_time;                           /* by the tick's, in the middle of it */
    g_run.tick_steps = TICK_STEPS - 5000;
    bc_scripts_torpedo_hit(1, 65.0f, 0.1f, false);
    ASSERT(g_run.tick_said && !is_off(65.0f) && sides(1, 1000, 1000, 1000, 1000, 1000, 1000));
    end();
    ASSERT(begin("import App\n"                          /* its own mistake: as in the game */
                 "def TorpedoShieldHit(it, event):\n"
                 "\tship = App.ShipClass_Cast(it)\n"
                 "\tship.GetShields().SetCurShields(2, 7)\n"
                 "\tif ship.GetRadius() == 2.0: [][1]\n"
                 "def TorpedoHullHit(it, event): return\n"));
    bc_scripts_torpedo_hit(1, 15.0f, 0.1f, false);
    ASSERT(!is_off(15.0f) && sides(1, 1000, 1000, 7, 1000, 1000, 1000));
    end();
}

/* Twenty at once: of the usual kind all do their work, of the worst the first is ended and
 * the others are plain hits, and in no tick do the scripts get more than their share. */
TEST(twenty_hits_in_one_tick)
{
    ASSERT(begin(HEAD));
    for (int i = 0; i < 20; i++) {
        for (int k = 0; k < 6; k++) g_peers.peers[1].ship.shield_hp[k] = 1000.0f;
        bc_scripts_torpedo_hit(1, 15.0f, 0.1f, false);
        ASSERT(sides(1, 700, 700, 700, 700, 700, 700));
    }
    ASSERT(!g_run.tick_said && g_run.tick_steps < TICK_STEPS);
    end();
    ASSERT(begin(HEAD));
    for (int i = 0; i < 20; i++) bc_scripts_torpedo_hit(1 + i % 3, i % 2 ? 50.0f : 65.0f, 0.1f, false);
    ASSERT(g_run.tick_steps <= TICK_STEPS);
    for (int s = 1; s < 4; s++) ASSERT(sides(s, 1000, 1000, 1000, 1000, 1000, 1000));
    g_game_time += 0.033f;
    bc_scripts_torpedo_hit(1, 15.0f, 0.1f, false);      /* the good one works in the next */
    ASSERT(sides(1, 700, 700, 700, 700, 700, 700));
    end();
}

TEST(scripts_that_do_not_load_or_have_no_hits)
{
    ASSERT(!begin("import App\nx = App.Nothing\n"));
    ASSERT(!g_run.vm);
    end();
    ASSERT(begin("def Other(a, b): return\n"));
    bc_scripts_torpedo_hit(1, 15.0f, 0.1f, false);
    ASSERT(g_run.kinds == 0 && sides(1, 1000, 1000, 1000, 1000, 1000, 1000));
    end();
}

TEST_MAIN_BEGIN()
    RUN(a_weapon_that_drains_all_sides_does);
    RUN(a_torpedo_that_hits_does_its_damage_and_calls_the_script);
    RUN(a_plain_projectile_calls_nothing);
    RUN(a_script_that_wants_what_there_is_not_leaves_the_hit_plain);
    RUN(one_that_acts_on_some_hits_only_is_noticed_at_the_start);
    RUN(a_side_holds_from_nothing_to_all_it_can);
    RUN(a_ship_kept_from_an_earlier_hit_is_out_of_reach);
    RUN(one_that_never_ends_is_ended_once);
    RUN(a_tick_has_only_so_much_time_for_scripts);
    RUN(one_that_is_stopped_halfway_leaves_nothing);
    RUN(twenty_hits_in_one_tick);
    RUN(scripts_that_do_not_load_or_have_no_hits);
TEST_MAIN_END()
