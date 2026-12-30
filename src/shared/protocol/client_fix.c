#include "openbc/client_fix.h"

#include <string.h>

/* Python 1.5, the game's: no nested scopes, no "+=". A line each, LF ends: the game
 * reads it as text on any system. */
static const char *const lines[] = {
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

int bc_client_fix_text(u8 *buf, int buf_size)
{
    int len = 0;
    for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        int n = (int)strlen(lines[i]);
        if (len + n + 1 > buf_size) return -1;
        memcpy(buf + len, lines[i], (size_t)n);
        len += n;
        buf[len++] = '\n';
    }
    return len;
}
