/* A story mission that the server runs, from its first captain to the round's end: the made-up
 * one in tests/fixtures/story, with the server's own code around it and the stock ships. What a
 * game is to show is a message [0x60][kind u8][count u8] then count x [len u8][text]. */
#include "server/server_gunnery.h"
#include "test_util.h"
#include "script_compiler.h"
#include "openbc/server_handshake.h"
#include "openbc/torpedo_tracker.h"
#include "openbc/world.h"

/* The server takes compiled scripts only; these come as they are written. */
static py_vm *new_with_compiler(const py_host *host)
{
    py_vm *vm = py_new(host);
    if (vm) vm->compile = pyi_compile;
    return vm;
}
#define py_new new_with_compiler
#include "../src/server/server_script_mission.c"
#undef py_new

#ifdef _WIN32
#  include <direct.h>
#  define make_dir(path) _mkdir(path)
#else
#  include <sys/stat.h>
#  define make_dir(path) mkdir(path, 0755)
#endif

#define FOLDER "test_story_mission_data"
#define MISSION_NAME "Multiplayer.Episode.Story.Story"
#define CAMPAIGN_NAME "Story.Made.Up"

/* A made-up campaign mission: two regions, named places, ships put on them */
static const char CAMPAIGN[] =
    "import App\nimport loadspacehelper\nimport MissionLib\n"
    "def PreLoadAssets(mission):\n"
    "\tloadspacehelper.PreloadShip('Galor', 1)\n"
    "def Initialize(mission):\n"
    "\ttexts = mission.SetDatabase('data/TGL/Story/Lines.tgl')\n"
    "\tif texts.HasString('Any') or texts.GetString('Any') != 'Any': raise ValueError\n"
    "\tif mission.GetDatabase() == None: raise ValueError\n"
    "\tMissionLib.SetupBridgeSet('OtherBridge', 'a.nif', 0, 0, 0)\n"
    "\tcaptain = MissionLib.SetupCharacter('Bridge.Characters.Somebody', 'OtherBridge')\n"
    "\tcaptain.SetLocation('Seated')\n"
    "\tcaptain.GetMenu().AddPythonFuncHandlerForInstance(1, 'x')\n"
    "\tif App.g_kSetManager.GetSet('OtherBridge').GetName() != 'OtherBridge': raise ValueError\n"
    "\tif App.g_kSetManager.GetSet('Nowhere') != None: raise ValueError\n"
    "\tif App.CharacterClass_GetObject(None, 'Somebody') == None: raise ValueError\n"
    "\tApp.g_kUtopiaModule.SetMaxFriendlyFire(100)\n"
    "\there = MissionLib.SetupSpaceSet('Systems.Made.Here')\n"
    "\tyard = MissionLib.SetupSpaceSet('Systems.Made.Yard')\n"
    "\tif MissionLib.GetPlayer() != None: raise ValueError\n"
    "\tif MissionLib.CreatePlayerShip('Galaxy', yard, 'player', 'x') == None: raise ValueError\n"
    "\tif yard.GetName() != 'Yard': raise ValueError\n"
    "\tApp.Waypoint_Create('Dock', 'Yard', None).SetTranslateXYZ(5, 6, 7)\n"
    "\tloadspacehelper.CreateShip('Galor', yard, 'Docked', 'Dock')\n"
    "\taway = MissionLib.SetupSpaceSet('Systems.Far.Away')\n"
    "\tat = App.Waypoint_Create('GuardStart', 'Here', None)\n"
    "\tat.SetTranslateXYZ(150.0, 250.0, 20.0)\n"
    "\tat.Update(0)\n"
    "\tif App.AT_TWO != 1 or App.Game.HARD != 2: raise ValueError\n"
    "\tMissionLib.SetupFriendlyFire()\n"
    "\timport Systems.Made.Yard\n"
    "\tSystems.Made.Yard.Initialize()\n"
    "\tif Systems.Made.Yard.GetSet().GetName() != 'Yard': raise ValueError\n"
    "\ttargets = App.ObjectGroupWithInfo()\n"
    "\ttargets['Guard'] = {'Priority': 1.0}\n"
    "\tif not targets.IsNameInGroup('Guard'): raise ValueError\n"
    "\tguard = loadspacehelper.CreateShip('Galor', here, 'Guard', 'GuardStart')\n"
    "\tguard.SetInvincible(0)\n"
    "\tguard.SetInvincible(1)\n"
    "\tMissionLib.MakeSubsystemsInvincible(None)\n"
    "\tif guard.GetContainingSet().GetName() != 'Yard': raise ValueError\n"
    "\tif yard.GetObject('Guard').GetName() != 'Guard': raise ValueError\n"
    "\tif yard.GetObject('Nobody') != None or away.GetObject('Guard') != None: raise ValueError\n"
    "\tif MissionLib.GetPlayerSet() == None: raise ValueError\n"
    "\tMissionLib.ViewscreenWatchObject(guard)\n"
    "\tMissionLib.SetTotalTorpsAtStarbase('Photon', -1)\n"
    "\tMissionLib.SaveGame('x')\n"
    "\tApp.g_kEventManager.AddBroadcastPythonFuncHandler(App.ET_SENSORS_SHIP_IDENTIFIED, mission, __name__ + '.Never')\n"
    "\ttry:\n"
    "\t\tguard.AddPythonFuncHandlerForInstance(App.ET_MADE_UP, __name__ + '.Never')\n"
    "\t\traise ValueError\n"
    "\texcept NotImplementedError:\n"
    "\t\tpass\n"
    "\tguard.AddPythonFuncHandlerForInstance(App.ET_WEAPON_HIT, __name__ + '.GuardHit')\n"
    "\tguard.SetSplashDamage(0.0, 1.0)\n"
    "\thull = guard.GetHull()\n"
    "\twhole = hull.GetCondition()\n"
    "\tguard.DamageSystem(hull, 100.0)\n"
    "\tguard.DamageSystem(hull, -5.0)\n"
    "\tMissionLib.MakeEnginesInvincible(guard, 1)\n"
    "\tif abs(whole - hull.GetCondition() - 100.0) > 0.5: raise ValueError\n"
    "\tMissionLib.DamageShip('Guard', 0.5, 0.5)\n"
    "\tif abs(hull.GetCondition() - 0.5 * hull.GetMaxCondition()) > 1.0: raise ValueError\n"
    "\ttube = yard.GetObject('Docked').GetTorpedoSystem().GetChildSubsystem(0)\n"
    "\tMissionLib.DamageShip('Docked', 0.9, 0.9)\n"
    "\theld = (tube.GetDisabledPercentage() + 0.1) * tube.GetMaxCondition()\n"
    "\tif abs(tube.GetCondition() - held) > 1.0: raise ValueError\n"
    "\tMissionLib.DamageShip('Docked', 0.9, 0.9, 0, 1)\n"
    "\tif abs(tube.GetCondition() - 0.1 * tube.GetMaxCondition()) > 1.0: raise ValueError\n"
    "\tfor name in ('Gone1', 'Gone2'): loadspacehelper.CreateShip('Galor', yard, name, 'Dock')\n"
    "\tyard.GetObject('Gone1').SetDeleteMe(1)\n"
    "\tyard.DeleteObjectFromSet('Gone2')\n"
    "\tyard.DeleteObjectFromSet('No Such Thing')\n"
    "\tif yard.GetObject('Gone1') != None or yard.GetObject('Gone2') != None: raise ValueError\n"
    "\tif MissionLib.IsPlayerWarping(): raise ValueError\n"
    "\tloadspacehelper.CreateShip('Galor', here, 'Post', 'GuardStart')\n"
    "\tif here.GetObject('Post') == None: raise ValueError\n"
    "\tApp.SortedRegionMenu_SetPauseSorting(0)\n"
    "\tApp.SortedRegionMenu_ClearSetCourseMenu()\n"
    "\tif App.STTopLevelMenu_Cast(None) != None or App.STButton_Cast(None) != None: raise ValueError\n"
    "\tApp.STTopLevelMenu_Cast(App.STButton_CreateW('y')).GetSubmenu('x').SetDisabled()\n"
    "\tApp.STButton_Cast(App.STButton_CreateW('x')).SetEnabled()\n"
    "\tApp.CharacterClass_Cast(None)\n"
    "\tmark = App.PlacementObject_GetObjectBySetName('Yard', 'SystemMark')\n"
    "\tif mark == None: raise ValueError\n"
    "\timport Systems.Made.Broken\n"
    "\tif Systems.Made.Broken.GetSet() == None: raise ValueError\n"
    "\tMissionLib.SetupSpaceSet('Systems.Made.Broken')\n"
    "\tif App.PlacementObject_GetObjectBySetName('Here', 'HereMark') == None: raise ValueError\n"
    "\tMissionLib.SetMaxTorpsForPlayer('Photon', 10)\n"
    "\tif MissionLib.GetEpisode() == None or MissionLib.GetMission() == None: raise ValueError\n"
    "\tif MissionLib.IsInSameSet('Gone1'): raise ValueError\n"
    "\tif not MissionLib.IsInSameSet('Guard'): raise ValueError\n"
    "\timport Bridge.BridgeUtils\n"
    "\tofficer = Bridge.BridgeUtils.GetBridgeCharacter('XO')\n"
    "\tif officer != None: officer.SetHidden(1)\n"
    "\tMissionLib.DeleteShipsFromWarpSetExceptForMe()\n"
    "\tbird = loadspacehelper.CreateShip('BirdOfPrey', yard, 'Hidden', 'Dock')\n"
    "\tbird.GetCloakingSubsystem().InstantCloak()\n"
    "\tif not bird.GetCloakingSubsystem().IsTryingToCloak(): raise ValueError\n"
    "\tMissionLib.SetConditionPercentage(hull, 0.75)\n"
    "\tif abs(hull.GetCondition() - 0.75 * hull.GetMaxCondition()) > 1.0: raise ValueError\n"
    "\tloadspacehelper.CreateShip('Galor', away, 'Elsewhere', 'GuardStart')\n"
    "\tfar = away.GetObject('Elsewhere')\n"
    "\tif far == None or far.GetContainingSet().GetName() != 'Away': raise ValueError\n"
    "\tif yard.GetObject('Elsewhere') != None: raise ValueError\n"
    "\tApp.Waypoint_Create('LoneAt', 'Away', None).SetTranslateXYZ(900, 0, 0)\n"
    "\tloadspacehelper.CreateShip('Galor', away, 'Lone', 'LoneAt')\n"
    "\tspot = App.TGPoint3()\n"
    "\tspot.SetXYZ(900, 0, 0)\n"
    "\tif away.IsLocationEmptyTG(spot, 1.0, 1) != 0 or yard.IsLocationEmptyTG(spot, 1.0, 1) != 1: raise ValueError\n"
    "\tspot.SetXYZ(5, 6, 7)\n"
    "\tif yard.IsLocationEmptyTG(spot, 1.0, 1) != 0 or away.IsLocationEmptyTG(spot, 1.0, 1) != 1: raise ValueError\n"
    "def Never(mission, event): raise ValueError\n"
    "def GuardHit(ship, event):\n"
    "\timport loadspacehelper\n"
    "\tif ship.GetName() != 'Guard' or event.GetFiringObject() == None: raise ValueError\n"
    "\tif event.GetCString() != 'Yard': raise ValueError\n"
    "\tship.RemoveHandlerForInstance(App.ET_WEAPON_HIT, __name__ + '.GuardHit')\n"
    "\tmission = MissionLib.GetMission()\n"
    "\tApp.g_kEventManager.AddBroadcastPythonFuncHandler(App.ET_EXITED_SET, mission, __name__ + '.Left')\n"
    "\tApp.g_kEventManager.AddBroadcastPythonFuncHandler(App.ET_ENTERED_SET, mission, __name__ + '.Came')\n"
    "\tMissionLib.GetPlayer().AddPythonFuncHandlerForInstance(App.ET_ENTERED_NEBULA, __name__ + '.InCloud')\n"
    "\tMissionLib.GetPlayer().AddPythonFuncHandlerForInstance(App.ET_ENVIRONMENT_DAMAGE, __name__ + '.Burnt')\n"
    "\tApp.Waypoint_Create('FarSide', 'Away', None).SetTranslateXYZ(40, 50, 60)\n"
    "\tflight = App.WarpSequence_Create(ship, 'Systems.Far.Away', 2.0, 'FarSide')\n"
    "\tflight.Play()\n"
    "\tloadspacehelper.CreateShip('Galor', ship.GetContainingSet(), 'Struck', 'Dock')\n";
/* more of the same mission: the players' warp */
static const char WARPS[] =
    "def InCloud(ship, event):\n"
    "\timport loadspacehelper\n"
    "\tloadspacehelper.CreateShip('Galor', ship.GetContainingSet(), 'Cloud', 'Dock')\n"
    "\tdoomed = loadspacehelper.CreateShip('Galor', ship.GetContainingSet(), 'Doomed', 'LoneAt')\n"
    "\tdoomed.AddPythonFuncHandlerForInstance(App.ET_ENTERED_NEBULA, __name__ + '.Gone')\n"
    "\tdoomed.AddPythonFuncHandlerForInstance(App.ET_ENVIRONMENT_DAMAGE, __name__ + '.Wrongly')\n"
    "def Gone(ship, event):\n"
    "\tApp.MultiplayerGame_Cast(App.Game_GetCurrentGame()).DeleteObjectFromGame(ship)\n"
    "def Wrongly(ship, event):\n"
    "\timport loadspacehelper\n"
    "\tloadspacehelper.CreateShip('Galor', MissionLib.GetPlayerSet(), 'Ghost', 'Dock')\n"
    "def Burnt(ship, event):\n"
    "\timport loadspacehelper\n"
    "\tloadspacehelper.CreateShip('Galor', ship.GetContainingSet(), 'Singed', 'Dock')\n"
    "def Left(mission, event):\n"
    "\timport App, MissionLib, loadspacehelper\n"
    "\tship = App.ShipClass_Cast(event.GetDestination())\n"
    "\tif ship.GetName() != 'player' or event.GetCString() != 'Yard': return\n"
    "\tloadspacehelper.CreateShip('Galor', MissionLib.SetupSpaceSet('Systems.Made.Yard'), 'Leaving', 'Dock')\n"
    "def Came(mission, event):\n"
    "\timport App, MissionLib, loadspacehelper\n"
    "\tship = App.ShipClass_Cast(event.GetDestination())\n"
    "\tif App.ShipClass_Cast(event.GetSource()).GetName() != ship.GetName(): raise ValueError\n"
    "\tif ship.GetName() != 'player' or ship.GetContainingSet().GetName() != 'Away': return\n"
    "\tif MissionLib.GetPlayerSet().GetObject('player') == None: raise ValueError\n"
    "\tloadspacehelper.CreateShip('Galor', MissionLib.GetPlayerSet(), 'Followed', 'LoneAt')\n"
    "\tMissionLib.CreatePlayerShip('Galaxy', MissionLib.SetupSpaceSet('Systems.Far.Away'), 'player', 'x')\n"
    "\tloadspacehelper.CreateShip('Galor', MissionLib.SetupSpaceSet('Systems.Made.Yard'), 'AtHome', 'Dock')\n"
    "\tloadspacehelper.CreateShip('Galor', MissionLib.GetPlayerSet(), 'Beside', 'LoneAt')\n"
    "\tif App.g_kSetManager.GetSet('Yard') != None:\n"
    "\t\tif App.g_kSetManager.GetSet('Yard').GetProximityManager() == None: raise ValueError\n";
static const char *g_mission = MISSION_NAME;
enum { STORY = 0x60, LINE = 1, GOAL_ADD, GOAL_DONE, CUTSCENE, CUTSCENE_END, WORDS };

/* What the mission asks of the game around it, as little as it needs. */
static const char SHARED[] =
    "import App\n"
    "g_pStartingSet = None\n"
    "g_iTimeLeft = 0\n"
    "def Initialize(mission): pass\n"
    "def EndGame(why = 0):\n"
    "\tstream = App.TGBufferStream()\n"
    "\tstream.OpenBuffer(16)\n"
    "\tstream.WriteChar(chr(App.MAX_MESSAGE_TYPES + 13))\n"
    "\tstream.WriteInt(why)\n"
    "\tmessage = App.TGMessage_Create()\n"
    "\tmessage.SetDataFromStream(stream)\n"
    "\tApp.g_kUtopiaModule.GetNetwork().SendTGMessage(0, message)\n";
static const char ATTACK[] =
    "import App\n"
    "def CreateAI(ship, group): return App.PlainAI_Create(ship, 'Stay')\n";

static char g_story[8192];

static char *read_text(void *ctx, const char *path, size_t *len, u32 *when)
{
    const char *text = NULL;
    (void)ctx;
    if (!strcmp(path, "Multiplayer/__init__.py") || !strcmp(path, "Multiplayer/Episode/__init__.py") ||
        !strcmp(path, "Multiplayer/Episode/Story/__init__.py") || !strcmp(path, "Multiplayer/SpeciesToShip.py") ||
        !strcmp(path, "Multiplayer/Modifier.py") || !strcmp(path, "AI/__init__.py") ||
        !strcmp(path, "AI/Compound/__init__.py") || !strcmp(path, "Systems/__init__.py") ||
        !strcmp(path, "Systems/Made/__init__.py")) text = "x = 1\n";
    else if (!strcmp(path, "Systems/Made/Here.py"))
        text = "import App\ndef LoadPlacements():\n\tApp.Waypoint_Create('HereMark', 'Here', None)\n";
    else if (!strcmp(path, "Systems/Made/Broken.py")) text = "def (\n";
    else if (!strcmp(path, "Systems/Made/Yard.py"))
        text = "import App\ndef LoadPlacements(sSetName):\n"
               "\tkThis = App.Waypoint_Create('SystemMark', sSetName, None)\n"
               "\tkThis.SetStatic(1)\n\tkThis.SetTranslateXYZ(-300, 700, 5)\n";
    else if (!strcmp(path, "Multiplayer/MissionShared.py")) text = SHARED;
    else if (!strcmp(path, "Multiplayer/Episode/Story/Story.py")) text = g_story;
    else if (!strcmp(path, "Story/Made/Up.py")) {
        static char whole_mission[sizeof(CAMPAIGN) + sizeof(WARPS)];
        snprintf(whole_mission, sizeof(whole_mission), "%s%s", CAMPAIGN, WARPS);
        text = whole_mission;
    }
    else if (!strcmp(path, "Story/__init__.py") || !strcmp(path, "Story/Made/__init__.py")) text = "x = 1\n";
    else if (!strcmp(path, "Multiplayer/Episode/Story/StoryMenus.py")) text = "g_iFragLimit = -1\n";
    else if (!strcmp(path, "AI/Compound/BasicAttack.py")) text = ATTACK;
    if (!text) return NULL;
    char *copy = malloc(strlen(text) + 1);
    if (!copy) return NULL;
    strcpy(copy, text);
    *len = strlen(text);
    *when = 1;
    return copy;
}

static bool write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fputs(text, f);
    return fclose(f) == 0;
}

static void forget(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        bc_reliable_clear(&g_peers.peers[i].reliable_out);
        bc_reliable_clear(&g_peers.peers[i].system_out);
    }
}

static char g_why[600];


static char g_why[600];

/* Two connected players without ships, and the round begun */
static bool story_begins(void)
{
    FILE *f = fopen("tests/fixtures/story/Story.py15", "r");
    if (!f) return false;
    const size_t n = fread(g_story, 1, sizeof(g_story) - 1, f);
    fclose(f);
    g_story[n] = '\0';
    bc_script_mission_stop();
    forget();
    memset(&g_peers, 0, sizeof(g_peers));
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    bc_torpedo_mgr_init(&g_torpedoes);
    g_game_time = 0.0f;
    g_game_ended = false;
    g_system_index = 1;
    g_map_name = g_mission;
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    make_dir(FOLDER);
    make_dir(FOLDER "/maps");
    make_dir(FOLDER "/gamemodes");
    bool damaged = false;
    char mode[160];
    snprintf(mode, sizeof(mode), "{\"script\":\"%s\",\"teams\":false,\"by_script\":true}",
             g_mission);
    /* the mode's file is named after the last part of the mission's name */
    const char *file = strcmp(g_mission, MISSION_NAME) ? FOLDER "/gamemodes/up.json"
                                                       : FOLDER "/gamemodes/story.json";
    const bool ok = write_file(FOLDER "/maps/system-1.json", strcmp(g_mission, CAMPAIGN_NAME)
                   ? "{\"name\":\"Here\",\"bodies\":[],\"nebulae\":[],\"ships\":[]}"
                   : "{\"name\":\"Here\",\"bodies\":[],\"nebulae\":[],\"ships\":[{\"name\":\"Post\",\"species\":10,"
                     "\"position\":[800,800,0],\"forward\":[0,1,0],\"up\":[0,0,1]}]}") &&
        /* the mission's other region is on the map, so that a newcomer is told of ships there */
        write_file(FOLDER "/maps/system-1-1.json",
                   "{\"name\":\"Away\",\"bodies\":[],\"nebulae\":[],\"ships\":[]}") &&
        write_file(file,
                   mode) &&
        bc_world_load(&g_world, FOLDER, 1, &damaged) && bc_mode_load(FOLDER, g_why, sizeof(g_why));
    remove(FOLDER "/maps/system-1.json");
    remove(FOLDER "/maps/system-1-1.json");
    remove(file);
    for (int i = 1; i <= 2; i++) {
        bc_player_id_take(&g_player_ids, i, 0);
        g_peers.peers[i].state = PEER_IN_GAME;
        snprintf(g_peers.peers[i].name, sizeof(g_peers.peers[i].name), "Pilot %d", i);
    }
    const py_host host = { .read = read_text };
    if (!ok || !g_registry_loaded || !bc_mode()->by_script ||
        !bc_script_mission_start(&host, g_why, sizeof(g_why))) return false;
    bc_server_ships_start();
    return true;
}
/* A player's ship, a Galaxy */
static void gets_ship(int slot)
{
    bc_peer_t *p = &g_peers.peers[slot];
    const int idx = bc_registry_find_ship_index(&g_registry, 3);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    p->class_index = idx;
    bc_ship_init(&p->ship, cls, idx, bc_make_ship_id(slot - 1) + 0x40, (u8)slot, 0);
    bc_ship_assign_subsystem_ids(&p->ship, cls);
    bc_ship_place(&p->ship, 0.0f, -300.0f * (f32)slot, 0.0f);
    p->has_ship = true;
    bc_script_mission_ship(slot);
}

static void time_goes(f32 seconds)
{
    const f32 until = g_game_time + seconds;
    while (g_game_time < until) {
        g_game_time += 0.1f;
        for (int s = 1; s < bc_ship_slots(); s++) {
            bc_peer_t *p = &g_peers.peers[s];
            bc_ship_dying_tick(&p->ship, bc_registry_get_ship(&g_registry, p->class_index), 0.1f);
            if (s >= BC_BASE_SLOT && p->has_ship) {     /* as the server's own loop does */
                bc_script_mission_flies(s, 0.1f);
                bc_world_step(s, 0.1f);
            }
        }
        bc_server_ships_tick(0.1f);
    }
}

static void shoot_down(int slot, int by, f32 damage)
{
    const bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) g_peers.peers[slot].ship.shield_hp[i] = 0.0f;
    bc_torpedo_t t = { .active = true, .shooter_slot = by, .shooter_number = bc_player_id_of(&g_player_ids, by),
                       .target_id = ship->object_id, .damage = damage,
                       .damage_radius = 3.0f, .pos = ship->pos,
                       .from = { ship->pos.x, ship->pos.y - 500.0f, ship->pos.z },
                       .dir = { 0.0f, 1.0f, 0.0f }, .speed = 100.0f };
    bc_torpedo_hit(&t, ship->object_id, ship->pos, NULL);
}


/* The kinds of the story messages that wait for a player, in order, as digits */
static const char *told(int slot)
{
    static char kinds[64];
    size_t n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next)
        if (e->data[5] == STORY && n + 1 < sizeof(kinds)) kinds[n++] = (char)('0' + e->data[6]);
    kinds[n] = '\0';
    return kinds;
}

static bool has_op(int slot, u8 op)
{
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next)
        if (e->data[5] == op) return true;
    return false;
}

static int slot_of(const char *name)
{
    for (int s = BC_BASE_SLOT; s < bc_ship_slots(); s++)
        if (g_peers.peers[s].has_ship && !strcmp(g_peers.peers[s].name, name)) return s;
    return 0;
}

TEST(the_story_waits_for_its_captains_then_runs_to_its_end)
{
    if (!story_begins()) { printf("[%s] ", g_why); ASSERT(false); }
    forget();
    gets_ship(1);
    time_goes(20.0f);                           /* one captain: nothing comes */
    ASSERT(!slot_of("Raider-1") && !*told(1));
    gets_ship(2);
    time_goes(7.5f);
    ASSERT(!slot_of("Raider-1"));
    time_goes(1.0f);                            /* a line, the goal, a look at the first */
    ASSERT(slot_of("Raider-1") && slot_of("Raider-2"));
    ASSERT(!strcmp(told(1), "124") && !strcmp(told(2), "124"));
    time_goes(8.0f);
    ASSERT(!strcmp(told(1), "1245"));

    /* Who comes late is told the goal. */
    forget();
    bc_script_mission_joined(bc_player_id_of(&g_player_ids, 2));
    ASSERT(!strcmp(told(2), "26") && !strcmp(told(1), ""));

    forget();
    shoot_down(slot_of("Raider-1"), 1, 1e7f);
    time_goes(1.0f);
    ASSERT(!strcmp(told(1), ""));
    shoot_down(slot_of("Raider-2"), 2, 1e7f);
    time_goes(1.0f);                            /* the goal struck and words */
    ASSERT(!strcmp(told(1), "36") && !strcmp(told(2), "36"));
    int over = 0;
    time_goes(10.0f);
    for (const bc_reliable_entry_t *e = g_peers.peers[1].reliable_out.first; e; e = e->next)
        over += e->data[5] == BC_MSG_END_GAME;
    ASSERT_EQ_INT(1, over);

    /* A multiplayer mission's round is followed by another; a story that has ended is not.
     * This one has a multiplayer's name, so it is told that it is a story. */
    g_restart_after = 5;
    g_game_ended = true;
    bc_script_story_start(NULL, "Story.Made.Up");
    bc_next_round_tick(60.0f);
    ASSERT(g_game_ended);
    bc_script_mission_stop();
    forget();
}

/* A third player who is in the game from now on, without a ship of its own */
static void third_comes(void)
{
    bc_player_id_take(&g_player_ids, 3, 0);
    g_peers.peers[3].state = PEER_IN_GAME;
    snprintf(g_peers.peers[3].name, sizeof(g_peers.peers[3].name), "Pilot 3");
    bc_script_mission_joined(bc_player_id_of(&g_player_ids, 3));
}

static int ends(int slot)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next)
        n += e->data[5] == BC_MSG_END_GAME;
    return n;
}

static void goals_of(int slot, const char *kinds, int goals)
{
    int n = 0;
    for (const char *k = told(slot); *k; k++) n += *k == '2';
    if (strcmp(told(slot), kinds)) printf("slot %d told %s ", slot, told(slot));
    ASSERT(!strcmp(told(slot), kinds));
    ASSERT_EQ_INT(goals, n);
}

/* Who joins in the wait before the raiders come is told the goal once, when all are. */
TEST(one_who_joins_in_the_wait_gets_one_goal)
{
    static const f32 AFTER[] = { 0.0f, 4.0f, 7.8f };
    for (int i = 0; i < 3; i++) {
        if (!story_begins()) { printf("[%s] ", g_why); ASSERT(false); }
        forget();
        gets_ship(1);
        gets_ship(2);
        time_goes(AFTER[i]);
        third_comes();
        ASSERT(!*told(3));
        time_goes(9.0f - AFTER[i]);
        goals_of(3, "124", 1);
    }
    bc_script_mission_stop();
    forget();
}

/* A third player mid-fight: the goal and how many are left; one end. */
TEST(one_who_joins_the_fight_is_told_where_it_stands)
{
    if (!story_begins()) { printf("[%s] ", g_why); ASSERT(false); }
    forget();
    gets_ship(1);
    gets_ship(2);
    time_goes(18.0f);
    const i32 first = g_peers.peers[slot_of("Raider-1")].ship.object_id;
    shoot_down(slot_of("Raider-1"), 1, 1e7f);
    happens("ET_OBJECT_EXPLODING", about(first));       /* told twice */
    bc_script_events_deliver();
    time_goes(1.0f);
    time_goes(1.0f);
    forget();
    third_comes();
    goals_of(3, "26", 1);
    ASSERT(!*told(1));                              /* one raider is left: not over */
    forget();
    shoot_down(slot_of("Raider-2"), 2, 1e7f);
    time_goes(12.0f);
    for (int slot = 1; slot <= 3; slot++) {
        goals_of(slot, "36", 0);
        ASSERT_EQ_INT(1, ends(slot));
    }
    bc_script_mission_stop();
    forget();
}

/* Nobody fires: the raiders get away, and the round ends without the goal. */
TEST(a_story_can_be_lost)
{
    if (!story_begins()) { printf("[%s] ", g_why); ASSERT(false); }
    forget();
    gets_ship(1);
    gets_ship(2);
    time_goes(18.0f);
    /* What a player is sent is read here by nobody, so it is thrown away as it comes. */
    for (int i = 0; i < 31 && !strchr(told(1), '6'); i++) {
        forget();
        time_goes(10.0f);
    }
    time_goes(10.0f);
    goals_of(1, "6", 0);
    ASSERT_EQ_INT(1, ends(1));
    ASSERT_EQ_INT(1, ends(2));
    bc_script_mission_stop();
    forget();
}

TEST(a_plot_that_needs_a_ship_safe_from_harm_stops_the_mission)
{
    g_mission = CAMPAIGN_NAME;
    const bool began = story_begins();
    g_mission = MISSION_NAME;
    ASSERT(began);
    gets_ship(1);
    time_goes(1.0f);
    ASSERT(g_game_ended);
    bc_script_mission_stop();
    forget();
}

TEST(a_campaign_mission_begins_with_its_first_captain)
{
    bc_script_mission_try();                            /* --story-try: past that */
    g_mission = CAMPAIGN_NAME;
    const bool began = story_begins();
    g_mission = MISSION_NAME;
    if (!began) { printf("[%s] ", g_why); ASSERT(false); }
    time_goes(5.0f);
    ASSERT_EQ_INT(0, slot_of("Guard"));                 /* nobody is there: nothing has happened */
    gets_ship(1);
    const int guard = slot_of("Guard");
    ASSERT(guard);
    int posts = 0;                                      /* the map's station, not a second one */
    for (int i = 1; i < bc_ship_slots(); i++)
        posts += g_peers.peers[i].has_ship && !strcmp(g_peers.peers[i].name, "Post");
    ASSERT_EQ_INT(1, posts);
    ASSERT(g_peers.peers[guard].ship.pos.x > 149.0f && g_peers.peers[guard].ship.pos.x < 151.0f);
    ASSERT(g_peers.peers[guard].ship.pos.y > 249.0f && g_peers.peers[guard].ship.pos.y < 251.0f);
    const int afar = slot_of("Elsewhere");              /* in its own region, not the players' */
    ASSERT(afar);
    ASSERT(!bc_same_place(&g_peers.peers[afar].ship, &g_peers.peers[1].ship));
    /* Their region is the one their ship is made in, whatever the map is called. */
    const int docked = slot_of("Docked");
    ASSERT(docked);
    ASSERT(g_peers.peers[docked].ship.pos.z > 6.0f && g_peers.peers[docked].ship.pos.z < 8.0f);
    /* A ship's own handler hears of a hit on that ship, and who fired. */
    shoot_down(docked, 1, 20.0f);
    time_goes(0.5f);
    ASSERT_EQ_INT(0, slot_of("Struck"));
    const i32 fled = g_peers.peers[guard].ship.object_id;
    ASSERT(bc_server_beam(1, 0x321, fled));             /* a captain holds a beam on it */
    bc_gunnery_t guns;                                  /* and a computer ship its own */
    memset(&guns, 0, sizeof(guns));
    bc_gunnery_add(&guns, docked, fled);
    ASSERT_EQ_INT(1, guns.count);
    forget();
    shoot_down(guard, 1, 20.0f);
    time_goes(0.5f);
    ASSERT(slot_of("Struck"));
    ASSERT(!g_game_ended);
    /* The one that was hit flees to the other region: both players hear it go and arrive,
     * one who joins on the way hears of it only when it is there. */
    ASSERT_EQ_INT(BC_PLACE_WARPING, g_peers.peers[guard].ship.place);
    ASSERT(has_op(1, BC_OP_STOP_FIRING));               /* the beam is let go of first */
    ASSERT(!bc_server_beam(1, 0x321, fled));            /* and none is begun on it in warp */
    ASSERT(has_op(1, BC_OP_START_WARP));
    ASSERT(has_op(2, BC_OP_START_WARP));
    forget();
    ASSERT(!bc_send_ship_as_it_is(2, guard));
    const f32 left_at = g_game_time;
    while (g_peers.peers[guard].ship.place == BC_PLACE_WARPING && g_game_time < left_at + 8.0f) time_goes(0.1f);
    ASSERT(g_game_time - left_at > 4.0f);         /* ticked once a step, not twice */
    time_goes(left_at + 8.0f - g_game_time);
    ASSERT(g_peers.peers[guard].ship.place != BC_PLACE_WARPING);
    ASSERT(!bc_same_place(&g_peers.peers[guard].ship, &g_peers.peers[1].ship));
    ASSERT(g_peers.peers[guard].ship.pos.x > 39.0f && g_peers.peers[guard].ship.pos.x < 41.0f);
    ASSERT(has_op(1, BC_OP_ENTER_SET));
    ASSERT(has_op(2, g_peers.peers[guard].spawn_payload[0]));
    bc_gunnery_tick(&guns, docked, 0.1f);               /* forgotten, so it can start anew */
    ASSERT_EQ_INT(0, guns.count);
    /* The lead captain warps to the other region: the mission hears them leave and come, and
     * the players' region is that one from then on. */
    const int away = bc_world_place(&g_world, "Away", 4);
    ASSERT(away > 0);
    bc_ship_warp(&g_peers.peers[1].ship, (u8)away, 1.0f);
    time_goes(0.5f);
    ASSERT(slot_of("Leaving"));
    ASSERT_EQ_INT(0, slot_of("Followed"));
    for (int i = 0; i < 100; i++) { bc_world_step(1, 0.1f); time_goes(0.05f); }
    ASSERT(slot_of("Followed"));
    ASSERT_EQ_INT(away, g_peers.peers[slot_of("Followed")].ship.place);
    /* Making "the player" anew there moves neither the start nor the players. */
    ASSERT(slot_of("AtHome"));
    ASSERT_EQ_INT(0, g_peers.peers[slot_of("AtHome")].ship.place);
    ASSERT_EQ_INT(away, g_peers.peers[slot_of("Beside")].ship.place);
    /* A nebula round the lead captain: the mission hears of it, and of the burning. */
    ASSERT_EQ_INT(0, slot_of("Cloud"));
    bc_nebula_t *cloud = &g_world.nebulae[g_world.nebula_count++];
    memset(cloud, 0, sizeof(*cloud));
    cloud->place = g_peers.peers[1].ship.place;
    cloud->sphere_count = 1;
    cloud->centre[0] = g_peers.peers[1].ship.pos;
    cloud->radius[0] = 5.0f;
    cloud->shield_damage = 1.0f;
    time_goes(0.5f);
    ASSERT(slot_of("Cloud"));
    ASSERT(slot_of("Singed"));
    /* One that goes the moment it hears of the nebula does not go on to burn there. */
    const int doomed = slot_of("Doomed");
    ASSERT(doomed);
    cloud->centre[0] = g_peers.peers[doomed].ship.pos;
    time_goes(1.5f);
    ASSERT_EQ_INT(0, slot_of("Doomed"));
    ASSERT_EQ_INT(0, slot_of("Ghost"));
    g_world.nebula_count--;
    /* Who joins is told the map as with no script, and nothing of the story stops at it. */
    forget();
    ASSERT(bc_script_mission_tell(2, 1, 8, -1, 0));
    ASSERT_EQ_INT(BC_MSG_MISSION_INIT, g_peers.peers[2].reliable_out.first->data[5]);
    time_goes(1.0f);
    ASSERT_EQ_INT(0, ends(1));
    /* Another captain does not begin it again, and it goes on when the first has gone. */
    gets_ship(2);
    g_peers.peers[1].state = PEER_EMPTY;
    g_peers.peers[1].has_ship = false;
    time_goes(2.0f);
    ASSERT(!bc_script_mission_deserted());
    ASSERT(slot_of("Guard"));
    /* When the last has gone it starts over, and waits. */
    g_peers.peers[2].state = PEER_EMPTY;
    g_peers.peers[2].has_ship = false;
    ASSERT(bc_script_mission_deserted());
    forget();
    bc_next_round_tick(0.1f);
    time_goes(2.0f);
    ASSERT(!bc_script_mission_deserted());
    ASSERT_EQ_INT(0, slot_of("Guard"));
    g_peers.peers[1].state = PEER_IN_GAME;
    gets_ship(1);
    ASSERT(slot_of("Guard"));
    bc_script_mission_stop();
    forget();
}

int main(void)
{
    run_test_the_story_waits_for_its_captains_then_runs_to_its_end();
    run_test_one_who_joins_in_the_wait_gets_one_goal();
    run_test_one_who_joins_the_fight_is_told_where_it_stands();
    run_test_a_story_can_be_lost();
    run_test_a_plot_that_needs_a_ship_safe_from_harm_stops_the_mission();
    run_test_a_campaign_mission_begins_with_its_first_captain();
    printf("%d/%d passed\n", test_pass, test_count);
    return test_fail ? 1 : 0;
}
