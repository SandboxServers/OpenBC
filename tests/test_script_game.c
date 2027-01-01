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
    "import Later\n"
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
    "\t\tship.GetWarpCore().Eject()\n"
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
    "\t\tif event.GetRadius() < 0.1: ship.GetWarpCore()\n"
    "\telif d == 90.0:\n"
    "\t\tif ship.GetShields().GetCurShields(4) == 0: ship.GetWarpCore()\n"
    "\telif d == 95.0:\n"
    "\t\tif ship.GetShipProperty().GetSpecies() == 105: ship.GetWarpCore()\n"
    "\telif d == 96.0:\n"                              /* has no place for one kind of ship */
    "\t\tship.GetHull().SetCondition({105: 900}[ship.GetShipProperty().GetSpecies()])\n"
    "\telif d == 97.0:\n"                              /* nor for any */
    "\t\tship.GetHull().SetCondition({1: 900}[ship.GetShipProperty().GetSpecies()])\n"
    "\telif d == 98.0:\n"                              /* asks what the mission's head has chosen */
    "\t\tif Later.side[105] == 'ours': ship.GetHull().SetCondition(800)\n"
    "\telif d == 17.0:\n"                              /* half the reactor, not on a station */
    "\t\tkind = ship.GetShipProperty()\n"
    "\t\tif kind.IsStationary() != 1 and 100 <= kind.GetSpecies() <= 199:\n"
    "\t\t\tcore = ship.GetPowerSubsystem()\n"
    "\t\t\tif core.GetCondition() > core.GetMaxCondition() * 0.5:\n"
    "\t\t\t\tcore.SetCondition(core.GetMaxCondition() * 0.5)\n"
    "\telif d == 18.0:\n"                              /* 900 of the hull */
    "\t\thull = ship.GetHull()\n"
    "\t\tif hull.GetCondition() > 900: hull.SetCondition(hull.GetCondition() - 900)\n"
    "\t\telse: hull.SetCondition(0)\n"
    "\telif d == 19.0:\n"                              /* begins, and never comes to its end */
    "\t\tship.GetHull().SetCondition(5)\n"
    "\t\tship.GetPowerSubsystem().SetConditionPercentage(0.1)\n"
    "\t\tif ship.GetRadius() == 2.0:\n"
    "\t\t\twhile 1: pass\n"
    "\telif d == 21.0:\n"                              /* no number, and more than there can be */
    "\t\tship.GetPowerSubsystem().SetCondition(1e30 * 1e30 - 1e30 * 1e30)\n"
    "\t\tship.GetHull().SetConditionPercentage(3)\n"
    "\telif d == 23.0:\n"                              /* does its work, then a long show */
    "\t\tdrain(ship, 100.0)\n"
    "\t\tship.GetHull().SetCondition(9)\n"
    "\t\tfor i in range(9999): App.TGSequence_Create().Play(ship.GetRadius(), i, i, i, i)\n"
    "\telif d == 24.0:\n"                              /* the show first */
    "\t\tfor i in range(9999): App.TGSequence_Create().Play(ship.GetRadius(), i, i, i, i)\n"
    "\t\tdrain(ship, 100.0)\n"
    "\telif d == 22.0:\n"                              /* a system this ship has not */
    "\t\tif ship.GetImpulseEngineSubsystem() == None: ship.GetHull().SetCondition(77)\n"
    "\telif d == 26.0: Later.half_for_a_while(ship)\n"
    "\telif d == 27.0: Later.weapons_off(ship)\n"
    "\telif d == 28.0: Later.engines_off(ship)\n"
    "\telif d == 29.0:\n"                              /* what it puts off never ends, on one ship */
    "\t\tLater.put_off(ship, 1.0, 'Later.for_ever')\n"
    "\telif d == 31.0: Later.put_off(ship, 1.0, 'Later.wants_more')\n"
    "\telif d == 32.0: Later.again_and_again(ship)\n"
    "def TorpedoHullHit(it, event):\n"
    "\tif event.GetDamage() == 15.0: drain(App.ShipClass_Cast(it), 200.0)\n";
/* A module of its own, as the mod has them: effects that end after a while */
static const char LATER[] =
    "import App\n"
    "kind = 0\n"
    "side = None\n"
    "def put_off(ship, seconds, name, every = 0.0):\n"
    "\tglobal kind\n"
    "\tkind = App.UtopiaModule_GetNextEventType()\n"
    "\tship.AddPythonFuncHandlerForInstance(kind, name)\n"
    "\tevent = App.TGIntEvent_Create()\n"
    "\tevent.SetEventType(kind)\n"
    "\tevent.SetDestination(ship)\n"
    "\ttimer = App.TGTimer_Create()\n"
    "\ttimer.SetEvent(event)\n"
    "\ttimer.SetTimerStart(App.g_kUtopiaModule.GetGameTime() + seconds)\n"
    "\tif every > 0: timer.SetDelay(every); timer.SetDuration(-1.0)\n"
    "\tApp.g_kTimerManager.AddTimer(timer)\n"
    "last = None\n"                                  /* the mod remembers one ship only */
    "had = 0\n"
    "def half_for_a_while(ship):\n"
    "\tglobal last, had\n"
    "\tlast = ship\n"
    "\tcore = ship.GetPowerSubsystem()\n"
    "\thad = core.GetCondition()\n"
    "\tcore.SetCondition(core.GetMaxCondition() * 0.5)\n"
    "\tput_off(ship, 25.0, __name__ + '.give_back')\n"
    "def give_back(it = None, event = None):\n"
    "\tlast.GetPowerSubsystem().SetCondition(had)\n"
    "\tlast.RemoveHandlerForInstance(kind, __name__ + '.give_back')\n"
    "def weapons_off(ship):\n"
    "\tfor part in ship.GetPhaserSystem(), ship.GetTorpedoSystem(), ship.GetPulseWeaponSystem():\n"
    "\t\tif part != None: part.SetConditionPercentage(0.1)\n"
    "def engines_off(ship):\n"
    "\tall = ship.GetImpulseEngineSubsystem()\n"
    "\tif all == None: return\n"
    "\tfor i in range(all.GetNumChildSubsystems()):\n"
    "\t\tone = all.GetChildSubsystem(i)\n"
    "\t\tone.SetCondition(one.GetCondition() * 0.5)\n"
    "\tif all.GetChildSubsystem(99) != None: ship.GetHull().SetCondition(1)\n"
    "def for_ever(it, event):\n"
    "\tit.GetPowerSubsystem().SetCondition(5)\n"
    "\tif it.GetRadius() == 2.0:\n"
    "\t\twhile 1: pass\n"
    "def wants_more(it, event): it.GetWarpCore()\n"
    "def again_and_again(ship): put_off(ship, 1.0, 'Later.a_bit', 1.0)\n"
    "def a_bit(it, event):\n"
    "\thull = it.GetHull()\n"
    "\thull.SetCondition(hull.GetCondition() - 10)\n";
/* The mission's script: its head chooses the mod's ships, then wants what is not there */
static const char MISSION[] =
    "import App\n"
    "import loadspacehelper\n"
    "import MissionLib\n"
    "import Tactical.Interface.ShieldPercentages\n"
    "import Later\n"
    "Later.side = {105: 'ours'}\n"
    "MORE = MissionLib.TRUE\n"
    "Later.side = None\n";
static const char *g_text;

static char *read_text(void *ctx, const char *path, size_t *len, u32 *when)
{
    (void)ctx;
    const char *from = !strcmp(path, "Effects.py") ? g_text : !strcmp(path, "Later.py") ? LATER :
                       !strcmp(path, "Multiplayer/Episode/Mission1/Mission1.py") ? MISSION :
                       !strcmp(path, "Multiplayer/__init__.py") || !strcmp(path, "Multiplayer/Episode/__init__.py") ||
                       !strcmp(path, "Multiplayer/Episode/Mission1/__init__.py") ? "" : NULL;
    if (!from) return NULL;
    char *text = malloc(strlen(from) + 1);
    if (!text) return NULL;
    strcpy(text, from);
    *len = strlen(from);
    *when = 1;
    return text;
}

static bc_ship_class_t g_class;
static bc_ship_class_t g_kinds[3];              /* ours, a station and one of another people */
enum { SHOTS = 29 };
static bc_projectile_def_t g_shots[SHOTS];

static bool begin(const char *text)
{
    static const f32 DAMAGE[SHOTS] = { 15, 25, 30, 40, 50, 60, 500, 70, 80, 90, 95, 65,
                                      17, 18, 19, 21, 22, 23, 24, 26, 27, 28, 29, 31, 32, 33, 96, 97, 98 };
    static char why[600];
    memset(&g_class, 0, sizeof(g_class));
    memset(g_shots, 0, sizeof(g_shots));
    g_class.radius = 2.0f;
    g_class.hull_hp = 4000.0f;
    for (int i = 0; i < 6; i++) g_class.shield_hp[i] = 1000.0f;
    g_class.species_known = true;
    g_class.species = 105;
    g_class.subsystem_count = 2;
    strcpy(g_class.subsystems[0].type, "hull");
    strcpy(g_class.subsystems[0].name, "Hull");
    strcpy(g_class.subsystems[1].type, "power");
    g_class.subsystems[0].max_condition = 4000.0f;
    g_class.subsystems[1].max_condition = 600.0f;
    for (int i = 0; i < 3; i++) g_kinds[i] = g_class;
    g_kinds[1].stationary = true;
    g_kinds[2].species = 300;
    for (int i = 0; i < SHOTS; i++) {
        g_shots[i].damage = DAMAGE[i];
        snprintf(g_shots[i].script, sizeof(g_shots[i].script), "Pebble%d", i);
    }
    g_registry.ships = g_kinds;
    g_registry.ship_count = 3;
    g_registry.projectiles = g_shots;
    g_registry.projectile_count = SHOTS;
    for (int s = 1; s < 4; s++) {
        bc_peer_t *p = &g_peers.peers[s];
        memset(&p->ship, 0, sizeof(p->ship));
        p->class_index = 0;
        p->has_ship = p->ship.alive = true;
        p->ship.object_id = 1000 * s;
        p->ship.hull_hp = p->ship.subsystem_hp[0] = 4000.0f;
        p->ship.subsystem_hp[1] = 600.0f;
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
    ASSERT(g_run.kinds == 21);                  /* 15 twice, and not one a plain hit has */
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

static bool health(int slot, f32 hull, f32 core)
{
    const bc_ship_state_t *s = &g_peers.peers[slot].ship;
    if (s->hull_hp == hull && s->subsystem_hp[0] == hull && s->subsystem_hp[1] == core) return true;
    printf("[%g %g %g] ", (double)s->hull_hp, (double)s->subsystem_hp[0], (double)s->subsystem_hp[1]);
    return false;
}

/* By what kind of ship it is: ours loses half its reactor, a station and another's do not. */
TEST(a_weapon_halves_the_reactor_of_some_ships)
{
    ASSERT(begin(HEAD));
    g_peers.peers[2].class_index = 1;
    g_peers.peers[3].class_index = 2;
    for (int s = 1; s < 4; s++) bc_scripts_torpedo_hit(s, 17.0f, 0.1f, false);
    ASSERT(health(1, 4000, 300) && health(2, 4000, 600) && health(3, 4000, 600));
    bc_ship_state_t *ship = &g_peers.peers[1].ship;
    ASSERT(ship->repair_count == 1 && ship->repair_queue[0] == 1);  /* and it is to be repaired */
    ship->subsystem_hp[1] = 200.0f;
    bc_scripts_torpedo_hit(1, 17.0f, 0.1f, false);
    ASSERT(health(1, 4000, 200) && ship->repair_count == 1);
    end();
}

/* Nothing left of the hull, and it still flies: as in the game, the next hit ends it, and
 * whoever that was has the kill. */
TEST(a_script_takes_the_hull_and_the_next_hit_the_ship)
{
    ASSERT(begin(HEAD));
    bc_ship_state_t *ship = &g_peers.peers[1].ship;
    bc_scripts_torpedo_hit(1, 18.0f, 0.1f, false);
    ASSERT(health(1, 3100, 600) && ship->repair_count == 1 && ship->repair_queue[0] == 0);
    for (int i = 0; i < 4; i++) bc_scripts_torpedo_hit(1, 18.0f, 0.1f, false);
    ASSERT(health(1, 0, 600) && ship->alive);
    for (int i = 0; i < 6; i++) ship->shield_hp[i] = 0.0f;
    bc_torpedo_t t = { .active = true, .shooter_slot = 2, .target_id = 1000, .damage = 1.0f };
    bc_torpedo_hit(&t, 1000, (bc_vec3_t){ 0.0f, 2.0f, 0.0f }, NULL);
    ASSERT(!ship->alive);
    end();
}

TEST(health_is_from_nothing_to_all_there_can_be)
{
    ASSERT(begin(HEAD));
    g_peers.peers[1].ship.hull_hp = g_peers.peers[1].ship.subsystem_hp[0] = 100.0f;
    bc_scripts_torpedo_hit(1, 21.0f, 0.1f, false);
    ASSERT(health(1, 4000, 0));
    bc_scripts_torpedo_hit(1, 22.0f, 0.1f, false);
    ASSERT(health(1, 77, 0));
    end();
}

/* What it does to the ship is done, and the server does not wait for the rest of the show.
 * One that does it after the show would be cut off before, so it is not called at all. */
TEST(a_long_show_after_the_work_is_cut_short)
{
    ASSERT(begin(HEAD));
    ASSERT(is_called(23.0f) && !is_called(24.0f));
    for (int i = 1; i < 4; i++) {
        bc_scripts_torpedo_hit(1, 23.0f, 0.1f, false);
        ASSERT(health(1, 9, 600) && g_peers.peers[1].ship.shield_hp[5] == 1000.0f - 100.0f * (f32)i);
        ASSERT(!is_off(23.0f) && g_run.tick_steps < 5000u * (u32)i);
    }
    end();
}

/* However many long scripts a mod has, the server starts: the first weapon that is one too
 * many does plain damage, and so do all after it. */
TEST(the_trial_of_all_together_has_an_end)
{
    ASSERT(begin(HEAD));
    const u64 whole = g_run.tried, most = g_most_tried;
    ASSERT(whole > 1000000u && whole < most / 2 && is_called(15.0f) && is_called(23.0f));
    end();
    g_most_tried = 1000000u;                            /* 15 is before the long one, 95 after it */
    const bool ok = begin(HEAD);
    g_most_tried = most;
    ASSERT(ok && g_run.tried < 1000000u + TRIAL_STEPS);
    ASSERT(is_called(15.0f) && !is_called(23.0f) && !is_called(95.0f));
    bc_scripts_torpedo_hit(1, 23.0f, 0.1f, false);
    ASSERT(g_run.tick_steps == 0 && sides(1, 1000, 1000, 1000, 1000, 1000, 1000));
    end();
}

TEST(health_is_given_back_when_a_script_is_stopped)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 19.0f, 0.1f, false);
    ASSERT(is_off(19.0f) && health(1, 4000, 600) && g_peers.peers[1].ship.repair_count == 0);
    end();
}

/* Data made before the tool wrote down what a ship is: such a weapon does plain damage. */
TEST(data_that_does_not_say_what_a_ship_is)
{
    ASSERT(begin(HEAD) && is_called(17.0f) && !g_run.never_said);
    bc_script_game_stop();
    for (int i = 0; i < 3; i++) g_kinds[i].species_known = false;
    const py_host host = { .read = read_text };
    char why[300];
    ASSERT(bc_script_game_start(&host, why, sizeof(why)));
    ASSERT(!is_called(17.0f) && is_called(18.0f) && g_run.never_said);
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

/* --- what a hit puts off --- */

static void at(f32 when)
{
    g_game_time = when;
    bc_scripts_tick();
}

TEST(a_weapon_takes_half_the_reactor_for_a_while)
{
    ASSERT(begin(HEAD) && is_called(26.0f));
    g_peers.peers[1].ship.subsystem_hp[1] = 500.0f;
    bc_scripts_torpedo_hit(1, 26.0f, 0.1f, false);
    ASSERT(health(1, 4000, 300));
    at(25.9f);
    ASSERT(health(1, 4000, 300) && health(2, 4000, 600));
    at(26.0f);
    ASSERT(health(1, 4000, 500));
    ASSERT(!bc_script_later_any());                 /* and it has taken itself away */
    g_peers.peers[1].ship.subsystem_hp[1] = 100.0f;
    at(60.0f);
    ASSERT(health(1, 4000, 100));
    end();
}

/* As such a script goes wrong in the game too: it remembers the last ship only, and that one
 * gets both. */
TEST(the_first_of_two_ships_hit_does_not_get_it_back)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 26.0f, 0.1f, false);
    g_game_time = 5.0f;
    bc_scripts_torpedo_hit(2, 26.0f, 0.1f, false);
    ASSERT(health(1, 4000, 300) && health(2, 4000, 300));
    at(26.5f);
    ASSERT(health(1, 4000, 300) && health(2, 4000, 600));
    at(31.0f);
    ASSERT(health(1, 4000, 300) && health(2, 4000, 600));
    end();
}

TEST(a_ship_that_is_gone_gets_nothing)
{
    ASSERT(begin(HEAD));
    bc_scripts_torpedo_hit(1, 26.0f, 0.1f, false);
    g_peers.peers[1].ship.object_id = 1001;         /* the same player's next one */
    at(30.0f);
    ASSERT(health(1, 4000, 300) && !bc_script_later_any());
    end();
}

TEST(what_is_put_off_has_its_limits_too)
{
    ASSERT(begin(HEAD) && is_called(29.0f) && !is_called(31.0f) && is_called(32.0f));
    bc_scripts_torpedo_hit(1, 29.0f, 0.1f, false);
    at(2.0f);
    ASSERT(health(1, 4000, 600) && g_run.later_said);
    /* One that goes on, and more hits than there is room for: never more than one a tick each */
    for (int i = 0; i < 300; i++) bc_scripts_torpedo_hit(2, 32.0f, 0.1f, false);
    ASSERT(bc_script_later_any());
    g_peers.peers[2].ship.object_id = 2001;
    at(3.0f);
    ASSERT(health(2, 4000, 600));
    bc_scripts_torpedo_hit(3, 32.0f, 0.1f, false);
    at(4.0f);
    at(4.5f);
    ASSERT(health(3, 3990, 600));
    at(5.0f);
    ASSERT(health(3, 3980, 600));
    end();
}

/* A mod's own list may have no place for one of its ships: that ship takes a plain hit, and the
 * others what the script does. One that fails whatever the ship is not taken up. */
TEST(a_kind_of_ship_the_mod_forgot_takes_a_plain_hit)
{
    ASSERT(begin(HEAD) && is_called(96.0f) && !is_called(97.0f));
    bc_scripts_torpedo_hit(1, 96.0f, 0.1f, false);
    ASSERT(health(1, 900, 600));
    g_peers.peers[2].class_index = 2;
    bc_scripts_torpedo_hit(2, 96.0f, 0.1f, false);
    ASSERT(health(2, 4000, 600));
    end();
}

/* The mission's script is loaded before anybody fires, as far as it goes */
TEST(what_the_mission_chose_is_there_for_the_hits)
{
    ASSERT(begin(HEAD) && is_called(98.0f));
    bc_scripts_torpedo_hit(1, 98.0f, 0.1f, false);
    ASSERT(health(1, 800, 600));
    end();
}

/* A ship with two banks, a tube and two engines, and no cannon */
TEST(a_weapon_reaches_weapons_and_single_engines)
{
    ASSERT(begin(HEAD) && is_called(27.0f) && is_called(28.0f));
    bc_ship_class_t *cls = &g_kinds[0];
    static const char *const TYPE[] = { "hull", "power", "phaser", "phaser", "torpedo_tube", "impulse_engine" };
    cls->subsystem_count = 6;
    for (int i = 2; i < 6; i++) {
        strcpy(cls->subsystems[i].type, TYPE[i]);
        cls->subsystems[i].max_condition = 100.0f;
    }
    cls->engine_count = 2;
    for (int i = 0; i < 2; i++) {
        cls->engine_slot[i] = 8 + i;
        cls->engines[i].max_condition = 50.0f;
    }
    bc_ss_entry_t *e = cls->ser_list.entries;
    memset(e, 0, 3 * sizeof(*e));
    cls->ser_list.count = 3;
    e[0] = (bc_ss_entry_t){ .hp_index = 6, .max_condition = 800.0f, .child_count = 2, .child_hp_index = { 2, 3 } };
    e[1] = (bc_ss_entry_t){ .hp_index = 7, .max_condition = 400.0f, .child_count = 1, .child_hp_index = { 4 } };
    e[2] = (bc_ss_entry_t){ .hp_index = 5, .max_condition = 100.0f, .child_count = 2, .child_hp_index = { 8, 9 } };
    f32 *hp = g_peers.peers[1].ship.subsystem_hp;
    hp[2] = hp[3] = hp[4] = hp[5] = 100.0f;
    hp[6] = 800.0f;
    hp[7] = 400.0f;
    hp[8] = 50.0f;
    hp[9] = 30.0f;
    bc_scripts_torpedo_hit(1, 27.0f, 0.1f, false);
    ASSERT(hp[6] == 80.0f && hp[7] == 40.0f && hp[2] == 100.0f && hp[4] == 100.0f);
    bc_scripts_torpedo_hit(1, 28.0f, 0.1f, false);
    ASSERT(hp[5] == 100.0f && hp[8] == 25.0f && hp[9] == 15.0f && hp[0] == 4000.0f);
    end();
}

TEST_MAIN_BEGIN()
    RUN(a_weapon_takes_half_the_reactor_for_a_while);
    RUN(the_first_of_two_ships_hit_does_not_get_it_back);
    RUN(a_ship_that_is_gone_gets_nothing);
    RUN(what_is_put_off_has_its_limits_too);
    RUN(a_weapon_reaches_weapons_and_single_engines);
    RUN(what_the_mission_chose_is_there_for_the_hits);
    RUN(a_weapon_that_drains_all_sides_does);
    RUN(a_torpedo_that_hits_does_its_damage_and_calls_the_script);
    RUN(a_plain_projectile_calls_nothing);
    RUN(a_kind_of_ship_the_mod_forgot_takes_a_plain_hit);
    RUN(a_script_that_wants_what_there_is_not_leaves_the_hit_plain);
    RUN(one_that_acts_on_some_hits_only_is_noticed_at_the_start);
    RUN(a_side_holds_from_nothing_to_all_it_can);
    RUN(a_ship_kept_from_an_earlier_hit_is_out_of_reach);
    RUN(one_that_never_ends_is_ended_once);
    RUN(a_tick_has_only_so_much_time_for_scripts);
    RUN(one_that_is_stopped_halfway_leaves_nothing);
    RUN(twenty_hits_in_one_tick);
    RUN(a_weapon_halves_the_reactor_of_some_ships);
    RUN(a_script_takes_the_hull_and_the_next_hit_the_ship);
    RUN(health_is_from_nothing_to_all_there_can_be);
    RUN(a_long_show_after_the_work_is_cut_short);
    RUN(the_trial_of_all_together_has_an_end);
    RUN(health_is_given_back_when_a_script_is_stopped);
    RUN(data_that_does_not_say_what_a_ship_is);
    RUN(scripts_that_do_not_load_or_have_no_hits);
TEST_MAIN_END()
