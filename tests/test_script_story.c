/* server_script_story.c by itself: sequences of a made-up mission, and what the players are told.
 * The clock, the sending and the events are this file's. */
#include "test_util.h"

#include "server/server_script_inside.h"
#include "server/script/pyrun.h"
#include "openbc/peer.h"
#include "openbc/world.h"

#include "server/script/pyint.h"
#include "script_compiler.h"

f32 g_game_time;
bc_script_ship_t g_script_ships[BC_SCRIPT_SHIPS];
bc_peer_mgr_t g_peers;
bc_world_t g_world;
static bc_vec3_t g_point;
py_val bc_script_the_set(py_vm *vm) { return py_str(vm, "the map's set"); }
bc_vec3_t *bc_script_point_of(py_val v) { (void)v; return &g_point; }
static int g_ended;

void bc_end_round(int reason, const char *by) { (void)reason; (void)by; g_ended++; }
py_val bc_script_a_ship(py_vm *vm, const bc_script_ship_t *s) { return s ? py_str(vm, s->name) : py_none(); }
static char g_told[2048], g_events[256];

/* one computer ship, in slot 20 under the id 7000 */
bc_script_ship_t *bc_script_ship_by_id(i32 id) { return id == 7000 ? &g_script_ships[0] : NULL; }
bc_script_ship_t *bc_script_ship_of(py_vm *vm, py_val v) { (void)vm; (void)v; return &g_script_ships[0]; }
bc_script_ship_t *bc_script_ship_named(const char *name)
{
    return !strcmp(name, g_script_ships[0].name) ? &g_script_ships[0] : NULL;
}
py_val bc_script_place_is_free(py_vm *vm, const py_val *arg, int n, int place)
{ (void)vm; (void)arg; (void)n; (void)place; return py_int(1); }
void bc_script_ship_left(const bc_script_ship_t *ship) { (void)ship; }
py_val bc_script_for_the_eye(py_vm *vm) { (void)vm; return py_none(); }
py_val bc_script_set_share(py_vm *vm, py_val self, const py_val *arg, int n)
{ (void)vm; (void)self; (void)arg; (void)n; return py_none(); }
void bc_script_mission_news(const char *kind, i32 ship_id) { (void)kind; (void)ship_id; }
bc_ship_state_t *bc_script_ship_state(const bc_script_ship_t *s, const bc_ship_class_t **cls)
{ (void)s; *cls = NULL; return NULL; }
void bc_script_mission_delete(bc_script_ship_t *s) { (void)s; }
py_val bc_script_preload_ship(py_vm *vm, py_val self, const py_val *arg, int n)
{ (void)vm; (void)self; (void)arg; (void)n; return py_none(); }
py_val bc_script_the_mission(py_vm *vm) { (void)vm; return py_none(); }
py_val bc_script_damage_ship(py_vm *vm, py_val self, const py_val *arg, int n)
{ (void)vm; (void)self; (void)arg; (void)n; return py_none(); }
py_val bc_script_space(py_vm *vm) { (void)vm; return py_none(); }
void bc_script_ship_arrived(const bc_script_ship_t *ship) { (void)ship; }
static char g_warped[160];
bool bc_server_warp_ship(int slot, const char *module, int to, bc_vec3_t at, bc_vec3_t fwd,
                         bc_vec3_t up, f32 seconds)
{
    (void)to; (void)fwd; (void)up;
    snprintf(g_warped, sizeof(g_warped), "%d %s %g %g %g", slot, module, (double)at.x,
             (double)seconds, (double)g_game_time);
    g_peers.peers[slot].ship.place = BC_PLACE_WARPING;
    return true;
}

void bc_send_to_all(const u8 *msg, int len, bool reliable)
{
    (void)reliable;
    size_t at = strlen(g_told);
    at += (size_t)snprintf(g_told + at, sizeof(g_told) - at, "%d", msg[1]);
    for (int i = 0, p = 3; i < msg[2] && p < len; i++, p += 1 + msg[p])
        at += (size_t)snprintf(g_told + at, sizeof(g_told) - at, ":%.*s", msg[p], (const char *)msg + p + 1);
    snprintf(g_told + at, sizeof(g_told) - at, ";");
}
/* to one player, as to all, with who it was */
bool bc_queue_reliable(int slot, const u8 *msg, int len)
{
    snprintf(g_told + strlen(g_told), sizeof(g_told) - strlen(g_told), "to%d:", slot);
    bc_send_to_all(msg, len, true);
    return true;
}
void bc_script_event_again(py_vm *vm, py_val event)
{
    (void)vm;
    snprintf(g_events + strlen(g_events), sizeof(g_events) - strlen(g_events), "%s;", py_text(event));
}

static const char *const SOURCE =
    "import App\n"
    "import MissionLib\n"
    "seen = []\n"
    "def note(pAction, what):\n"
    "\tseen.append(what)\n"
    "\treturn 0\n"
    "def later(pAction):\n"
    "\tglobal held\n"
    "\theld = pAction\n"
    "\tseen.append('asked')\n"
    "\treturn 1\n"
    "def done():\n"
    "\theld.Completed()\n"
    "def script(what):\n"
    "\treturn App.TGScriptAction_Create(__name__, 'note', what)\n"
    "def bookkeeping():\n"
    "\tdb = App.g_kLocalizationManager.Load('data/TGL/Made/Up.tgl')\n"
    "\tMissionLib.AddGoal('Goal')\n"
    "\ts = App.TGSequence_Create()\n"
    "\ts.AppendAction(App.TGScriptAction_Create('MissionLib', 'SubtitledLine', db, 'Sub1', 'Set', 'Science'))\n"
    "\ts.Play()\n"
    "\tgone = App.TGSequence_Create()\n"
    "\tgone.AppendAction(script('killed'), 1.0)\n"
    "\tApp.TGActionManager_RegisterAction(gone, 'Stay')\n"
    "\tgone.Play()\n"
    "\tApp.TGActionManager_KillActions('Stay')\n"
    "\tMissionLib.QueueActionToPlay(script('dropped'))\n"
    "\tMissionLib.DeleteQueuedActions()\n"
    "\tMissionLib.QueueActionToPlay(script('kept'))\n"
    "\tApp.CharacterClass_GetObject(None, 'Tactical').SayLine(db, 'Said1', 'Set', 1)\n"
    "\tMissionLib.DeleteAllGoals()\n"
    "def dropped_often():\n"
    "\tfor i in range(100):\n"
    "\t\ts = script('never')\n"
    "\t\ts.AddCompletedEvent('never done')\n"
    "\t\tApp.TGActionManager_RegisterAction(s, 'Gone')\n"
    "\t\ts.Play()\n"
    "\t\tApp.TGActionManager_KillActions('Gone')\n"
    "def long_name():\n"
    "\tApp.TGActionManager_RegisterAction(script('x'), 'a name far longer than is kept')\n"
    "def asks():\n"
    "\ts = App.TGScriptAction_Create(__name__, 'later')\n"
    "\ts.AddCompletedEvent('answered')\n"
    "\ts.Play()\n"
    "def manager():\n"
    "\treturn App.g_kTGActionManager\n"
    "def over():\n"
    "\ts = App.TGSequence_Create()\n"
    "\ts.AppendAction(App.TGScriptAction_Create('MissionLib', 'GameOver'))\n"
    "\ts.AppendAction(script('after the end'))\n"
    "\ts.Play()\n"
    "def play():\n"
    "\tdb = App.g_kLocalizationManager.Load('data/TGL/Made/Up.tgl')\n"
    "\thelm = App.CharacterClass_GetObject(None, 'Helm')\n"
    "\ts = App.TGSequence_Create()\n"
    "\ts.AppendAction(script('first'))\n"
    "\ts.AppendAction(App.CharacterAction_Create(helm, App.CharacterAction.AT_SAY_LINE, 'Line1', 'Captain', 0, db))\n"
    "\ts.AppendAction(App.CharacterAction_Create(helm, App.CharacterAction.AT_LOOK_AT_ME))\n"
    "\ts.AppendAction(script('after the line'))\n"
    "\ts.AppendAction(script('two later'), 2.0)\n"
    "\ts.AppendAction(App.TGScriptAction_Create(__name__, 'later'))\n"
    "\ts.AppendAction(script('when answered'))\n"
    "\ts.AppendAction(App.TGScriptAction_Create('Actions.CameraScriptActions', 'DropAndWatch', 'Set', 'Ship'))\n"
    "\ts.AppendAction(App.TGScriptAction_Create('MissionLib', 'EndCutscene'))\n"
    "\ts.AddCompletedEvent('over')\n"
    "\ts.Play()\n"
    "\tMissionLib.AddGoal('MadeUpGoal')\n"
    "def queued():\n"
    "\tfor word in ('one', 'two'):\n"
    "\t\ts = App.TGSequence_Create()\n"
    "\t\ts.AppendAction(script(word), 1.0)\n"
    "\t\tMissionLib.QueueActionToPlay(s)\n"
    "def who():\n"
    "\tseen.append(str(MissionLib.GetPlayer()))\n"
    "def lacking():\n"
    "\ts = App.TGSequence_Create()\n"
    "\ts.AppendAction(App.TGScriptAction_Create('MissionLib', 'NotBuilt'))\n"
    "\ts.AppendAction(script('gone on'))\n"
    "\ts.Play()\n"
    "def broken():\n"
    "\ts = App.TGSequence_Create()\n"
    "\ts.AppendAction(App.TGScriptAction_Create(__name__, 'not_there'))\n"
    "\ts.AppendAction(script('gone on'))\n"
    "\ts.Play()\n"
    "def places():\n"
    "\there = MissionLib.SetupSpaceSet('Systems.Made.Here')\n"
    "\taway = MissionLib.SetupSpaceSet('Systems.Made.Away')\n"
    "\tseen.append(str(here) + ' ' + away.GetName())\n"
    "\tat = App.Waypoint_Create('Start', 'Here', None)\n"
    "\tat.SetTranslateXYZ(1.5, 2, 3)\n"
    "\tat.SetSpeed(25.0)\n"
    "\tApp.Waypoint_Create('Start', 'Away', None).SetTranslateXYZ(7, 8, 9)\n"
    "def lacking_with_events():\n"
    "\ts = App.TGSequence_Create()\n"
    "\tfirst = App.TGScriptAction_Create('MissionLib', 'NotBuilt')\n"
    "\tfirst.AddCompletedEvent('over')\n"
    "\ts.AddAction(first)\n"
    "\ts.AddAction(script('due with it'))\n"
    "\ts.Play()\n"
    "def too_many_events():\n"
    "\ta = App.TGSequence_Create()\n"
    "\tfor i in range(70):\n"
    "\t\ta.AddCompletedEvent('over')\n"
    "def goals():\n"
    "\tMissionLib.AddGoal('First', 'Second')\n"
    "\tMissionLib.RemoveGoal('First')\n"
    "\ts = App.TGSequence_Create()\n"
    "\ts.AppendAction(App.TGScriptAction_Create('Actions.CameraScriptActions', 'DropAndWatch', 'Set', 'Ship'))\n"
    "\ts.Play()\n"
    "def far_place():\n"
    "\tApp.Waypoint_Create('Far', 'Here', None).SetTranslateXYZ(1e30, 0, 0)\n"
    "def landed(action):\n"
    "\tseen.append('arrived')\n"
    "\treturn 0\n"
    "def flee():\n"
    "\twarp = App.WarpSequence_Create(None, 'Systems.Made.There', 4.0, 'Exit')\n"
    "\twarp.AddActionAfterWarp(App.TGScriptAction_Create(__name__, 'landed'), 0)\n"
    "\twarp.Play()\n"
    "def odd(seconds):\n"
    "\tApp.WarpSequence_Create(None, 'Systems.Made.There', seconds).Play()\n"
    "def odd_ones():\n"
    "\todd(-1.0)\n"
    "def long_ones():\n"
    "\todd(1e30)\n"
    "def many():\n"
    "\tfor i in range(1100):\n"
    "\t\tApp.TGSequence_Create().Play()\n";

static char *read_file(void *ctx, const char *path, size_t *len, u32 *mtime)
{
    (void)ctx;
    if (strcmp(path, "made.py")) return NULL;
    *len = strlen(SOURCE);
    char *copy = malloc(*len + 1);
    if (!copy) return NULL;
    memcpy(copy, SOURCE, *len + 1);
    *mtime = 0;
    return copy;
}

static py_val manager_attr(py_vm *vm, py_val self, const char *name) { (void)self; return bc_script_story_manager(vm, name); }
static const py_type MANAGER_OF_FILES = { "Manager", manager_attr };
static py_val lib_attr(py_vm *vm, py_val self, const char *name) { (void)self; return bc_script_story_mission_lib(vm, name); }
static const py_type LIB = { "module", lib_attr };
static py_val app_with_managers(py_vm *vm, py_val self, const char *name)
{
    (void)self;
    if (!strcmp(name, "g_kLocalizationManager")) return py_host_obj(vm, &MANAGER_OF_FILES, 0, 0);
    return bc_script_story_app(vm, name);
}
static const py_type APP_WITH_MANAGERS = { "App", app_with_managers };

static py_vm *g_vm;
static py_val g_module;

static bool start(const char *mission)
{
    const py_host host = { .read = read_file };
    g_vm = py_new(&host);
    if (!g_vm) return false;
    g_vm->compile = pyi_compile;
    g_told[0] = g_events[0] = 0;
    g_ended = 0;
    memset(g_script_ships, 0, sizeof(g_script_ships));
    memset(&g_peers, 0, sizeof(g_peers));
    g_game_time = 10.0f;
    bc_script_story_start(g_vm, mission);
    py_watch(g_vm, bc_script_story_hold, NULL);
    py_module(g_vm, "App", &APP_WITH_MANAGERS);
    py_module(g_vm, "MissionLib", &LIB);
    return py_import(g_vm, "made", &g_module);
}
static void stop(void)
{
    bc_script_story_stop();
    py_free(g_vm);
}
static bool run(const char *function)
{
    py_val fn, result;
    const bool ok = py_get(g_vm, g_module, function, &fn) && py_call(g_vm, fn, NULL, 0, &result);
    if (!ok) printf("%s\n", py_error(g_vm));
    return ok;
}
static void pass_seconds(f32 seconds)
{
    for (f32 t = 0.0f; t < seconds; t += 0.1f) {
        g_game_time += 0.1f;
        bc_script_story_tick();
    }
}
static bool seen_is(const char *expected)
{
    py_val seen;
    if (!py_get(g_vm, g_module, "seen", &seen)) return false;
    char text[512] = "";
    for (int i = 0; i < py_len(seen); i++)
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s;", py_text(py_at(seen, i)));
    if (strcmp(text, expected)) printf("seen: %s\n", text);
    return !strcmp(text, expected);
}

TEST(a_sequence_runs_in_order_and_the_players_are_told)
{
    ASSERT(start("Story.Made.Up"));
    ASSERT(run("play"));
    ASSERT(seen_is(""));                            /* nothing runs inside the call that asks for it */
    pass_seconds(1.0f);
    ASSERT(seen_is("first;"));
    ASSERT(!strcmp(g_told, "2::MadeUpGoal;1:data/TGL/Made/Up.tgl:Line1:Helm;"));
    pass_seconds(4.0f);
    ASSERT(seen_is("first;after the line;"));
    pass_seconds(2.0f);
    ASSERT(seen_is("first;after the line;two later;asked;"));
    pass_seconds(5.0f);
    ASSERT(seen_is("first;after the line;two later;asked;"));      /* it waits to be told */
    ASSERT(!g_events[0]);
    g_told[0] = 0;
    ASSERT(run("done"));
    pass_seconds(0.3f);
    ASSERT(seen_is("first;after the line;two later;asked;when answered;"));
    ASSERT(!strcmp(g_told, "4:Ship;5;"));
    ASSERT(!strcmp(g_events, "over;"));
    stop();
}

TEST(goals_lines_and_actions_are_kept_and_ended_and_a_mission_can_be_lost)
{
    ASSERT(start("Story.Made.Up"));
    g_told[0] = 0;
    ASSERT(run("bookkeeping"));
    pass_seconds(6.0f);
    ASSERT(seen_is("kept;"));                       /* the killed and the dropped never happen */
    ASSERT(strstr(g_told, "2::Goal;"));
    ASSERT(strstr(g_told, "1:data/TGL/Made/Up.tgl:Said1:Tactical;"));
    ASSERT(strstr(g_told, "3:Goal;"));
    ASSERT(strstr(g_told, "1:data/TGL/Made/Up.tgl:Sub1:Science;"));
    /* What is ended makes room again, and nobody hears that it was over. */
    g_events[0] = 0;
    ASSERT(run("dropped_often"));
    pass_seconds(1.0f);
    ASSERT_EQ_INT(0, g_ended);
    ASSERT(!g_events[0]);
    ASSERT(!run("long_name"));
    /* A step told to be over between two ticks is said to be over too. */
    ASSERT(run("asks"));
    pass_seconds(1.0f);
    ASSERT(!g_events[0]);
    ASSERT(run("done"));
    pass_seconds(0.3f);
    ASSERT(!strcmp(g_events, "answered;"));
    /* So it is where the event for the action manager says so. */
    g_events[0] = 0;
    ASSERT(run("asks"));
    pass_seconds(1.0f);
    py_val fn, manager, held;
    ASSERT(py_get(g_vm, g_module, "manager", &fn) && py_call(g_vm, fn, NULL, 0, &manager));
    ASSERT(py_get(g_vm, g_module, "held", &held));
    ASSERT(!bc_script_story_takes(held, held));      /* not for the manager */
    ASSERT(!g_events[0]);
    ASSERT(bc_script_story_takes(manager, held));
    ASSERT(!strcmp(g_events, "answered;"));
    const int ended = g_ended;
    ASSERT(run("over"));
    pass_seconds(2.0f);
    ASSERT_EQ_INT(ended + 1, g_ended);
    ASSERT(seen_is("kept;asked;asked;"));            /* nothing after the end */
    stop();
}

TEST(queued_sequences_play_one_after_another)
{
    ASSERT(start("Story.Made.Up"));
    ASSERT(run("queued"));
    pass_seconds(1.5f);
    ASSERT(seen_is("one;"));
    pass_seconds(1.5f);
    ASSERT(seen_is("one;two;"));
    stop();
}

TEST(there_is_a_most_and_what_is_over_makes_room)
{
    ASSERT(start("Story.Made.Up"));
    ASSERT(run("many"));                            /* more than there is room for */
    pass_seconds(10.0f);
    ASSERT(strstr(g_told, "actions") != NULL);      /* said, and the round is over */
    ASSERT_EQ_INT(1, g_ended);
    ASSERT(run("play"));
    pass_seconds(0.5f);
    ASSERT(seen_is(""));
    stop();
}

static void captain(int i, int slot, i32 player, u32 arrived, const char *name)
{
    g_peers.peers[slot].state = PEER_IN_GAME;
    g_peers.peers[slot].arrived = arrived;
    g_script_ships[i] = (bc_script_ship_t){ .state = HERE, .player = player, .slot = slot };
    snprintf(g_script_ships[i].name, sizeof(g_script_ships[i].name), "%s", name);
}

TEST(the_player_is_the_lead_captain_and_there_is_always_one)
{
    ASSERT(start("Story.Made.Up"));
    ASSERT(run("who"));                             /* nobody has a ship */
    captain(0, 1, 11, 200, "Second");
    captain(1, 2, 12, 100, "First");
    ASSERT(run("who"));                             /* who has been here longest */
    g_script_ships[1].state = BURNING;
    ASSERT(run("who"));                             /* another stands in */
    g_script_ships[1].state = HERE;
    ASSERT(run("who"));                             /* and the lead is the lead again */
    g_peers.peers[2].state = PEER_EMPTY;
    ASSERT(run("who"));                             /* gone: the next one */
    captain(1, 2, 13, 300, "Back");
    ASSERT(run("who"));                             /* a newcomer does not take over */
    g_script_ships[0].state = BURNING;
    g_script_ships[1].state = FREE;
    ASSERT(run("who"));                             /* the only one, though burning */
    ASSERT(seen_is("None;First;Second;First;Second;Second;Second;"));
    stop();
}

TEST(a_story_that_lacks_something_stops_and_says_what)
{
    static const char *const RUNS[] = { "lacking", "broken" };
    static const char *const WHAT[] = { "MissionLib.NotBuilt", "not_there" };
    for (int i = 0; i < 2; i++) {
        ASSERT(start("Story.Made.Up"));
        ASSERT(run(RUNS[i]));
        pass_seconds(2.0f);
        ASSERT(seen_is(""));
        ASSERT(strstr(g_told, WHAT[i]) != NULL);
        ASSERT_EQ_INT(1, g_ended);
        stop();
    }
}

TEST(places_are_kept_by_region_and_name)
{
    bc_vec3_t pos, fwd, up;
    ASSERT(start("Story.Made.Up"));
    snprintf(g_world.name, sizeof(g_world.name), "Here");
    ASSERT(run("places"));
    ASSERT(seen_is("the map's set Away;"));
    ASSERT(bc_script_story_place("Here", "Start", &pos, &fwd, &up));
    ASSERT(pos.x == 1.5f && pos.y == 2.0f && pos.z == 3.0f);
    ASSERT(bc_script_story_place("Away", "Start", &pos, &fwd, &up));
    ASSERT(pos.x == 7.0f);
    ASSERT(!bc_script_story_place("Here", "Nowhere", &pos, &fwd, &up));
    py_val fn, result;
    ASSERT(py_get(g_vm, g_module, "far_place", &fn) && !py_call(g_vm, fn, NULL, 0, &result));
    ASSERT(strstr(py_error(g_vm), "no place is there"));
    stop();
}

TEST(nothing_goes_on_from_a_step_that_ended_the_story)
{
    ASSERT(start("Story.Made.Up"));
    ASSERT(run("lacking_with_events"));
    pass_seconds(2.0f);
    ASSERT(!g_events[0]);               /* the step did not happen */
    ASSERT(seen_is(""));                /* nor did another one that was due with it */
    ASSERT_EQ_INT(1, g_ended);
    stop();
    ASSERT(start("Story.Made.Up"));
    ASSERT(run("too_many_events"));
    ASSERT(strstr(g_told, "events") != NULL);
    ASSERT_EQ_INT(1, g_ended);
    stop();
}

TEST(who_joins_later_is_told_what_still_holds)
{
    ASSERT(start("Story.Made.Up"));
    ASSERT(run("goals"));
    pass_seconds(1.0f);
    g_told[0] = 0;
    bc_script_story_joined(3);
    ASSERT(!strcmp(g_told, "to3:2::Second;to3:4:Ship;"));
    stop();
}

TEST(a_computer_ship_warps_and_what_follows_waits_for_its_arrival)
{
    ASSERT(start("Story.Made.Up"));
    bc_script_ship_t *s = &g_script_ships[0];
    s->id = 7000;
    s->slot = 20;
    g_peers.peers[20].ship.alive = true;
    g_peers.peers[20].ship.object_id = 7000;
    g_warped[0] = 0;
    ASSERT(run("flee"));
    pass_seconds(0.5f);
    ASSERT(!strncmp(g_warped, "20 Systems.Made.There 0 4 ", 26));  /* no such place: where it is */
    ASSERT(seen_is(""));
    pass_seconds(2.0f);
    ASSERT(seen_is(""));                            /* it is still on its way */
    g_peers.peers[20].ship.place = 1;
    pass_seconds(0.5f);
    ASSERT(seen_is("arrived;"));
    stop();
}

TEST(a_warp_takes_a_sensible_time_whatever_the_mission_asks)
{
    static const char *const ASKED[] = { "odd_ones", "long_ones" }, *const TAKEN[] = { "5", "60" };
    for (int i = 0; i < 2; i++) {
        ASSERT(start("Story.Made.Up"));
        bc_script_ship_t *s = &g_script_ships[0];
        s->id = 7000;
        s->slot = 20;
        g_peers.peers[20].ship.alive = true;
        g_peers.peers[20].ship.object_id = 7000;
        g_warped[0] = 0;
        ASSERT(run(ASKED[i]));
        pass_seconds(0.5f);
        char want[64];
        snprintf(want, sizeof(want), "20 Systems.Made.There 0 %s ", TAKEN[i]);
        ASSERT(!strncmp(g_warped, want, strlen(want)));
        stop();
    }
}

TEST(a_multiplayer_mission_has_none_of_it)
{
    ASSERT(start("Multiplayer.Episode.Mission1.Mission1"));
    ASSERT(!bc_script_story_on());
    /* but its own functions called later */
    ASSERT(bc_script_story_app(g_vm, "TGSequence_Create").kind != PY_NULL);
    ASSERT(bc_script_story_app(g_vm, "CharacterAction_Create").kind == PY_NULL);
    ASSERT(bc_script_story_app(g_vm, "WarpSequence_Create").kind == PY_NULL);
    ASSERT(bc_script_story_mission_lib(g_vm, "AddGoal").kind == PY_NULL);
    ASSERT(bc_script_story_manager(g_vm, "Load").kind == PY_NULL);
    stop();
}

int main(void)
{
    run_test_a_sequence_runs_in_order_and_the_players_are_told();
    run_test_goals_lines_and_actions_are_kept_and_ended_and_a_mission_can_be_lost();
    run_test_queued_sequences_play_one_after_another();
    run_test_there_is_a_most_and_what_is_over_makes_room();
    run_test_the_player_is_the_lead_captain_and_there_is_always_one();
    run_test_a_story_that_lacks_something_stops_and_says_what();
    run_test_places_are_kept_by_region_and_name();
    run_test_nothing_goes_on_from_a_step_that_ended_the_story();
    run_test_who_joins_later_is_told_what_still_holds();
    run_test_a_computer_ship_warps_and_what_follows_waits_for_its_arrival();
    run_test_a_warp_takes_a_sensible_time_whatever_the_mission_asks();
    run_test_a_multiplayer_mission_has_none_of_it();
    printf("%d/%d passed\n", test_pass, test_count);
    return test_fail ? 1 : 0;
}
