/* A mission whose rules are its script's: what the script sees, and what comes of it. The
 * mission here is ours, with the server's own code around it and the stock ships. */
#include "test_util.h"
#include "script_compiler.h"
#include "openbc/server_handshake.h"
#include "openbc/checksum.h"
#include "openbc/client_fix.h"
#include "openbc/client_transport.h"
#include "openbc/handshake.h"
#include "openbc/ship_power.h"
#include "openbc/torpedo_tracker.h"
#include "openbc/viewer_update.h"
#include "openbc/world.h"
#include "openbc/movement.h"
#include <math.h>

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

#define FOLDER "test_script_mission_data"
#define FIRST  (BC_BASE_SLOT + 1)
enum { LIST_MESSAGE = 0x42 };

/* A depot stands 30 away from everything, two raiders come 5 seconds after it and three
 * more 5 seconds after the last of those has blown up. A player's loss takes 10 from the
 * limit, and below 10 it is over. */
static const char FIRST_HALF[] =
    "import App\n"
    "import loadspacehelper\n"
    "import MissionLib\n"
    "import DynamicMusic\n"
    "import WavesMenus\n"
    "import Orders\n"
    "import Multiplayer.MissionShared\n"
    "import Multiplayer.MissionMenusShared\n"
    "shared = Multiplayer.MissionShared\n"
    "windows = Multiplayer.MissionMenusShared\n"
    "ET_NEXT = App.Mission_GetNextEventType()\n"
    "LIST = App.MAX_MESSAGE_TYPES + 23\n"
    "raiders = None\n"
    "players = None\n"
    "ids = []\n"
    "left = 0\n"
    "wave = 0\n"
    "score = {}\n"
    "hurt = {}\n"
    "teams = {}\n"
    "seen = []\n"
    "def Tell(action, what, more):\n"
    "\tseen.append('told ' + what)\n"
    "\tif more: PutOff(what + '+', more - 1, 1)\n"
    "\treturn 0\n"
    "def Trips(action): return action.nothing + None\n"
    "def PutOff(what, more, seconds):\n"
    "\tline = App.TGSequence_Create()\n"
    "\tline.AppendAction(App.TGScriptAction_Create('Actions.CameraScriptActions', 'Look', 1))\n"
    "\tline.AppendAction(App.TGScriptAction_Create(__name__, 'Trips'))\n"
    "\tline.AppendAction(App.TGScriptAction_Create(__name__, 'Tell', what, more), seconds)\n"
    "\tline.SetAnythingElse(1)\n"
    "\tline.Play()\n"
    "def Initialize(mission):\n"
    "\tglobal raiders, players\n"
    "\tshared.Start(mission)\n"
    "\tWavesMenus.BuildWavesMenus()\n"
    "\tevents = App.g_kEventManager\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_OBJECT_EXPLODING, mission, __name__ + '.Lost')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_OBJECT_DESTROYED, mission, __name__ + '.Gone')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_WEAPON_HIT, mission, __name__ + '.Hit')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_OBJECT_CREATED_NOTIFY, mission, __name__ + '.Made')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_NEW_PLAYER_IN_GAME, mission, __name__ + '.Joined')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_NETWORK_DELETE_PLAYER, mission, __name__ + '.Left')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_NETWORK_MESSAGE_EVENT, mission, __name__ + '.Said')\n"
    "\traiders = App.ObjectGroupWithInfo()\n"
    "\tplayers = App.ObjectGroupWithInfo()\n"
    "def CreateStarbase():\n"
    "\tplace = shared.g_pStartingSet\n"
    "\tbase = loadspacehelper.CreateShip('FedStarbase', place, 'Depot', '')\n"
    "\tat = App.TGPoint3()\n"
    "\tat.SetXYZ(0.0, 0.0, 0.0)\n"
    "\twhile not place.IsLocationEmptyTG(at, 30.0, 1): at.SetX(at.GetX() + 10)\n"
    "\tbase.SetTranslate(at)\n"
    "\tbase.UpdateNodeOnly()\n"
    "\tplayers.AddName(base.GetName())\n"
    "\tbase.SetAI(Orders.CreateAI(base))\n"
    "\tMissionLib.CreateTimer(ET_NEXT, __name__ + '.Wave', App.g_kUtopiaModule.GetGameTime() + 5, 0, 0)\n"
    "def Message(kind):\n"
    "\tstream = App.TGBufferStream()\n"
    "\tstream.OpenBuffer(256)\n"
    "\tstream.WriteChar(chr(kind))\n"
    "\treturn stream\n"
    "def Send(stream, to = 0):\n"
    "\tmessage = App.TGMessage_Create()\n"
    "\tmessage.SetGuaranteed(1)\n"
    "\tmessage.SetDataFromStream(stream)\n"
    "\tnet = App.g_kUtopiaModule.GetNetwork()\n"
    "\tif to: net.SendTGMessage(to, message)\n"
    "\telse: net.SendTGMessageToGroup('NoMe', message)\n"
    "\tstream.CloseBuffer()\n"
    "def Wave(it, event):\n"
    "\tglobal ids, left, wave\n"
    "\twave = wave + 1\n"
    "\tMissionLib.TextBanner(None, App.TGString('Wave'), 0, 0.2, 3.0, 20, 1)\n"
    "\tcome = []\n"
    "\tids = []\n"
    "\tfor i in range(wave + 1):\n"
    "\t\tship = loadspacehelper.CreateShip('Galor', shared.g_pStartingSet, 'Raider %d' % (i + wave * wave), '')\n"
    "\t\traiders.AddName(ship.GetName())\n"
    "\t\tcome.append(ship)\n"
    "\t\tids.append(ship.GetObjID())\n"
    "\tleft = len(ids)\n"
    "\tstream = Message(LIST)\n"
    "\tstream.WriteInt(wave)\n"
    "\tfor i in ids: stream.WriteLong(i)\n"
    "\tSend(stream)\n"
    "\tfor ship in come:\n"
    "\t\tat = App.TGPoint3()\n"
    "\t\tat.SetXYZ(500 + App.g_kSystemWrapper.GetRandomNumber(9), 100 * wave, 5)\n"
    "\t\tship.SetTranslate(at)\n"
    "\t\tship.SetAI(Orders.CreateAI(ship))\n"
    "";
static const char OTHER_HALF[] =
    "def Made(it, event):\n"
    "\tship = App.ShipClass_Cast(event.GetDestination())\n"
    "\tif ship.IsPlayerShip():\n"
    "\t\tplayers.AddName(ship.GetName())\n"
    "\tseen.append(ship.GetName())\n"
    "def Hit(it, event):\n"
    "\tship = App.ShipClass_Cast(event.GetDestination())\n"
    "\twho = event.GetFiringPlayerID()\n"
    "\tif App.IsNull(ship) or not who: return\n"
    "\tif event.GetDamage() == 666.0:\n"
    "\t\twhile 1: pass\n"
    "\tif not hurt.has_key(who): hurt[who] = [0.0, 0.0]\n"
    "\thurt[who][event.IsHullHit()] = hurt[who][event.IsHullHit()] + event.GetDamage()\n"
    "def Lost(it, event):\n"
    "\tglobal left\n"
    "\tship = App.ShipClass_Cast(event.GetDestination())\n"
    "\twho = event.GetFiringPlayerID()\n"
    "\tif who: score[who] = score.get(who, 0) + 1\n"
    "\tif ship.GetObjID() in ids:\n"
    "\t\tleft = left - 1\n"
    "\t\tif not left: MissionLib.CreateTimer(ET_NEXT, __name__ + '.Wave', App.g_kUtopiaModule.GetGameTime() + 5, 0, 0)\n"
    "\telif ship.IsPlayerShip(): WavesMenus.g_iFragLimit = WavesMenus.g_iFragLimit - 10\n"
    "\tstream = Message(App.MAX_MESSAGE_TYPES + 11)\n"
    "\tstream.WriteLong(who)\n"
    "\tif who:\n"
    "\t\tstream.WriteLong(score[who])\n"
    "\t\tstream.WriteLong(score[who] * 100)\n"
    "\tstream.WriteLong(ship.GetNetPlayerID())\n"
    "\tstream.WriteLong(1)\n"
    "\tstream.WriteChar(chr(0))\n"
    "\tSend(stream)\n"
    "\tif WavesMenus.g_iFragLimit < 10: shared.EndGame(2)\n"
    "def Gone(it, event):\n"
    "\tship = App.ShipClass_Cast(event.GetDestination())\n"
    "\tseen.append('-' + ship.GetName())\n"
    "def Joined(it, event): seen.append('in %d' % event.GetPlayerID())\n"
    "def Left(it, event): seen.append('out %d' % event.GetPlayerID())\n"
    "def Said(it, event):\n"
    "\tstream = event.GetMessage().GetBufferStream()\n"
    "\tkind = ord(stream.ReadChar())\n"
    "\tif kind == App.MAX_MESSAGE_TYPES + 22:\n"
    "\t\twho = stream.ReadLong()\n"
    "\t\tteams[who] = ord(stream.ReadChar())\n"
    "\t\tApp.g_kUtopiaModule.GetNetwork().SendTGMessageToGroup('NoMe', event.GetMessage().Copy())\n"
    "def InitNetwork(who):\n"
    "\tstream = Message(App.MAX_MESSAGE_TYPES + 10)\n"
    "\tstream.WriteChar(chr(windows.g_iPlayerLimit))\n"
    "\tstream.WriteChar(chr(windows.g_iSystem))\n"
    "\tif windows.g_iTimeLimit == -1: stream.WriteChar(chr(255))\n"
    "\telse:\n"
    "\t\tstream.WriteChar(chr(windows.g_iTimeLimit))\n"
    "\t\tstream.WriteInt(shared.g_iTimeLeft + int(App.g_kUtopiaModule.GetGameTime()))\n"
    "\tstream.WriteChar(chr(WavesMenus.g_iFragLimit))\n"
    "\tSend(stream, who)\n";
static bool g_menu_asks;
static const char MENUS_THAT_ASK[] =
    "g_iFragLimit = 25\n"
    "def BuildWavesMenus(): raise 'windows'\n"
    "def myObjectDestroyedHandler(it, event): event.GetDestination().IsTypeOf(1)\n";
static const char MENUS[] =
    "g_iFragLimit = 25\n"
    "def BuildWavesMenus(): raise 'windows'\n";     /* the server has none */
static const char SHARED[] =
    "import App\n"
    "g_pStartingSet = None\n"
    "g_iTimeLeft = 0\n"
    "g_pDatabase = None\n"
    "def Start(mission):\n"
    "\tglobal g_pDatabase\n"
    "\timport MissionMenusShared\n"
    "\tMissionMenusShared.g_pInfoPane = None\n"
    "\tg_pDatabase = App.g_kLocalizationManager.Load('data/some.tgl')\n"
    "\tApp.SortedRegionMenu_GetWarpButton().AddPythonFuncHandlerForInstance(App.ET_WARP_BUTTON_PRESSED, 'no')\n"
    "def EndGame(why):\n"
    "\tstream = App.TGBufferStream()\n"
    "\tstream.OpenBuffer(16)\n"
    "\tstream.WriteChar(chr(App.MAX_MESSAGE_TYPES + 13))\n"
    "\tstream.WriteInt(why)\n"
    "\tmessage = App.TGMessage_Create()\n"
    "\tmessage.SetDataFromStream(stream)\n"
    "\tApp.g_kUtopiaModule.GetNetwork().SendTGMessage(0, message)\n";
static const char ORDERS[] =
    "import App\n"
    "import AI.Compound.StarbaseAttack\n"
    "def CreateAI(ship):\n"
    "\tif ship.GetName() != 'Depot': return App.PlainAI_Create(ship, 'Stay')\n"
    "\tfires = AI.Compound.StarbaseAttack.CreateAI(ship, App.ObjectGroup_FromModule("
    "'Multiplayer.Episode.Waves.Waves', 'raiders'))\n"
    "\twait = App.ConditionalAI_Create(ship, 'Wait')\n"
    "\twait.SetContainedAI(fires)\n"
    "\twait.AddCondition(App.ConditionScript_Create('Conditions.ConditionTimer', 'ConditionTimer', 7, 0))\n"
    "\treturn wait\n";

/* Orders of our own: a clock as a condition, one that flies to a ship, one that jumps there, and
 * two whose work the server does by the names of their classes */
static const char CLOCK[] =
    "import App\n"
    "class ConditionTimer:\n"
    "\tdef __init__(self, code, after, active = 1):\n"
    "\t\tself.code = code\n"
    "\t\tself.handler = App.TGPythonInstanceWrapper()\n"
    "\t\tself.handler.SetPyWrapper(self)\n"
    "\t\tkind = App.UtopiaModule_GetNextEventType()\n"
    "\t\tself.handler.AddPythonMethodHandlerForInstance(kind, 'Rings')\n"
    "\t\tevent = App.TGEvent_Create()\n"
    "\t\tevent.SetEventType(kind)\n"
    "\t\tevent.SetDestination(self.handler)\n"
    "\t\ttimer = App.TGTimer_Create()\n"
    "\t\ttimer.SetEvent(event)\n"
    "\t\ttimer.SetTimerStart(App.g_kUtopiaModule.GetGameTime() + after)\n"
    "\t\ttimer.SetDelay(0)\n"
    "\t\ttimer.SetDuration(0)\n"
    "\t\tApp.g_kTimerManager.AddTimer(timer)\n"
    "\tdef Rings(self, event):\n"
    "\t\tself.code.SetStatus(1)\n"
    "kept = []\n"
    "class Sees:\n"
    "\tdef __init__(self, code, own, other):\n"
    "\t\tself.code = code\n"
    "\t\tself.handler = App.TGPythonInstanceWrapper()\n"
    "\t\tself.handler.SetPyWrapper(self)\n"
    "\t\tkind = App.UtopiaModule_GetNextEventType()\n"
    "\t\tself.handler.AddPythonMethodHandlerForInstance(kind, 'Near')\n"
    "\t\tcheck = App.ProximityCheck_Create(kind, self.handler)\n"
    "\t\tcheck.SetRadius(1000000.0)\n"
    "\t\tcheck.AddObjectToCheckList(other, App.ProximityCheck.TT_INSIDE)\n"
    "\t\town.AttachObject(check)\n"
    "\t\tkept[:] = [check, self.handler, kind]\n"
    "\tdef Near(self, event):\n"
    "\t\timport AI.PlainAI.Go\n"
    "\t\tAI.PlainAI.Go.log.append('near')\n"
    "\t\tkept[0].SetTriggerType(event.GetObject(), App.ProximityCheck.TT_OUTSIDE)\n"
    "class Never:\n"
    "\tdef __init__(self, code): self.code = code\n"
    "class Leaves:\n"
    "\tdef __init__(self, code):\n"
    "\t\tself.code = code\n"
    "\t\tself.handler = App.TGPythonInstanceWrapper()\n"
    "\t\tself.handler.SetPyWrapper(self)\n"
    "\t\tApp.g_kEventManager.AddBroadcastPythonMethodHandler(App.ET_EXITED_SET, self.handler, 'Left')\n"
    "\tdef Left(self, event):\n"
    "\t\timport AI.PlainAI.Go\n"
    "\t\tAI.PlainAI.Go.log.append(event.GetDestination().GetName() + ' left')\n"
    "\t\tself.code.SetStatus(1)\n";
static const char GO[] =
    "import App\n"
    "log = []\n"
    "turns = []\n"
    "class Go:\n"
    "\tdef __init__(self, code):\n"
    "\t\tself.code = code\n"
    "\t\tself.target = None\n"
    "\t\tcode.RegisterExternalFunction('SetTarget', {'Name': 'SetTarget'})\n"
    "\t\tcode.RegisterExternalFunction('UsingWeaponType', {'Name': 'Uses'})\n"
    "\tdef Uses(self, weapons):\n"
    "\t\tlog.append('uses %d' % len(weapons))\n"
    "\t\tif turns: turns.pop().SetTarget('Nobody')\n"
    "\tdef SetTarget(self, name):\n"
    "\t\tlog.append(self.code.GetShip().GetName() + ' to ' + name)\n"
    "\t\tself.target = name\n"
    "\tdef Activate(self): log.append('active')\n"
    "\tdef GetNextUpdateTime(self): return 0.2\n"
    "\tdef Update(self):\n"
    "\t\tship = self.code.GetShip()\n"
    "\t\tto = App.ShipClass_GetObject(ship.GetContainingSet(), self.target)\n"
    "\t\tif not to: return App.ArtificialIntelligence.US_DORMANT\n"
    "\t\tship.TurnTowardLocation(to.GetWorldLocation())\n"
    "\t\tship.SetImpulse(1.0, App.TGPoint3_GetModelForward(), App.PhysicsObjectClass.DIRECTION_MODEL_SPACE)\n"
    "\t\treturn App.ArtificialIntelligence.US_ACTIVE\n";
static const char JUMP[] =
    "import App\n"
    "goal = []\n"
    "class Jump:\n"
    "\tdef __init__(self, code): self.code = code\n"
    "\tdef GetNextUpdateTime(self): return 0.2\n"
    "\tdef Update(self):\n"
    "\t\tship = self.code.GetShip()\n"
    "\t\tto = App.ShipClass_GetObject(ship.GetContainingSet(), 'Depot')\n"
    "\t\tif goal: to = goal[0]\n"
    "\t\tif ship.InSystemWarp(to, 60.0): return App.ArtificialIntelligence.US_ACTIVE\n"
    "\t\treturn App.ArtificialIntelligence.US_DONE\n";
static const char BEFORE[] =
    "import App\n"
    "class SelectTarget:\n"
    "\tdef __init__(self, group):\n"
    "\t\tself.pTargetGroup = group\n"
    "\t\tself.sCurrentTarget = None\n"
    "class AvoidObstacles:\n"
    "\tdef __init__(self): pass\n"
    "class ManagePower:\n"
    "\tdef __init__(self, saves): self.bConservePower = saves\n"
    "class FireScript:\n"
    "\tdef __init__(self, ship, target):\n"
    "\t\tself.ship = ship\n"
    "\t\tself.sTarget = target\n"
    "\t\tself.lWeapons = [ship.GetTorpedoSystem(), ship.GetPhaserSystem(), ship.GetPulseWeaponSystem()]\n"
    "\t\tself.lTargetSubsystems = []\n"
    "\t\tself.fMaxFiringRange = 1e20\n"
    "\t\tself.fFireDotThreshold = 0.98\n"
    "\t\tself.bEnabled = self.bCallUsingWeaponTypeFunc = self.bAttackDisabledSubsystems = 1\n"
    "\t\tself.bAttackIfNoSubsystemsLeft = self.bHighPower = self.bChangePowerSetting = 1\n"
    "\tdef CodeAISet(self): self.pCodeAI.RegisterExternalFunction('SetTarget', {'Name': 'SetTarget'})\n"
    "\tdef SetTarget(self, name):\n"
    "\t\tto = App.ShipClass_GetObject(App.SetClass_GetNull(), self.sTarget)\n"
    "\t\tfor w in self.lWeapons: w.StopFiringAtTarget(to)\n"
    "\t\tself.sTarget = name\n";
static const char FLY[] =
    "import App\n"
    "import AI.Preprocessors\n"
    "import AI.PlainAI.Go\n"
    "log = AI.PlainAI.Go.log\n"
    "def ship(name): return App.ShipClass_GetObject(App.SetClass_GetNull(), name)\n"
    "def plain(s, what, target = None):\n"
    "\torder = App.PlainAI_Create(s, what)\n"
    "\torder.SetScriptModule(what)\n"
    "\tif target: order.GetScriptInstance().SetTarget(target)\n"
    "\treturn order\n"
    "def before(s, what, order):\n"
    "\tfirst = App.PreprocessingAI_Create(s, 'before')\n"
    "\tfirst.SetPreprocessingMethod(what, 'Update')\n"
    "\tfirst.SetContainedAI(order)\n"
    "\treturn first\n"
    "def Passes(): ship('Raider 1').SetCollisionsOn(0)\n"
    "def Solid(): ship('Raider 1').SetCollisionsOn(1)\n"
    "def Through(): ship('Raider 1').EnableCollisionsWith(ship('Raider 2'), 0)\n"
    "def Against(): ship('Raider 2').EnableCollisionsWith(ship('Raider 1'), 1)\n"
    "def Unhurt(): ship('Raider 1').DisableCollisionDamage(1)\n"
    "def Later():\n"
    "\timport Multiplayer.Episode.Waves.Waves\n"
    "\tmission = Multiplayer.Episode.Waves.Waves\n"
    "\tdel mission.seen[:]\n"
    "\tmission.PutOff('a', 2, 5)\n"
    "def Many():\n"
    "\tfor i in range(3000): App.TGSequence_Create()\n"
    "def Sides():\n"
    "\tship('Raider 1').SetNetPlayerID(-1)\n"
    "\tship('Raider 2').SetNetPlayerID(-2)\n"
    "def Listens():\n"
    "\timport MissionLib\n"
    "\tApp.g_kEventManager.AddBroadcastPythonFuncHandler(App.ET_OBJECT_COLLISION, MissionLib.GetMission(), __name__ + '.Met')\n"
    "def Met(it, event):\n"
    "\ta, b = App.ShipClass_Cast(event.GetSource()), App.ShipClass_Cast(event.GetDestination())\n"
    "\tlog.append('%s into %s, %d point, %d' % (a.GetName(), b.GetName(), event.GetNumPoints(), event.GetCollisionForce() > 0 and event.GetPoint(0).x > 4000))\n"
    "\tb.GetHull().SetCondition(b.GetHull().GetCondition() - 100.0)\n"
    "def Breaks(): ship('Raider 1').DestroySystem(ship('Raider 1').GetHull())\n"
    "def Goes(): \n"
    "\ts = ship('Raider 1')\n"
    "\ts.SetAI(plain(s, 'Go', 'Depot'))\n"
    "has = []\n"
    "def Has():\n"
    "\tit = ship('Raider 1').GetAI()\n"
    "\tif it: has.append('one')\n"
    "\telse: has.append('none')\n"
    "def Stops(): ship('Raider 1').ClearAI()\n"
    "def Waits():\n"
    "\ts = ship('Raider 1')\n"
    "\torder = App.ConditionalAI_Create(s, 'Wait')\n"
    "\torder.SetContainedAI(plain(s, 'Go', 'Depot'))\n"
    "\torder.AddCondition(App.ConditionScript_Create('Conditions.ConditionTimer', 'ConditionTimer', 3.0))\n"
    "\torder.SetEvaluationFunction(rung)\n"
    "\ts.SetAI(order)\n"
    "def Watches(name):\n"
    "\ts = ship(name)\n"
    "\torder = App.ConditionalAI_Create(s, 'Watch')\n"
    "\torder.SetContainedAI(plain(s, 'Go'))\n"
    "\torder.AddCondition(App.ConditionScript_Create('Conditions.ConditionTimer', 'Leaves'))\n"
    "\torder.SetEvaluationFunction(rung)\n"
    "\ts.SetAI(order)\n"
    "def Watch():\n"
    "\tWatches('Raider 1')\n"
    "\tWatches('Raider 2')\n"
    "def rung(yes):\n"
    "\tif yes: return App.ArtificialIntelligence.US_ACTIVE\n"
    "\treturn App.ArtificialIntelligence.US_DORMANT\n"
    "group = App.ObjectGroup()\n"
    "def Picks():\n"
    "\tgroup.AddName('Pilot 1')\n"
    "\tgroup.AddName('Pilot 2')\n"
    "\ts = ship('Raider 1')\n"
    "\ts.SetAI(before(s, AI.Preprocessors.SelectTarget(group), plain(s, 'Go')))\n"
    "def Told():\n"
    "\tt = ship('Raider 1').GetTarget()\n"
    "\tif t: log.append('at ' + t.GetName())\n"
    "\telse: log.append('at none')\n"
    "def Full():\n"
    "\tshields = ship('Pilot 2').GetShields()\n"
    "\tlog.append('%d%% and %d%%' % (100 * shields.GetShieldPercentage() + 0.5, 100 * shields.GetSingleShieldPercentage(1) + 0.5))\n"
    "def Avoids():\n"
    "\ts = ship('Raider 1')\n"
    "\ts.SetAI(before(s, AI.Preprocessors.AvoidObstacles(), plain(s, 'Go', 'Depot')))\n"
    "def Shares():\n"
    "\ts = ship('Raider 1')\n"
    "\ts.SetAI(before(s, AI.Preprocessors.ManagePower(0), plain(s, 'Go', 'Depot')))\n"
    "hunts = []\n"
    "def Hunts():\n"
    "\timport loadspacehelper\n"
    "\ts = loadspacehelper.CreateShip('Vorcha', None, 'Hunter', '')\n"
    "\tat = App.TGPoint3()\n"
    "\tat.SetXYZ(0, -400, 0)\n"
    "\ts.SetTranslate(at)\n"
    "\tstands = plain(s, 'Go')\n"
    "\tstands.GetScriptInstance().target = 'Nobody'\n"
    "\thunts.append(AI.Preprocessors.FireScript(s, 'Pilot 1'))\n"
    "\ts.SetAI(before(s, hunts[0], stands))\n"
    "def Spares(): hunts[0].SetTarget('Nobody')\n"
    "def Cloak(): return App.ShipClass_GetObject(App.SetClass_GetNull(), 'Hunter').GetCloakingSubsystem()\n"
    "def Hides(): Cloak().StartCloaking()\n"
    "def Shows(): Cloak().StopCloaking()\n"
    "def Hidden():\n"
    "\tc = Cloak()\n"
    "\tlog.append('%d%d%d%d' % (c.IsTryingToCloak(), c.IsCloaking(), c.IsCloaked(), c.IsDecloaking()))\n"
    "def Crowd():\n"                 /* as the orders of two dozen ships have */
    "\tkept = []\n"
    "\tfor i in range(2000): kept.append(App.ConditionScript_Create('Conditions.ConditionTimer', 'Never'))\n"
    "\tcreator = App.ConditionEventCreator()\n"
    "\tfor i in range(300): creator.AddCondition(kept[i])\n"
    "\tlog.append('%d at once' % len(kept))\n"
    "def Stock():\n"
    "\ttubes = hunts[0].ship.GetTorpedoSystem()\n"
    "\tlog.append('%d of %d kinds' % (tubes.GetNumAvailableTorpsToType(0), tubes.GetNumAmmoTypes()))\n"
    "\ttubes.FillAmmoType(99)\n"
    "\tfor kind in range(tubes.GetNumAmmoTypes()): tubes.FillAmmoType(kind)\n"
    /* Its fire is told of the target its order picks, though it began with another. */
    "def HuntsBoth():\n"
    "\ts = App.ShipClass_GetObject(App.SetClass_GetNull(), 'Hunter')\n"
    "\tstands = plain(s, 'Go')\n"
    "\tgroup.AddName('Pilot 2')\n"
    "\tgroup.AddName('Depot')\n"
    "\thunts.append(AI.Preprocessors.FireScript(s, 'Pilot 1'))\n"
    "\ts.SetAI(before(s, AI.Preprocessors.SelectTarget(group), before(s, hunts[-1], stands)))\n"
    "def Behind(): hunts[0].SetTarget('Pilot 2')\n"
    "def Swaps(): hunts[0].sTarget = 'Pilot 2'\n"
    "def Anew():\n"
    "\ts = App.ShipClass_GetObject(App.SetClass_GetNull(), 'Hunter')\n"
    "\thunts[0] = AI.Preprocessors.FireScript(s, 'Pilot 1')\n"
    "\ts.SetAI(before(s, hunts[0], plain(s, 'Go')))\n"
    "def Rests(): hunts[0].bEnabled = 0\n"
    "class Counts:\n"
    "\tdef Fired(self, event): log.append('fired')\n"
    "\tdef Loaded(self, event): log.append('loaded')\n"
    "def Counted():\n"
    "\tcounts = Counts()\n"
    "\tcounts.ear = App.TGPythonInstanceWrapper()\n"
    "\tcounts.ear.SetPyWrapper(counts)\n"
    "\tkept.append(counts)\n"
    "\tApp.g_kEventManager.AddBroadcastPythonMethodHandler(App.ET_TORPEDO_FIRED, counts.ear, 'Fired')\n"
    "\tApp.g_kEventManager.AddBroadcastPythonMethodHandler(App.ET_TORPEDO_RELOAD, counts.ear, 'Loaded')\n"
    /* Who hears of its weapons has it let go of its target. */
    "def Turns():\n"
    "\tAI.PlainAI.Go.turns[:] = [hunts[0]]\n"
    "\thunts[0].bCallUsingWeaponTypeFunc = 1\n"
    "def Loads():\n"
    "\ttubes = ship('Hunter').GetTorpedoSystem()\n"
    "\tfull = tubes.GetNumReady()\n"
    "\ttubes.SetAmmoType(0)\n"
    "\tempty = tubes.GetNumReady()\n"
    "\ttubes.SetAmmoType(0, 0)\n"
    "\tagain = tubes.GetNumReady()\n"
    "\ttubes.SetAmmoType(0, 1)\n"
    "\tlog.append('%d, %d, %d, %d' % (full > 0, empty, again == full, tubes.GetNumReady()))\n"
    "def Shield(): hunts[0].lTargetSubsystems = [(App.CT_SHIELD_SUBSYSTEM, 1.0)]\n"
    "def Judges():\n"
    "\thunts[0].lTargetSubsystems = []\n"
    "\thunts[0].bChooseSubsystemTargets = 1\n"
    /* Whatever a script may ask of a ship's weapons, with whatever it likes */
    "def Odd():\n"
    "\ts = App.ShipClass_GetObject(App.SetClass_GetNull(), 'Hunter')\n"
    "\tthings = [s, s.GetTorpedoSystem(), s.GetPhaserSystem(), s.GetPulseWeaponSystem(), s.GetShields(), s.GetHull()]\n"
    "\tfor whole in things[1:4]:\n"
    "\t\tfor i in (0, 1, 2, -1, 99): things.append(whole.GetChildSubsystem(i))\n"
    "\todd = [None, 0, 1, 3, 4, 255, 256, -1, 2147483647, -2147483647 - 1, 1.5, 1e38, -1e38, 1e38 * 1e300 * 1e300,\n"
    "\t\t'', 'Pilot 1', (), [], {}, App.TGPoint3(), s, things[1], things[6]]\n"
    "\tfar = App.TGPoint3()\n"
    "\tfar.SetXYZ(1e38, -1e38, 1e38)\n"
    "\todd.append(far)\n"
    "\tcalls = 0\n"
    "\tglobal odd_at\n"
    "\tname, how = odd_names[odd_at / 4], odd_at % 4\n"
    "\tfor thing in things:\n"
    "\t\ttry: f = getattr(thing, name)\n"
    "\t\texcept: continue\n"
    "\t\tfor a in odd:\n"
    "\t\t\tcalls = calls + 1\n"
    "\t\t\ttry: apply(f, ((a,), (a, 1e38), (a, far), (s, a))[how])\n"
    "\t\t\texcept: pass\n"
    "\todd_calls.append(calls)\n"
    "\todd_at = odd_at + 1\n"
    "odd_at = 0\n"
    "odd_calls = []\n"
    "odd_names = ('StartFiring', 'StopFiring', 'StopFiringAtTarget', 'IsInTargetList', 'IsFiring', 'IsTryingToFire',\n"
    "\t'SetAmmoType', 'GetAmmoType', 'GetAmmoTypeNumber', 'GetNumAvailableTorpsToType', 'SetPowerLevel', 'GetPowerLevel',\n"
    "\t'SetMode', 'GetNumReady', 'FireDumb', 'IsHittableFromLocation', 'IsTargetable', 'GetChildSubsystem')\n"
    "def OddOnes():\n"
    "\tsum = 0\n"
    "\tfor n in odd_calls: sum = sum + n\n"
    "\tlog.append('%d rounds, enough %d' % (len(odd_calls), sum > 5000))\n"
    /* And whatever may stand in the script of an order that fires */
    "def Strange():\n"
    "\tglobal odd_at\n"
    "\ts = hunts[0].ship\n"
    "\tw = [s.GetTorpedoSystem(), s.GetPhaserSystem(), s.GetPulseWeaponSystem()]\n"
    "\tcases = [('sTarget', None), ('sTarget', 5), ('sTarget', ''), ('sTarget', 'x' * 300), ('sTarget', 'Hunter'), ('sTarget', 'Starbase'),\n"
    "\t\t('lWeapons', None), ('lWeapons', 'abc'), ('lWeapons', [None, 1, 'x', ()]), ('lWeapons', w * 100), ('lWeapons', []),\n"
    "\t\t('lTargetSubsystems', None), ('lTargetSubsystems', [1, None, 'x']), ('lTargetSubsystems', [(None, None), ()]),\n"
    "\t\t('lTargetSubsystems', [(-1, 1e38), (2147483647, -1e38), (0, 0)] * 50), ('lTargetSubsystems', [(0, 1.0)] * 200),\n"
    "\t\t('fMaxFiringRange', 'far'), ('fMaxFiringRange', -1e38), ('fFireDotThreshold', None), ('fFireDotThreshold', -1e38),\n"
    "\t\t('bAttackDisabledSubsystems', 0), ('bChooseTorpsWisely', 1), ('bSmartPhasers', 1), ('bDumbFireTorps', 1), ('bDisableFirst', 1)]\n"
    "\ti = odd_at - 4 * len(odd_names)\n"
    "\todd_at = odd_at + 1\n"
    "\tif i > 0 and i <= len(cases): setattr(hunts[0], kept[0], kept[1])\n"
    "\tif i < len(cases):\n"
    "\t\tname, value = cases[i]\n"
    "\t\tkept[:] = [name, getattr(hunts[0], name, 0)]\n"
    "\t\tsetattr(hunts[0], name, value)\n"
    "\telse: log.append('all')\n"
    "kept = []\n"
    "def Friends():\n"
    "\timport MissionLib\n"
    "\tfor name in ('Hunter', 'Raider 1'): MissionLib.GetMission().GetEnemyGroup().AddName(name)\n"
    "def Twice():\n"
    "\timport loadspacehelper\n"
    "\tfor name in ('Raider 1', 'Alpha', 'Raider 9'):\n"
    "\t\tif loadspacehelper.CreateShip('Galor', None, name, ''): log.append('made ' + name)\n"
    "\t\telse: log.append('no ' + name)\n"
    "def Rules():\n"
    "\tfor most in (65, 1000, 2147483647, -1, 3):\n"
    "\t\tlogic = App.FuzzyLogic()\n"
    "\t\ttry: logic.SetMaxRules(most)\n"
    "\t\texcept: log.append('no')\n"
    "\t\tn = 0\n"
    "\t\tfor i in range(300):\n"
    "\t\t\tif logic.AddRule(1, 2, 1.0) >= 0: n = n + 1\n"
    "\t\tlogic.SetPercentageInSet(1, 0.5)\n"
    "\t\tlog.append('%d %d' % (n, logic.GetResultBySet(2) * 2))\n"
    "def Deletes():\n"
    "\tApp.Game_GetCurrentGame().DeleteObjectFromGame(ship('Raider 1'))\n"
    "\tif ship('Raider 1'): log.append('still there')\n"
    "\telse: log.append('deleted')\n"
    /* Conditions only something that sends an event has */
    "def Creates():\n"
    "\tfor i in range(40):\n"
    "\t\tcreator = App.ConditionEventCreator()\n"
    "\t\tcreator.AddCondition(App.ConditionScript_Create('Conditions.ConditionTimer', 'Never'))\n"
    "\tjunk = 'x' * 400000\n"
    "\tcreated.append(1)\n"
    "created = []\n"
    "def Sees():\n"
    "\ts = ship('Raider 1')\n"
    "\torder = App.ConditionalAI_Create(s, 'Watch')\n"
    "\torder.SetContainedAI(plain(s, 'Go'))\n"
    "\torder.AddCondition(App.ConditionScript_Create('Conditions.ConditionTimer', 'Sees', s, ship('Pilot 1')))\n"
    "\torder.SetEvaluationFunction(rung)\n"
    "\ts.SetAI(order)\n"
    "class Other:\n"
    "\tdef Near(self, event): log.append('near again')\n"
    "other = Other()\n"
    "def SeesAgain():\n"
    "\timport Conditions.ConditionTimer\n"
    "\tcheck, handler, kind = Conditions.ConditionTimer.kept\n"
    "\thandler.SetPyWrapper(other)\n"
    "\thandler.AddPythonMethodHandlerForInstance(kind, 'Near')\n"
    "\tcheck.SetTriggerType(ship('Pilot 1'), App.ProximityCheck.TT_INSIDE)\n"
    "\tship('Raider 1').AttachObject(check)\n"
    "def Created(): log.append('%d times' % len(created))\n"
    "def JumpsToRock():\n"
    "\ts = ship('Raider 1')\n"
    "\ts.SetAI(plain(s, 'Jump'))\n"
    "\tspace = s.GetContainingSet().GetProximityManager()\n"
    "\tat = App.TGPoint3()\n"
    "\tat.SetXYZ(3000, 900, 5)\n"
    "\tnear = space.GetNearObjects(at, 10.0)\n"
    "\trock = space.GetNextObject(near)\n"
    "\tAI.PlainAI.Jump.goal.append(rock)\n"
    "def Jumps():\n"
    "\ts = ship('Raider 1')\n"
    "\ts.SetAI(plain(s, 'Jump'))\n"
    "def Builds():\n"
    "\ts = ship('Raider 1')\n"
    "\torder = App.BuilderAI_Create(s, 'Builder', __name__)\n"
    "\torder.AddAIBlock('Go', 'BuildGo')\n"
    "\torder.AddDependencyObject('Go', 'name', 'Depot')\n"
    "\torder.AddAIBlock('Wrap', 'BuildWrap')\n"
    "\torder.AddDependency('Wrap', 'Go')\n"
    "\ts.SetAI(order)\n"
    "def BuildGo(s, name): return plain(s, 'Go', name)\n"
    "def BuildWrap(s, go):\n"
    "\tlog.append('built')\n"
    "\torder = App.SequenceAI_Create(s, 'Wrap')\n"
    "\torder.AddAI(go)\n"
    "\treturn order\n"
    "def Fails():\n"
    "\ts = ship('Raider 1')\n"
    "\torder = App.PlainAI_Create(s, 'Wrong')\n"
    "\torder.SetScriptInstance(Wrong())\n"
    "\ts.SetAI(order)\n"
    "class Wrong:\n"
    "\tdef Update(self): return nobody\n";

/* An object that waits for things, as the conditions of the game's orders do */
static const char EAR[] =
    "import App\n"
    "heard = []\n"
    "ears = {}\n"
    "OWN = App.UtopiaModule_GetNextEventType()\n"
    "LEVEL = App.UtopiaModule_GetNextEventType()\n"
    "NEAR = App.UtopiaModule_GetNextEventType()\n"
    "class Ear:\n"
    "\tdef __init__(self, name):\n"
    "\t\tself.name = name\n"
    "\t\tself.handler = App.TGPythonInstanceWrapper()\n"
    "\t\tself.handler.SetPyWrapper(self)\n"
    "\tdef own(self, how): self.handler.AddPythonMethodHandlerForInstance(OWN, how)\n"
    "\tdef all(self, kind, how, about = None):\n"
    "\t\tApp.g_kEventManager.AddBroadcastPythonMethodHandler(kind, self.handler, how, about)\n"
    "\tdef event(self, kind, number = 0):\n"
    "\t\tevent = App.TGFloatEvent_Create()\n"
    "\t\tevent.SetEventType(kind)\n"
    "\t\tevent.SetDestination(self.handler)\n"
    "\t\tevent.SetFloat(number)\n"
    "\t\treturn event\n"
    "\tdef send(self): App.g_kEventManager.AddEvent(self.event(OWN))\n"
    "\tdef clock(self, at, every, until):\n"
    "\t\ttimer = App.TGTimer_Create()\n"
    "\t\ttimer.SetEvent(self.event(OWN))\n"
    "\t\ttimer.SetTimerStart(App.g_kUtopiaModule.GetGameTime() + at)\n"
    "\t\ttimer.SetDelay(every)\n"
    "\t\ttimer.SetDuration(until)\n"
    "\t\tApp.g_kTimerManager.AddTimer(timer)\n"
    "\t\treturn timer.GetObjID()\n"
    "\tdef look(self, every):\n"
    "\t\tself.process = App.PythonMethodProcess()\n"
    "\t\tself.process.SetInstance(self)\n"
    "\t\tself.process.SetFunction('Look')\n"
    "\t\tself.process.SetDelay(every)\n"
    "\t\tself.process.SetPriority(App.TimeSliceProcess.LOW)\n"
    "\tdef say(self, what): heard.append(self.name + what)\n"
    "\tdef Look(self, left): self.say(' looks')\n"
    "\tdef One(self, event): self.say(' one')\n"
    "\tdef Two(self, event):\n"
    "\t\tself.say(' two')\n"
    "\t\tself.handler.CallNextHandler(event)\n"
    "\tdef Level(self, event): self.say(' %d%%' % int(event.GetFloat() * 100 + 0.5))\n"
    "\tdef Of(self, event): self.say(' ' + event.GetDestination().GetName())\n"
    "\tdef Part(self, event): self.say(' %s of %s' % (event.GetSource().GetName(), event.GetDestination().GetName()))\n"
    "\tdef Near(self, event): self.say(' near ' + event.GetObject().GetName())\n"
    "";
static const char EAR_CALLS[] =
    "def ship(name): return App.ShipClass_GetObject(App.SetClass_GetNull(), name)\n"
    "def Events():\n"
    "\ta = ears['a'] = Ear('a')\n"
    "\ta.own('One')\n"
    "\ta.own('Two')\n"
    "\tb = ears['b'] = Ear('b')\n"
    "\tb.all(OWN, 'One')\n"
    "\tb.all(OWN, 'Two', b.handler)\n"             /* about another, so never */
    "\ta.send()\n"
    "\theard.append('sent')\n"
    "def Forget():\n"
    "\tdel ears['b']\n"
    "\tears['a'].send()\n"
    "def Clocks():\n"
    "\ta = ears['a'] = Ear('a')\n"
    "\ta.own('One')\n"
    "\ta.clock(1.0, 1.0, -1.0)\n"
    "\tb = ears['b'] = Ear('b')\n"
    "\tb.own('One')\n"
    "\tb.clock(0.5, 0, 0)\n"
    "\tears['id'] = a.clock(0.7, 0, 0)\n"
    "\tApp.g_kTimerManager.DeleteTimer(ears['id'])\n"
    "def Looks():\n"
    "\tears['a'] = Ear('a')\n"
    "\tears['a'].look(1.0)\n"
    "def LooksNoMore(): ears['a'].process = None\n"
    "def Limits():\n"
    "\ta = ears['a'] = Ear('a')\n"
    "\ta.handler.AddPythonMethodHandlerForInstance(LEVEL, 'Level')\n"
    "\tmain = ship('Pilot 1').GetPowerSubsystem()\n"
    "\tw = main.GetMainBatteryWatcher()\n"
    "\tw.AddRangeCheck(0.5, App.FloatRangeWatcher.FRW_BOTH, a.event(LEVEL))\n"
    "\tw.AddRangeCheck(0.25, App.FloatRangeWatcher.FRW_BELOW, a.event(LEVEL))\n"
    "\tw.RemoveRangeCheck(w.AddRangeCheck(0.4, App.FloatRangeWatcher.FRW_BOTH, a.event(LEVEL)))\n"
    "def Parts():\n"
    "\ta = ears['a'] = Ear('a')\n"
    "\ta.all(App.ET_SUBSYSTEM_DISABLED, 'Part', ship('Pilot 1'))\n"
    "\ta.all(App.ET_SUBSYSTEM_OPERATIONAL, 'Part', ship('Pilot 1'))\n"
    "\ta.all(App.ET_EXITED_SET, 'Of')\n"
    "def AboutOne():\n"
    "\ta = ears['a'] = Ear('a')\n"
    "\ta.all(App.ET_DELETE_OBJECT_PUBLIC, 'Of', ship('Raider 1'))\n"
    "\ta.all(0, 'Of', ship('Raider 2'))\n"                 /* there is no such event */
    "def Litter():\n"
    "\tfor i in range(400): ship('Raider 2')\n"
    "def Nears():\n"
    "\ta = ears['a'] = Ear('a')\n"
    "\ta.handler.AddPythonMethodHandlerForInstance(NEAR, 'Near')\n"
    "\tcheck = App.ProximityCheck_Create(NEAR, a.handler)\n"
    "\tcheck.SetRadius(100.0)\n"
    "\tcheck.SetIgnoreObjectSize(1)\n"
    "\tcheck.AddObjectToCheckList(ship('Pilot 2'), App.ProximityCheck.TT_INSIDE)\n"
    "\tship('Pilot 1').AttachObject(check)\n"
    "\tears['check'] = check\n"
    "def NearsAgain(): ship('Pilot 1').AttachObject(ears['check'])\n"
    "def Ask():\n"
    "\ts = ship('Pilot 1')\n"
    "\theard.append('%d' % s.GetShipProperty().GetSpecies())\n"
    "\tit = s.StartGetSubsystemMatch(App.CT_WEAPON_SYSTEM)\n"
    "\tone = s.GetNextSubsystemMatch(it)\n"
    "\twhile one:\n"
    "\t\theard.append('%s %d' % (one.GetName(), one.GetNumChildSubsystems()))\n"
    "\t\tif App.PhaserBank_Cast(one): heard.append('wrong')\n"
    "\t\tchild = one.GetChildSubsystem(0)\n"
    "\t\tif not App.Weapon_Cast(child) or App.WeaponSystem_Cast(child): heard.append('wrong')\n"
    "\t\tif child.GetParentSubsystem().GetObjID() != one.GetObjID(): heard.append('wrong')\n"
    "\t\tif App.TGObject_GetTGObjectPtr(child.GetObjID()).GetName() != child.GetName(): heard.append('wrong')\n"
    "\t\tone = s.GetNextSubsystemMatch(it)\n"
    "\tif s.GetCloakingSubsystem(): heard.append('wrong')\n"
    "\tahead = App.TGPoint3()\n"
    "\tahead.SetXYZ(0.0, 700.0, 0.0)\n"
    "\tbanks = s.GetPhaserSystem()\n"
    "\tn = 0\n"
    "\tfor i in range(banks.GetNumChildSubsystems()):\n"
    "\t\tbank = banks.GetChildSubsystem(i)\n"
    "\t\tif bank.CanFire() and bank.CanHit(ahead): n = n + 1\n"
    "\theard.append('%d' % n)\n"
    "\ttube = s.GetTorpedoSystem().GetChildSubsystem(0)\n"
    "\theard.append('%d %d' % (tube.GetNumReady(), tube.CalculateRoughDirection().GetY()))\n"
    "\theard.append('%d%%' % int(100 * s.GetShields().GetShieldPercentage()))\n";

/* One whose host adds ships during the game, and that has its settings from a module when
 * there is nobody at the host */
static const char ADDS[] =
    "import App\n"
    "import loadspacehelper\n"
    "import WavesMenus\n"
    "import Multiplayer.MissionShared\n"
    "import string\n"
    "icons = App.g_kIconManager.GetIconGroup('ShipIcons')\n"
    "icons.SetIconLocation(1, icons.LoadIconTexture('a.tga'), 0, 0, 8, 8)\n"
    "NAMES = {3: 'Galaxy', 8: 'Warbird'}\n"
    "made = []\n"
    "set = []\n"
    "def Initialize(mission):\n"
    "\timport DedicatedServer\n"
    "\tfor name in ('PlayerLimit', 'System', 'UseScoreLimit', 'FragLimit', 'TimeLimit'):\n"
    "\t\tset.append(str(getattr(DedicatedServer, name)))\n"
    "\tWavesMenus.StartMission(0, DedicatedServer.System)\n"
    "def add(side):\n"
    "\tname = '%s %d' % (NAMES[g_iSpecies], len(made))\n"
    "\tship = loadspacehelper.CreateShip(string.upper(NAMES[g_iSpecies]), Multiplayer.MissionShared.g_pStartingSet, name, '')\n"
    "\tat = App.TGPoint3()\n"
    "\tat.SetXYZ(300.0 * side, 100.0 * len(made), 0.0)\n"
    "\tship.SetTranslate(at)\n"
    "\tmade.append('%s %d' % (name, side))\n"
    "def AddToTeam1(it = None, event = None): add(1)\n"
    "def AddToTeam2(it = None, event = None): add(2)\n";

/* A mission without a starbase, whose host picks ships for both sides by their numbers */
static const char FLEETS[] =
    "import App\n"
    "import loadspacehelper\n"
    "import MissionLib\n"
    "import WavesMenus\n"
    "import Orders\n"
    "import Multiplayer.MissionShared\n"
    "import Multiplayer.MissionMenusShared\n"
    "shared = Multiplayer.MissionShared\n"
    "NAMES = {3: 'Galaxy', 8: 'Warbird', 10: 'Galor'}\n"
    "made = []\n"
    "words = App.g_kLocalizationManager.Load('FBCMP.tgl')\n"
    "gone = [words.GetString('Killed').GetCString() % 'Ann']\n"
    "did = []\n"
    "said = []\n"
    "def Initialize(mission):\n"
    "\tevents = App.g_kEventManager\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_WEAPON_HIT, mission, __name__ + '.Hit')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_OBJECT_EXPLODING, mission, __name__ + '.Lost')\n"
    "\tevents.AddBroadcastPythonFuncHandler(App.ET_NETWORK_MESSAGE_EVENT, mission, __name__ + '.Said')\n"
    "def CreateShips():\n"
    "\tfor side, picked in ((-1, WavesMenus.groupTeam1), (-2, WavesMenus.groupTeam2)):\n"
    "\t\tfor i in range(len(picked.keys())):\n"
    "\t\t\tname = '%s %d' % (NAMES[picked[i]], len(made))\n"
    "\t\t\tship = loadspacehelper.CreateShip(NAMES[picked[i]], shared.g_pStartingSet, name, '')\n"
    "\t\t\tat = App.TGPoint3()\n"
    "\t\t\tat.SetXYZ(300.0 * side, 100.0 * i, 0.0)\n"
    "\t\t\tship.SetTranslate(at)\n"
    "\t\t\tship.SetNetPlayerID(side)\n"
    "\t\t\tif side == -1: MissionLib.GetFriendlyGroup().AddName(name)\n"
    "\t\t\telse: MissionLib.GetEnemyGroup().AddName(name)\n"
    "\t\t\tall = MissionLib.GetFriendlyGroup()\n"
    "\t\t\tif all.GetNumActiveObjects() != len(all.GetActiveObjectTuple()): made.append('wrong')\n"
    "\t\t\tif side == -1 and not all.GetNumActiveObjects(): made.append('wrong')\n"
    "\t\t\tif ship.GetShipProperty().IsStationary():\n"
    "\t\t\t\timport AI.Compound.StarbaseAttack\n"
    "\t\t\t\tAI.Compound.StarbaseAttack.CreateAI(ship, MissionLib.GetFriendlyGroup())\n"
    "\t\t\tif MissionLib.GetShip(name) or not MissionLib.GetShip(name, shared.g_pStartingSet): made.append('wrong')\n"
    "\t\t\tmade.append('%s %d %s' % (name, MissionLib.GetShip(name, None, 1).GetNetPlayerID(), ship.GetScript()))\n"
    "\tWavesMenus.groupTeam1 = {}\n"
    "\tWavesMenus.groupTeam2 = {}\n"
    "def Hit(it, event): did.append('hit by %d' % event.GetFiringPlayerID())\n"
    "def Lost(it, event): did.append('lost to %d' % event.GetFiringPlayerID())\n"
    "def Said(it, event):\n"
    "\tstream = event.GetMessage().GetBufferStream()\n"
    "\tkind = ord(stream.ReadChar())\n"
    "\tship = App.ShipClass_GetObjectByID(None, stream.ReadInt())\n"
    "\tsaid.append('%d %s' % (kind, ship.GetName()))\n"
    "\tif kind == 196:\n"
    "\t\tship.SetScript(stream.ReadChar() + stream.ReadChar())\n"
    "\t\tsaid.append(ship.GetScript())\n"
    "def InitNetwork(who):\n"
    "\tstream = App.TGBufferStream()\n"
    "\tstream.OpenBuffer(64)\n"
    "\tstream.WriteChar(chr(App.MAX_MESSAGE_TYPES + 10))\n"
    "\tstream.WriteInt(WavesMenus.lastSystem)\n"
    "\tfor one in WavesMenus.g_iSystem: stream.WriteInt(one)\n"
    "\tstream.WriteInt(Multiplayer.MissionMenusShared.g_SpecMode)\n"
    "\tstream.WriteInt(Multiplayer.MissionMenusShared.g_iFragLimit)\n"
    "\tmessage = App.TGMessage_Create()\n"
    "\tmessage.SetDataFromStream(stream)\n"
    "\tApp.g_kUtopiaModule.GetNetwork().SendTGMessage(who, message)\n";

static char LISTENS[sizeof(EAR) + sizeof(EAR_CALLS)];
static char WAVES[sizeof(FIRST_HALF) + sizeof(OTHER_HALF)];
static const char *g_mission;
static const char *g_attack = "";    /* what the Galaxy's own file says it attacks with */
static bool g_shut;                 /* the server is up: only what was read then */
static char g_read[48][64];
static int g_read_count;

/* A new round's runner asks for the files again. The server itself gives it those of the
 * start out of its memory; once it is up no other can be had. */
static bool was_read(const char *path)
{
    for (int i = 0; i < g_read_count; i++) if (!strcmp(g_read[i], path)) return true;
    if (g_shut || g_read_count == COUNT(g_read)) return false;
    snprintf(g_read[g_read_count++], sizeof(g_read[0]), "%s", path);
    return true;
}

static char *read_text(void *ctx, const char *path, size_t *len, u32 *when)
{
    static const char HERE[] = "Multiplayer/Episode/Waves/";
    const char *text = NULL, *in = strncmp(path, HERE, strlen(HERE)) ? "" : path + strlen(HERE);
    (void)ctx;
    if (!strcmp(path, "Multiplayer/__init__.py") || !strcmp(path, "Multiplayer/Episode/__init__.py") ||
        !strcmp(in, "__init__.py") || !strcmp(path, "Multiplayer/SpeciesToShip.py") ||
        !strcmp(path, "Multiplayer/Modifier.py") || !strcmp(path, "AI/__init__.py") ||
        !strcmp(path, "AI/Compound/__init__.py") || !strcmp(path, "AI/PlainAI/__init__.py") ||
        !strcmp(path, "Conditions/__init__.py")) text = "x = 1\n";
    else if (!strcmp(path, "Conditions/ConditionTimer.py")) text = CLOCK;
    else if (!strcmp(path, "AI/Compound/Charge.py")) text = "def CreateAI(ship): return 'charges'\n";
    else if (!strcmp(path, "AI/PlainAI/Go.py")) text = GO;
    else if (!strcmp(path, "AI/PlainAI/Jump.py")) text = JUMP;
    else if (!strcmp(path, "AI/Preprocessors.py")) text = BEFORE;
    else if (!strcmp(path, "Fly.py")) text = FLY;
    else if (!strcmp(path, "Multiplayer/MissionShared.py")) text = SHARED;
    else if (!strcmp(in, "Waves.py")) text = g_mission;
    else if (!strcmp(in, "WavesMenus.py")) text = g_menu_asks ? MENUS_THAT_ASK : MENUS;
    else if (!strcmp(in, "Orders.py")) text = ORDERS;
    else if (!strcmp(path, "Ear.py")) text = LISTENS;
    else if (!strcmp(path, "Late.py")) text = "import Later\ndef f():\n\timport Last\n\treturn Last.x\n";
    else if (!strcmp(path, "Later.py") || !strcmp(path, "Last.py")) text = "x = 'late'\n";
    if (!text || !was_read(path)) return NULL;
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

/* Two players who are there, and no round yet */
static bool begin(const char *mission)
{
    bc_script_mission_stop();
    forget();
    memset(&g_peers, 0, sizeof(g_peers));
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    memset(g_holes, 0, sizeof(g_holes));
    memset(g_player_kills, 0, sizeof(g_player_kills));
    memset(g_player_scores, 0, sizeof(g_player_scores));
    memset(g_player_deaths, 0, sizeof(g_player_deaths));
    bc_torpedo_mgr_init(&g_torpedoes);
    g_base_lost = g_game_ended = false;
    g_team_mode = true;
    g_frag_limit = 0;
    g_game_time = 0.0f;
    g_system_index = 1;
    g_map_name = "Multiplayer.Episode.Waves.Waves";
    g_mission = mission;
    g_shut = false;
    g_read_count = 0;
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    bc_ship_class_t *galaxy = (bc_ship_class_t *)bc_registry_get_ship(&g_registry, bc_registry_find_ship_index(&g_registry, 3));
    if (galaxy) snprintf(galaxy->attack_script, sizeof(galaxy->attack_script), "%s", g_attack);
    make_dir(FOLDER);
    make_dir(FOLDER "/maps");
    make_dir(FOLDER "/gamemodes");
    bool damaged = false;
    const bool ok = write_file(FOLDER "/maps/system-1.json",
                               "{\"name\":\"Here\",\"bodies\":[],\"nebulae\":[],\"ships\":[]}") &&
        write_file(FOLDER "/gamemodes/waves.json",
                   "{\"id\":\"waves\",\"name\":\"Waves\",\"script\":\"Multiplayer.Episode.Waves.Waves\","
                   "\"teams\":true,\"starbase\":30,\"by_script\":true}") &&
        bc_world_load(&g_world, FOLDER, 1, &damaged) && bc_mode_load(FOLDER, g_why, sizeof(g_why));
    remove(FOLDER "/maps/system-1.json");
    remove(FOLDER "/gamemodes/waves.json");
    for (int i = 1; i <= 2; i++) {
        bc_player_id_take(&g_player_ids, i, 0);
        g_peers.peers[i].state = PEER_IN_GAME;
        snprintf(g_peers.peers[i].name, sizeof(g_peers.peers[i].name), "Pilot %d", i);
    }
    const py_host host = { .read = read_text };
    return ok && g_registry_loaded && bc_mode()->by_script &&
           bc_script_mission_start(&host, g_why, sizeof(g_why));
}

static bool round_begins(const char *mission)
{
    if (!begin(mission)) {
        printf("[%s] ", g_why);
        return false;
    }
    bc_server_ships_start();
    return g_peers.peers[BC_BASE_SLOT].has_ship;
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
            if (s >= BC_BASE_SLOT && p->has_ship) bc_script_mission_flies(s, 0.1f);
        }
        bc_server_ships_tick(0.1f);
    }
}

static int waits(int slot, u8 opcode, const u8 **last)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[slot].reliable_out.first; e; e = e->next) {
        if (e->data[5] != opcode) continue;
        n++;
        if (last) *last = e->data + 5;
    }
    return n;
}

/* What a name of a script's stands for, as text */
static const char *says_in(const char *module, const char *name)
{
    static char text_of_it[400];
    py_val m, v, str, out;
    text_of_it[0] = '\0';
    if (py_import(g_m.vm, module, &m) && py_get(g_m.vm, m, name, &v)) {
        py_keep(g_m.vm, "asked", v);
        if (v.kind == PY_INT) snprintf(text_of_it, sizeof(text_of_it), "%d", (int)v.u.i);
        else if (py_import(g_m.vm, "string", &m) && py_get(g_m.vm, m, "join", &str)) {
            const py_val arg[2] = { v, py_str(g_m.vm, ", ") };
            if (py_call(g_m.vm, str, arg, 2, &out))
                snprintf(text_of_it, sizeof(text_of_it), "%s", py_text(out));
        }
    }
    return text_of_it;
}

static const char *says(const char *name) { return says_in("Multiplayer.Episode.Waves.Waves", name); }

/* The other script's: one of its functions, and what it has heard since the last time */
static bool runs(const char *module, const char *function_)
{
    py_val m, fn, out;
    if (py_import(g_m.vm, module, &m) && py_get(g_m.vm, m, function_, &fn) && py_call(g_m.vm, fn, NULL, 0, &out)) return true;
    printf("[%s] ", py_error(g_m.vm));
    return false;
}
static bool ear(const char *function_) { return runs("Ear", function_); }
static const char *heard(const char *module, const char *list)
{
    static char text_of_it[400];
    py_val m, v;
    snprintf(text_of_it, sizeof(text_of_it), "%s", says_in(module, list));
    if (py_import(g_m.vm, module, &m) && py_get(g_m.vm, m, list, &v)) py_cut(v, 0);
    return text_of_it;
}
#define SAYS(module, list, words) do { const char *h = heard(module, list); \
    if (strcmp(h, words)) { printf("[%s] ", h); ASSERT(false); } } while (0)
#define HEARS(words) SAYS("Ear", "heard", words)
#define LOGS(words) SAYS("Fly", "log", words)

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

TEST(trying_it_out_makes_nothing)
{
    ASSERT(begin(WAVES));
    ASSERT(bc_script_mission_on() && !g_m.begun);
    ASSERT(g_peers.peers[BC_BASE_SLOT].state == PEER_EMPTY && g_peers.more_ships == 0);
    for (int i = 1; i <= 2; i++) ASSERT(!g_peers.peers[i].reliable_out.first);
}

TEST(its_starbase_stands_where_the_script_puts_it)
{
    ASSERT(round_begins(WAVES));
    const bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    const f32 radius = bc_registry_get_ship(&g_registry, p->class_index)->radius;
    ASSERT(!strcmp(p->name, "Depot") || !strcmp(p->name, "Starbase"));
    ASSERT(p->ship.pos.x > 30.0f + radius && p->ship.pos.x <= 40.0f + radius && p->ship.pos.y == 0.0f);
    ASSERT_EQ_INT(1, waits(1, BC_OP_OBJ_CREATE, NULL));
    ASSERT(!strcmp(says("seen"), "Depot"));
}

/* A place for a ship must be a real number within the world's bounds. One that is not a
 * number, or lies beyond the limit, is refused and the ship stays where it was; a real one
 * inside the limit still takes. */
TEST(a_place_that_is_no_number_or_too_far_is_refused)
{
    ASSERT(round_begins(WAVES));
    bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    ASSERT(p->has_ship);
    const bc_vec3_t was = p->ship.pos;

    bc_server_ships_put(BC_BASE_SLOT, (bc_vec3_t){ NAN, was.y, was.z });
    bc_server_ships_put(BC_BASE_SLOT, (bc_vec3_t){ was.x, INFINITY, was.z });
    bc_server_ships_put(BC_BASE_SLOT, (bc_vec3_t){ was.x, was.y, BC_POS_LIMIT });
    bc_server_ships_put(BC_BASE_SLOT, (bc_vec3_t){ 2.0e9f, 0.0f, 0.0f });
    ASSERT(p->ship.pos.x == was.x && p->ship.pos.y == was.y && p->ship.pos.z == was.z);

    bc_server_ships_put(BC_BASE_SLOT, (bc_vec3_t){ was.x + 25.0f, was.y, was.z });
    ASSERT(p->ship.pos.x == was.x + 25.0f && p->ship.pos.y == was.y && p->ship.pos.z == was.z);
}

TEST(its_waves_come_when_it_says)
{
    ASSERT(round_begins(WAVES));
    forget();
    time_goes(4.7f);
    ASSERT(g_peers.more_ships == 0 && !waits(1, LIST_MESSAGE, NULL));
    time_goes(0.5f);
    const u8 *m = NULL;
    ASSERT_EQ_INT(2, g_peers.more_ships);
    ASSERT_EQ_INT(1, waits(1, LIST_MESSAGE, &m));
    ASSERT_EQ_INT(1, long_at(m + 1));
    for (int k = 0; k < 2; k++) {
        const bc_peer_t *p = &g_peers.peers[FIRST + k];
        ASSERT(p->has_ship && p->ship.object_id == long_at(m + 5 + 4 * k));
        ASSERT(!strcmp(p->name, k ? "Raider 2" : "Raider 1"));
        ASSERT(p->ship.pos.x >= 500.0f && p->ship.pos.x < 509.0f && p->ship.pos.y == 100.0f);
    }
    ASSERT_EQ_INT(2, waits(2, BC_OP_OBJ_CREATE, NULL));
    ASSERT(!strcmp(says("seen"), "Depot, Raider 1, Raider 2"));

    /* The next only after both are gone, and in slots of ships that have burned out */
    shoot_down(FIRST, 1, 1e7f);
    time_goes(12.0f);
    ASSERT_EQ_INT(1, waits(1, LIST_MESSAGE, NULL));
    shoot_down(FIRST + 1, 1, 1e7f);
    time_goes(4.5f);
    ASSERT_EQ_INT(1, waits(1, LIST_MESSAGE, NULL));
    time_goes(1.0f);
    ASSERT_EQ_INT(2, waits(1, LIST_MESSAGE, &m));
    ASSERT_EQ_INT(2, long_at(m + 1));
    int here = 0;
    for (int s = FIRST; s < bc_ship_slots(); s++) here += g_peers.peers[s].has_ship;
    ASSERT_EQ_INT(3, here);
    ASSERT(g_peers.more_ships <= 4);
}

/* A whole wave shot down at once does not take one tick for all that hangs on it */
TEST(wrecks_go_one_a_tick)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    time_goes(5.5f);
    shoot_down(FIRST, 1, 1e7f);
    shoot_down(FIRST + 1, 1, 1e7f);
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++)          /* both have burned out at the same time */
        if (g_script_ships[i].state == BURNING) g_script_ships[i].burnt = g_game_time + 2.0f;
    int had = 2, most = 0, last = -9;
    for (int tick = 0; tick < 300 && had; tick++) {
        time_goes(0.05f);
        int now = 0;
        for (int i = 0; i < BC_SCRIPT_SHIPS; i++) now += g_script_ships[i].state == BURNING;
        if (had - now > most) most = had - now;
        if (now < had) {
            ASSERT(tick - last > 1);            /* the ships' orders have a tick between them */
            last = tick;
        }
        had = now;
    }
    ASSERT(had == 0 && most == 1);
}

TEST(who_joins_is_told_what_the_script_says)
{
    ASSERT(round_begins(WAVES));
    const u8 *m = NULL;
    forget();
    g_game_time = 100.0f;
    ASSERT(bc_script_mission_tell(2, 3, 8, 20, 1300));
    ASSERT_EQ_INT(0, waits(1, BC_MSG_MISSION_INIT, NULL));
    ASSERT_EQ_INT(1, waits(2, BC_MSG_MISSION_INIT, &m));
    ASSERT(m[1] == 8 && m[2] == 3 && m[3] == 20 && long_at(m + 4) == 1300 && m[8] == 25);
    ASSERT(bc_script_mission_tell(1, 3, 8, -1, 0));
    ASSERT_EQ_INT(1, waits(1, BC_MSG_MISSION_INIT, &m));
    ASSERT(m[3] == 255 && m[4] == 25);
    bc_script_mission_joined(3);
    bc_script_mission_left(3);
    ASSERT(!strcmp(says("seen"), "Depot, in 3, out 3"));
}

TEST(a_kill_is_counted_by_the_script_alone)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    time_goes(5.5f);
    forget();
    shoot_down(FIRST, 1, 1e7f);
    const u8 *m = NULL;
    ASSERT_EQ_INT(1, waits(2, BC_MSG_SCORE_CHANGE, &m));
    ASSERT(long_at(m + 1) == 2 && long_at(m + 5) == 1 && long_at(m + 9) == 100 && long_at(m + 13) == 0);
    ASSERT(g_player_kills[1] == 1 && g_player_scores[1] == 100 && g_peers.peers[1].score == 100);
    ASSERT(!strcmp(says("left"), "1") && !g_game_ended);
    /* The burning ship is still one the script can ask about, and then it is told of its end */
    ASSERT(!strcmp(says("seen"), "Depot, Pilot 1, Raider 1, Raider 2"));
    time_goes(15.0f);
    ASSERT(!strcmp(says("seen"), "Depot, Pilot 1, Raider 1, Raider 2, -Raider 1"));
}

TEST(the_round_is_over_when_the_script_says_so)
{
    ASSERT(round_begins(WAVES));
    const u8 *m = NULL;
    gets_ship(1);
    gets_ship(2);
    shoot_down(1, 2, 1e7f);
    ASSERT(!g_game_ended && g_player_deaths[1] == 1 && g_player_kills[2] == 1);
    forget();
    gets_ship(1);
    shoot_down(1, 2, 1e7f);
    ASSERT(g_game_ended);
    ASSERT_EQ_INT(1, waits(1, BC_MSG_END_GAME, &m));
    ASSERT_EQ_INT(BC_END_REASON_FRAG_LIMIT, long_at(m + 1));
    /* and after that nothing more comes */
    forget();
    time_goes(20.0f);
    ASSERT(!waits(1, LIST_MESSAGE, NULL) && !waits(1, BC_OP_OBJ_CREATE, NULL));
}

TEST(a_new_round_begins_with_everything_as_it_was)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    shoot_down(1, 2, 1e7f);
    time_goes(6.0f);
    ASSERT(!strcmp(says("wave"), "1"));
    bc_server_ships_leave(false);
    for (int i = 1; i <= 2; i++) g_peers.peers[i].has_ship = false;
    g_game_ended = false;
    forget();
    bc_script_mission_renew();
    const u8 *m = NULL;
    ASSERT(bc_script_mission_tell(1, 1, 8, -1, 0) && waits(1, BC_MSG_MISSION_INIT, &m) == 1);
    ASSERT(m[4] == 25);
    bc_server_ships_start();
    ASSERT(!strcmp(says("wave"), "0") && !strcmp(says("seen"), "Depot"));
    ASSERT(g_peers.more_ships == 0);
    time_goes(5.5f);
    ASSERT(!strcmp(says("wave"), "1") && g_peers.more_ships == 2);
}

TEST(the_servers_own_limit_goes_before_the_menus)
{
    ASSERT(begin(WAVES));
    g_frag_limit = 90;
    bc_server_ships_start();
    const u8 *m = NULL;
    forget();
    ASSERT(bc_script_mission_tell(1, 1, 8, -1, 0) && waits(1, BC_MSG_MISSION_INIT, &m) == 1);
    ASSERT_EQ_INT(90, m[4]);
}

TEST(a_team_is_passed_on_and_half_a_message_is_not)
{
    ASSERT(round_begins(WAVES));
    const u8 said[6] = { 0x41, 2, 0, 0, 0, 1 };
    forget();
    bc_script_mission_team(1, said, 6);
    ASSERT(waits(1, 0x41, NULL) == 1 && waits(2, 0x41, NULL) == 1);
    for (int cut = 0; cut < 6; cut++) bc_script_mission_team(1, said, cut);
    ASSERT_EQ_INT(1, waits(2, 0x41, NULL));
    ASSERT(bc_script_mission_on() && g_m.vm);
}

TEST(a_player_cannot_keep_the_script_busy)
{
    ASSERT(round_begins(WAVES));
    const u8 said[6] = { 0x41, 2, 0, 0, 0, 1 };
    time_goes(4.0f);
    forget();
    const int before = g_m.made;
    for (int i = 0; i < 1000; i++) bc_script_mission_team(1, said, 6);
    ASSERT_EQ_INT((int)ASKS, waits(2, 0x41, NULL));
    ASSERT(g_m.asks_said && g_m.made - before < 100);
    for (int i = 0; i < 100; i++) {                 /* nor by any other way */
        ASSERT(!bc_script_mission_may_ask(1));
        bc_handle_payload(1, (u8[]){ BC_OP_NEW_PLAYER_IN_GAME, 1 }, 2);
        bc_script_mission_joined(2);
    }
    ASSERT(g_m.made - before < 100);
    bc_script_mission_team(2, (const u8[]){ 0x41, 3, 0, 0, 0, 1 }, 6);      /* the others are heard */
    ASSERT_EQ_INT((int)ASKS + 1, waits(2, 0x41, NULL));
    time_goes(1.1f);                                /* and that one again, after a while */
    for (int i = 0; i < 10; i++) bc_script_mission_team(1, said, 6);
    ASSERT_EQ_INT((int)(ASKS + ASKS_A_SECOND) + 1, waits(2, 0x41, NULL));
    /* Nor does a team come through once the tick is used up. */
    time_goes(5.0f);
    forget();
    g_m.tick_steps = HITS_STEPS + 1;
    bc_script_mission_team(1, said, 6);
    ASSERT_EQ_INT(0, waits(2, 0x41, NULL));
    time_goes(0.1f);
    bc_script_mission_team(1, said, 6);
    ASSERT_EQ_INT(1, waits(2, 0x41, NULL));
}

/* The script knows such a player's ship all the same, and hears of its making later. */
TEST(a_busy_players_ship_is_known_and_told_of_later)
{
    ASSERT(round_begins(WAVES));
    const u8 said[6] = { 0x41, 2, 0, 0, 0, 1 };
    time_goes(2.0f);
    for (int i = 0; i < 20; i++) bc_script_mission_team(1, said, 6);
    gets_ship(1);
    for (int i = 0; i < 50; i++) bc_script_mission_ship(1);
    ASSERT(bc_script_ship_in(1) && !strcmp(says("seen"), "Depot"));
    ASSERT_EQ_INT(1, g_m.created_count);
    shoot_down(1, 2, 1e7f);
    ASSERT(g_player_deaths[1] == 1 && g_player_kills[2] == 1);
    time_goes(1.0f);
    ASSERT(!strcmp(says("seen"), "Depot, Pilot 1") && !g_m.created_count);
    /* One that is gone by then is not told of. */
    for (int i = 0; i < 20; i++) bc_script_mission_team(2, said, 6);
    gets_ship(2);
    ASSERT_EQ_INT(1, g_m.created_count);
    bc_script_mission_took_away(2);
    time_goes(1.0f);
    ASSERT(!strcmp(says("seen"), "Depot, Pilot 1") && !g_m.created_count);
}

/* With every map at once a player who joins is told of each, the one they start in last. */
TEST(every_map_is_one_question)
{
    ASSERT(round_begins(WAVES));
    forget();
    g_all_maps = true;
    g_system_index = 4;
    g_peers.peers[1].state = PEER_LOBBY;
    bc_handle_payload(1, (u8[]){ BC_OP_NEW_PLAYER_IN_GAME, 1 }, 2);
    const u8 *m = NULL;
    const int first = waits(1, BC_MSG_MISSION_INIT, &m), start = m ? m[2] : 0;
    /* A game that says so again and again does not have the script run for each map again. */
    time_goes(1.0f);
    for (int i = 0; i < 5; i++) bc_handle_payload(1, (u8[]){ BC_OP_NEW_PLAYER_IN_GAME, 1 }, 2);
    const int more = waits(1, BC_MSG_MISSION_INIT, NULL);
    time_goes(3.0f);
    g_peers.peers[1].state_sent_ms -= 5000;         /* later it is told once more */
    for (int i = 0; i < 5; i++) bc_handle_payload(1, (u8[]){ BC_OP_NEW_PLAYER_IN_GAME, 1 }, 2);
    const int later = waits(1, BC_MSG_MISSION_INIT, NULL);
    g_all_maps = false;
    g_system_index = 1;
    ASSERT_EQ_INT(BC_STOCK_MAPS, first);
    ASSERT_EQ_INT(4, start);
    ASSERT_EQ_INT(first, more);
    ASSERT_EQ_INT(2 * first, later);
}

/* A first start that found no room is made good by the next "ready", and that one time only. */
TEST(a_start_without_room_is_made_good)
{
    u8 ready[2] = { BC_OP_NEW_PLAYER_IN_GAME, 1 };
    const u8 chat[4] = { 0x2C, 0, 0, 0 };
    static char counts[sizeof(WAVES) + 200];
    snprintf(counts, sizeof(counts), "%stold = 0\nTells = InitNetwork\n"
             "def InitNetwork(who):\n\tglobal told\n\ttold = told + 1\n\tTells(who)\n", WAVES);
    ASSERT(round_begins(counts));
    forget();
    g_peers.peers[1].state = PEER_LOBBY;
    while (bc_reliable_add(&g_peers.peers[1].reliable_out, BC_TRANSPORT_RELIABLE, chat, 4, 0)) {}
    bc_handle_payload(1, ready, 2);
    ASSERT_EQ_INT(0, waits(1, BC_MSG_MISSION_INIT, NULL));
    ASSERT(!strcmp(says("told"), "1"));
    for (int i = 0; i < 3; i++) bc_handle_payload(1, ready, 2);     /* still none: not run for it */
    ASSERT(!strcmp(says("told"), "1") && !waits(1, BC_MSG_MISSION_INIT, NULL));
    time_goes(4.0f);
    forget();
    for (int i = 0; i < 5; i++) bc_handle_payload(1, ready, 2);
    ASSERT(!strcmp(says("told"), "2") && waits(1, BC_MSG_MISSION_INIT, NULL) == 1);
}

/* A message is copied whole, also into the place it is in itself. */
TEST(a_copy_of_an_old_message_is_whole)
{
    static char many[sizeof(WAVES) + 500];
    snprintf(many, sizeof(many), "%sdef Joined(it, event):\n"
             "\tstream = Message(App.MAX_MESSAGE_TYPES + 9)\n\tstream.WriteLong(77)\n"
             "\tmessage = App.TGMessage_Create()\n\tmessage.SetDataFromStream(stream)\n"
             "\tfor i in range(event.GetPlayerID()): App.TGString('x')\n"
             "\tcopy = message.Copy().GetBufferStream()\n\tcopy.ReadChar()\n"
             "\tseen.append('%%d' %% copy.ReadLong())\n", WAVES);
    ASSERT(round_begins(many));
    for (int between = RING - 4; between < RING; between++) bc_script_mission_joined(between);
    time_goes(2.0f);
    ASSERT(!strcmp(says("seen"), "Depot, 77, 77, 77, 77"));
}

/* A torpedo of somebody who has left still counts, on the list they are left on. */
TEST(who_has_left_keeps_the_points_that_come_after)
{
    ASSERT(round_begins(WAVES));
    time_goes(5.5f);
    const i32 who = bc_player_id_of(&g_player_ids, 1);
    bc_player_id_leave(&g_player_ids, 1, 0);
    g_peers.peers[1].state = PEER_EMPTY;
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
    bc_script_mission_lost(who, 0, FIRST, 1.0f);
    ASSERT(!g_gone_scores[who].kills);              /* on no list: of nobody */
    g_gone_scores[who] = (bc_gone_score_t){ .listed = true, .kills = 1, .deaths = 3, .score = 100 };
    bc_script_mission_lost(who, 0, FIRST + 1, 1.0f);
    ASSERT(g_gone_scores[who].kills == 2 && g_gone_scores[who].score == 200 && g_gone_scores[who].deaths == 3);
    ASSERT(!g_player_kills[1] && !g_player_scores[1]);
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
}

/* A new ship may have the wreck's seat by the time everybody has heard of its end. */
TEST(a_ship_made_when_another_burns_out_stays)
{
    static char many[sizeof(WAVES) + 400];
    snprintf(many, sizeof(many), "%sdef Gone(it, event):\n"
             "\tship = App.ShipClass_Cast(event.GetDestination())\n"
             "\tApp.Game_GetCurrentGame().DeleteObjectFromGame(ship)\n"
             "\tloadspacehelper.CreateShip('Galor', None, 'Again', '')\n", WAVES);
    ASSERT(round_begins(many));
    time_goes(5.5f);
    const i32 was = bc_script_ship_in(FIRST)->id;
    shoot_down(FIRST, 1, 1e7f);
    time_goes(15.0f);
    const bc_script_ship_t *now = bc_script_ship_in(FIRST);
    ASSERT(now && now->id != was && !bc_script_ship_by_id(was) && !strcmp(now->name, "Again"));
    ASSERT_EQ_INT(g_peers.peers[FIRST].ship.object_id, now->id);
}

/* Its blast hurts who is near when it has burned out, and once, whichever of the two clocks
 * of its explosion is ahead. */
TEST(a_script_s_ship_ends_in_a_blast)
{
    for (int late = 0; late < 2; late++) {
        ASSERT(round_begins(WAVES));
        time_goes(5.5f);
        bc_peer_t *wreck = &g_peers.peers[FIRST], *pilot = &g_peers.peers[1];
        const bc_script_ship_t *said = bc_script_ship_in(FIRST);
        ASSERT(said);
        const i32 id = said->id;
        bc_ship_class_t *cls = &g_registry.ships[wreck->class_index];
        cls->blast_known = true;
        cls->blast_damage = 1200.0f;
        cls->blast_reach = 80.0f;
        gets_ship(1);
        bc_ship_place(&pilot->ship, wreck->ship.pos.x, wreck->ship.pos.y + 40.0f, wreck->ship.pos.z);
        shoot_down(FIRST, 2, 1e7f);
        ASSERT(!wreck->has_ship && wreck->ship.dying_time > 0.0f);
        if (late) wreck->ship.dying_time += 0.55f;
        const f32 was = pilot->ship.shield_hp[0];
        while (wreck->ship.object_id == id && wreck->ship.dying_time > 0.15f) {
            time_goes(0.1f);
            ASSERT(pilot->ship.shield_hp[0] == was && bc_script_ship_by_id(id));
        }
        time_goes(1.0f);
        ASSERT(fabsf(was - pilot->ship.shield_hp[0] - 100.0f) < 1.0f);
        ASSERT(!bc_script_ship_by_id(id));
    }
}

/* An old wreck that a script still has: another ship has its seat by now. */
TEST(a_wrecks_end_takes_no_other_ship)
{
    ASSERT(round_begins(WAVES));
    time_goes(5.5f);
    bc_script_ship_t *wreck = bc_script_ship_in(FIRST), *other = bc_script_ship_in(FIRST + 1);
    ASSERT(wreck && other);
    wreck->state = BURNING;
    wreck->slot = FIRST + 1;
    const py_val which = bc_script_a_ship(g_m.vm, wreck);
    game_delete(g_m.vm, py_none(), &which, 1);
    ASSERT(!bc_script_ship_named(wreck->name));
    after_a_call();
    ASSERT(wreck->state == FREE && other->state == HERE && g_peers.peers[FIRST + 1].has_ship);
}

/* A player in the game who asks too much keeps what they have: news of a leaver goes to them
 * at once. And whoever takes the seat next may ask as anybody. */
TEST(a_refused_ready_changes_nothing_and_the_next_in_the_seat_is_heard)
{
    u8 ready[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
    ASSERT(round_begins(WAVES));
    forget();
    g_peers.peers[1].state = PEER_LOBBY;
    bc_handle_payload(1, ready, (int)sizeof(ready));
    ASSERT_EQ_INT(1, waits(1, BC_MSG_MISSION_INIT, NULL));
    ASSERT(!bc_mission_init_missing(1));
    forget();
    while (bc_script_mission_may_ask(1)) {}
    g_peers.peers[1].state_sent_ms = bc_ms_now() - 60000;       /* long ago */
    bc_handle_payload(1, ready, (int)sizeof(ready));
    ASSERT_EQ_INT(0, waits(1, BC_MSG_MISSION_INIT, NULL));      /* refused */
    ASSERT(!bc_mission_init_missing(1));

    bc_handle_peer_disconnect(1, false);
    ASSERT(bc_script_mission_may_ask(1));
}

TEST(a_new_starbase_is_told_of_once)
{
    ASSERT(round_begins(WAVES));
    forget();
    bc_server_ships_leave(false);
    bc_script_mission_renew();
    bc_server_ships_start();
    bc_server_ships_tell_all();
    ASSERT_EQ_INT(1, waits(1, BC_OP_OBJ_CREATE, NULL));
}

TEST(after_the_round_its_station_takes_no_new_target)
{
    ASSERT(round_begins(WAVES));
    time_goes(4.0f);
    g_game_ended = true;
    ASSERT(bc_server_ships_call(g_registry.ships[g_peers.peers[BC_BASE_SLOT].class_index].species_id, "x") >= FIRST);
    ASSERT(new_ship(FIRST));
    snprintf(bc_script_ship_in(FIRST)->name, sizeof(bc_script_ship_in(FIRST)->name), "Raider 1");
    py_val m, group, add;
    ASSERT(py_import(g_m.vm, "Multiplayer.Episode.Waves.Waves", &m) && py_get(g_m.vm, m, "raiders", &group) &&
           py_get(g_m.vm, group, "AddName", &add));
    const py_val name = py_str(g_m.vm, "Raider 1");
    ASSERT(py_call(g_m.vm, add, &name, 1, NULL));
    i32 who[2];
    ASSERT_EQ_INT(1, bc_script_mission_enemies(g_peers.peers[BC_BASE_SLOT].ship.object_id, who, 2));
    forget();
    time_goes(7.0f);
    ASSERT_EQ_INT(0, waits(1, BC_OP_START_FIRING, NULL));
    g_game_ended = false;                           /* the same in a round */
    time_goes(4.0f);
    ASSERT(waits(1, BC_OP_START_FIRING, NULL) > 0);
}

TEST(who_chose_a_team_is_said_by_the_server)
{
    ASSERT(round_begins(WAVES));
    bc_script_mission_team(2, (const u8[]){ 0x41, 9, 0, 0, 0, 1 }, 6);
    const event *e = &g_m.events[0];
    for (int i = 0; i < RING; i++) if (g_m.events[i].no > e->no) e = &g_m.events[i];
    ASSERT_EQ_INT(bc_player_id_of(&g_player_ids, 2), e->player);
}

TEST(a_new_game_is_left_alone_for_a_while)
{
    ASSERT(round_begins(WAVES));
    ASSERT(bc_script_mission_rests());
    time_goes(RESTS + 0.2f);
    ASSERT(!bc_script_mission_rests());
    bc_script_mission_renew();
    ASSERT(bc_script_mission_rests());
    /* A player's restart as it comes in: at once it changes nothing, later it does. */
    u8 again[1] = { BC_MSG_RESTART };
    time_goes(3.0f);
    f32 began = g_m.began;
    for (int i = 0; i < 50; i++) bc_handle_payload(1, again, 1);
    ASSERT(g_m.began == began);
    time_goes(RESTS - 2.8f);
    bc_handle_payload(1, again, 1);
    ASSERT(g_m.began > began);
    began = g_m.began;
    for (int i = 0; i < 50; i++) bc_handle_payload(1, again, 1);
    ASSERT(g_m.began == began && bc_script_mission_on());
}

TEST(hits_are_told_apart_and_one_that_hangs_is_ended)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    bc_script_mission_hurt(3, 0, 1, 40.0f, 0.0f);
    bc_script_mission_hurt(3, 0, 1, 5.0f, 7.0f);
    bc_script_mission_hurt(0, 0, 1, 5.0f, 7.0f);
    py_val m, hurt, of;
    ASSERT(py_import(g_m.vm, "Multiplayer.Episode.Waves.Waves", &m) && py_get(g_m.vm, m, "hurt", &hurt));
    ASSERT(py_get(g_m.vm, hurt, "items", &of) && py_call(g_m.vm, of, NULL, 0, &of));
    ASSERT_EQ_INT(1, py_len(of));                   /* nobody's hits are nobody's */
    const py_val did = py_at(py_at(of, 0), 1);
    ASSERT(py_at(py_at(of, 0), 0).u.i == 3 && py_len(did) == 2);
    ASSERT(py_number(py_at(did, 0), -1.0) == 45.0 && py_number(py_at(did, 1), -1.0) == 7.0);
    for (int i = 0; i < g_m.handler_count; i++) ASSERT(!g_m.handlers[i].said);
    /* A second script's endless loop costs its own call and leaves the game */
    bc_script_mission_hurt(3, 0, 1, 666.0f, 1.0f);
    ASSERT(g_m.tick_steps <= CALL_STEPS + HITS_STEPS);
    time_goes(5.5f);
    ASSERT_EQ_INT(2, g_peers.more_ships);
    for (int i = 0; i < 20; i++) bc_script_mission_hurt(3, 0, 1, 666.0f, 0.0f);
    ASSERT(g_m.tick_steps <= CALL_STEPS + HITS_STEPS && g_m.full_said);
}

/* A script that gives every ship new orders whenever one comes: each gets its time, in a tick of its own. */
TEST(what_new_ships_take_is_spread_over_ticks)
{
    static char slow[sizeof(WAVES) + 400];
    snprintf(slow, sizeof(slow), "%sheard = []\nMakes = Made\ndef Made(it, event):\n"
             "\tfor i in range(150):\n\t\tfor j in range(150): pass\n"
             "\theard.append('%%.1f' %% App.g_kUtopiaModule.GetGameTime())\n\tMakes(it, event)\n", WAVES);
    ASSERT(round_begins(slow));
    time_goes(5.5f);
    ASSERT_EQ_INT(2, g_peers.more_ships);               /* two raiders at once */
    py_val m, heard;
    ASSERT(py_import(g_m.vm, "Multiplayer.Episode.Waves.Waves", &m) && py_get(g_m.vm, m, "heard", &heard));
    const int count = py_len(heard);
    ASSERT(count >= 2);
    ASSERT(strcmp(py_text(py_at(heard, count - 1)), py_text(py_at(heard, count - 2))));
    for (int i = 0; i < g_m.handler_count; i++) ASSERT(!g_m.handlers[i].said);
    ASSERT(!g_m.full_said);
}

TEST(its_station_fires_at_whom_the_script_names)
{
    i32 who[8];
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    const i32 base = g_peers.peers[BC_BASE_SLOT].ship.object_id;
    ASSERT_EQ_INT(0, bc_script_mission_enemies(base, who, 8));
    time_goes(5.5f);
    ASSERT_EQ_INT(2, bc_script_mission_enemies(base, who, 8));
    ASSERT(who[0] == g_peers.peers[FIRST].ship.object_id || who[1] == g_peers.peers[FIRST].ship.object_id);
    ASSERT_EQ_INT(1, bc_script_mission_enemies(base, who, 1));
    ASSERT_EQ_INT(0, bc_script_mission_enemies(who[0], who + 1, 7));    /* a raider has no such orders */
    shoot_down(FIRST, 1, 1e7f);
    ASSERT_EQ_INT(1, bc_script_mission_enemies(base, who, 8));
}

/* The game's own messages are the server's to send; a script that tries is stopped there. */
TEST(a_script_sends_only_scripts_messages)
{
    static char bad[sizeof(WAVES) + 200];
    static const char *const tries[] = { "Send(Message(5))", "Send(App.TGBufferStream())",
        "App.g_kUtopiaModule.GetNetwork().SendTGMessage(0, None)", "MissionLib.GetMission().Win()",
        "App.TGPoint3().Set(3)", "Message('x')", "seen.append(open('x'))" };
    for (size_t i = 0; i < COUNT(tries); i++) {
        snprintf(bad, sizeof(bad), "%sdef Joined(it, event):\n\t%s\n\tseen.append('done')\n", WAVES, tries[i]);
        ASSERT(round_begins(bad));
        forget();
        bc_script_mission_joined(3);
        ASSERT(!g_peers.peers[1].reliable_out.first && !g_peers.peers[2].reliable_out.first);
        ASSERT(!strcmp(says("seen"), "Depot"));
        ASSERT(g_m.handlers[4].said);
    }
}

TEST(more_ships_than_there_is_room_for_are_not_made)
{
    static char many[sizeof(WAVES) + 300];
    snprintf(many, sizeof(many), "%sdef Joined(it, event):\n"
             "\tfor i in range(200): loadspacehelper.CreateShip('Galor', None, 'X %%d' %% i, '')\n", WAVES);
    ASSERT(round_begins(many));
    bc_script_mission_joined(3);
    ASSERT(g_peers.more_ships == BC_MORE_SHIPS && g_m.handlers[4].said);
    time_goes(1.0f);
    ASSERT(g_peers.peers[BC_BASE_SLOT].has_ship);
}

TEST(one_that_does_not_run_stops_the_start)
{
    ASSERT(!begin("import App\nx = App.Nothing\n") && strstr(g_why, "Nothing"));
    ASSERT(!begin("import App\ndef Initialize(m): m.Nothing()\ndef CreateStarbase(): pass\n") &&
           strstr(g_why, "Nothing"));
    ASSERT(!begin("import App\nimport nowhere\n") && strstr(g_why, "nowhere"));
    /* a wave's own mistake shows at the start too, not when it comes */
    static char late[sizeof(WAVES) + 100];
    snprintf(late, sizeof(late), "%sdef Wave(it, event): App.Nothing\n", WAVES);
    ASSERT(!begin(late) && strstr(g_why, "Nothing"));
    bc_script_mission_stop();
    ASSERT(!bc_script_mission_on());
}

/* As the game's: the newest of the mission's own alone, unless that asks for the one before;
 * everybody's all, the oldest first. */
TEST(who_is_called_for_an_event)
{
    static char many[sizeof(WAVES) + 700];
    snprintf(many, sizeof(many), "%sET_X = App.Mission_GetNextEventType()\n"
             "def Old(it, event): seen.append('old')\n"
             "def Quiet(it, event): seen.append('quiet')\n"
             "def New(it, event):\n\tseen.append('new')\n\tit.CallNextHandler(event)\n"
             "def Joined(it, event):\n"
             "\tnow = App.g_kUtopiaModule.GetGameTime()\n"
             "\tMissionLib.CreateTimer(ET_X, __name__ + '.Old', now, 0, 0)\n"
             "\tif event.GetPlayerID() == 2: it.AddPythonFuncHandlerForInstance(ET_X, __name__ + '.Quiet')\n"
             "\telse: it.AddPythonFuncHandlerForInstance(ET_X, __name__ + '.New')\n", WAVES);
    ASSERT(round_begins(many));
    bc_script_mission_joined(2);
    time_goes(0.2f);
    ASSERT(!strcmp(says("seen"), "Depot, quiet"));
    ASSERT(round_begins(many));
    bc_script_mission_joined(3);
    time_goes(0.2f);
    ASSERT(!strcmp(says("seen"), "Depot, new, old"));
}

/* While the server starts its files are read and checked, and none after that. */
TEST(what_a_handler_imports_is_read_at_the_start)
{
    static char late[sizeof(WAVES) + 200];
    snprintf(late, sizeof(late), "%sdef Joined(it, event):\n\timport Late\n\tseen.append(Late.f())\n", WAVES);
    ASSERT(begin(late));
    g_shut = true;
    ASSERT(was_read("Late.py") && was_read("Later.py") && was_read("Last.py"));
    bc_server_ships_start();
    bc_script_mission_joined(3);
    ASSERT(!strcmp(says("seen"), "Depot, late"));
}

/* A ship's own file names the script it attacks with, and no script does: read at the start too. */
TEST(what_a_ship_attacks_with_is_read_at_the_start)
{
    static char asks[sizeof(WAVES) + 400];
    snprintf(asks, sizeof(asks), "%sdef Joined(it, event):\n"
             "\tfor kind in ('Galaxy', 'Galor'):\n"
             "\t\tship = loadspacehelper.CreateShip(kind, None, 'New ' + kind, '')\n"
             "\t\tname = ship.GetShipProperty().GetAIString()\n"
             "\t\tif name: seen.append(__import__('AI.Compound.' + name).CreateAI(ship))\n"
             "\t\telse: seen.append('none')\n", WAVES);
    g_attack = "Charge";
    const bool ok = begin(asks);
    g_attack = "";
    ASSERT(ok);
    g_shut = true;
    bc_server_ships_start();
    bc_script_mission_joined(3);
    ASSERT(strstr(says("seen"), "charges") && strstr(says("seen"), "none"));     /* and the new ships' names */
}

/* What is sent comes when the script is through: to the one it is for, the newest handler
 * first, then to all who wait for such a one. Whoever is gone hears nothing. */
TEST(an_object_of_a_script_hears_of_events)
{
    ASSERT(round_begins(WAVES));
    ASSERT(ear("Events"));
    HEARS("sent");
    bc_script_events_deliver();
    HEARS("a two, a one, b one");
    ASSERT(ear("Forget"));
    py_settle(g_m.vm);
    bc_script_events_deliver();
    HEARS("a two, a one");
}

TEST(its_clocks_ring_and_what_it_looks_at_is_looked_at)
{
    ASSERT(round_begins(WAVES));
    ASSERT(ear("Clocks"));
    time_goes(3.2f);
    HEARS("b one, a one, a one, a one");
    ASSERT(ear("Looks"));
    time_goes(2.5f);
    HEARS("a looks, a one, a looks, a one, a looks");
}

TEST(what_a_script_lets_go_of_is_over_at_once)
{
    ASSERT(round_begins(WAVES));
    ASSERT(ear("Looks"));
    time_goes(0.2f);
    HEARS("a looks");
    ASSERT(ear("LooksNoMore"));
    time_goes(3.0f);
    HEARS("");
}

TEST(a_figure_that_crosses_a_limit_is_told_of)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    ASSERT(ear("Limits"));
    bc_ship_state_t *ship = &g_peers.peers[1].ship;
    const f32 full = bc_registry_get_ship(&g_registry, g_peers.peers[1].class_index)->main_battery_limit;
    time_goes(0.2f);
    HEARS("");
    ship->main_battery = full * 0.45f;
    time_goes(0.2f);
    HEARS("a 45%");
    ship->main_battery = full * 0.1f;
    time_goes(0.2f);
    HEARS("a 10%");
    ship->main_battery = full * 0.9f;               /* the lower one only tells of the way down */
    time_goes(0.2f);
    HEARS("a 90%");
}

TEST(a_system_that_fails_is_told_of_and_a_ship_that_goes)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    gets_ship(2);
    ASSERT(ear("Parts"));
    time_goes(0.2f);
    HEARS("");
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, g_peers.peers[1].class_index);
    int sensors = 0;
    while (strcmp(cls->subsystems[sensors].type, "sensor")) sensors++;
    for (int i = 1; i <= 2; i++) g_peers.peers[i].ship.subsystem_hp[sensors] = 1.0f;
    time_goes(0.2f);
    HEARS("a Sensor Array of Pilot 1");
    g_peers.peers[1].ship.subsystem_hp[sensors] = cls->subsystems[sensors].max_condition;
    time_goes(0.2f);
    HEARS("a Sensor Array of Pilot 1");
    bc_script_mission_took_away(2);
    HEARS("a Pilot 2");
}

TEST(who_comes_near_is_told_of)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    gets_ship(2);
    ASSERT(ear("Nears"));
    time_goes(0.3f);
    HEARS("");
    g_peers.peers[2].ship.pos = g_peers.peers[1].ship.pos;
    g_peers.peers[2].ship.pos.x += 99.0f;
    time_goes(0.1f);
    HEARS("a near Pilot 2");
    bc_script_mission_took_away(1);
    time_goes(0.2f);
    HEARS("");
    /* Its next ship has the same number here, and nobody looks around from that one. */
    g_peers.peers[2].ship.pos.x += 900.0f;
    gets_ship(1);
    time_goes(0.3f);
    g_peers.peers[2].ship.pos.x -= 900.0f;
    time_goes(0.3f);
    HEARS("");
    ASSERT(ear("NearsAgain"));                      /* the same check, given to the new one */
    time_goes(0.1f);
    HEARS("a near Pilot 2");
}

TEST(a_ship_is_asked_about_its_systems)
{
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    ASSERT(ear("Ask"));
    /* The stock data names no species; ahead bear four of the eight banks. */
    HEARS("0, torpedo_tube 6, phaser 8, tractor_beam 4, 4, 1 1, 100%");
}

/* The first raider, once it is there */
static bc_ship_state_t *raider(void)
{
    if (!round_begins(WAVES)) return NULL;
    gets_ship(1);
    gets_ship(2);
    time_goes(6.0f);
    const bc_script_ship_t *s = bc_script_ship_named("Raider 1");
    if (!s || !runs("Fly", "Told")) return NULL;
    heard("Fly", "log");
    return &g_peers.peers[s->slot].ship;
}
static bc_ship_state_t *raider_there(void) { return &g_peers.peers[bc_script_ship_named("Raider 1")->slot].ship; }
static f32 to_depot(const bc_ship_state_t *ship)
{
    return bc_vec3_len(bc_vec3_sub(g_peers.peers[BC_BASE_SLOT].ship.pos, ship->pos));
}

TEST(a_ship_flies_as_its_order_says)
{
    const bc_ship_state_t *ship = raider();
    ASSERT(ship && ship->alive);
    const bc_vec3_t stood = ship->pos;
    time_goes(5.0f);
    ASSERT(bc_vec3_len(bc_vec3_sub(ship->pos, stood)) < 0.001f);    /* without one it stands */
    const f32 away = to_depot(ship);
    ASSERT(runs("Fly", "Has") && runs("Fly", "Goes") && runs("Fly", "Has"));
    time_goes(20.0f);
    ASSERT(runs("Fly", "Has"));
    SAYS("Fly", "has", "none, one, one");           /* asked before, at once and under way */
    LOGS("Raider 1 to Depot, active");
    ASSERT(to_depot(ship) < away - 20.0f);
    const bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(g_peers.peers[BC_BASE_SLOT].ship.pos, ship->pos));
    ASSERT(bc_vec3_dot(ship->fwd, way) > 0.99f);
    ASSERT(bc_vec3_len(bc_vec3_sub(ship->told.pos, ship->pos)) < 0.001f);
}

TEST(an_order_waits_for_its_condition)
{
    const bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const f32 away = to_depot(ship);
    ASSERT(runs("Fly", "Waits"));
    time_goes(2.5f);
    LOGS("Raider 1 to Depot");
    ASSERT(fabsf(to_depot(ship) - away) < 0.001f);
    time_goes(10.0f);
    LOGS("active");
    ASSERT(to_depot(ship) < away - 5.0f);
}

/* A condition goes with its ship at once: that of the first hears of its own ship and no more,
 * also when another goes in the same moment. */
TEST(a_condition_goes_with_its_ship)
{
    ASSERT(raider());
    ASSERT(runs("Fly", "Watch"));
    time_goes(0.2f);
    LOGS("");
    lets_go((bc_script_ship_t *)bc_script_ship_named("Raider 1"));
    lets_go((bc_script_ship_t *)bc_script_ship_named("Raider 2"));
    LOGS("Raider 1 left, Raider 1 left, Raider 2 left");
}

/* The same when a script takes a ship out of the game itself, or its seat gets another. */
TEST(a_ship_a_script_takes_away_is_heard_of)
{
    ASSERT(raider());
    ASSERT(runs("Fly", "Watch"));
    time_goes(0.2f);
    LOGS("");
    ASSERT(runs("Fly", "Deletes"));
    time_goes(0.2f);
    LOGS("deleted, Raider 1 left, active");      /* the other one waited for that */
    ASSERT(!bc_script_ship_named("Raider 1"));
    for (int i = 0; i < BC_SCRIPT_SHIPS; i++) ASSERT(g_script_ships[i].state <= BURNING);
    g_peers.peers[1].ship.object_id += 0x40;
    bc_script_mission_ship(1);
    LOGS("Pilot 1 left");
    ASSERT(bc_script_ship_in(1) && bc_script_ship_in(1)->id == g_peers.peers[1].ship.object_id);
}

/* Who waits for the end of one ship hears of it however long that takes: what the script
 * named the ship with is given back long before. */
TEST(the_end_of_one_ship_is_heard_of_much_later)
{
    ASSERT(raider());
    (void)heard("Ear", "heard");
    ASSERT(ear("AboutOne"));
    for (int i = 0; i < 100; i++) ASSERT(ear("Litter"));
    lets_go((bc_script_ship_t *)bc_script_ship_named("Raider 2"));
    HEARS("");
    lets_go((bc_script_ship_t *)bc_script_ship_named("Raider 1"));
    HEARS("a Raider 1");
}

TEST(a_condition_goes_with_the_last_who_has_it)
{
    ASSERT(raider());
    (void)heard("Fly", "log");
    for (int i = 0; i < 40; i++) {                  /* 1600 of them, and there is room for 1024 */
        ASSERT(runs("Fly", "Creates"));
        time_goes(0.1f);
    }
    ASSERT(runs("Fly", "Created"));
    LOGS("40 times");
}

/* A condition's look around ends with it, and what it looked with is good for another. */
TEST(a_look_around_ends_with_who_looks)
{
    ASSERT(raider());
    ASSERT(runs("Fly", "Sees"));
    time_goes(0.3f);
    LOGS("near");
    ASSERT(runs("Fly", "Stops"));
    time_goes(0.3f);
    (void)heard("Fly", "log");
    ASSERT(runs("Fly", "SeesAgain"));
    time_goes(0.1f);
    ASSERT(strstr(heard("Fly", "log"), "near again") != NULL);
}

/* What a script asks for beyond that is refused, and changes nothing. */
TEST(there_is_an_end_to_a_scripts_rules)
{
    ASSERT(raider());
    (void)heard("Fly", "log");
    ASSERT(runs("Fly", "Rules"));
    LOGS("no, 64 64, no, 64 64, no, 64 64, 0 0, 3 3");
}

/* Many have hurt it, and then somebody does so much more. */
TEST(who_hurt_it_most_is_not_forgotten)
{
    const bc_ship_state_t *ship = raider();
    ASSERT(ship);
    bc_ship_place(&g_peers.peers[1].ship, 504.0f, 300.0f, 5.0f);
    bc_ship_place(&g_peers.peers[2].ship, 504.0f, 340.0f, 5.0f);
    ASSERT(runs("Fly", "Picks"));
    time_goes(1.0f);
    LOGS("active, Raider 1 to Pilot 1");
    for (int i = 0; i < 40; i++) bc_script_natives_hurt(ship->object_id, 0x7000000 + i, 0.5f);
    bc_script_natives_hurt(ship->object_id, g_peers.peers[2].ship.object_id, 50.0f);
    time_goes(10.0f);
    LOGS("Raider 1 to Pilot 2");
}

TEST(an_order_is_built_of_its_blocks)
{
    const bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const f32 away = to_depot(ship);
    ASSERT(runs("Fly", "Builds"));
    time_goes(15.0f);
    LOGS("Raider 1 to Depot, built, active");
    ASSERT(to_depot(ship) < away - 10.0f);
}

/* The nearer one of two alike; the other once that has gone; and none when both have. */
TEST(a_ship_picks_its_target)
{
    ASSERT(raider());
    bc_ship_place(&g_peers.peers[1].ship, 504.0f, 300.0f, 5.0f);
    bc_ship_place(&g_peers.peers[2].ship, 504.0f, 900.0f, 5.0f);
    ASSERT(runs("Fly", "Picks"));
    time_goes(1.0f);
    ASSERT(runs("Fly", "Told"));
    LOGS("active, Raider 1 to Pilot 1, at Pilot 1");
    g_peers.peers[1].ship.cloak_state = BC_CLOAK_CLOAKED;
    time_goes(1.0f);
    ASSERT(runs("Fly", "Told"));
    LOGS("Raider 1 to Pilot 2, at Pilot 2");
    g_peers.peers[2].ship.cloak_state = BC_CLOAK_CLOAKED;
    time_goes(1.0f);
    ASSERT(runs("Fly", "Told"));
    LOGS("at none");
    g_peers.peers[2].ship.cloak_state = BC_CLOAK_DECLOAKING;
    time_goes(1.0f);                                /* not only after 45 seconds */
    ASSERT(runs("Fly", "Told"));
    LOGS("Raider 1 to Pilot 2, at Pilot 2");
}

/* All that is left of a ship's shields is what its weakest side has: one that is open on one
 * side is a better target than one that lost more in all. */
TEST(shields_are_as_good_as_their_weakest_side)
{
    const bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const bc_vec3_t ahead = bc_vec3_add(ship->pos, bc_vec3_scale(ship->fwd, 300.0f));
    const bc_vec3_t aside = bc_vec3_scale(bc_vec3_cross(ship->fwd, ship->up), 20.0f);
    bc_ship_state_t *whole = &g_peers.peers[1].ship, *open = &g_peers.peers[2].ship;
    const bc_vec3_t left = bc_vec3_sub(ahead, aside), right = bc_vec3_add(ahead, aside);
    bc_ship_place(whole, left.x, left.y, left.z);
    bc_ship_place(open, right.x, right.y, right.z);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, g_peers.peers[2].class_index);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        whole->shield_hp[i] = bc_registry_get_ship(&g_registry, g_peers.peers[1].class_index)->shield_hp[i] * 0.7f;
        open->shield_hp[i] = cls->shield_hp[i] * (i == 1 ? 0.1f : 1.0f);
    }
    ASSERT(runs("Fly", "Full") && runs("Fly", "Picks"));
    LOGS("10% and 10%");
    time_goes(1.0f);
    ASSERT(runs("Fly", "Told"));
    LOGS("active, Raider 1 to Pilot 2, at Pilot 2");
    /* Switched off they count for nothing. */
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) open->shield_hp[i] = cls->shield_hp[i];
    ASSERT(runs("Fly", "Full"));
    LOGS("100% and 100%");
    for (int i = 0; i < cls->ser_list.count; i++)
        if (!strcmp(cls->subsystems[cls->ser_list.entries[i].hp_index].type, "shield")) open->subsys_enabled[i] = 0;
    ASSERT(runs("Fly", "Full"));
    LOGS("0% and 0%");
}

TEST(a_ship_keeps_clear_of_what_is_in_its_way)
{
    f32 nearest[2] = { 1e9f, 1e9f };
    for (int careful = 0; careful < 2; careful++) {
        const bc_ship_state_t *ship = raider();
        ASSERT(ship);
        ASSERT(runs("Fly", careful ? "Avoids" : "Goes"));
        for (int i = 0; i < 1200; i++) {
            time_goes(0.05f);
            nearest[careful] = fminf(nearest[careful], to_depot(ship));
        }
    }
    printf("(%.0f and %.0f from it) ", nearest[0], nearest[1]);
    ASSERT(nearest[0] < 10.0f && nearest[1] > 25.0f);
}

/* Two of a script's ships, so far apart, flying at each other for two seconds: the hull each loses */
static bool meet(f32 apart, f32 speed, f32 lost[2], f32 *fastest)
{
    bc_ship_state_t *ship[2];
    for (int i = 0; i < 2; i++) {
        const bc_script_ship_t *s = bc_script_ship_named(i ? "Raider 2" : "Raider 1");
        if (!s) return false;
        ship[i] = &g_peers.peers[s->slot].ship;
        for (int k = 0; k < BC_MAX_SUBSYSTEMS; k++) ship[i]->subsystem_hp[k] = 1e6f;      /* nothing ends it */
        ship[i]->hull_hp = 1e6f;
        bc_ship_place(ship[i], 5000.0f, i ? apart : 0.0f, 0.0f);
    }
    bc_script_ships_collide(1.0f / 30.0f);          /* whatever touched before is forgotten, or rests */
    ship[0]->vel.y = speed;
    ship[1]->vel.y = -speed;
    for (int k = 0; k < 60; k++) {
        for (int i = 0; i < 2; i++) ship[i]->pos = bc_vec3_add(ship[i]->pos, bc_vec3_scale(ship[i]->vel, 1.0f / 30.0f));
        bc_script_ships_collide(1.0f / 30.0f);
    }
    for (int i = 0; i < 2; i++) lost[i] = 1e6f - ship[i]->hull_hp;
    *fastest = fmaxf(ship[0]->vel.y, -ship[1]->vel.y);
    return true;
}

/* What no player reports the server does itself: two ships of a script that run into each other
 * are pushed apart and hurt, unless the script says they pass or take no harm. */
TEST(ships_of_a_script_that_meet_are_hurt)
{
    f32 lost[2], fastest;
    ASSERT(raider() && bc_script_ship_named("Raider 2"));
    ASSERT(meet(20.0f, 8.0f, lost, &fastest));
    printf("(hull %.0f and %.0f, then %.1f) ", lost[0], lost[1], fastest);
    ASSERT(lost[0] > 500.0f && lost[1] > 500.0f && fastest < 0.0f);     /* and they fly apart */
    ASSERT(meet(1.0f, 0.0f, lost, &fastest));       /* made in one place: nothing while both rest */
    ASSERT(lost[0] == 0.0f && lost[1] == 0.0f);
    ASSERT(meet(1.0f, 0.5f, lost, &fastest));       /* and as soon as they move, again and again */
    printf("(in each other %.0f) ", lost[0]);
    ASSERT(lost[0] > 2000.0f && lost[1] > 2000.0f);

    static const char *const SAYS_NO[][2] = { { "Passes", "Solid" }, { "Through", "Against" } };
    for (int i = 0; i < 2; i++) {
        ASSERT(runs("Fly", SAYS_NO[i][0]) && meet(20.0f, 8.0f, lost, &fastest));
        ASSERT(lost[0] == 0.0f && lost[1] == 0.0f && fastest == 8.0f);
        ASSERT(runs("Fly", SAYS_NO[i][1]) && meet(20.0f, 8.0f, lost, &fastest));
        ASSERT(lost[0] > 500.0f && lost[1] > 500.0f);
    }
    ASSERT(runs("Fly", "Unhurt") && meet(20.0f, 8.0f, lost, &fastest));
    ASSERT(lost[0] == 0.0f && lost[1] > 500.0f && fastest < 0.0f);

    /* The server's setting is about players' ships */
    g_collision_dmg = false;
    const bool met = meet(20.0f, 8.0f, lost, &fastest);
    g_collision_dmg = true;
    ASSERT(met && lost[1] > 500.0f);

    /* A player's ship in the way: that player's game tells of it, not this */
    bc_script_ship_t *second = bc_script_ship_named("Raider 2");
    second->player = 2;
    ASSERT(meet(20.0f, 8.0f, lost, &fastest));
    ASSERT(lost[0] == 0.0f && lost[1] == 0.0f && fastest == 8.0f);
    second->player = 0;
}

/* On the original a ship whose orders have not begun yet drifts off after a hit and slows down.
 * It does not come back to where it stood, into the other once more. */
TEST(a_ship_nobody_steers_yet_drifts_off_when_hit)
{
    f32 lost[2], fastest;
    ASSERT(raider() && bc_script_ship_named("Raider 2"));
    const bc_script_ship_t *const s[2] = { bc_script_ship_named("Raider 1"), bc_script_ship_named("Raider 2") };
    for (int i = 0; i < 2; i++) bc_script_flight(s[i])->flown = false;
    ASSERT(!bc_script_mission_flies(s[0]->slot, 0.033f));
    ASSERT(meet(20.0f, 3.0f, lost, &fastest) && lost[0] == 0.0f);   /* not there yet */
    ASSERT(meet(12.0f, 3.0f, lost, &fastest) && lost[0] > 500.0f);
    bc_ship_state_t *ship = &g_peers.peers[s[0]->slot].ship, *other = &g_peers.peers[s[1]->slot].ship;
    const f32 hull = ship->hull_hp, apart = bc_vec3_dist(ship->pos, other->pos), speed = bc_vec3_len(ship->vel);
    for (int k = 0; k < 150; k++) {
        ASSERT(bc_script_mission_flies(s[0]->slot, 1.0f / 30.0f) && bc_script_mission_flies(s[1]->slot, 1.0f / 30.0f));
        bc_script_ships_collide(1.0f / 30.0f);
    }
    printf("(%.1f apart, then %.1f; speed %.1f, then %.1f) ", apart, bc_vec3_dist(ship->pos, other->pos), speed, bc_vec3_len(ship->vel));
    ASSERT(ship->hull_hp == hull && bc_vec3_dist(ship->pos, other->pos) > apart && bc_vec3_len(ship->vel) < 0.5f * speed);
}

/* A mission of a mode can have a function of its own called later. The camera's steps are not run. */
TEST(a_mission_calls_itself_later)
{
    ASSERT(raider() && runs("Fly", "Later"));
    time_goes(4.0f);
    SAYS("Multiplayer.Episode.Waves.Waves", "seen", "");
    time_goes(1.5f);                                /* a step that fails does not hold up the next */
    SAYS("Multiplayer.Episode.Waves.Waves", "seen", "told a");
    ASSERT(runs("Fly", "Many"));                    /* what nobody plays takes no room from the rest */
    time_goes(3.0f);
    SAYS("Multiplayer.Episode.Waves.Waves", "seen", "told a+, told a++");
}

/* Ships of a side: on the original a mod's own script says what comes of it, not the host */
TEST(a_script_hears_of_ships_of_a_side_that_meet)
{
    f32 lost[2], fastest;
    ASSERT(raider() && bc_script_ship_named("Raider 2"));
    ASSERT(runs("Fly", "Sides") && meet(20.0f, 8.0f, lost, &fastest));
    ASSERT(lost[0] == 0.0f && lost[1] == 0.0f && fastest < 0.0f);       /* pushed apart, and no more */
    LOGS("");
    ASSERT(runs("Fly", "Listens") && meet(20.0f, 8.0f, lost, &fastest));
    printf("(hull %.0f and %.0f) ", lost[0], lost[1]);
    LOGS("Raider 2 into Raider 1, 1 point, 1, Raider 1 into Raider 2, 1 point, 1");
    g_collision_dmg = false;
    const bool met = meet(20.0f, 8.0f, lost, &fastest);
    g_collision_dmg = true;
    ASSERT(met && fastest == 8.0f);                 /* and with collisions off they pass */
    LOGS("");

    /* What the script does to a ship counts when its call is over */
    const int slot = bc_script_ship_named("Raider 1")->slot;
    ASSERT(g_peers.peers[slot].ship.alive && runs("Fly", "Breaks"));
    bc_script_mission_tick();
    ASSERT(!g_peers.peers[slot].ship.alive && g_peers.peers[bc_script_ship_named("Raider 2")->slot].ship.alive);
}

/* One that is destroyed by it is lost to nobody */
TEST(a_script_ship_lost_by_running_into_another_is_nobodys_kill)
{
    f32 lost[2], fastest;
    ASSERT(raider() && bc_script_ship_named("Raider 2"));
    const int slot = bc_script_ship_named("Raider 1")->slot;
    ASSERT(meet(20.0f, 8.0f, lost, &fastest));
    g_peers.peers[slot].ship.hull_hp = 10.0f;
    bc_ship_state_t *ship = &g_peers.peers[slot].ship, *other = &g_peers.peers[bc_script_ship_named("Raider 2")->slot].ship;
    bc_ship_place(ship, 5000.0f, 0.0f, 0.0f);
    bc_ship_place(other, 5000.0f, 1.0f, 0.0f);
    other->vel.y = -0.5f;
    const i32 kills = g_peers.peers[1].kills + g_peers.peers[2].kills;
    bc_script_ships_collide(1.0f / 30.0f);
    ASSERT(!ship->alive && other->alive);
    ASSERT_EQ_INT(kills, g_peers.peers[1].kills + g_peers.peers[2].kills);
}

/* Planets and nebulae do to a script's ship what they do to a player's, and its loss is
 * nobody's kill. One that burns down is not lost again. */
TEST(a_scripts_ship_is_harmed_by_a_nebula_and_a_planet)
{
    bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const int slot = bc_script_ship_named("Raider 1")->slot;
    ASSERT(slot >= BC_BASE_SLOT);
    bc_world_t *was = malloc(sizeof(*was));
    ASSERT(was);
    *was = g_world;
    memset(&g_world, 0, sizeof(g_world));
    gets_ship(1);

    g_world.nebula_count = 1;
    bc_nebula_t *n = &g_world.nebulae[0];
    n->place = ship->place;
    n->sphere_count = 1;
    n->centre[0] = ship->pos;
    n->radius[0] = 50.0f;
    n->shield_damage = 20.0f;
    f32 side[BC_MAX_SHIELD_FACINGS];
    memcpy(side, ship->shield_hp, sizeof(side));
    f32 hull = ship->hull_hp;
    ASSERT(bc_world_step(slot, 1.0f));
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++)
        ASSERT(fabsf(side[i] - ship->shield_hp[i] - 20.0f) < 0.01f);
    ASSERT(ship->hull_hp == hull);
    n->hull_damage = 5.0f;
    ship->shield_hp[0] = 0.0f;
    ASSERT(bc_world_step(slot, 1.0f) && fabsf(hull - ship->hull_hp - 5.0f) < 0.01f);

    /* out of it again, nothing more */
    n->centre[0].x += 5000.0f;
    hull = ship->hull_hp;
    ASSERT(bc_world_step(slot, 1.0f) && ship->hull_hp == hull);

    bc_body_t *b = &g_world.bodies[0];
    b->kind = BC_BODY_PLANET;
    b->place = ship->place;
    b->pos = ship->pos;
    b->radius = 50.0f;
    g_world.body_count = 1;
    const i32 id = ship->object_id, kills = g_player_kills[1];
    const int losses = (int)g_ship_losses[slot];
    ASSERT(!bc_world_step(slot, 0.1f));
    ASSERT(!g_peers.peers[slot].has_ship && ship->dying_time > 0.0f && bc_script_ship_by_id(id));
    ASSERT_EQ_INT(losses + 1, (int)g_ship_losses[slot]);

    const f32 burns = ship->dying_time;
    g_world.body_count = 0;
    n->centre[0] = ship->pos;
    ASSERT(!bc_world_step(slot, 1.0f) && ship->dying_time == burns);
    ASSERT_EQ_INT(losses + 1, (int)g_ship_losses[slot]);
    ASSERT_EQ_INT((int)kills, (int)g_player_kills[1]);
    g_world = *was;
    free(was);
}

/* The depot's script looks along a line, 10 further each time, for a place with 30 around it. A
 * sun there counts with its glow, one of another place not at all. */
TEST(a_free_place_is_free_of_planets_too)
{
    f32 stands[3];
    for (int sun = 0; sun < 3; sun++) {
        ASSERT(begin(WAVES));
        if (sun) g_world.bodies[g_world.body_count++] = (bc_body_t){ .kind = BC_BODY_SUN, .place = (u8)(sun - 1),
            .pos = { stands[0], 0.0f, 0.0f }, .radius = 20.0f, .extent = 45.0f };
        bc_server_ships_start();
        ASSERT(g_peers.peers[BC_BASE_SLOT].has_ship);
        stands[sun] = g_peers.peers[BC_BASE_SLOT].ship.pos.x;
    }
    ASSERT(fabsf(stands[1] - stands[0] - 80.0f) < 0.01f && stands[2] == stands[0]);
}

/* A sun that covers every place the script would take: the search has no end of its own, and the
 * original hangs in it. Here it is ended, and the log says once that the ship may stand in the sun. */
static int g_no_place_said;
static void hears_no_place(bc_log_level_t level, const char *tag, const char *fmt, va_list args)
{
    (void)level; (void)args;
    if (!strcmp(tag, "script") && strstr(fmt, "places in a row")) g_no_place_said++;
}
TEST(a_search_for_a_place_that_finds_none_is_ended)
{
    ASSERT(begin(WAVES));
    g_world.bodies[g_world.body_count++] = (bc_body_t){ .kind = BC_BODY_SUN, .radius = 1e6f, .extent = 2e6f };
    g_no_place_said = 0;
    bc_log_set_hook(hears_no_place, LOG_WARN);
    bc_server_ships_start();
    bc_log_set_hook(NULL, LOG_WARN);
    ASSERT_EQ_INT(1, g_no_place_said);
    ASSERT(g_m.tick_steps <= BEGIN_STEPS + 1000);       /* the longest a start may take, and no more */
    ASSERT(bc_script_mission_on());
}

/* Without a script's mission the server's own ships are left alone. */
TEST(a_station_without_a_script_is_not_harmed)
{
    bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const int slot = bc_script_ship_named("Raider 1")->slot;
    const int bodies = g_world.body_count;
    const bc_body_t first = g_world.bodies[0];
    g_world.bodies[0] = (bc_body_t){ .kind = BC_BODY_PLANET, .place = ship->place, .pos = ship->pos, .radius = 50.0f };
    g_world.body_count = 1;
    g_m.on = false;
    ASSERT(bc_world_step(slot, 1.0f) && ship->alive);
    g_m.on = true;
    ASSERT(!bc_world_step(slot, 1.0f));
    g_world.bodies[0] = first;
    g_world.body_count = bodies;
}

/* What a ship's systems are given together, and one kind of them */
static f32 given(const bc_ship_state_t *ship, const char *type)
{
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, ship->class_index);
    f32 sum = 0.0f, most;
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        const bc_subsystem_def_t *def = bc_ship_part(cls, e->hp_index, &most);
        if (e->normal_power <= 0.0f || e->power_mode == BC_POWER_MODE_BACKUP_ONLY) continue;
        if (!type || (def && !strcmp(def->type, type))) sum += e->normal_power * (f32)ship->power_pct[i] / 100.0f;
    }
    return sum;
}

static void runs_dry(bc_ship_state_t *ship, f32 seconds)
{
    for (int i = 0; i < (int)(seconds * 10.0f); i++) {
        ship->main_battery = 0.0f;
        time_goes(0.05f);
    }
}

/* With empty batteries the systems get a tenth of what the reactor makes, the sensors a quarter
 * of an engine's share; with full ones each gets all it takes. Its order goes on meanwhile. */
TEST(a_ship_shares_out_its_power)
{
    bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, ship->class_index);
    ASSERT(cls->power_output > 0.0f && cls->main_battery_limit > 0.0f);
    ship->main_battery = 0.0f;
    ASSERT(runs("Fly", "Shares"));
    time_goes(1.0f);
    LOGS("Raider 1 to Depot, active");
    const f32 low = given(ship, NULL), engine = given(ship, "impulse_engine");
    ASSERT(low > 0.0f && low < 0.13f * cls->power_output);
    ASSERT(engine > 0.0f && fabsf(given(ship, "sensor") / engine - 0.25f) < 0.05f);
    ship->main_battery = cls->main_battery_limit;
    ship->backup_battery = cls->backup_battery_limit;
    time_goes(1.0f);
    ASSERT(fabsf(given(ship, NULL) - low) < 0.001f);            /* it looks every three seconds */
    time_goes(3.0f);
    ASSERT(given(ship, "impulse_engine") > engine * 2.0f && given(ship, NULL) > cls->power_output);
    /* What draws nothing now keeps its share and leaves it unused: a system that is off, and a
     * tractor beam that holds nothing */
    bc_ss_list_t *list = (bc_ss_list_t *)&cls->ser_list;
    int sensor = -1, last = -1;
    for (int i = 0; i < list->count; i++) {
        f32 most;
        const bc_subsystem_def_t *def = bc_ship_part(cls, list->entries[i].hp_index, &most);
        if (def && !strcmp(def->type, "sensor")) sensor = i;
        else if (list->entries[i].normal_power > 0.0f && list->entries[i].format == BC_SS_FORMAT_POWERED &&
                 def && strcmp(def->type, "impulse_engine")) last = i;
    }
    ASSERT(sensor >= 0 && last >= 0);
    runs_dry(ship, 4.0f);
    const f32 all_on = given(ship, "impulse_engine");
    ASSERT(all_on > 0.0f && ship->power_pct[sensor] > 0 && ship->power_pct[last] > 0);
    ship->subsys_enabled[sensor] = false;
    runs_dry(ship, 4.0f);
    ASSERT_EQ_INT(ship->power_pct[sensor], 0);
    ASSERT(fabsf(given(ship, "impulse_engine") - all_on) < 0.001f * all_on);
    list->entries[last].power_mode = BC_POWER_MODE_BACKUP_FIRST;    /* it needs little and gave back the rest */
    runs_dry(ship, 4.0f);
    ASSERT_EQ_INT(ship->power_pct[last], 0);
    ASSERT(given(ship, "impulse_engine") < 0.9f * all_on);
    ship->tractor_beam = 0;
    runs_dry(ship, 4.0f);
    ASSERT(ship->power_pct[last] > 0 && fabsf(given(ship, "impulse_engine") - all_on) < 0.001f * all_on);
    list->entries[last].power_mode = 0;
}

/* As in the game a name is there once; what a player is called stops no wave */
/* A ship of the script's that fires at the first pilot, a hundred ahead of it */
static bc_ship_state_t *hunter(void)
{
    if (!raider() || !runs("Fly", "Hunts")) return NULL;
    const bc_script_ship_t *s = bc_script_ship_named("Hunter");
    bc_ship_place(&g_peers.peers[1].ship, 0.0f, -300.0f, 0.0f);
    bc_ship_place(&g_peers.peers[2].ship, 0.0f, -500.0f, 0.0f);
    forget();
    return s ? &g_peers.peers[s->slot].ship : NULL;
}
/* A ship's cloak, and what a player is told of it. */
static void cloak_goes(bc_peer_t *p, f32 seconds)
{
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    for (f32 t = 0.0f; t < seconds; t += 0.1f) {
        bc_ship_power_own_tick(&p->ship, cls, 0.1f);
        bc_cloak_run((int)(p - g_peers.peers), cls, 0.1f);
    }
}
static bool told_cloaked(const bc_peer_t *p)
{
    u8 msg[512];
    bc_viewer_record_t rec = { 0 };
    bc_state_update_t su;
    const int len = bc_viewer_build_update(&rec, &p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                                           false, 1.0f, msg, sizeof(msg));
    return len > 0 && bc_parse_state_update(msg, len, &su) && su.has_cloak && su.cloaked;
}
TEST(players_are_told_that_a_ship_cloaks)
{
    ASSERT(hunter());
    bc_peer_t *p = &g_peers.peers[bc_script_ship_named("Hunter")->slot];
    ASSERT(!told_cloaked(p));
    ASSERT(runs("Fly", "Hides") && told_cloaked(p));
    cloak_goes(p, 1.0f);
    ASSERT(runs("Fly", "Hidden"));
    LOGS("1100");
    cloak_goes(p, 10.0f);                                   /* and it stays so, with power */
    ASSERT(runs("Fly", "Hidden") && told_cloaked(p) && !bc_cloak_shields_active(&p->ship));
    LOGS("1010");
    ASSERT(runs("Fly", "Shows") && runs("Fly", "Hidden") && !told_cloaked(p));
    LOGS("0001");
    cloak_goes(p, 10.0f);
    ASSERT(runs("Fly", "Hidden") && bc_cloak_shields_active(&p->ship));
    LOGS("0000");
    /* Short of power it comes out by itself. */
    ASSERT(runs("Fly", "Hides"));
    cloak_goes(p, 10.0f);
    ASSERT(p->ship.cloak_state == BC_CLOAK_CLOAKED);
    for (int i = 0; i < 20 && told_cloaked(p); i++) {
        p->ship.main_battery = p->ship.backup_battery = 0.0f;
        p->ship.main_conduit_remaining = p->ship.backup_conduit_remaining = 0.0f;
        cloak_goes(p, 0.1f);
    }
    ASSERT(runs("Fly", "Hidden") && !told_cloaked(p));
    LOGS("0001");
}

/* What the first pilot was told of a ship's weapons: the station fires, too. */
static int says_of(const bc_ship_state_t *ship, u8 opcode, const u8 **last)
{
    int n = 0;
    for (const bc_reliable_entry_t *e = g_peers.peers[1].reliable_out.first; e; e = e->next) {
        const u8 *m = e->data + 5, *id = m + (opcode == BC_OP_START_FIRING || opcode == BC_OP_STOP_FIRING ? 13 : 1);
        if (m[0] != opcode) continue;
        const i32 weapon = (i32)((u32)id[0] | (u32)id[1] << 8 | (u32)id[2] << 16 | (u32)id[3] << 24);
        if (weapon <= ship->object_id || weapon > ship->object_id + 255) continue;
        n++;
        if (last) *last = m;
    }
    return n;
}
static int shots(const bc_ship_state_t *ship) { return says_of(ship, BC_OP_TORPEDO_FIRE, NULL) + says_of(ship, BC_OP_PULSE_FIRE, NULL); }

TEST(a_ship_fires_as_its_order_says)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    const i32 pilot = g_peers.peers[1].ship.object_id;
    const u8 *msg = NULL;
    bc_torpedo_event_t shot;
    int most = 0;
    f32 last = -1.0f;
    for (int before = 0, i = 0; i < 100; i++) {
        time_goes(0.05f);
        const int now = says_of(ship, BC_OP_TORPEDO_FIRE, NULL);
        if (now == before) continue;
        ASSERT_EQ_INT(before + 1, now);             /* never two at once, nor sooner than half a second */
        ASSERT(last < 0.0f || g_game_time - last > 0.45f);
        last = g_game_time;
        most = before = now;
    }
    LOGS("active, uses 3");
    ASSERT(most >= 1 && says_of(ship, BC_OP_PULSE_FIRE, NULL) >= 2);
    ASSERT(says_of(ship, BC_OP_TORPEDO_FIRE, &msg) && bc_parse_torpedo_fire(msg, 20, &shot));
    ASSERT(shot.has_target && shot.target_id == pilot && shot.vel_y > 0.99f);
    ASSERT_EQ_INT(pilot, ship->phaser_target_id);
    ASSERT_EQ_INT(2, ship->phaser_level);
    const int said = says_of(ship, BC_OP_START_FIRING, NULL);
    printf("(told %d times in ten seconds) ", said);
    ASSERT(said >= 4 && said <= 6);
    /* The tubes are empty after a while, and fire again as they load. */
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, ship->class_index);
    f32 loads = 0.0f;
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *w = &cls->subsystems[i];
        if (strcmp(w->type, "torpedo_tube") || w->direction.y < 0.5f) continue;
        loads += (f32)(w->max_ready > 1 ? w->max_ready : 1) + 60.0f / w->reload_delay;
    }
    time_goes(55.0f);
    const int fired = says_of(ship, BC_OP_TORPEDO_FIRE, NULL);
    printf("(%d torpedoes in a minute, %.1f at most) ", fired, loads);
    ASSERT(fired > most && (f32)fired <= loads + 0.5f && (f32)fired >= loads * 0.6f);
    /* It ceases at once, and nobody is told of that. */
    ASSERT(runs("Fly", "Spares"));
    ASSERT_EQ_INT(-1, ship->phaser_target_id);
    const int then = shots(ship);
    time_goes(3.0f);
    ASSERT_EQ_INT(then, shots(ship));
    ASSERT_EQ_INT(0, says_of(ship, BC_OP_STOP_FIRING, NULL));
}

/* When the ship's cannons fired within a time: how many at each of those moments */
static int volleys(const bc_ship_state_t *ship, f32 seconds, f32 when[], int many[], int most)
{
    const f32 until = g_game_time + seconds;
    int n = 0, before = says_of(ship, BC_OP_PULSE_FIRE, NULL);
    while (g_game_time < until) {
        time_goes(0.05f);
        const int now = says_of(ship, BC_OP_PULSE_FIRE, NULL);
        if (now > before && n < most) { when[n] = g_game_time; many[n++] = now - before; }
        before = now;
    }
    return n;
}

/* A ship's weapon systems are stepped every 0.33 s. Cannons that fire one at a time fire one
 * in a step, each in its turn; the others all that can. Steps without a target are lost. */
TEST(cannons_fire_in_steps)
{
    enum { MOST = 40 };
    for (int single = 0; single < 2; single++) {
        bc_ship_state_t *ship = hunter();
        ASSERT(ship && runs("Fly", "Spares"));
        const bc_script_ship_t *s = bc_script_ship_named("Hunter");
        bc_ship_class_t *cls = (bc_ship_class_t *)bc_registry_get_ship(&g_registry, ship->class_index);
        const bc_ship_class_t was = *cls;
        const i32 pilot = g_peers.peers[1].ship.object_id;
        const bc_vec3_t middle = { 0.0f, 0.0f, 0.0f };
        f32 when[3][MOST];
        int many[3][MOST], n[3], cannons = 0;
        cls->pulses_single = single != 0;
        for (int i = 0; i < cls->subsystem_count; i++) {
            bc_subsystem_def_t *w = &cls->subsystems[i];
            if (strcmp(w->type, "pulse_weapon")) continue;
            cannons++;
            w->max_charge = 5.0f;
            w->min_firing_charge = w->discharge_rate = 1.0f;
            w->cooldown_time = 0.1f;
        }
        for (int i = 0; i < 3; i++) {
            time_goes(3.0f);                        /* nine steps without a target */
            for (int k = 0; k < BC_MAX_PHASER_BANKS; k++) ship->phaser_charge[k] = 5.0f;
            forget();
            bc_script_guns_fire_at(s, BC_GUNS_CANNONS, pilot, middle);
            n[i] = volleys(ship, 1.5f, when[i], many[i], MOST);
            bc_script_guns_cease(s, BC_GUNS_CANNONS, pilot);
        }
        *cls = was;
        ASSERT(cannons >= 2);
        for (int i = 0; i < 3; i++) {
            ASSERT(n[i] >= 4 && n[i] <= 5);
            for (int k = 0; k < n[i]; k++) {
                ASSERT_EQ_INT(single ? 1 : cannons, many[i][k]);
                ASSERT(k == 0 || (when[i][k] - when[i][k - 1] > 0.25f && when[i][k] - when[i][k - 1] < 0.45f));
            }
        }
    }
}

/* Where in its step a ship's weapon system begins is left to chance: how long the first bolt
 * takes differs from ship to ship, and is never more than a step. */
TEST(weapon_systems_begin_anywhere_in_their_step)
{
    f32 least = 1.0f, most = 0.0f;
    for (int ships = 0; ships < 40; ships++) {
        bc_ship_state_t *ship = hunter();
        ASSERT(ship && runs("Fly", "Spares"));
        time_goes(1.0f);
        for (int k = 0; k < BC_MAX_PHASER_BANKS; k++) ship->phaser_charge[k] = 5.0f;
        forget();
        bc_script_guns_fire_at(bc_script_ship_named("Hunter"), BC_GUNS_CANNONS, g_peers.peers[1].ship.object_id,
                               (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
        const f32 asked = g_game_time;
        while (g_game_time - asked < 1.0f && !says_of(ship, BC_OP_PULSE_FIRE, NULL)) time_goes(0.05f);
        const f32 waits = g_game_time - asked;
        if (waits < least) least = waits;
        if (waits > most) most = waits;
    }
    printf("(%.2f to %.2f s) ", least, most);
    ASSERT(most < 0.45f && most - least > 0.12f);
}

/* Shots of each kind within three seconds, with the target this far off its nose */
static void shots_at(bc_ship_state_t *ship, f32 degrees, int *bolts, int *torpedoes)
{
    const f32 off = degrees * 3.14159265f / 180.0f;
    bc_ship_place(&g_peers.peers[1].ship, ship->pos.x + 100.0f * sinf(off), ship->pos.y + 100.0f * cosf(off), ship->pos.z);
    time_goes(2.0f);                                /* what it was at before is over */
    for (int k = 0; k < BC_MAX_PHASER_BANKS; k++) ship->phaser_charge[k] = 5.0f;
    bc_script_guns_load(bc_script_ship_named("Hunter"), ship->torpedo_type, true);
    forget();
    time_goes(3.0f);
    *bolts = says_of(ship, BC_OP_PULSE_FIRE, NULL);
    *torpedoes = says_of(ship, BC_OP_TORPEDO_FIRE, NULL);
}

/* Cannons that need no aiming wait for no angle. Torpedoes always do, until a tube points at the target. */
TEST(unaimed_cannons_wait_for_no_angle)
{
    for (int unaimed = 0; unaimed < 2; unaimed++) {
        bc_ship_state_t *ship = hunter();
        ASSERT(ship);
        bc_ship_class_t *cls = (bc_ship_class_t *)bc_registry_get_ship(&g_registry, ship->class_index);
        const bc_ship_class_t was = *cls;
        int ahead[2], aside[2], past[2];
        cls->pulses_unaimed = unaimed != 0;
        for (int i = 0; i < cls->subsystem_count; i++)
            if (!strcmp(cls->subsystems[i].type, "pulse_weapon")) cls->subsystems[i].max_charge = 5.0f;
        shots_at(ship, 0.0f, &ahead[0], &ahead[1]);
        shots_at(ship, 16.0f, &aside[0], &aside[1]); /* past the order's 0.98, within every arc */
        shots_at(ship, 80.0f, &past[0], &past[1]);
        *cls = was;
        printf("(%d: %d %d, %d %d, %d %d) ", unaimed, ahead[0], ahead[1], aside[0], aside[1], past[0], past[1]);
        ASSERT(ahead[0] > 0 && ahead[1] > 0);
        ASSERT((aside[0] > 0) == (unaimed != 0));
        ASSERT(aside[1] == 0);
        ASSERT(past[0] == 0 && past[1] == 0);       /* each still keeps to its arc */
    }
}

/* Nobody on and nothing to do for any script: what the server asks for itself every tick is
 * given back all the same, for as long as it runs. */
TEST(a_quiet_mission_takes_no_more_memory)
{
    ASSERT(hunter());
    time_goes(5.0f);
    size_t most = 0;
    for (int i = 0; i < 2000; i++) bc_script_mission_tick();    /* the clock stands still */
    const size_t before = py_memory(g_m.vm);
    for (int i = 0; i < 60000; i++) {
        bc_script_mission_tick();
        if (py_memory(g_m.vm) > most) most = py_memory(g_m.vm);
    }
    printf("(%u KB, at most %u) ", (unsigned)(before / 1024), (unsigned)(most / 1024));
    ASSERT(most < before + 2u * 1024 * 1024);
    time_goes(5.0f);                                /* and the ships still have their orders */
    ASSERT(waits(1, BC_OP_TORPEDO_FIRE, NULL) + waits(1, BC_OP_PULSE_FIRE, NULL) > 0);
}

/* Its shots count as a player's do: past the mark, a game they don't concern gets them by name. */
TEST(a_ships_shots_are_counted)
{
    ASSERT(hunter());
    forget();
    g_named_shots_after = 1;
    time_goes(10.0f);
    g_named_shots_after = -1;
    int plain[3], named[3];
    for (int i = 1; i <= 2; i++) {
        plain[i] = waits(i, BC_OP_TORPEDO_FIRE, NULL) + waits(i, BC_OP_PULSE_FIRE, NULL);
        named[i] = waits(i, BC_OP_OBJ_CREATE, NULL);
    }
    printf("(%d and %d of the one it fires at, %d and %d of the other) ", plain[1], named[1], plain[2], named[2]);
    ASSERT_EQ_INT(plain[1] + named[1], plain[2] + named[2]);
    ASSERT(plain[1] > plain[2] && named[2] > named[1]);
}

/* It fires at the one its order picks, not at the first it was told of, and that is who has hurt
 * it most: a player or a ship of the server's. */
TEST(a_ship_fires_at_the_target_it_picks)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    const bc_script_ship_t *base = bc_script_ship_in(BC_BASE_SLOT);
    ASSERT(runs("Fly", "HuntsBoth"));
    time_goes(4.0f);
    ASSERT(base);
    ASSERT_EQ_INT(base->id, ship->phaser_target_id);
    const int slot = bc_script_ship_named("Hunter")->slot;
    const f32 hull = bc_registry_get_ship(&g_registry, ship->class_index)->hull_hp;
    for (int i = 0; i < 2; i++) {
        const bc_ship_state_t well = *ship;
        for (int hits = i ? 120 : 60; hits > 0; hits--) {
            shoot_down(slot, i ? BC_BASE_SLOT : 2, 0.05f * hull);
            ASSERT(ship->alive);
            *ship = well;
        }
        time_goes(6.0f);
        ASSERT_EQ_INT(i ? base->id : g_peers.peers[2].ship.object_id, ship->phaser_target_id);
    }
}

/* An order that hears of its weapons may change its target in that moment, whichever step it is
 * at; the old one is not fired at any more. */
TEST(a_target_dropped_while_it_fires_stays_dropped)
{
    for (int i = 0; i < 6; i++) {
        const bc_ship_state_t *ship = hunter();     /* a new one, as an order without a target is over */
        ASSERT(ship);
        time_goes(4.0f + 0.1f * (f32)i);
        ASSERT_EQ_INT(g_peers.peers[1].ship.object_id, ship->phaser_target_id);
        ASSERT(runs("Fly", "Turns"));
        time_goes(1.5f);
        ASSERT_EQ_INT(-1, ship->phaser_target_id);
        const int then = shots(ship);
        time_goes(1.5f);
        ASSERT_EQ_INT(then, shots(ship));
    }
}

/* Another kind of torpedo loads from the start, unless the script asks for it at once. */
TEST(tubes_load_as_the_script_asks)
{
    ASSERT(hunter());
    (void)heard("Fly", "log");
    ASSERT(runs("Fly", "Loads"));
    LOGS("1, 0, 1, 0");
}

static int first_tube(const bc_ship_class_t *cls)
{
    int hp = 0;
    while (hp < cls->subsystem_count && strcmp(cls->subsystems[hp].type, "torpedo_tube")) hp++;
    return hp;
}
static int all_ready(const bc_script_ship_t *s)
{
    int sum = 0;
    for (int tube = 0; tube < BC_MAX_TORPEDO_TUBES; tube++) sum += bc_script_guns_ready(s, tube);
    return sum;
}

/* What a hand-made ship may leave out, and a sky full of shots */
TEST(a_shot_that_cannot_fly_is_not_fired)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    const bc_script_ship_t *s = bc_script_ship_named("Hunter");
    bc_ship_class_t *cls = (bc_ship_class_t *)bc_registry_get_ship(&g_registry, ship->class_index);
    const int hp = first_tube(cls);
    const bc_vec3_t out = cls->subsystems[hp].direction, none = { 0.0f, 0.0f, 0.0f };
    const u8 *msg = NULL;
    bc_torpedo_event_t shot;
    /* A tube that says no direction fires over the bow. */
    ship->vel = none;
    cls->subsystems[hp].direction = none;
    const bool fired = bc_ship_fires_torpedo(s->slot, hp, 0, none);
    cls->subsystems[hp].direction = out;
    ASSERT(fired && says_of(ship, BC_OP_TORPEDO_FIRE, &msg) == 1 && bc_parse_torpedo_fire(msg, 20, &shot));
    ASSERT(shot.vel_x * ship->fwd.x + shot.vel_y * ship->fwd.y + shot.vel_z * ship->fwd.z > 0.99f);
    /* Where no more shots fly, none is told of and the torpedo stays in its tube. */
    forget();
    const int ready = all_ready(s);
    static bool was[BC_MAX_TORPEDOES];
    for (int i = 0; i < BC_MAX_TORPEDOES; i++) { was[i] = g_torpedoes.torpedoes[i].active; g_torpedoes.torpedoes[i].active = true; }
    bc_script_guns_fire_ahead(s, hp);
    const int left = all_ready(s), told = shots(ship);
    g_torpedoes.torpedoes[0].active = false;        /* room for one */
    bc_script_guns_fire_ahead(s, hp);
    for (int i = 0; i < BC_MAX_TORPEDOES; i++) g_torpedoes.torpedoes[i].active = was[i];
    ASSERT(ready > 0);
    ASSERT_EQ_INT(ready, left);
    ASSERT_EQ_INT(0, told);
    ASSERT_EQ_INT(ready - 1, all_ready(s));
    ASSERT_EQ_INT(1, shots(ship));
}

/* No more is in the tubes at first than the ship carries. */
TEST(a_new_ships_tubes_hold_what_it_carries)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    bc_ship_class_t *cls = (bc_ship_class_t *)bc_registry_get_ship(&g_registry, ship->class_index);
    const bc_script_ship_t *s = bc_script_ship_named("Hunter");
    const i32 store = cls->torpedo_store[0];
    int ready[3];
    for (int i = 0; i < 3; i++) {
        cls->torpedo_store[0] = i - 1;              /* no end, none, one */
        bc_script_guns_clear();
        ready[i] = all_ready(s);
    }
    cls->torpedo_store[0] = store;
    ASSERT(ready[0] > 1);
    ASSERT_EQ_INT(0, ready[1]);
    ASSERT_EQ_INT(1, ready[2]);
}

static bool any_at(const bc_script_ship_t *s, i32 target)
{
    return bc_script_guns_aims_at(s, BC_GUNS_TUBES, target) || bc_script_guns_aims_at(s, BC_GUNS_PHASERS, target) ||
           bc_script_guns_aims_at(s, BC_GUNS_CANNONS, target);
}
TEST(it_ceases_at_a_target_a_script_replaces_and_when_it_is_off)
{
    for (int off = 0; off < 2; off++) {
        ASSERT(hunter());
        const bc_script_ship_t *s = bc_script_ship_named("Hunter");
        time_goes(3.0f);
        ASSERT(any_at(s, g_peers.peers[1].ship.object_id));
        ASSERT(runs("Fly", off ? "Rests" : "Swaps"));
        time_goes(0.5f);
        ASSERT(!any_at(s, g_peers.peers[1].ship.object_id));
        /* Once: what somebody else has it fire at goes on. */
        bc_script_guns_fire_at(s, BC_GUNS_PHASERS, g_peers.peers[1].ship.object_id, (bc_vec3_t){ 0.0f, 0.0f, 0.0f });
        time_goes(1.0f);
        ASSERT(any_at(s, g_peers.peers[1].ship.object_id));
    }
}

/* A torpedo that is in and out again between two looks is told of as both. */
TEST(each_torpedo_loaded_and_fired_is_told_of)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    const bc_script_ship_t *s = bc_script_ship_named("Hunter");
    const int hp = first_tube(bc_registry_get_ship(&g_registry, ship->class_index));
    ASSERT(runs("Fly", "Spares") && runs("Fly", "Counted"));
    time_goes(0.3f);
    (void)heard("Fly", "log");
    bc_script_guns_fire_ahead(s, hp);
    bc_script_guns_load(s, 0, true);                /* the rest out, all in again */
    const int ready = all_ready(s);
    time_goes(0.2f);
    const char *log = heard("Fly", "log");
    int fired = 0, loaded = 0;
    for (const char *p = log; (p = strstr(p, "fired")) != NULL; p++) fired++;
    for (const char *p = log; (p = strstr(p, "loaded")) != NULL; p++) loaded++;
    printf("(%d in the tubes, %d out, %d in) ", ready, fired, loaded);
    ASSERT_EQ_INT(ready, fired);
    ASSERT_EQ_INT(ready, loaded);
}

/* A wave that gives everybody torpedoes again */
TEST(a_ship_is_given_all_its_torpedoes_again)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, ship->class_index);
    const bc_script_ship_t *s = bc_script_ship_named("Hunter");
    const i32 store = cls->torpedo_store[0];
    int kinds = 0;
    char want[40];
    for (int i = 0; i < BC_MAX_AMMO_TYPES; i++) if (cls->torpedo_types[i]) kinds = i + 1;
    ASSERT(runs("Fly", "Spares") && store > 1);
    bc_script_guns_fire_ahead(s, first_tube(cls));
    ASSERT_EQ_INT(store - 1, bc_script_guns_left(s, 0));
    (void)heard("Fly", "log");
    ASSERT(runs("Fly", "Stock"));
    snprintf(want, sizeof(want), "%d of %d kinds", (int)store - 1, kinds);
    ASSERT(strstr(heard("Fly", "log"), want));
    ASSERT_EQ_INT(store, bc_script_guns_left(s, 0));
}

TEST(the_orders_of_many_ships_have_room)
{
    ASSERT(hunter());
    py_budget(g_m.vm, CLOCK_STEPS);
    const bool good = runs("Fly", "Crowd");
    py_budget(g_m.vm, CALL_STEPS);
    ASSERT(good && strstr(heard("Fly", "log"), "2000 at once"));
}

TEST(what_a_ship_cannot_hit_it_does_not_fire_at)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    ASSERT(runs("Fly", "Behind"));
    time_goes(4.0f);
    for (const bc_reliable_entry_t *e = g_peers.peers[1].reliable_out.first; e; e = e->next) {
        bc_torpedo_event_t shot;
        if (e->data[5] == BC_OP_TORPEDO_FIRE && bc_parse_torpedo_fire(e->data + 5, 20, &shot)) ASSERT(shot.vel_y < 0.0f);
    }
    ASSERT_EQ_INT(0, says_of(ship, BC_OP_PULSE_FIRE, NULL));
    /* One of its own side in the way */
    ship = hunter();
    ASSERT(ship);
    ASSERT(runs("Fly", "Friends"));
    bc_ship_place(raider_there(), 0.0f, -350.0f, 0.0f);
    time_goes(4.0f);
    ASSERT_EQ_INT(0, shots(ship));
    ASSERT_EQ_INT(0, says_of(ship, BC_OP_START_FIRING, NULL));
    bc_ship_place(raider_there(), 90.0f, -350.0f, 0.0f);
    time_goes(4.0f);
    ASSERT(shots(ship) > 0 && says_of(ship, BC_OP_START_FIRING, NULL) > 0);
}

TEST(a_ship_aims_at_a_system)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    bc_ship_state_t *pilot = &g_peers.peers[1].ship;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, pilot->class_index);
    ASSERT(runs("Fly", "Shield"));
    time_goes(2.0f);
    int shield = -1, hull = -1;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (!strcmp(cls->subsystems[i].type, "shield")) shield = i;
        if (!strcmp(cls->subsystems[i].type, "hull")) hull = i;
    }
    ASSERT(shield >= 0 && hull >= 0);
    ASSERT(bc_vec3_dist(ship->phaser_aim, cls->subsystems[shield].damage_point) < 0.001f);
    const u8 *msg = NULL;
    bc_firing_event_t told;
    ASSERT(says_of(ship, BC_OP_START_FIRING, &msg) && bc_parse_start_firing(msg, 25, &told));
    ASSERT_EQ_INT(pilot->object_id, told.target_id);
    /* As in the game a kind is looked for among the ship's own systems, not in them. */
    static const struct { const char *kind; bool there; } KINDS[] = {
        { "CT_PHASER_SYSTEM", true }, { "CT_WEAPON_SYSTEM", true }, { "CT_TORPEDO_SYSTEM", true },
        { "CT_PHASER_BANK", false }, { "CT_WEAPON", false }, { "CT_TORPEDO_TUBE", false },
    };
    u16 parts[BC_MAX_SUBSYSTEMS];
    for (int i = 0; i < 6; i++) {
        const i32 kind = bc_script_kind_number(KINDS[i].kind);
        ASSERT(kind > 0);
        ASSERT((bc_script_aims(bc_script_ship_by_id(pilot->object_id), kind, false, parts, BC_MAX_SUBSYSTEMS) > 0) == KINDS[i].there);
    }
    /* Left to itself it takes a system that matters, and never the hull. */
    ASSERT(runs("Fly", "Judges"));
    time_goes(12.0f);
    int aimed = -1;
    for (int i = 0; i < cls->subsystem_count; i++)
        if (bc_vec3_dist(ship->phaser_aim, cls->subsystems[i].damage_point) < 0.001f) aimed = i;
    ASSERT(aimed >= 0 && aimed != hull);
    printf("(at its %s) ", cls->subsystems[aimed].type);
}

TEST(nothing_a_script_asks_of_weapons_does_harm)
{
    bc_ship_state_t *ship = hunter();
    ASSERT(ship);
    time_goes(1.0f);
    (void)heard("Fly", "log");
    for (int i = 0; i < 18 * 4; i++) {
        ASSERT(runs("Fly", "Odd"));
        time_goes(0.2f);
        ASSERT(ship->alive && ship->torpedo_type < BC_MAX_AMMO_TYPES && ship->phaser_level <= 2);
        ASSERT(isfinite(ship->pos.x) && isfinite(ship->phaser_aim.x));
    }
    (void)heard("Fly", "log");
    ASSERT(runs("Fly", "OddOnes"));
    LOGS("72 rounds, enough 1");
    for (int i = 0; i < 26; i++) {
        ASSERT(runs("Fly", "Strange"));
        time_goes(1.0f);
        ASSERT(ship->alive && ship->torpedo_type < BC_MAX_AMMO_TYPES && ship->phaser_level <= 2);
    }
    ASSERT(strstr(heard("Fly", "log"), "all"));
    /* Its order is over, as it was without a target for a while. With another it fights on as if
     * nothing had been, once what it fired is gone: nothing flies here. */
    bc_torpedo_mgr_init(&g_torpedoes);
    forget();
    time_goes(5.0f);
    ASSERT_EQ_INT(0, shots(ship));
    ASSERT(runs("Fly", "Anew"));
    forget();
    time_goes(40.0f);
    ASSERT(shots(ship) > 0);
}

TEST(a_name_is_given_once)
{
    ASSERT(raider());
    snprintf(g_peers.peers[1].name, sizeof(g_peers.peers[1].name), "Alpha");
    gets_ship(1);
    const int before = g_peers.more_ships;
    ASSERT(runs("Fly", "Twice"));
    LOGS("no Raider 1, made Alpha, made Raider 9");
    ASSERT_EQ_INT(before + 2, g_peers.more_ships);
}

TEST(a_ship_jumps_within_its_place)
{
    bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const bc_vec3_t stood = ship->pos;
    ASSERT(runs("Fly", "Jumps"));
    time_goes(3.0f);                                /* the other raider is too near for one */
    ASSERT(bc_vec3_len(bc_vec3_sub(ship->pos, stood)) < 0.001f);
    bc_ship_place(ship, 504.0f, 900.0f, 5.0f);
    ASSERT(runs("Fly", "Jumps"));
    f32 most = 0.0f;
    for (int i = 0; i < 600; i++) {
        const bc_vec3_t was = ship->pos;
        time_goes(0.05f);
        most = fmaxf(most, bc_vec3_len(bc_vec3_sub(ship->pos, was)) / 0.1f);
    }
    const f32 off = to_depot(ship) - bc_script_ship_named("Depot")->radius;
    printf("(at %.0f, to %.0f) ", most, off);
    ASSERT(most > 74.0f && most < 76.0f);
    ASSERT(off > 40.0f && off < 65.0f);
    ASSERT(bc_vec3_len(ship->vel) < 10.0f);
}

/* Also to a planet, and also once it burns: the wreck comes out of it where the ship would have. */
TEST(a_ship_jumps_to_a_planet_and_as_a_wreck)
{
    bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const bc_vec3_t rock = { 3000.0f, 900.0f, 5.0f };
    g_world.bodies[0] = (bc_body_t){ .kind = BC_BODY_PLANET, .name = "Rock", .pos = rock, .radius = 90.0f, .extent = 90.0f };
    g_world.body_count = 1;
    bc_ship_place(ship, 504.0f, 900.0f, 5.0f);
    ASSERT(runs("Fly", "JumpsToRock"));
    time_goes(26.0f);
    const f32 on = bc_vec3_dist(ship->pos, rock);
    ASSERT(on < 1500.0f && on > 300.0f && bc_vec3_len(ship->vel) > 70.0f);
    ship->alive = false;
    ship->dying_time = 60.0f;
    time_goes(13.0f);
    g_world.body_count = 0;
    printf("(at %.0f, then at %.0f) ", on, bc_vec3_dist(ship->pos, rock));
    ASSERT(bc_vec3_dist(ship->pos, rock) < 260.0f && bc_vec3_dist(ship->pos, rock) > 90.0f);
    ASSERT(bc_vec3_len(ship->vel) < 10.0f);
}

/* It is said once, and the others go on. */
TEST(an_order_that_fails_does_no_harm)
{
    const bc_ship_state_t *ship = raider();
    ASSERT(ship);
    const bc_vec3_t stood = ship->pos;
    ASSERT(runs("Fly", "Fails"));
    time_goes(5.0f);
    ASSERT(bc_vec3_len(bc_vec3_sub(ship->pos, stood)) < 0.001f);
    ASSERT(runs("Fly", "Goes"));
    time_goes(5.0f);
    ASSERT(bc_vec3_len(bc_vec3_sub(ship->pos, stood)) > 1.0f);
    const i32 order = bc_orders_of(bc_script_orders(), ship->object_id);
    ASSERT(order && bc_script_order_script(order).kind);
    ASSERT(runs("Fly", "Stops"));
    time_goes(1.0f);
    ASSERT(!bc_orders_of(bc_script_orders(), ship->object_id) && !bc_script_order_script(order).kind);
}

/* A round of the mission whose host picks the ships */
static bool fleets_meet(const char *one, const char *other)
{
    memset(g_picked, 0, sizeof(g_picked));
    if (!begin(FLEETS) || !bc_script_mission_pick(0, one, g_why, sizeof(g_why)) ||
        !bc_script_mission_pick(1, other, g_why, sizeof(g_why))) {
        printf("[%s] ", g_why);
        return false;
    }
    bc_server_ships_start();
    return true;
}
/* Only those its owner names: a host who adds nothing has none. */
TEST(the_ships_a_host_adds_come_each_round)
{
    memset(g_picked, 0, sizeof(g_picked));
    ASSERT(bc_script_mission_pick(0, "", g_why, sizeof(g_why)) && bc_script_mission_pick(1, "", g_why, sizeof(g_why)));
    ASSERT(begin(ADDS));
    bc_server_ships_start();
    ASSERT(!strcmp(says("made"), "") && !bc_script_mission_has_picked());
    ASSERT(!g_peers.peers[FIRST].has_ship);

    memset(g_picked, 0, sizeof(g_picked));
    g_time_limit = 15;
    ASSERT(begin(ADDS) && bc_script_mission_pick(0, "Galaxy", g_why, sizeof(g_why)) &&
           bc_script_mission_pick(1, "Warbird,Warbird", g_why, sizeof(g_why)));
    bc_server_ships_start();
    for (int round = 0; round < 2; round++) {
        ASSERT(!strcmp(says("made"), "Galaxy 0 1, Warbird 1 2, Warbird 2 2"));
        ASSERT(g_peers.peers[FIRST + 2].has_ship && !g_peers.peers[FIRST + 3].has_ship);
        ASSERT(bc_script_mission_has_picked());
        bc_script_mission_renew();
        bc_server_ships_leave(false);
        bc_server_ships_start();
    }
    char want[64];
    snprintf(want, sizeof(want), "%d, 1, 1, -1, 15", g_max_players);
    ASSERT(!strcmp(says("set"), want));
    g_use_score_limit = false;                          /* kills end the round, not points */
    const bool begun = begin(ADDS);
    bc_server_ships_start();
    g_use_score_limit = true;
    snprintf(want, sizeof(want), "%d, 1, 0, -1, 15", g_max_players);
    ASSERT(begun && !strcmp(says("set"), want));
    g_time_limit = 0;
}

#define MADE "Galaxy 0 -1 ships.Galaxy, Warbird 1 -2 ships.Warbird, Warbird 2 -2 ships.Warbird"

/* Each round has the ships that were picked, though the script lets go of the list. */
TEST(the_ships_a_host_picks_come_each_round)
{
    const u8 *m = NULL;
    ASSERT(fleets_meet("Galaxy", "Warbird,Warbird"));
    ASSERT(!strcmp(says("gone"), "Ann"));           /* a name fits into what is said of a death */
    for (int round = 0; round < 2; round++) {
        ASSERT(!strcmp(says("made"), MADE));
        ASSERT(!g_peers.peers[BC_BASE_SLOT].has_ship && g_peers.peers[FIRST + 2].has_ship && !g_peers.peers[FIRST + 3].has_ship);
        forget();
        ASSERT(bc_script_mission_tell(1, 7, 8, -1, 0));     /* the map, all maps, no more */
        ASSERT_EQ_INT(1, waits(1, 53, &m));
        ASSERT(long_at(m + 1) == 7 && long_at(m + 5) == 7 && long_at(m + 9) == 0);
        ASSERT_EQ_INT(round ? 12 : -1, long_at(m + 13));    /* no limit of kills, then one */
        g_frag_limit = 12;
        bc_script_mission_renew();
        bc_server_ships_leave(false);
        bc_server_ships_start();
    }
}

/* They fight on with nobody there, and the clock waits. So the first to come gets a new round,
 * and nobody after that one. */
static bool come(bool accepted)             /* true: with a new round */
{
    const f32 began = g_m.began;
    bc_round_for_first_person(0x0100007F);      /* as a connect does */
    if (accepted) bc_round_for_accepted_person();   /* as it does once the files are right */
    return g_m.began != began;
}
TEST(the_first_to_come_finds_all_picked_ships)
{
    ASSERT(fleets_meet("Galaxy", "Warbird"));
    for (int i = 1; i < BC_MAX_PLAYERS; i++) if (i != BC_BASE_SLOT) g_peers.peers[i].state = PEER_EMPTY;
    const int lost = FIRST + 1;
    g_peers.peers[lost].has_ship = g_peers.peers[lost].ship.alive = false;
    ASSERT(!come(true));                        /* the round has only begun */
    g_game_time += 400.0f;
    ASSERT(!come(false));                       /* turned away for their files */
    ASSERT(!g_peers.peers[lost].has_ship);
    g_peers.peers[1].state = PEER_CHECKSUMMING_FINAL;
    g_peers.peers[2].state = PEER_CHECKSUMMING; /* who stays there keeps nobody from it */
    ASSERT(come(true));
    ASSERT(g_peers.peers[lost].has_ship && g_peers.peers[lost].ship.alive);

    /* Somebody is there, if only choosing a ship: the round is theirs. */
    g_game_time += 400.0f;
    g_peers.peers[1].state = PEER_LOBBY;
    ASSERT(!come(true));
    g_peers.peers[1].state = PEER_IN_GAME;
    ASSERT(!come(true));
    g_peers.peers[1].state = g_peers.peers[2].state = PEER_EMPTY;
    ASSERT(come(true));
}

/* Every other game goes on as it was: one without such a script, as all of the game's own modes
 * and a mod's Deathmatch are, and one whose script brings its own ships. */
/* A ship that a script gave a side is sent with it, as the original does: who plays when it
 * comes is told, and who joins later; in the next round too. One without has no such number. */
TEST(players_are_told_which_side_a_ship_is_on)
{
    static const char *const NAME[] = { "Galaxy 0", "Warbird 1", "Warbird 2" };
    ASSERT(fleets_meet("Galaxy", "Warbird,Warbird"));
    for (int round = 0; round < 2; round++) {
        for (int viewer = 1; viewer <= 2; viewer++) {
            ASSERT_EQ_INT(3, waits(viewer, BC_OP_OBJ_CREATE_TEAM, NULL));
            ASSERT_EQ_INT(0, waits(viewer, BC_OP_OBJ_CREATE, NULL));
        }
        for (int k = 0; k < 3; k++) {
            const u8 *m = NULL;
            bc_server_ships_put(FIRST + k, (bc_vec3_t){ 10.0f, 20.0f, 30.0f });     /* moved, it keeps its side */
            forget();
            ASSERT(bc_send_ship_as_it_is(1, FIRST + k));
            ASSERT_EQ_INT(1, waits(1, BC_OP_OBJ_CREATE_TEAM, &m));
            ASSERT_EQ_INT(k ? 0xFE : 0xFF, m[2]);
            ASSERT_EQ_INT(g_peers.peers[FIRST + k].ship.object_id, long_at(m + 7));
            ASSERT(m[47] == strlen(NAME[k]) && !memcmp(m + 48, NAME[k], m[47]));
        }
        bc_script_mission_renew();
        bc_server_ships_leave(false);
        forget();
        bc_server_ships_start();
    }
    /* A ship in the same place of a round without sides */
    ASSERT(round_begins(WAVES));
    forget();
    time_goes(6.0f);
    ASSERT_EQ_INT(2, waits(1, BC_OP_OBJ_CREATE, NULL));
    ASSERT_EQ_INT(0, waits(1, BC_OP_OBJ_CREATE_TEAM, NULL));
}

TEST(other_rounds_wait_as_they_did)
{
    bc_script_mission_stop();
    for (int i = 1; i < BC_MAX_PLAYERS; i++) if (i != BC_BASE_SLOT) g_peers.peers[i].state = PEER_EMPTY;
    g_game_time = 500.0f;
    g_round_end_time = 900.0f;
    g_team_kills[0] = 3;                        /* a new round would forget them */
    bc_round_for_first_person(0x0100007F);
    bc_round_for_accepted_person();
    ASSERT(g_team_kills[0] == 3 && g_round_end_time == 900.0f);
    ASSERT(round_begins(WAVES));
    for (int i = 1; i < BC_MAX_PLAYERS; i++) if (i != BC_BASE_SLOT) g_peers.peers[i].state = PEER_EMPTY;
    g_game_time += 400.0f;
    ASSERT(!g_m.picks && !come(true));
    g_team_kills[0] = 0;
}

TEST(what_a_host_picks_is_looked_at_first)
{
    char many[BC_SCRIPT_PICKED * 8 + 8] = "";
    ASSERT(fleets_meet("Galaxy", "Warbird"));
    ASSERT(!bc_script_mission_pick(0, "Galaxy,Nobody", g_why, sizeof(g_why)) && strstr(g_why, "team1_ships names Nobody"));
    ASSERT(!bc_script_mission_pick(1, "Gala", g_why, sizeof(g_why)) && strstr(g_why, "team2_ships"));
    for (int i = 0; i < BC_SCRIPT_PICKED; i++) strcat(many, i ? ",Galaxy" : "Galaxy");
    ASSERT(bc_script_mission_pick(0, many, g_why, sizeof(g_why)));
    strcat(many, ",Galaxy");
    ASSERT(!bc_script_mission_pick(0, many, g_why, sizeof(g_why)) && strstr(g_why, "more than"));
    ASSERT(bc_script_mission_pick(0, NULL, g_why, sizeof(g_why)) && g_picked[0].count == 2);
    ASSERT(bc_script_mission_pick(1, "", g_why, sizeof(g_why)) && g_picked[1].count == 2);
}

/* A ship nobody flies fires and kills under the number of its side. */
TEST(a_side_counts_as_who_did_it)
{
    ASSERT(fleets_meet("Galaxy", "Warbird"));
    bc_script_mission_hurt(0, FIRST + 1, FIRST, 5.0f, 0.0f);
    bc_script_mission_hurt(2, 1, FIRST, 5.0f, 0.0f);
    bc_script_mission_hurt(0, 0, FIRST, 5.0f, 0.0f);
    bc_script_mission_lost(0, FIRST + 1, FIRST, 1.0f);
    ASSERT(!strcmp(says("did"), "hit by -2, hit by 2, hit by 0, lost to -2"));
}

TEST(a_picked_station_fires_at_the_other_side)
{
    memset(g_picked, 0, sizeof(g_picked));
    ASSERT(begin(FLEETS));
    ((bc_ship_class_t *)bc_registry_get_ship(&g_registry, bc_registry_find_ship_index(&g_registry, 10)))->stationary = true;
    ASSERT(bc_script_mission_pick(0, "Galaxy", g_why, sizeof(g_why)) && bc_script_mission_pick(1, "Galor", g_why, sizeof(g_why)));
    bc_server_ships_start();
    i32 who[4];
    ASSERT(bc_script_mission_station(FIRST + 1) && !bc_script_mission_station(FIRST) && !bc_script_mission_station(1));
    ASSERT_EQ_INT(1, bc_script_mission_enemies(g_peers.peers[FIRST + 1].ship.object_id, who, 4));
    ASSERT_EQ_INT(g_peers.peers[FIRST].ship.object_id, who[0]);
    bc_ship_place(&g_peers.peers[FIRST].ship, -600.0f, 60.0f, 0.0f);
    forget();
    time_goes(8.0f);
    ASSERT(waits(1, BC_OP_START_FIRING, NULL) > 0);
}

/* A message about a ship: kind, whose, and a number or a text behind it */
static bool tells(int slot, u8 kind, i32 ship, i32 more, int len)
{
    u8 m[96] = { kind };
    for (int i = 0; i < 4; i++) { m[1 + i] = (u8)((u32)ship >> (8 * i)); m[5 + i] = (u8)((u32)more >> (8 * i)); }
    g_game_time += 2.0f;                            /* so that no brake is in the way */
    g_m.tick_steps = 0;
    return bc_script_mission_said(slot, m, len);
}
TEST(a_player_speaks_for_the_own_ship_only)
{
    ASSERT(fleets_meet("Galaxy", "Warbird"));
    gets_ship(1);
    gets_ship(2);
    const i32 own = g_peers.peers[1].ship.object_id, other = g_peers.peers[2].ship.object_id,
              nobodys = g_peers.peers[FIRST].ship.object_id;
    const i32 name = 'a' | 'b' << 8;                /* and its end */
    ASSERT(tells(1, 210, own, 1, 9) && tells(1, 215, own, nobodys, 9) && tells(1, 216, own, 0, 9) && tells(1, 196, own, name, 8));
    ASSERT(!strcmp(says("said"), "210 Pilot 1, 215 Pilot 1, 216 Pilot 1, 196 Pilot 1, ab"));
    /* Of others, of none, too short, too long, a level there is none of, a text without an end */
    static const u8 KINDS[] = { 66, 194, 196, 210, 215, 216 };
    for (size_t k = 0; k < COUNT(KINDS); k++)
        ASSERT(tells(1, KINDS[k], other, 1, 9) && tells(1, KINDS[k], nobodys, 1, 9) && tells(1, KINDS[k], 0, 1, 9) &&
               tells(1, KINDS[k], own, 1, 3) && tells(1, KINDS[k], own, 1, 90));
    ASSERT(tells(1, 210, own, 3, 9) && tells(1, 210, own, -1, 9) && tells(1, 196, own, name, 7) && tells(1, 196, own, 'a', 9));
    ASSERT(!strcmp(says("said"), "210 Pilot 1, 215 Pilot 1, 216 Pilot 1, 196 Pilot 1, ab"));
    static const u8 LOST[] = "aPilot 2";            /* a ship that flies on, by its name */
    u8 lost[sizeof LOST];
    memcpy(lost, LOST, sizeof LOST);
    lost[0] = 97;
    ASSERT(bc_script_mission_said(1, lost, (int)sizeof lost) && g_peers.peers[2].ship.alive);
    ASSERT(!strcmp(says("said"), "210 Pilot 1, 215 Pilot 1, 216 Pilot 1, 196 Pilot 1, ab"));
    ASSERT(!tells(1, 211, own, 1, 9) && !tells(1, 205, own, 1, 9));    /* what only add-ons send */
    ASSERT(round_begins(WAVES));
    gets_ship(1);
    ASSERT(!tells(1, 210, g_peers.peers[1].ship.object_id, 1, 9));     /* a mission without them */
}

/* Who changes targets fast is not heard without end, and loses neither the team nor the ship by it. */
TEST(changing_targets_takes_nothing_else_from_a_player)
{
    ASSERT(fleets_meet("Galaxy", "Warbird"));
    gets_ship(1);
    time_goes(10.0f);
    const i32 own = g_peers.peers[1].ship.object_id;
    u8 m[9] = { 216 };
    for (int i = 0; i < 4; i++) m[1 + i] = (u8)((u32)own >> (8 * i));
    const int before = g_m.made;
    for (int i = 0; i < 1000; i++) {
        g_m.tick_steps = 0;
        ASSERT(bc_script_mission_said(1, m, 9));
    }
    const char *said = says("said");
    int heard = 0;
    while ((said = strstr(said, "216 Pilot 1")) != NULL) { heard++; said++; }
    ASSERT_EQ_INT((int)TELLS, heard);
    ASSERT(g_m.asks_said && g_m.made - before < 100);
    for (int i = 0; i < (int)ASKS; i++) ASSERT(bc_script_mission_may_ask(1));
    ASSERT(!bc_script_mission_may_ask(1));
    bc_script_mission_seat_free(1);                 /* and both begin anew with the next one there */
    ASSERT(bc_script_mission_may_ask(1) && g_m.tells[1].used == 0.0f);
}

/* Without such a mission all of it does nothing, whatever it is told. */
/* What a game says of our file: it has it with these parts, or with 0, not at all. Returns
 * whether its player is asked to take a file now. */
static bool is_offered_a_file(int slot, u32 has)
{
    static u8 file[BC_CLIENT_FIX_MAX];
    const int len = has ? bc_client_fix_text(has, file, (int)sizeof(file)) : 0;
    bc_peer_t *p = &g_peers.peers[slot];
    static u32 from = 0x0a00007f;
    memset(p, 0, sizeof(*p));
    p->state = PEER_CONNECTING;
    p->addr.ip = from += 0x01000000;                    /* nobody who was offered one before */
    bc_start_checksums(slot);
    u8 resp[64];
    bc_client_file_hash_t held = { string_hash(BC_CLIENT_FIX_NAME), file_hash(file, (size_t)len) };
    bc_transport_msg_t msg = { 0 };
    msg.payload = resp;
    msg.payload_len = bc_client_build_checksum_resp(resp, sizeof(resp), BC_CLIENT_FIX_ROUND, 0, 0,
                                                    &held, has ? 1 : 0);
    bc_handle_checksum_response(slot, &msg);
    /* only who reads the box has more time than that */
    return !bc_join_first_answer_overdue(slot, bc_ms_now() + 1000 * 1000);
}

/* The guard for a mod's menu goes only to games on a server that runs such a menu, and only
 * with the file that its owner has switched on. */
TEST(the_guard_for_a_menu_is_offered_where_the_menu_needs_it)
{
    const u32 with = BC_FIX_TORPEDO | BC_FIX_MENUS;
    ASSERT(round_begins(WAVES));
    ASSERT(!bc_script_mission_menu_asks());
    g_torpedo_fix = true;
    ASSERT(is_offered_a_file(3, 0));
    ASSERT(!is_offered_a_file(3, BC_FIX_TORPEDO));      /* has all there is for it here */

    g_menu_asks = true;
    ASSERT(round_begins(WAVES));
    ASSERT(bc_script_mission_menu_asks());
    ASSERT(is_offered_a_file(3, BC_FIX_TORPEDO));
    ASSERT(!is_offered_a_file(3, with));
    ASSERT(bc_client_has_part(3, BC_FIX_MENUS));
    bc_script_mission_renew();                          /* and in the rounds after */
    bc_script_mission_begin();
    ASSERT(bc_script_mission_menu_asks());

    g_torpedo_fix = false;                              /* off: nobody is asked anything */
    bc_peer_t *p = &g_peers.peers[3];
    memset(p, 0, sizeof(*p));
    p->state = PEER_CONNECTING;
    bc_start_checksums(3);
    u8 usual[256];
    const int n = bc_checksum_request_build(usual, sizeof(usual), 0);
    ASSERT_EQ_INT(1, p->reliable_out.count);
    const bc_reliable_entry_t *only = p->reliable_out.first;    /* the usual first check */
    ASSERT(only && only->len >= n && memcmp(only->data + only->len - n, usual, (size_t)n) == 0);

    g_menu_asks = false;
    bc_script_mission_stop();
    ASSERT(!bc_script_mission_menu_asks());
}

TEST(no_such_mission)
{
    bc_script_mission_stop();
    forget();
    i32 who[2];
    bc_script_mission_tick();
    bc_script_mission_hurt(2, 0, 1, 1.0f, 1.0f);
    bc_script_mission_lost(2, 0, 1, 1.0f);
    bc_script_mission_joined(2);
    bc_script_mission_renew();
    ASSERT(!bc_script_mission_on() && !bc_script_mission_enemies(1, who, 2) && !g_m.vm);
    ASSERT(!bc_script_mission_tell(1, 1, 8, -1, 0));
    ASSERT(!bc_script_mission_station(1) && !tells(1, 210, 1, 1, 9));
}

TEST_MAIN_BEGIN()
    snprintf(WAVES, sizeof(WAVES), "%s%s", FIRST_HALF, OTHER_HALF);
    snprintf(LISTENS, sizeof(LISTENS), "%s%s", EAR, EAR_CALLS);
    RUN(trying_it_out_makes_nothing);
    RUN(its_starbase_stands_where_the_script_puts_it);
    RUN(a_place_that_is_no_number_or_too_far_is_refused);
    RUN(its_waves_come_when_it_says);
    RUN(wrecks_go_one_a_tick);
    RUN(who_joins_is_told_what_the_script_says);
    RUN(a_kill_is_counted_by_the_script_alone);
    RUN(the_round_is_over_when_the_script_says_so);
    RUN(a_new_round_begins_with_everything_as_it_was);
    RUN(the_servers_own_limit_goes_before_the_menus);
    RUN(a_team_is_passed_on_and_half_a_message_is_not);
    RUN(a_player_cannot_keep_the_script_busy);
    RUN(a_busy_players_ship_is_known_and_told_of_later);
    RUN(every_map_is_one_question);
    RUN(a_start_without_room_is_made_good);
    RUN(a_copy_of_an_old_message_is_whole);
    RUN(who_has_left_keeps_the_points_that_come_after);
    RUN(a_ship_made_when_another_burns_out_stays);
    RUN(a_script_s_ship_ends_in_a_blast);
    RUN(a_wrecks_end_takes_no_other_ship);
    RUN(a_refused_ready_changes_nothing_and_the_next_in_the_seat_is_heard);
    RUN(a_new_starbase_is_told_of_once);
    RUN(after_the_round_its_station_takes_no_new_target);
    RUN(who_chose_a_team_is_said_by_the_server);
    RUN(a_new_game_is_left_alone_for_a_while);
    RUN(hits_are_told_apart_and_one_that_hangs_is_ended);
    RUN(what_new_ships_take_is_spread_over_ticks);
    RUN(its_station_fires_at_whom_the_script_names);
    RUN(a_script_sends_only_scripts_messages);
    RUN(more_ships_than_there_is_room_for_are_not_made);
    RUN(one_that_does_not_run_stops_the_start);
    RUN(who_is_called_for_an_event);
    RUN(what_a_handler_imports_is_read_at_the_start);
    RUN(what_a_ship_attacks_with_is_read_at_the_start);
    RUN(an_object_of_a_script_hears_of_events);
    RUN(its_clocks_ring_and_what_it_looks_at_is_looked_at);
    RUN(what_a_script_lets_go_of_is_over_at_once);
    RUN(a_figure_that_crosses_a_limit_is_told_of);
    RUN(a_system_that_fails_is_told_of_and_a_ship_that_goes);
    RUN(who_comes_near_is_told_of);
    RUN(a_ship_is_asked_about_its_systems);
    RUN(a_ship_flies_as_its_order_says);
    RUN(an_order_waits_for_its_condition);
    RUN(a_condition_goes_with_its_ship);
    RUN(a_ship_a_script_takes_away_is_heard_of);
    RUN(the_end_of_one_ship_is_heard_of_much_later);
    RUN(a_condition_goes_with_the_last_who_has_it);
    RUN(a_look_around_ends_with_who_looks);
    RUN(there_is_an_end_to_a_scripts_rules);
    RUN(who_hurt_it_most_is_not_forgotten);
    RUN(an_order_is_built_of_its_blocks);
    RUN(a_ship_picks_its_target);
    RUN(shields_are_as_good_as_their_weakest_side);
    RUN(players_are_told_that_a_ship_cloaks);
    RUN(a_ship_keeps_clear_of_what_is_in_its_way);
    RUN(ships_of_a_script_that_meet_are_hurt);
    RUN(a_ship_nobody_steers_yet_drifts_off_when_hit);
    RUN(a_mission_calls_itself_later);
    RUN(a_script_hears_of_ships_of_a_side_that_meet);
    RUN(a_script_ship_lost_by_running_into_another_is_nobodys_kill);
    RUN(a_scripts_ship_is_harmed_by_a_nebula_and_a_planet);
    RUN(a_free_place_is_free_of_planets_too);
    RUN(a_search_for_a_place_that_finds_none_is_ended);
    RUN(a_station_without_a_script_is_not_harmed);
    RUN(a_ship_shares_out_its_power);
    RUN(a_ship_fires_as_its_order_says);
    RUN(cannons_fire_in_steps);
    RUN(weapon_systems_begin_anywhere_in_their_step);
    RUN(unaimed_cannons_wait_for_no_angle);
    RUN(a_quiet_mission_takes_no_more_memory);
    RUN(a_ships_shots_are_counted);
    RUN(a_ship_fires_at_the_target_it_picks);
    RUN(a_target_dropped_while_it_fires_stays_dropped);
    RUN(tubes_load_as_the_script_asks);
    RUN(a_shot_that_cannot_fly_is_not_fired);
    RUN(a_new_ships_tubes_hold_what_it_carries);
    RUN(it_ceases_at_a_target_a_script_replaces_and_when_it_is_off);
    RUN(each_torpedo_loaded_and_fired_is_told_of);
    RUN(a_ship_is_given_all_its_torpedoes_again);
    RUN(the_orders_of_many_ships_have_room);
    RUN(what_a_ship_cannot_hit_it_does_not_fire_at);
    RUN(a_ship_aims_at_a_system);
    RUN(nothing_a_script_asks_of_weapons_does_harm);
    RUN(a_name_is_given_once);
    RUN(a_ship_jumps_within_its_place);
    RUN(a_ship_jumps_to_a_planet_and_as_a_wreck);
    RUN(an_order_that_fails_does_no_harm);
    RUN(the_ships_a_host_picks_come_each_round);
    RUN(the_ships_a_host_adds_come_each_round);
    RUN(the_first_to_come_finds_all_picked_ships);
    RUN(players_are_told_which_side_a_ship_is_on);
    RUN(other_rounds_wait_as_they_did);
    RUN(what_a_host_picks_is_looked_at_first);
    RUN(a_side_counts_as_who_did_it);
    RUN(a_picked_station_fires_at_the_other_side);
    RUN(a_player_speaks_for_the_own_ship_only);
    RUN(changing_targets_takes_nothing_else_from_a_player);
    RUN(the_guard_for_a_menu_is_offered_where_the_menu_needs_it);
    RUN(no_such_mission);
TEST_MAIN_END()
