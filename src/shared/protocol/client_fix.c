#include "openbc/client_fix.h"

#include <string.h>

/* Python 1.5, the game's: no nested scopes, no "+=". A line each, LF ends: the game
 * reads it as text on any system. */
/* The torpedo fix alone is byte for byte what version 2 was: who has it is not asked
 * again where only that is offered. */
static const char *const header_v2[] = {
    "# OpenBC torpedo fix, version 2",
    "#",
    "# What it is: the game loses a little of Python's None for every torpedo and",
    "# pulse bolt it sees, and after a long multiplayer battle it crashes. This file",
    "# stops the bridge menus from asking a torpedo for its name, which is where it",
    "# is lost. For the places it can't reach, it also puts None by: four million",
    "# times, which takes about 16 MB of memory until you close the game.",
    "# The OpenBC server you joined sent it, after your game asked you.",
    "#",
    "# To remove it: delete OpenBCTorpedoFix.py and OpenBCTorpedoFix.pyc from the",
    "# folder scripts/Multiplayer. It changes no file of the game or of a mod.",
    "",
};

static const char *const header_v3[] = {
    "# OpenBC fixes for players, version 3",
    "#",
    "# What it is: mends and additions for playing on an OpenBC server. Which of them",
    "# are in this file depends on the server that sent it; each says below what it",
    "# does. The OpenBC server you joined sent it, after your game asked you.",
    "#",
    "# To remove it: delete OpenBCTorpedoFix.py and OpenBCTorpedoFix.pyc from the",
    "# folder scripts/Multiplayer. It changes no file of the game or of a mod.",
    "",
    "# Torpedoes. The game loses a little of Python's None for every torpedo and",
    "# pulse bolt it sees, and after a long multiplayer battle it crashes. This part",
    "# stops the bridge menus from asking a torpedo for its name, which is where it",
    "# is lost. For the places it can't reach, it also puts None by: four million",
    "# times, which takes about 16 MB of memory until you close the game.",
};

static const char *const torpedo[] = {
    "_sWrapper = \"\"\"",
    "OpenBC_old_%(f)s = %(f)s",
    "def %(f)s(pObject, pEvent = None, fOld = OpenBC_old_%(f)s):",
    "    iTorpedo = 0",
    "    try:",
    "        if pEvent:",
    "            pOther = pEvent.%(get)s()",
    "        else:",
    "            pOther = pObject",
    "        if App.Torpedo_Cast(pOther):",
    "            iTorpedo = 1",
    "    except:",
    "        pass",
    "    if not iTorpedo:",
    "        return fOld(pObject, pEvent)",
    "    if %(next)d and pObject and pEvent:",
    "        pObject.CallNextHandler(pEvent)",
    "OpenBC_new_%(f)s = %(f)s",
    "\"\"\"",
    "",
    "def _Install():",
    "    for sModule, sFunction, sGet, iNext in (",
    "        (\"Bridge.HelmMenuHandlers\", \"HailableChange\", \"GetSource\", 1),",
    "        (\"Bridge.HelmMenuHandlers\", \"ShipIdentified\", \"GetDestination\", 1),",
    "        (\"Bridge.ScienceMenuHandlers\", \"PropertyChange\", \"GetSource\", 0),",
    "        (\"Bridge.ScienceMenuHandlers\", \"ShipIdentified\", \"GetDestination\", 0)):",
    "        try:",
    "            import sys",
    "            __import__(sModule)",
    "            dModule = sys.modules[sModule].__dict__",
    "            if dModule.has_key(sFunction):",
    "                sDone = \"OpenBC_new_\" + sFunction",
    "                if dModule[sFunction] is not dModule.get(sDone):",
    "                    sCode = _sWrapper % {\"f\": sFunction, \"get\": sGet, \"next\": iNext}",
    "                    exec sCode in dModule",
    "        except:",
    "            pass",
    "",
    "# A reserve: the game has other places that lose None, as when a new ship of",
    "# yours lists what is around it. So None is held four million times more, in a",
    "# list that holds itself and is never freed, not even as the game quits: what",
    "# is lost comes out of that. Once a game, however often this file is loaded.",
    "# Where the memory is not to be had, the rest of this file still works.",
    "try:",
    "    import sys",
    "    if not sys.__dict__.has_key(\"OpenBC_reserve\"):",
    "        lReserve = [None] * 4000000",
    "        lReserve[0] = lReserve",
    "        sys.OpenBC_reserve = lReserve",
    "        del lReserve",
    "except:",
    "    pass",
    "",
    "try:",
    "    _Install()",
    "except:",
    "    pass",
};

static const char *const clock[] = {
    "",
    "# The clock. The game starts another countdown of the round's time at every",
    "# change of map, so its clock runs ever faster, and leaves the old clock",
    "# standing on the screen. With this part there is one countdown and one clock.",
    "# The clock. Each time the round's time is started, the countdown before it is",
    "# taken off with its handler, so that one of each is left. Before the menus are",
    "# built anew, the clock they made last is removed.",
    "_sClock = \"\"\"",
    "def CreateTimeLeftTimer(iTimeLeft, fOld = CreateTimeLeftTimer):",
    "    import sys",
    "    import MissionLib",
    "    idLast = sys.__dict__.get(\"OpenBC_countdown\")",
    "    if idLast:",
    "        App.g_kRealtimeTimerManager.DeleteTimer(idLast)",
    "    pMission = MissionLib.GetMission()",
    "    if pMission:",
    "        for i in range(32):",
    "            pMission.RemoveHandlerForInstance(ET_UPDATE_TIME_LEFT,",
    "                                              __name__ + \".UpdateTimeLeftHandler\")",
    "    fOld(iTimeLeft)",
    "    sys.OpenBC_countdown = g_idTimeLeftTimer",
    "\"\"\"",
    "",
    "_sClockPane = \"\"\"",
    "OpenBC_fOldEndWindow = BuildEndWindow",
    "def BuildEndWindow(*lArgs):",
    "    global g_pEndTimePane",
    "    if g_pEndTimePane:",
    "        App.TopWindow_GetTopWindow().DeleteChild(g_pEndTimePane)",
    "        g_pEndTimePane = None",
    "    return apply(OpenBC_fOldEndWindow, lArgs)",
    "\"\"\"",
    "",
    "for sModule, sMark, sCode in (",
    "        (\"Multiplayer.MissionShared\", \"OpenBC_clock\", _sClock),",
    "        (\"Multiplayer.MissionMenusShared\", \"OpenBC_clock\", _sClockPane)):",
    "    try:",
    "        import sys",
    "        __import__(sModule)",
    "        dModule = sys.modules[sModule].__dict__",
    "        if not dModule.has_key(sMark):",
    "            exec sCode in dModule",
    "            dModule[sMark] = 1",
    "    except:",
    "        pass",
};

static const char *const systems[] = {
    "",
    "# The single-player systems in the Set Course menu. Only an OpenBC server",
    "# that has this file's player tells their game system number 0, which the game",
    "# alone does nothing with.",
    "_sSystems = \"\"\"",
    "def CreateSystemFromSpecies(iSpecies, fOld = CreateSystemFromSpecies):",
    "    if iSpecies == 0:",
    "        for sSystem, sMenu, sFirst in (",
    "                (\"Alioth\", \"Alioth\", \"Alioth1\"), (\"Artrus\", \"Artrus\", \"Artrus1\"),",
    "                (\"Ascella\", \"Ascella\", \"Ascella1\"), (\"Beol\", \"Beol\", \"Beol1\"),",
    "                (\"Biranu\", \"Biranu\", \"Biranu1\"), (\"Chambana\", \"Chambana\", \"Chambana1\"),",
    "                (\"DryDock\", \"DryDockSystem\", \"DryDock\"), (\"Geble\", \"Geble\", \"Geble1\"),",
    "                (\"Itari\", \"Itari\", \"Itari1\"), (\"Nepenthe\", \"Nepenthe\", \"Nepenthe1\"),",
    "                (\"OmegaDraconis\", \"OmegaDraconis\", \"OmegaDraconis1\"), (\"Ona\", \"Ona\", \"Ona1\"),",
    "                (\"Prendel\", \"Prendel\", \"Prendel1\"), (\"Riha\", \"Riha\", \"Riha1\"),",
    "                (\"Savoy\", \"Savoy\", \"Savoy1\"), (\"Serris\", \"Serris\", \"Serris1\"),",
    "                (\"Tevron\", \"Tevron\", \"Tevron1\"), (\"Tezle\", \"Tezle\", \"Tezle1\"),",
    "                (\"Voltair\", \"Voltair\", \"Voltair1\"), (\"XiEntrades\", \"XiEntrades\", \"XiEntrades1\"),",
    "                (\"Yiles\", \"Yiles\", \"Yiles1\"),",
    "                ):",
    "            try:",
    "                if not App.g_kSetManager.GetSet(sFirst):",
    "                    pModule = __import__(\"Systems.\" + sSystem + \".\" + sMenu)",
    "                    pModule.CreateMenus().InitializeAllSets()",
    "            except:",
    "                pass",
    "    return fOld(iSpecies)",
    "\"\"\"",
    "",
    "try:",
    "    import sys",
    "    __import__(\"Multiplayer.SpeciesToSystem\")",
    "    dModule = sys.modules[\"Multiplayer.SpeciesToSystem\"].__dict__",
    "    if not dModule.has_key(\"OpenBC_systems\"):",
    "        exec _sSystems in dModule",
    "        dModule[\"OpenBC_systems\"] = 1",
    "except:",
    "    pass",
};

/* Adds the lines to buf at `at`, -1 when they do not fit */
static int add_lines(u8 *buf, int buf_size, int at, const char *const *lines, size_t count)
{
    for (size_t i = 0; i < count && at >= 0; i++) {
        size_t len = strlen(lines[i]);
        if (at + (int)len + 1 > buf_size) return -1;
        memcpy(buf + at, lines[i], len);
        buf[at + (int)len] = '\n';
        at += (int)len + 1;
    }
    return at;
}

#define ADD(name) at = add_lines(buf, buf_size, at, name, sizeof(name) / sizeof(name[0]))

int bc_client_fix_text(u32 parts, u8 *buf, int buf_size)
{
    int at = 0;
    if (parts & (BC_FIX_CLOCK | BC_FIX_SYSTEMS)) ADD(header_v3);
    else ADD(header_v2);
    ADD(torpedo);
    if (parts & BC_FIX_CLOCK) ADD(clock);
    if (parts & BC_FIX_SYSTEMS) ADD(systems);
    return at;
}
