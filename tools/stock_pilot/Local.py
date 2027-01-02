# OpenBC test pilot for an unmodified Bridge Commander.
#
# Goes in the scripts folder of a separate copy of the game, which loads it by
# itself. It changes none of the game's files or rules: it picks a ship and
# flies it with the calls the game's own menus and AIs use, and writes down what
# this copy of the game thinks is going on.
#
# Bridge Commander does not let scripts open files, so orders and reports go
# through its own settings files. orders.cfg, beside the game's program, holds a
# [Pilot Orders] section of "word=value" lines:
#   ship=N        species to fly (see Multiplayer/SpeciesToShip); 0 = none
#   system=N      map, when hosting (see Multiplayer/SpeciesToSystem)
#   join=1        from the main menu, find a game on the LAN and join it: Join()
#   time=N        time limit in minutes, when hosting
#   frags=N       kills that end the round, when hosting
#   points=1|0    the limit is of points (frags times 10000) or of kills; the
#                 game's own choice is points
#   team1ships=N,N  the ships nobody flies on the first side, when hosting a mod's game
#   team2ships=N,N  that has them (BC Remastered's AI Deathmatch), and on the second
#   team=N        0 or 1, in a team game
#   at=X Y Z      where to put the ship when it appears
#   face=random   which way the game turned it; else along the map's Y axis
#   do=WHAT       hold, ram, phasers, pulse, torpedoes or attack (with all of them)
#   tunnelfire=1  go on firing from the Warp button to the arrival, which no person can
#   target=NAME   whom; "nearest" for the nearest other ship
#   survey=1      when hosting: write down every ship's size and mass, once
#   survey=2      when hosting: write down the shape of the hulls, from "ship" on
#   survey=3      when hosting: write down where it has every ship and torpedo
#   survey=5      when hosting: write down every hit, and who draws how much power
#   survey=6      when hosting: write down where lines meet the hulls, from "ship" on
#   survey=7      when hosting: write down what each phaser bank can hit
#   sound=1       let the game be heard; without it, it is silent
#   often=1       write down shields and hulls at every tick, not once a second
#   banks=1       write down what every phaser bank is doing, at every tick
#   collisions=1  write down every collision this copy raises, or is told of
#   apart=10      every second ship of this player is put that far to the side of "at",
#                 so that no new ship appears on the wreck of the last one
#   overlap=1     appear at "at" even where a ship already is, instead of further back
#   draws=1       on a flying client: what each system of its ship draws, once a second
#   shots=1       on a flying client: every torpedo and pulse in its set, at every tick
#   senses=1      on a flying client: how far its sensors reach and what they see of
#                 every other ship, once a second
#   ping=1        on a client: once a second, how long since it last heard the host
#   act=N WHAT    do one thing a player can do, once for every new N: see Act()
# "do" and "target" may be changed while the game runs. What happens is kept in
# the [Pilot Log] section of pilot.cfg, the last LINES lines of it;
# tools/stock_lab.py writes the one and collects the other.
#
# Python 1.5.

import App
import math
import string
import time

ET_BEGIN = None
ET_TICK = None
TICK = 0.1
LONG_AGO = -1000000000.0
LINES = 200
WORDS = ("browse", "bare", "ship", "system", "time", "frags", "seats", "team", "at", "face", "do", "target", "survey", "cells", "rays", "points", "sound", "often", "banks", "act", "trace",
         "join", "collisions", "draws", "apart", "overlap", "dialog", "nones",
         "shots", "senses", "alter", "ping", "clock", "team1ships", "team2ships", "race", "tunnelfire", "bodies", "census",
         "stream")
g_dOrders = {}
g_iLine = 0
g_iSurveyed = 0
g_dMeasured = {}
g_dRadius = {}
g_bNews = 0
g_iTicks = 0
g_sState = ""
g_bPlaced = 0
g_iPlaced = 0
g_pNewShip = None
g_kFindLocation = None
g_kCreateShip = None
g_fImpulse = None
g_sFiring = ""
g_lVolley = None                        # a "volley" order under way
g_sWarpFrom = ""                        # the set the Warp button was pressed in
g_iWarpUntil = 0
g_sError = ""
g_sActed = ""
g_dGear = {}
g_dTubes = {}
g_fSpeed = 0.0
g_sScores = ""
g_sPlayers = ""


def Log(*lWhat):
    global g_iLine, g_bNews
    lOut = [str(g_iLine), "%.3f" % time.time()]
    for kItem in lWhat:
        lOut.append(str(kItem))
    # A line of a settings file holds 255 characters.
    App.g_kConfigMapping.SetStringValue("Pilot Log", "L%d" % (g_iLine % LINES),
                                        string.join(lOut, "\t")[:230])
    g_iLine = g_iLine + 1
    g_bNews = 1


def SaveLog():
    global g_bNews
    if g_bNews:
        App.g_kConfigMapping.SaveConfigFile("pilot.cfg")
        g_bNews = 0


def Error():
    import sys
    global g_sError
    pTrace = sys.exc_info()[2]
    while pTrace.tb_next:
        pTrace = pTrace.tb_next
    sText = "%s: %s (line %d of %s)" % (sys.exc_info()[0], sys.exc_info()[1],
        pTrace.tb_lineno, pTrace.tb_frame.f_code.co_name)
    if sText != g_sError:
        Log("error", sText)
        g_sError = sText


def State(sNew):
    global g_sState
    if sNew != g_sState:
        g_sState = sNew
        Log("state", sNew)


# How the connection stands, whenever that changes. A client that never gets into a
# game has nothing else to show for it.
g_sLink = ""


g_iPing = 0


def Ping(pNetwork):
    global g_iPing, LINES
    LINES = 2000                        # waking, more is said at once than 200 lines
    iNow = int(time.time())
    if iNow != g_iPing:
        g_iPing = iNow
        Log("ping", "status %d, heard the host %.1f s ago" % (
            pNetwork.GetConnectStatus(), pNetwork.GetTimeElapsedSinceLastHostPing()))


def Link():
    global g_sLink
    pNetwork = App.g_kUtopiaModule.GetNetwork()
    if pNetwork is None or App.IsNull(pNetwork):
        sNew = "none"
    else:
        if Order("ping", ""):
            Ping(pNetwork)
        sNew = "status %d, boot reason %d, host %d" % (
            pNetwork.GetConnectStatus(), pNetwork.GetBootReason(), pNetwork.GetHostID())
    if sNew != g_sLink:
        g_sLink = sNew
        Log("network", sNew)


# What the line on the menu says, which is where a player reads why he is not in a game.
g_sTold = ""


def Told():
    global g_sTold
    pTop = App.TopWindow_GetTopWindow()
    if pTop is None or App.IsNull(pTop):
        return
    pWindow = App.MultiplayerWindow_Cast(pTop.FindMainWindow(App.MWT_MULTIPLAYER))
    if pWindow is None or App.IsNull(pWindow):
        return
    pPane = pWindow.GetStatusWindow()
    if pPane is None or App.IsNull(pPane):
        return
    pPane = App.TGPane_Cast(pPane.GetNthChild(0))
    pLine = App.TGParagraph_Cast(pPane.GetNthChild(0))
    kText = App.TGString()
    pLine.GetString(kText)
    sNew = kText.GetCString()
    if sNew != g_sTold:
        g_sTold = sNew
        Log("told", sNew)


# What the file last said, apart from the orders in force: the pilot takes some back.
g_dFile = {}
g_sPressed = ""                         # the "dialog" already pressed


def ReadOrders():
    global g_dOrders, g_dFile, g_sPressed
    App.g_kConfigMapping.LoadConfigFile("orders.cfg")
    dNew = {}
    for sWord in WORDS:
        if App.g_kConfigMapping.HasValue("Pilot Orders", sWord):
            dNew[sWord] = App.g_kConfigMapping.GetStringValue("Pilot Orders", sWord)
    if dNew != g_dFile:
        g_dFile = dNew
        g_dOrders = dNew.copy()
        if dNew.get("dialog", "") != g_sPressed:
            g_sPressed = ""             # changed or gone: it may be pressed again
        else:
            g_dOrders["dialog"] = ""
        Log("orders", dNew)
        TryAct()


# A question in a box over the menus, as the one before a host's file is taken: report
# its buttons, and press the one the order "dialog" names.
g_sDialog = ""


def Buttons(pPane, lFound):
    for i in range(pPane.GetNumChildren()):
        pChild = pPane.GetNthChild(i)
        pButton = App.STButton_Cast(pChild)
        if pButton is not None and not App.IsNull(pButton):
            kName = App.TGString()
            pButton.GetName(kName)
            lFound.append((kName.GetCString(), pButton))
            continue
        pInner = App.TGPane_Cast(pChild)
        if pInner is not None and not App.IsNull(pInner):
            Buttons(pInner, lFound)


def Dialog():
    global g_sDialog, g_sPressed
    pTop = App.TopWindow_GetTopWindow()
    if pTop is None or App.IsNull(pTop):
        return
    pWindow = App.ModalDialogWindow_Cast(pTop.FindMainWindow(App.MWT_MODAL_DIALOG))
    if pWindow is None or App.IsNull(pWindow) or not pWindow.IsVisible():
        g_sDialog = ""
        return
    lFound = []
    Buttons(pWindow, lFound)
    sNew = string.join(map(lambda t: t[0], lFound), "/")
    if sNew != g_sDialog:
        g_sDialog = sNew
        Log("dialog", "shown", sNew)
    sWant = string.lower(Order("dialog", ""))
    for sName, pButton in lFound:
        if sWant and string.lower(sName) == sWant:
            Log("dialog", "pressed", sName)
            g_sPressed = g_dOrders["dialog"]
            g_dOrders["dialog"] = ""
            pButton.SendActivationEvent()
            return


def Order(sName, sDefault):
    if g_dOrders.has_key(sName):
        return g_dOrders[sName]
    return sDefault


# Called by the game's TopWindow script.
def TopWindowInitialized(pTopWindow):
    try:
        Start(pTopWindow)
    except:
        Error()
    SaveLog()


# Nothing is heard, whatever the settings of this copy.
def Hush():
    if Order("sound", "0") != "1":
        App.g_kMovieManager.SetMovieVolume(0.0)
        App.g_kSoundManager.SetInterfaceVolume(0.0)
        App.g_kSoundManager.SetMasterVolume(0.0)


# A mod whose server starts its round by itself, from a file of settings: the orders go there.
def Settings():
    try:
        import DedicatedServer
    except ImportError:
        return
    if not hasattr(DedicatedServer, "FragLimit"):
        return
    DedicatedServer.System = string.atoi(Order("system", "1"))
    DedicatedServer.TimeLimit = string.atoi(Order("time", "-1"))
    DedicatedServer.FragLimit = string.atoi(Order("frags", "-1"))
    if Order("points", ""):
        DedicatedServer.UseScoreLimit = string.atoi(Order("points", ""))
    Log("settings", DedicatedServer.System, DedicatedServer.TimeLimit, DedicatedServer.FragLimit)


def Start(pTopWindow):
    global ET_BEGIN, ET_TICK
    Log("state", "started")
    ReadOrders()
    Settings()
    Hush()
    ET_BEGIN = App.UtopiaModule_GetNextEventType()
    ET_TICK = App.UtopiaModule_GetNextEventType()
    pTopWindow.AddPythonFuncHandlerForInstance(ET_BEGIN, __name__ + ".Begin")
    pTopWindow.AddPythonFuncHandlerForInstance(ET_TICK, __name__ + ".Tick")
    if Order("bare", "0") != "1":
        App.g_kEventManager.AddBroadcastPythonFuncHandler(
            App.ET_NETWORK_MESSAGE_EVENT, pTopWindow, __name__ + ".Message")
    AddTimer(pTopWindow, ET_BEGIN, LONG_AGO, 0.0)


# Every message meant for the game's scripts: chat, scores, the end of a round.
def Message(pTopWindow, pEvent):
    try:
        pMessage = pEvent.GetMessage()
        if pMessage is not None and not App.IsNull(pMessage):
            pCopy = pMessage.Copy()     # the game reads the message after us
            kStream = pCopy.GetBufferStream()
            iType = ord(kStream.ReadChar())
            if iType == 28:             # where a ship is: ten a second for each
                kStream.CloseBuffer()
                pTopWindow.CallNextHandler(pEvent)
                return
            sText = ""
            if iType in (App.MAX_MESSAGE_TYPES + 1, App.MAX_MESSAGE_TYPES + 2):
                sText = "from %d: " % kStream.ReadLong()
                for i in range(kStream.ReadShort()):
                    sText = sText + kStream.ReadChar()
            bStream = iType == App.MAX_MESSAGE_TYPES + 1 and string.find(sText, ": wrap ") > 0
            if bStream:
                Heard(sText)        # too many to write each one down
            else:
                Log("message", iType, sText)
            if iType > App.MAX_MESSAGE_TYPES and not bStream:
                # On disk before the game reads it: a game that hangs on a round's end
                # saves nothing more.
                SaveLog()
            kStream.CloseBuffer()
    except:
        Error()
    pTopWindow.CallNextHandler(pEvent)


# For the order "stream N": N numbered chat lines every second tick, and what of the
# others' arrived: how many, the last, still missing, come late, come twice.
g_iStreamed = 0
g_dHeard = {}


def Stream():
    global g_iStreamed
    for i in range(string.atoi(Order("stream", "0"))):
        kStream = App.TGBufferStream()
        kStream.OpenBuffer(64)
        kStream.WriteChar(chr(App.MAX_MESSAGE_TYPES + 1))
        kStream.WriteLong(App.g_kUtopiaModule.GetNetwork().GetLocalID())
        sText = "wrap %d" % g_iStreamed
        kStream.WriteShort(len(sText))
        kStream.Write(sText, len(sText))
        Send(kStream)
        g_iStreamed = g_iStreamed + 1


def Heard(sText):
    lWords = string.split(sText)        # "from N: wrap M"
    sFrom = lWords[1][:-1]
    n = string.atoi(lWords[3])
    if not g_dHeard.has_key(sFrom):
        g_dHeard[sFrom] = [-1, 0, {}, 0, 0]
    l = g_dHeard[sFrom]
    l[1] = l[1] + 1
    if n > l[0]:
        for i in range(l[0] + 1, n):
            l[2][i] = 1
        l[0] = n
    elif l[2].has_key(n):
        del l[2][n]
        l[3] = l[3] + 1
    else:
        l[4] = l[4] + 1


def Streamed():
    for sFrom in g_dHeard.keys():
        l = g_dHeard[sFrom]
        Log("heard", sFrom, l[1], l[0], len(l[2]), l[3], l[4])
    if g_iStreamed:
        Log("streamed", g_iStreamed)


def AddTimer(pTopWindow, eType, fStart, fDuration):
    pEvent = App.TGEvent_Create()
    pEvent.SetEventType(eType)
    pEvent.SetDestination(pTopWindow)
    pTimer = App.TGTimer_Create()
    pTimer.SetEvent(pEvent)
    pTimer.SetTimerStart(fStart)
    pTimer.SetDelay(TICK)
    pTimer.SetDuration(fDuration)
    App.g_kRealtimeTimerManager.AddTimer(pTimer)


# The game's clock starts at the time the PC has been on, after TopWindow is
# made, and timers from before are moved by twice that. So the first timer is
# overdue however long that is, and the lasting one waits for the clock.
def Begin(pTopWindow, pOldEvent):
    try:
        fNow = App.g_kUtopiaModule.GetRealTime()
        if fNow == 0.0:
            AddTimer(pTopWindow, ET_BEGIN, LONG_AGO, 0.0)
        else:
            AddTimer(pTopWindow, ET_TICK, fNow + 1.0, -1.0)
    except:
        Error()
    SaveLog()
    pTopWindow.CallNextHandler(pOldEvent)


# A bare host, to see how the game does with as little of this file in it as can be:
# once it hosts, nothing more is read, asked of the game or written.
g_bDone = 0


def Tick(pObject, pEvent):
    global g_iTicks, g_bDone
    if g_bDone:
        pObject.CallNextHandler(pEvent)
        return
    g_iTicks = g_iTicks + 1
    try:
        if g_iTicks % 10 == 0:
            ReadOrders()
            Hush()
        if g_iTicks % 2 == 0:
            Stream()
        if g_iTicks % 100 == 0:
            Streamed()
        Pilot()
        if Order("bare", "0") == "1" and g_sState == "hosting":
            g_bDone = 1
        elif g_iTicks % 10 == 0 or Order("often", "0") == "1":
            Report()
    except:
        Error()
    SaveLog()
    pObject.CallNextHandler(pEvent)


# The way into a game from the main menu, one press at a time, as a player goes: the
# multiplayer pane, Join Game, LAN, Start Query, the game found, Start. Nothing is
# searched unless LAN is chosen, or the game would ask a server on the internet.
g_iJoin = 0
g_iWait = 0
g_iSettle = 20                          # ticks of a tenth of a second between presses


def Joined(sStep, sWhat=""):
    global g_iJoin, g_iWait
    g_iJoin = g_iJoin + 1
    g_iWait = 0
    Log("join", sStep, sWhat)


class Escape:
    def GetKeyState(self):
        return App.TGKeyboardEvent.KS_KEYUP

    def GetUnicode(self):
        return App.WC_ESCAPE

    def SetHandled(self):
        pass

    def EventHandled(self):
        return 1


# What the panel of the selected game says: its system, its limits, as the player reads it.
def Info(pMenus):
    try:
        kText = App.TGString()
        pMenus.g_pClientGameInfoPara.GetString(kText)
        sText = kText.GetCString()
        for sBreak in ("\r", "\n", "\t"):
            sText = string.join(string.split(sText, sBreak), "|")
        Log("info", sText)
    except:
        Log("info", "?")


# What the game found says in the other columns of its row, as the player reads it.
def Listed(pMenus):
    lCells = []
    for pColumn in (pMenus.g_pClientGamesTypeMenu, pMenus.g_pClientGamesPingMenu,
                    pMenus.g_pClientGamesPlayersMenu):
        try:
            pCell = App.TGPane_Cast(pColumn.GetNthChild(0))
            kText = App.TGString()
            App.TGParagraph_Cast(pCell.GetNthChild(0)).GetString(kText)
            lCells.append(kText.GetCString())
        except:
            lCells.append("?")
    Log("listed", lCells[0], lCells[1], lCells[2])


def Join():
    global g_iWait
    g_iWait = g_iWait + 1
    if g_iWait < g_iSettle:             # for the menu to settle
        return
    import MainMenu.mainmenu
    import Multiplayer.MultiplayerMenus
    pMenus = Multiplayer.MultiplayerMenus
    if g_iJoin == 0:
        # Nothing happens while the main menu is not up yet: ask again every five seconds.
        if pMenus.g_pClientButton is not None:
            Joined("menu")
        elif g_iWait % 50 == 20:
            pOptions = App.TopWindow_GetTopWindow().FindMainWindow(App.MWT_OPTIONS)
            Log("menus", pOptions is not None and pOptions.GetNumChildren(),
                pMenus.g_bPreGameUIBuilt)
            if pOptions is not None and pOptions.GetNumChildren() == 0:
                # Still the movies before the menu. A player presses Escape.
                MainMenu.mainmenu.HandleKeyboardOpening(None, Escape())
            else:
                MainMenu.mainmenu.SwitchMiddlePane("Multiplayer")
    elif g_iJoin == 1:
        pMenus.g_pClientButton.SendActivationEvent()
        Joined("join")
    elif g_iJoin == 2 and Order("browse", "") == "net":
        pMenus.g_pClientInternetButton.SendActivationEvent()
        Joined("internet")
    elif g_iJoin == 2:
        pMenus.g_pClientLanButton.SendActivationEvent()
        Joined("lan")
    elif g_iJoin == 3:
        bNet = Order("browse", "") == "net"
        if not bNet and (not pMenus.g_pClientLanButton.IsChosen() or pMenus.g_pClientInternetButton.IsChosen()):
            return
        pMenus.g_pClientStartQueryButton.SendActivationEvent()
        Joined("search")
    elif g_iJoin == 4 and Order("browse", ""):
        Browse(pMenus)
    elif g_iJoin == 4:
        pButton = App.STButton_Cast(pMenus.g_pClientGamesNameMenu.GetNthChild(0))
        if pButton is None or App.IsNull(pButton):
            return
        kName = App.TGString()
        pButton.GetName(kName)
        Listed(pMenus)
        pButton.SendActivationEvent()
        Joined("found", kName.GetCString())
    elif g_iJoin == 5:
        Info(pMenus)
        pMenus.g_pClientStartButton.SendActivationEvent()
        Joined("start")


# The order "browse": the server list is written down as it changes; Refresh is
# pressed 20, 40 and 80 seconds after the first search. "net" takes the Internet list.
g_iBrowse = 0
g_iCount = -1
def Browse(pMenus):
    global g_iBrowse, g_iCount
    g_iBrowse = g_iBrowse + 1
    pList = pMenus.g_pClientGamesNameMenu
    if pList.GetNumChildren() != g_iCount:
        g_iCount = pList.GetNumChildren()
        sNames = ""
        for i in range(g_iCount):
            pButton = App.STButton_Cast(pList.GetNthChild(i))
            if pButton is not None and not App.IsNull(pButton):
                kName = App.TGString()
                pButton.GetName(kName)
                sNames = sNames + "[" + kName.GetCString() + "]"
        Log("count", g_iBrowse, g_iCount, sNames)
    if g_iBrowse % 100 == 0:
        sNames = ""
        for i in range(pList.GetNumChildren()):
            pButton = App.STButton_Cast(pList.GetNthChild(i))
            if pButton is not None and not App.IsNull(pButton):
                kName = App.TGString()
                pButton.GetName(kName)
                sNames = sNames + "[" + kName.GetCString() + "]"
        Log("listed", g_iBrowse / 10, sNames)
    if g_iBrowse in (200, 400, 800):
        pStart = pMenus.g_pClientStartQueryButton
        pStop = pMenus.g_pClientStopQueryButton
        Log("refresh", g_iBrowse / 10, pStart.IsEnabled(), pStop.IsEnabled())
        pStart.SendActivationEvent()
        Log("pressed", pList.GetNumChildren())


# The mission's menu script once the ship selection is up, else None.
# In team games the score list has a line for the player at this PC, whom a dedicated
# host has not got: a script error. On a full screen the game prints that and goes on; in
# a window it opens a console and stands still until somebody types "resume" there.
class Guarded:
    def __init__(self, pFunction):
        self.pFunction = pFunction

    def __call__(self):
        try:
            return self.pFunction()
        except:
            Error()


def Guard(pMenus):
    if type(pMenus.RebuildPlayerList) is type(Guard):
        pMenus.RebuildPlayerList = Guarded(pMenus.RebuildPlayerList)


# BC Remastered's AI Deathmatch asks a ship that is gone what it was, whenever the end of a
# round clears them away: also in the players' games.
def GuardGone(pMenus):
    if not hasattr(pMenus, "myObjectDestroyedHandler") or hasattr(pMenus, "g_bPilotGuard"):
        return

    def Handler(pObject, pEvent, pFunction=pMenus.myObjectDestroyedHandler):
        try:
            pFunction(pObject, pEvent)
        except:
            Error()
    pMenus.myObjectDestroyedHandler = Handler
    pMenus.g_bPilotGuard = 1


# After a restart the mission fails at every hit on a ship that was hit before it: it
# clears the list of who did what damage with zeros where the entries are tables. The
# game looks its handlers up by name, so this one has to be a function.
def GuardDamage(pMission):
    import sys
    pScript = sys.modules.get(pMission.GetScript())
    if pScript is None or not hasattr(pScript, "DamageEventHandler") or \
       hasattr(pScript, "g_bPilotGuard"):
        return

    def Handler(pObject, pEvent, pFunction=pScript.DamageEventHandler):
        try:
            pFunction(pObject, pEvent)
        except:
            Error()
    pScript.DamageEventHandler = Handler
    pScript.g_bPilotGuard = 1


def MissionMenus():
    import MissionLib
    pMission = MissionLib.GetMission()
    if pMission is None or App.IsNull(pMission):
        return None
    import Multiplayer.MissionMenusShared
    if Multiplayer.MissionMenusShared.g_pStartButton is None:
        return None
    sName = pMission.GetScript() + "Menus"
    __import__(sName)
    import sys
    return sys.modules[sName]


# For the order "nones": how many references None has, and whether the server's torpedo
# fix (client_fix.h) has wrapped the bridge's handlers. Every 100th call.
g_iNones = 0


def Nones():
    global g_iNones
    if Order("nones", "0") != "1":
        return
    g_iNones = g_iNones + 1
    if g_iNones % 100 != 0:
        return
    import sys
    iWrapped = 0
    for sName, sFunction in (("Bridge.HelmMenuHandlers", "HailableChange"),
                             ("Bridge.HelmMenuHandlers", "ShipIdentified"),
                             ("Bridge.ScienceMenuHandlers", "PropertyChange"),
                             ("Bridge.ScienceMenuHandlers", "ShipIdentified")):
        if sys.modules.has_key(sName):
            d = sys.modules[sName].__dict__
            if d.has_key(sFunction) and d[sFunction] is d.get("OpenBC_new_" + sFunction):
                iWrapped = iWrapped + 1
    Log("nones", sys.getrefcount(None), iWrapped,
        sys.modules.has_key("Multiplayer.OpenBCTorpedoFix"))


# For the order "clock": about once a second, the game's time, the time left in the round
# as this game counts it, its time limit, and how many references None has. Reads only.
g_iClock = 0


def Clock():
    global g_iClock
    if Order("clock", "0") != "1":
        return
    g_iClock = g_iClock + 1
    if g_iClock % 10 != 0:
        return
    import sys
    if not sys.modules.has_key("Multiplayer.MissionShared"):
        return
    pShared = sys.modules["Multiplayer.MissionShared"]
    pMenus = sys.modules.get("Multiplayer.MissionMenusShared")
    if pMenus is None:
        return
    Log("clock", "%.3f" % App.g_kUtopiaModule.GetGameTime(), pShared.g_iTimeLeft,
        pMenus.g_iTimeLimit, sys.getrefcount(None), pMenus.g_iFragLimit)
    Log("limit", pMenus.g_iPlayerLimit)


# As many seats as the order says, by the host menu's own button: it goes round from 2 to 8
# and sets the number players are told with the seats. Beyond it only the seats are set.
def Seats(pShared, pHosted, iSeats):
    for iPress in range(8):
        if pShared.g_iPlayerLimit == iSeats:
            break
        pShared.HandlePlayerLimitClicked(None, None)
    if pHosted.GetMaxPlayers() != iSeats:
        pHosted.SetMaxPlayers(iSeats)


def Pilot():
    global g_bPlaced, g_fImpulse
    try:
        Link()
        Told()
        Dialog()
        DockWatch()
        FileErrors()
        Nones()
        Clock()
    except:
        Error()
    pGame = App.Game_GetCurrentGame()
    if pGame is None or App.IsNull(pGame):
        State("no game")
        if Order("join", "") == "1":
            Join()
        return
    pMenus = MissionMenus()
    if pMenus is None:
        State("joining")
        return
    Beams(pGame)
    if Order("collisions", "") == "1":
        Collisions(pGame)
    import Multiplayer.MissionMenusShared
    import Multiplayer.MissionShared
    pShared = Multiplayer.MissionMenusShared
    if Order("join", "") == "1" and g_iJoin == 6:
        Joined("in")

    if Order("bare", "0") != "1":
        GuardGone(pMenus)
    if App.g_kUtopiaModule.IsHost() and not App.g_kUtopiaModule.IsClient():
        if Order("bare", "0") != "1":
            Guard(pMenus)
            import MissionLib
            GuardDamage(MissionLib.GetMission())
        if not pShared.g_bGameStarted:
            Finish(pMenus, 0)
            pHosted = App.MultiplayerGame_Cast(pGame)
            if Order("seats", ""):
                Seats(pShared, pHosted, string.atoi(Order("seats", "")))
            Log("ready", pHosted.IsReadyForNewPlayers(), pHosted.GetMaxPlayers(),
                pShared.g_iPlayerLimit)
        if Multiplayer.MissionShared.g_bGameOver:
            State("round over")
        else:
            State("hosting")
            Added(pMenus)
        if Order("survey", "0") == "1":
            Survey()
        elif Order("survey", "0") == "2":
            Shapes()
        elif Order("survey", "0") == "3":
            Watch()
        elif Order("survey", "0") == "4":
            Bodies()
        elif Order("survey", "0") == "6":
            Lines()
        elif Order("survey", "0") == "7":
            Arcs()
        elif Order("survey", "0") == "5":
            Account(pGame)
        return

    pShip = pGame.GetPlayer()
    if Multiplayer.MissionShared.g_bGameOver:
        State("round over")
        g_bPlaced = 0
        return
    if pShip is None or App.IsNull(pShip):
        g_bPlaced = 0
        iShip = string.atoi(Order("ship", "0"))
        pSet = Multiplayer.MissionShared.g_pStartingSet
        if iShip == 0 or pSet is None or App.IsNull(pSet):
            State("choosing a ship")
            return
        Finish(pMenus, iShip)
        if Order("join", "") == "1" and g_iJoin == 7:
            Joined("ship")
        State("ship %d chosen" % iShip)
        return
    if not g_bPlaced:
        g_bPlaced = 1
        g_fImpulse = None
        pSet = pShip.GetContainingSet()
        if pSet is not None and not App.IsNull(pSet):
            Log("map", pSet.GetName())
    if pShip.IsDead() or pShip.IsDying():
        State("dead")
        return
    if Order("alter", "") and not g_bPlaced > 1:
        g_bPlaced = 2
        Alter(pShip, Order("alter", ""))
    State("flying")
    if Order("draws", "") == "1" and g_iTicks % 10 == 0:
        Draws(pShip)
    if Order("senses", "") == "1" and g_iTicks % 10 == 0 or Order("senses", "") == "2":
        Senses(pShip)
    if Order("shots", "") == "1":
        Shots(pShip)
    Fly(pShip)


# What this copy has in flight: which script made it, its damage and its place.
def Shots(pShip):
    pSet = pShip.GetContainingSet()
    if pSet is None or App.IsNull(pSet):
        return
    fNow = "%.3f" % App.g_kUtopiaModule.GetGameTime()
    for pObject in pSet.GetClassObjectList(App.CT_TORPEDO):
        pShot = App.Torpedo_Cast(pObject)
        if pShot is not None and not App.IsNull(pShot):
            vAt = pShot.GetWorldLocation()
            Log("shot", fNow, pShot.GetObjID(),
                string.split(pShot.GetModuleName(), ".")[-1], "%.0f" % pShot.GetDamage(),
                "%.3f %.3f %.3f" % (vAt.x, vAt.y, vAt.z))


# Every collision this copy raises between two objects, and on the host those a player
# reported for their own ship: on whom, with what, the force and the points of contact.
g_bCollisions = 0


def Collisions(pGame):
    global g_bCollisions
    if not g_bCollisions:
        g_bCollisions = 1
        for eType, sName in ((App.ET_OBJECT_COLLISION, ".Collided"),
                             (App.ET_HOST_OBJECT_COLLISION, ".Reported")):
            App.g_kEventManager.AddBroadcastPythonFuncHandler(eType, pGame, __name__ + sName)


def Collided(pObject, pEvent):
    Collision("raised", pEvent)
    pObject.CallNextHandler(pEvent)


def Reported(pObject, pEvent):
    Collision("reported", pEvent)
    pObject.CallNextHandler(pEvent)


def Collision(sHow, pEvent):
    try:
        lNames = []
        for pSide in (pEvent.GetDestination(), pEvent.GetSource()):
            pShip = App.ShipClass_Cast(pSide)
            if pShip is None or App.IsNull(pShip):
                lNames.append("-")
            else:
                lNames.append(pShip.GetName())
        pCollision = App.CollisionEvent(pEvent.this)
        Log("collision", "%.2f" % App.g_kUtopiaModule.GetGameTime(), sHow, lNames[0],
            lNames[1], "%.1f" % pCollision.GetCollisionForce(), pCollision.GetNumPoints())
    except:
        Error()


# Every hit the host counts: on whom, by what, where on the ship, how much and how far
# it reaches. And every second what each system of each ship draws, and the batteries.
g_bHits = 0


def Account(pGame):
    global g_bHits
    if not g_bHits:
        g_bHits = 1
        App.g_kEventManager.AddBroadcastPythonFuncHandler(App.ET_WEAPON_HIT, pGame,
                                                          __name__ + ".Hit")
    if g_iTicks % 10:
        return
    for pShip in Ships(None):
        Draws(pShip)


# draws: game time, ship, main and backup battery, output, taken from them, then
# "part/parts/systems" and what some of the systems want, are set to, get, and whether
# they are on. All systems do not fit on one line of a settings file, so a sample is
# written in parts, each saying which it is and how many systems there are in all.
DRAWS = 110


def Draws(pShip):
        pPower = pShip.GetPowerSubsystem()
        if pPower is None or App.IsNull(pPower):
            return
        lLine = []
        for pSystem in pShip.GetSubsystems():
            pDraws = App.PoweredSubsystem_Cast(pSystem)
            if pDraws is not None and not App.IsNull(pDraws):
                lLine.append("%s=%.0f,%.0f%%,%.1f,%d" % (
                    pSystem.GetName(), pDraws.GetNormalPowerWanted(),
                    100 * pDraws.GetPowerPercentageWanted(), pDraws.GetPowerReceived(),
                    pDraws.IsOn()))
        lParts = [""]
        for sOne in lLine:
            if lParts[-1] and len(lParts[-1]) + 1 + len(sOne) > DRAWS:
                lParts.append("")
            if lParts[-1]:
                lParts[-1] = lParts[-1] + "|" + sOne
            else:
                lParts[-1] = sOne
        sTime = "%.2f" % App.g_kUtopiaModule.GetGameTime()
        sPower = "%.1f %.1f %.1f %.1f" % (pPower.GetMainBatteryPower(),
                                          pPower.GetBackupBatteryPower(), pPower.GetPowerOutput(),
                                          pPower.GetPowerDispensed())
        for i in range(len(lParts)):
            Log("draws", sTime, pShip.GetName(), sPower,
                "%d/%d/%d" % (i + 1, len(lParts), len(lLine)), lParts[i])


# tractorhit: game time, on or off, whose beam, what it hits, in every copy of the game
g_bBeams = 0


def Beams(pGame):
    global g_bBeams
    if not g_bBeams:
        g_bBeams = 1
        for eType, sName in ((App.ET_TRACTOR_BEAM_STARTED_HITTING, ".BeamOn"),
                             (App.ET_TRACTOR_BEAM_STOPPED_HITTING, ".BeamOff")):
            App.g_kEventManager.AddBroadcastPythonFuncHandler(eType, pGame, __name__ + sName)


def BeamOn(pObject, pEvent):
    BeamAt("on", pEvent)
    pObject.CallNextHandler(pEvent)


def BeamOff(pObject, pEvent):
    BeamAt("off", pEvent)
    pObject.CallNextHandler(pEvent)


def BeamAt(sHow, pEvent):
    try:
        pBeam = App.TractorBeamProjector_Cast(pEvent.GetSource())
        pShip = App.ShipClass_Cast(pEvent.GetDestination())
        sOn = "-"
        if pShip is not None and not App.IsNull(pShip):
            sOn = pShip.GetName()
        Log("tractorhit", "%.2f" % App.g_kUtopiaModule.GetGameTime(), sHow,
            pBeam.GetParentShip().GetName(), sOn)
    except:
        Error()


def Hit(pObject, pEvent):
    try:
        pShip = App.ShipClass_Cast(pEvent.GetDestination())
        if pShip is not None and not App.IsNull(pShip):
            vAt = pEvent.GetObjectHitPoint()
            Log("hit", "%.2f" % App.g_kUtopiaModule.GetGameTime(), pShip.GetName(),
                pEvent.GetWeaponType(), pEvent.IsHullHit(), "%.1f" % pEvent.GetDamage(),
                "%.3f" % pEvent.GetRadius(), "%.3f %.3f %.3f" % (vAt.x, vAt.y, vAt.z))
    except:
        Error()
    pObject.CallNextHandler(pEvent)


class Silent:
    """Stands for the menu a button's handler passes its event on to."""
    def CallNextHandler(self, pEvent):
        pass


# trace=1, with often=1: every step, what the lines above do not say often enough.
# power: game-time name main-battery backup-battery power-output power-dispensed
def Power(pShip):
    pPower = pShip.GetPowerSubsystem()
    if pPower is None or App.IsNull(pPower):
        return
    Log("power", "%.3f" % App.g_kUtopiaModule.GetGameTime(), pShip.GetName(),
        "%.1f" % pPower.GetMainBatteryPower(), "%.1f" % pPower.GetBackupBatteryPower(),
        "%.1f" % pPower.GetPowerOutput(), "%.1f" % pPower.GetPowerDispensed())


# Make one of each ship, outside the game's world, and measure it. One a tick.
def Survey():
    global g_iSurveyed
    if g_iSurveyed >= 15:
        return
    g_iSurveyed = g_iSurveyed + 1
    import Multiplayer.SpeciesToShip
    pShip = Multiplayer.SpeciesToShip.CreateShip(g_iSurveyed)
    if pShip is None or App.IsNull(pShip):
        Log("survey", g_iSurveyed, "none")
        return
    Log("survey", g_iSurveyed, Multiplayer.SpeciesToShip.GetScriptFromSpecies(g_iSurveyed),
        "%.4f" % pShip.GetRadius(), "%.3f" % pShip.GetMass(),
        "%.3f" % pShip.GetRotationalInertia(), "%.1f" % pShip.GetHull().GetMaxCondition())
    # The number of each system and its parts, counted from the ship's own
    lLine = []
    for pSystem in pShip.GetSubsystems():
        lParts = [str(pSystem.GetObjID() - pShip.GetObjID())]
        for i in range(pSystem.GetNumChildSubsystems()):
            pPart = pSystem.GetChildSubsystem(i)
            lParts.append("%d:%s" % (pPart.GetObjID() - pShip.GetObjID(),
                                     pPart.GetName()))
        sSystem = "%s=%s" % (pSystem.GetName(), string.join(lParts, ","))
        if len(string.join(lLine + [sSystem], "|")) > 190:
            Log("numbers", g_iSurveyed, string.join(lLine, "|"))
            lLine = []
        lLine.append(sSystem)
    Log("numbers", g_iSurveyed, string.join(lLine, "|"))
    # Where shots hurt each system: on the hull for one that lies outside of it
    for pSystem in pShip.GetSubsystems():
        lAll = [pSystem]
        for i in range(pSystem.GetNumChildSubsystems()):
            lAll.append(pSystem.GetChildSubsystem(i))
        for pPart in lAll:
            vAt, vHurt = pPart.GetPosition(), pPart.GetDamagePoint()
            Log("point", g_iSurveyed, pSystem.GetName(), pPart.GetName(),
                "%.4f %.4f %.4f" % (vAt.x, vAt.y, vAt.z),
                "%.4f %.4f %.4f" % (vHurt.x, vHurt.y, vHurt.z))
    # Where each phaser bank points and how far it reaches, in radians
    for pSystem in pShip.GetSubsystems():
        for i in range(pSystem.GetNumChildSubsystems()):
            pBank = App.PhaserBank_Cast(pSystem.GetChildSubsystem(i))
            if pBank is None or App.IsNull(pBank):
                continue
            vAt, vAhead = pBank.GetPosition(), pBank.GetOrientationForward()
            vUp = pBank.GetOrientationUp()
            Log("bank", g_iSurveyed, pBank.GetName(),
                "%.4f %.4f" % (pBank.GetArcWidthAngleMin(), pBank.GetArcWidthAngleMax()),
                "%.4f %.4f" % (pBank.GetArcHeightAngleMin(), pBank.GetArcHeightAngleMax()),
                "%.3f %.3f" % (pBank.GetLength(), pBank.GetWidth()),
                "%.3f %.3f %.3f" % (vAt.x, vAt.y, vAt.z),
                "%.3f %.3f %.3f" % (vAhead.x, vAhead.y, vAhead.z),
                "%.3f %.3f %.3f" % (vUp.x, vUp.y, vUp.z))
    pShip.SetDeleteMe(1)


# What each phaser bank can hit, one ship a tick: 2000 directions, evenly spread, 30 units
# away, one bit each, the first the highest of its digit.
def Arcs():
    global g_iSurveyed
    import math
    if g_iSurveyed >= 15:
        return
    g_iSurveyed = g_iSurveyed + 1
    import Multiplayer.SpeciesToShip
    pShip = Multiplayer.SpeciesToShip.CreateShip(g_iSurveyed)
    if pShip is None or App.IsNull(pShip):
        return
    lWays = []
    for i in range(2000):
        fUp = 1.0 - (2.0 * i + 1.0) / 2000.0
        fFlat, fTurn = math.sqrt(1.0 - fUp * fUp), i * 2.3999632
        vWay = App.TGPoint3()
        vWay.SetXYZ(30.0 * fFlat * math.cos(fTurn), 30.0 * fFlat * math.sin(fTurn), 30.0 * fUp)
        lWays.append(vWay)
    for pSystem in pShip.GetSubsystems():
        for i in range(pSystem.GetNumChildSubsystems()):
            pBank = App.PhaserBank_Cast(pSystem.GetChildSubsystem(i))
            if pBank is None or App.IsNull(pBank):
                continue
            sHits = ""
            for iWay in range(0, 2000, 4):
                iDigit = 0
                for vWay in lWays[iWay:iWay + 4]:
                    iDigit = 2 * iDigit + (pBank.CanHit(vWay) != 0)
                sHits = sHits + "%x" % iDigit
            for iPart in range(5):
                Log("arc", g_iSurveyed, pBank.GetName(), iPart,
                    sHits[100 * iPart:100 * iPart + 100])
    pShip.SetDeleteMe(1)


# At every tick: each ship's place, attitude and shields, and each torpedo's place.
def Watch():
    fNow = "%.3f" % App.g_kUtopiaModule.GetGameTime()
    for pShip in Ships(None):
        vAt, vAhead, vUp = (pShip.GetWorldLocation(), pShip.GetWorldForwardTG(),
                            pShip.GetWorldUpTG())
        pShields = pShip.GetShields()
        lShields = []
        for i in range(6):
            lShields.append("%.0f" % pShields.GetCurShields(i))
        Log("held", fNow, pShip.GetObjID(), "%.3f %.3f %.3f" % (vAt.x, vAt.y, vAt.z),
            "%.3f %.3f %.3f" % (vAhead.x, vAhead.y, vAhead.z),
            "%.3f %.3f %.3f" % (vUp.x, vUp.y, vUp.z), string.join(lShields, " "))
    import Multiplayer.MissionShared
    pSet = Multiplayer.MissionShared.g_pStartingSet
    if pSet is None or App.IsNull(pSet):
        return
    for pObject in pSet.GetClassObjectList(App.CT_TORPEDO):
        vAt = pObject.GetWorldLocation()
        Log("torpedo", fNow, pObject.GetObjID(), "%.3f %.3f %.3f" % (vAt.x, vAt.y, vAt.z))


# What the map has besides ships, a few a tick: kind, name, place and size.
g_iBody = 0


def Bodies():
    global g_iBody
    import Multiplayer.MissionShared
    pSet = Multiplayer.MissionShared.g_pStartingSet
    if pSet is None or App.IsNull(pSet) or g_iBody < 0:
        return
    lFound = []
    for sKind in ("PLANET", "NEBULA", "DAMAGEABLE_OBJECT"):
        if hasattr(App, "CT_" + sKind):
            for pObject in pSet.GetClassObjectList(getattr(App, "CT_" + sKind)):
                lFound.append((sKind, pObject))
    for sKind, pObject in lFound[g_iBody:g_iBody + 20]:
        vAt = pObject.GetWorldLocation()
        Log("body", sKind, pObject.GetName(), "%.4f %.4f %.4f" % (vAt.x, vAt.y, vAt.z),
            "%.4f" % pObject.GetRadius())
    g_iBody = g_iBody + 20
    if g_iBody >= len(lFound):
        Log("bodies", len(lFound))
        g_iBody = -1


# The hull of each ship: the box around it, and which cells of a grid laid over
# that box it passes through. Whether a line hits the hull is all the game tells a
# script, so the box is found by moving lines in from outside.
CELLS = [24, 40, 12]
DIGITS = 120                # of a layer in one line of the log
SLICE = 0.3                 # seconds of measuring in a tick
RAYS = 40
g_lShape = None             # ship number, ship, step, place in the step, box
g_vFrom = None
g_vTo = None


def Hits(pShip, lFrom, lTo):
    g_vFrom.SetXYZ(lFrom[0], lFrom[1], lFrom[2])
    g_vTo.SetXYZ(lTo[0], lTo[1], lTo[2])
    return pShip.LineCollides(g_vFrom, g_vTo)


# Lines along one axis, from one side: does any get past the best so far?
def MoveIn(pShip, fRadius, iAxis, iSide, iRow, fBest):
    i1, i2 = (iAxis + 1) % 3, (iAxis + 2) % 3
    lFrom, lTo = [0.0, 0.0, 0.0], [0.0, 0.0, 0.0]
    lFrom[iAxis] = iSide * fRadius * 1.5
    lFrom[i1] = lTo[i1] = fRadius * (2.0 * (iRow + 0.5) / RAYS - 1.0)
    for i in range(RAYS):
        lFrom[i2] = lTo[i2] = fRadius * (2.0 * (i + 0.5) / RAYS - 1.0)
        lTo[iAxis] = iSide * fBest
        if not Hits(pShip, lFrom, lTo):
            continue
        fNear, fFar = fRadius * 1.5, fBest
        for j in range(12):
            fHalf = (fNear + fFar) / 2
            lTo[iAxis] = iSide * fHalf
            if Hits(pShip, lFrom, lTo):
                fFar = fHalf
            else:
                fNear = fHalf
        fBest = fFar
    return fBest


# A point of the hull on a line that meets it, as three digits: how far along the
# cell it is, across, forward and up, in sixteenths.
def Surface(pShip, lFrom, lTo, lLow, lSize):
    fNear, fFar = 0.0, 1.0
    for i in range(6):
        fHalf = (fNear + fFar) / 2
        lMid = []
        for j in range(3):
            lMid.append(lFrom[j] + (lTo[j] - lFrom[j]) * fHalf)
        if Hits(pShip, lFrom, lMid):
            fFar = fHalf
        else:
            fNear = fHalf
    sOut = ""
    for j in range(3):
        f = lFrom[j] + (lTo[j] - lFrom[j]) * fFar
        iAt = int((f - lLow[j]) / lSize[j] * 16)
        sOut = sOut + "%x" % max(0, min(15, iAt))
    return sOut


# Part of a layer of the grid, four cells to a digit. Into lFound, if it is not None,
# go the points of the cells that are filled, in the same order.
def Cells(pShip, lLow, lHigh, iZ, iPart, lFound):
    lSize = []
    for i in range(3):
        lSize.append((lHigh[i] - lLow[i]) / CELLS[i])
    x, y, z = lSize[0] / 2, lSize[1] / 2, lSize[2] / 2
    lLines = ((x, 0, 0), (0, y, 0), (0, 0, z), (x, y, z), (x, y, -z), (x, -y, z),
              (-x, y, z))
    lOut = []
    iBits, iCount = 0, 0
    fZ = lLow[2] + (iZ + 0.5) * lSize[2]
    iRows = DIGITS * 4 / CELLS[0]
    for iY in range(iPart * iRows, (iPart + 1) * iRows):
        fY = lLow[1] + (iY + 0.5) * lSize[1]
        for iX in range(CELLS[0]):
            fX = lLow[0] + (iX + 0.5) * lSize[0]
            iBits = iBits * 2
            for l in lLines:
                lA = (fX - l[0], fY - l[1], fZ - l[2])
                lB = (fX + l[0], fY + l[1], fZ + l[2])
                # The game sees the hull from its outside only
                if Hits(pShip, lA, lB):
                    pass
                elif Hits(pShip, lB, lA):
                    lA, lB = lB, lA
                else:
                    continue
                iBits = iBits + 1
                if lFound is not None:
                    lCell = (fX - x, fY - y, fZ - z)
                    lFound.append(Surface(pShip, lA, lB, lCell, lSize))
                break
            iCount = iCount + 1
            if iCount == 4:
                lOut.append("%x" % iBits)
                iBits, iCount = 0, 0
    return string.join(lOut, "")


MARGIN = 0.001             # around the box found for a ship


def Shapes():
    global g_lShape, g_vFrom, g_vTo
    import Multiplayer.SpeciesToShip
    if g_lShape is None:
        g_vFrom, g_vTo = App.TGPoint3(), App.TGPoint3()
        g_lShape = [string.atoi(Order("ship", "1")) - 1, None, 0, 0, None]
        if Order("cells", ""):
            CELLS[:] = map(string.atoi, string.split(Order("cells", "")))
        global RAYS                 # more find parts too thin for the usual spacing
        RAYS = string.atoi(Order("rays", "40"))
        if RAYS < 1:                # none would never finish a side
            Log("shapes", "no rays", RAYS)
            RAYS = 40
    iParts = CELLS[0] * CELLS[1] / 4 / DIGITS
    fEnd = time.time() + SLICE
    while time.time() < fEnd:
        iShip, pShip, iStep, iPlace, lBox = g_lShape
        if pShip is None:
            iShip = iShip + 1
            if (iShip > 15 and iShip != 30) or iShip > 30:    # 30 is the starbase
                if iShip == 16 or iShip == 31:
                    Log("shapes", "done")
                    g_lShape[0] = 31
                return
            pShip = Multiplayer.SpeciesToShip.CreateShip(iShip)
            pShip.SetTranslateXYZ(0.0, 0.0, 0.0)
            pShip.UpdateNodeOnly()
            g_lShape = [iShip, pShip, 0, 0, [0.0] * 6]
        elif iStep < 6:
            iAxis, iSide = iStep / 2, 1 - 2 * (iStep % 2)
            lBox[iStep] = MoveIn(pShip, pShip.GetRadius(), iAxis, iSide, iPlace,
                                 lBox[iStep])
            g_lShape[3] = iPlace + 1
            if g_lShape[3] == RAYS:
                g_lShape[2:4] = [iStep + 1, 0]
        elif iStep == 6:
            # A flat face at the very edge would lie just outside the grid and be
            # in no cell of it: the Shuttle's nose was lost so.
            for i in range(6):
                lBox[i] = lBox[i] + MARGIN
            Log("box", iShip, "%.4f %.4f %.4f" % (-lBox[1], -lBox[3], -lBox[5]),
                "%.4f %.4f %.4f" % (lBox[0], lBox[2], lBox[4]))
            g_lShape[2:4] = [7, 0]
        else:
            lFound = None
            if Order("points", "") == "1":
                lFound = []
            Log("cells", iShip, iPlace, Cells(pShip, (-lBox[1], -lBox[3], -lBox[5]),
                (lBox[0], lBox[2], lBox[4]), iPlace / iParts, iPlace % iParts, lFound))
            if lFound is not None:
                sFound = string.join(lFound, "")
                for i in range(0, len(sFound), 180):
                    Log("points", iShip, iPlace, i / 180, sFound[i:i + 180])
            g_lShape[3] = iPlace + 1
            if g_lShape[3] == CELLS[2] * iParts:
                pShip.SetDeleteMe(1)
                g_lShape = [iShip, None, 0, 0, None]


# Where lines from 15 units away meet the hull: to the middle of the ship from all
# around, then from about its own level, then the same to each of its systems in turn.
EACH = 400                  # lines for a ship
g_lLines = None


def Lines():
    global g_lLines, g_vFrom, g_vTo
    import math
    import Multiplayer.SpeciesToShip
    if g_lLines is None:
        g_vFrom, g_vTo = App.TGPoint3(), App.TGPoint3()
        g_lLines = [string.atoi(Order("ship", "1")) - 1, None, 0, None]
    fEnd, iMost = time.time() + SLICE, 40       # the log holds LINES of them
    while time.time() < fEnd and iMost > 0:
        iMost = iMost - 1
        iShip, pShip, iLine, lGoals = g_lLines
        if pShip is None:
            iShip = iShip + 1
            if iShip > 15:
                if iShip == 16:
                    Log("lines", "done")
                    g_lLines[0] = 16
                return
            pShip = Multiplayer.SpeciesToShip.CreateShip(iShip)
            pShip.SetTranslateXYZ(0.0, 0.0, 0.0)
            pShip.UpdateNodeOnly()
            lGoals = []
            for pSystem in pShip.GetSubsystems():
                vAt = pSystem.GetPosition()
                lGoals.append([vAt.x, vAt.y, vAt.z])
            g_lLines = [iShip, pShip, 0, lGoals]
            continue
        lGoal = [0.0, 0.0, 0.0]
        if iLine >= EACH / 2:
            lGoal = lGoals[iLine % len(lGoals)]
        fUp = 1.0 - (2.0 * (iLine % 100) + 1.0) / 100.0
        if (iLine / 100) % 2:
            fUp = fUp * 0.1
        fFlat, fTurn = math.sqrt(1.0 - fUp * fUp), iLine * 2.3999632
        lFrom = [lGoal[0] + 15.0 * fFlat * math.cos(fTurn),
                 lGoal[1] + 15.0 * fFlat * math.sin(fTurn), lGoal[2] + 15.0 * fUp]
        sMet = "-"
        if Hits(pShip, lFrom, lGoal):
            fNear, fFar = 0.0, 1.0
            for j in range(15):
                fHalf = (fNear + fFar) / 2
                lTo = [0.0, 0.0, 0.0]
                for i in range(3):
                    lTo[i] = lFrom[i] + fHalf * (lGoal[i] - lFrom[i])
                if Hits(pShip, lFrom, lTo):
                    fFar = fHalf
                else:
                    fNear = fHalf
            sMet = "%.5f" % fFar
        Log("line", iShip, "%.4f %.4f %.4f" % tuple(lFrom), "%.4f %.4f %.4f" % tuple(lGoal),
            sMet)
        g_lLines[2] = iLine + 1
        if g_lLines[2] == EACH:
            pShip.SetDeleteMe(1)
            g_lLines = [iShip, None, 0, None]


# Join a team: what the Start button does in a team game besides.
def Team(pMenus, iTeam):
    pMission = __import__(pMenus.__name__[:-5], globals(), locals(), ["TEAM_MESSAGE"])
    pMenus.g_iTeam = iTeam
    iOwn = App.g_kUtopiaModule.GetNetwork().GetLocalID()
    kStream = App.TGBufferStream()
    kStream.OpenBuffer(256)
    kStream.WriteChar(chr(pMission.TEAM_MESSAGE))
    kStream.WriteLong(iOwn)
    kStream.WriteChar(chr(iTeam))
    Send(kStream)
    pMission.g_kTeamDictionary[iOwn] = iTeam


# What the menu's Start button does.
# The game puts a new ship at a random place and tells the others of it. Ours has to be at
# its own place by then: moved later, it slides there on everybody else's screen, and they
# chase and shoot at a ship that is somewhere else.
def NewShip(iType):
    global g_pNewShip
    g_pNewShip = apply(g_kCreateShip, (iType,))
    return g_pNewShip


def PlaceShip(pSet, fRadius):
    lAt = string.split(Order("at", ""))
    if len(lAt) != 3:
        return apply(g_kFindLocation, (pSet, fRadius))
    global g_iPlaced
    fSide = string.atof(Order("apart", "0")) * (g_iPlaced % 2)
    g_iPlaced = g_iPlaced + 1
    kPos = App.TGPoint3()
    fBack = 0.0
    while fBack < 200.0:                # further off if somebody is there
        kPos.SetXYZ(string.atof(lAt[0]) + fSide - fBack, string.atof(lAt[1]),
                    string.atof(lAt[2]))
        if Order("overlap", "") != "" or pSet.IsLocationEmptyTG(kPos, fRadius, 1):
            break
        fBack = fBack + 5.0
    if fBack > 0.0:
        Log("moved over", fBack)
    if g_pNewShip is not None and Order("face", "") != "random":
        g_pNewShip.AlignToVectors(App.TGPoint3_GetModelForward(),
                                  App.TGPoint3_GetModelUp())
        g_pNewShip.UpdateNodeOnly()
    return kPos


# A mod's menu that takes a list of maps, and ships nobody flies for each side: chosen as
# its host would by its buttons. They are used up when the round's ships are made.
def Computers(pMenus):
    pMenus.SelectSystem(string.atoi(Order("system", "1")), 1)
    for sOrder, kGroup in (("team1ships", pMenus.groupTeam1), ("team2ships", pMenus.groupTeam2)):
        if Order(sOrder, ""):
            for sShip in string.split(Order(sOrder, ""), ","):
                kGroup[len(kGroup)] = string.atoi(sShip)
    Log("computers", len(pMenus.groupTeam1), len(pMenus.groupTeam2))


# A mod whose host adds such ships during the game, one by one with the button of a side.
g_bAdded = 0
def Added(pMenus):
    global g_bAdded
    import sys
    if g_bAdded:
        return
    g_bAdded = 1
    pMission = sys.modules[pMenus.__name__[:-len("Menus")]]
    if hasattr(pMenus, "groupTeam1") or not hasattr(pMission, "AddToTeam1"):
        return
    for sOrder, pAdd in (("team1ships", pMission.AddToTeam1), ("team2ships", pMission.AddToTeam2)):
        if Order(sOrder, ""):
            for sShip in string.split(Order(sOrder, ""), ","):
                pMission.g_iSpecies = string.atoi(sShip)
                pAdd()
                Log("added", sOrder, sShip)


# A mod's menu that takes a side and not a ship: the mod then gives the smallest of that
# side's ships, and by itself the next bigger one after each death.
def Race(pMenus):
    pMenus.SelRace = Order("race", "")
    pMenus.UpdateRaceShips(pMenus.SelRace)
    Log("race", pMenus.SelRace, pMenus.FF)
    return pMenus.FF


def Finish(pMenus, iShip):
    global g_kFindLocation, g_kCreateShip
    import Multiplayer.MissionMenusShared
    pShared = Multiplayer.MissionMenusShared
    if g_kFindLocation is None:
        g_kFindLocation = pShared.FindGoodLocation
        g_kCreateShip = pShared.CreateShip
        pShared.FindGoodLocation = PlaceShip
        pShared.CreateShip = NewShip
    if App.g_kUtopiaModule.IsHost():
        if hasattr(pMenus, "groupTeam1"):
            Computers(pMenus)
        else:
            pShared.SelectSystem(string.atoi(Order("system", "1")))
        pShared.g_iTimeLimit = string.atoi(Order("time", "-1"))
        pShared.g_iFragLimit = string.atoi(Order("frags", "-1"))
        if Order("points", ""):
            pShared.g_iUseScoreLimit = string.atoi(Order("points", ""))
    if iShip and Order("race", ""):
        iShip = Race(pMenus)
    if iShip:
        pShared.SelectSpecies(iShip)
    if iShip and hasattr(pMenus, "g_iTeam"):
        Team(pMenus, string.atoi(Order("team", "0")))
    pTop = App.TopWindow_GetTopWindow()
    pWindow = App.MultiplayerWindow_Cast(pTop.FindMainWindow(App.MWT_MULTIPLAYER))
    pWindow.GetMissionPane().SetNotVisible()
    if hasattr(pMenus, "groupTeam1"):
        pMenus.StartMission(iShip, pMenus.g_iSystem)
    else:
        pMenus.StartMission(iShip, pShared.g_iSystem)
    if App.g_kUtopiaModule.IsHost() and not App.g_kUtopiaModule.IsClient():
        # The game's own button leaves a dedicated host in the options, which show the
        # scores.
        pWindow.HideAllChildren()
        pMain = pTop.FindMainWindow(App.MWT_OPTIONS)
        pMain.SetVisible()
        pTop.MoveToFront(pMain)


def Ships(pShip):
    pSet = None
    if pShip is not None and not App.IsNull(pShip):
        pSet = pShip.GetContainingSet()
    if pSet is None or App.IsNull(pSet):
        import Multiplayer.MissionShared
        pSet = Multiplayer.MissionShared.g_pStartingSet
    if pSet is None or App.IsNull(pSet):
        return []
    lShips = []
    for pObject in pSet.GetClassObjectList(App.CT_SHIP):
        pOther = App.ShipClass_Cast(pObject)
        if pOther is not None and not App.IsNull(pOther):
            lShips.append(pOther)
    return lShips


# On a map whose system has several places: every ship in every one of them, as this
# game has it, and the ship it targets; the own ship's planets when it changes place.
PLACES = ("Albirea1", "Albirea2", "Albirea3", "Poseidon1", "Poseidon2", "warp",
          "Multi1", "Multi2", "Multi3", "Multi4", "Multi5", "Multi6", "Multi7",
          "Starbase12", "Vesuvi4", "Vesuvi5", "Vesuvi6")
g_sPlace = ""
g_sDock = ""


# At Starbase 12: whether the helm's dock button can be pressed, and whether the set of
# the control room is there, which the game sets up just before it enables the button.
def Dock(pShip):
    global g_sDock
    if pShip is None or App.IsNull(pShip):
        return
    pSet = pShip.GetContainingSet()
    if pSet is None or App.IsNull(pSet) or pSet.GetName() != "Starbase12":
        return
    pControls = App.TacticalControlWindow_GetTacticalControlWindow()
    pNames = App.g_kLocalizationManager.Load("data/TGL/Bridge Menus.tgl")
    pHelm = pControls.FindMenu(pNames.GetString("Helm"))
    pButton = None
    if pHelm is not None:
        pButton = pHelm.GetButtonW(pNames.GetString("Dock"))
    App.g_kLocalizationManager.Unload(pNames)
    sEnabled = "no button"
    if pButton is not None and not App.IsNull(pButton):
        sEnabled = "%d" % pButton.IsEnabled()
    pRoom = App.g_kSetManager.GetSet("FedOutpostSet_Graff")
    bRoom = pRoom is not None and not App.IsNull(pRoom)
    sNow = "%s %d" % (sEnabled, bRoom)
    if sNow != g_sDock:
        g_sDock = sNow
        Log("dock", sEnabled, bRoom)


def Places(pShip):
    global g_sPlace
    Dock(pShip)
    for sSet in ("Albirea1", "Poseidon1", "Starbase12"):
        pSet = App.g_kSetManager.GetSet(sSet)
        if pSet is not None and not App.IsNull(pSet):
            break
    else:
        return
    if pShip is not None and not App.IsNull(pShip):
        pSet = pShip.GetContainingSet()
        if pSet is not None and not App.IsNull(pSet) and pSet.GetName() != g_sPlace:
            g_sPlace = pSet.GetName()
            lNames = []
            for pObject in pSet.GetClassObjectList(App.CT_PLANET):
                lNames.append(pObject.GetName())
            Log("bodies", g_sPlace, string.join(lNames, ","))
    for sSet in PLACES:
        pSet = App.g_kSetManager.GetSet(sSet)
        if pSet is None or App.IsNull(pSet):
            continue
        for pObject in pSet.GetClassObjectList(App.CT_SHIP):
            pOther = App.ShipClass_Cast(pObject)
            if pOther is None or App.IsNull(pOther):
                continue
            vAt = pOther.GetWorldLocation()
            sTarget = "-"
            pTarget = pOther.GetTarget()
            if pTarget is not None and not App.IsNull(pTarget):
                sTarget = pTarget.GetName()
            sShields = ""
            pShields = pOther.GetShields()
            if pShields is not None and not App.IsNull(pShields):
                for i in range(6):
                    sShields = sShields + "%.0f," % pShields.GetCurShields(i)
            Log("in", sSet, pOther.GetName(), "%.1f" % vAt.x, "%.1f" % vAt.y, "%.1f" % vAt.z,
                Percent(pOther.GetHull()), sShields, sTarget)


# With the order "senses": the sensors' range, then for each other ship in the set its
# name, how far it is, and whether it is visible, near, far and known to them.
def Senses(pShip):
    pSensors = pShip.GetSensorSubsystem()
    if pSensors is None or App.IsNull(pSensors):
        return
    Log("senses", pShip.GetName(), "%.1f" % pSensors.GetSensorRange())
    vAt = pShip.GetWorldLocation()
    for pOther in Ships(pShip):
        if pOther.GetObjID() == pShip.GetObjID():
            continue
        v = pOther.GetWorldLocation()
        x, y, z = v.x - vAt.x, v.y - vAt.y, v.z - vAt.z
        Log("sensed", pOther.GetName(), "%.1f" % ((x * x + y * y + z * z) ** 0.5),
            pSensors.IsObjectVisible(pOther), pSensors.IsObjectNear(pOther),
            pSensors.IsObjectFar(pOther), pSensors.IsObjectKnown(pOther))


# With the order "banks", what each phaser bank of a ship is doing: its charge,
# and whether it can fire and does.
def Banks(pShip):
    pSystem = pShip.GetPhaserSystem()
    if pSystem is None or App.IsNull(pSystem):
        return
    lLine = []
    for i in range(pSystem.GetNumChildSubsystems()):
        pBank = App.PhaserBank_Cast(pSystem.GetChildSubsystem(i))
        if pBank is not None and not App.IsNull(pBank):
            lLine.append("%.2f/%d/%d" % (pBank.GetChargeLevel(), pBank.CanFire(),
                                         pBank.IsFiring()))
    vAt = pShip.GetWorldLocation()
    vAhead = pShip.GetWorldForwardTG()
    vUp = pShip.GetWorldUpTG()
    Log("banks", pShip.GetName(), "%.3f %.3f %.3f" % (vAt.x, vAt.y, vAt.z),
        "%.4f %.4f %.4f" % (vAhead.x, vAhead.y, vAhead.z), string.join(lLine, " "),
        "on %d" % pSystem.IsOn(), "power %.2f" % pSystem.GetNormalPowerPercentage(),
        "up %.4f %.4f %.4f" % (vUp.x, vUp.y, vUp.z))
    # What lights a bank's arc on the weapons display: the target in its arc and
    # range, asked as the game's ConditionInPhaserFiringArc asks it. In the order
    # of the banks above.
    pTarget = pShip.GetTarget()
    if pTarget is None or App.IsNull(pTarget):
        return
    vTarget = pTarget.GetWorldLocation()
    lLit = []
    for i in range(pSystem.GetNumChildSubsystems()):
        pBank = App.PhaserBank_Cast(pSystem.GetChildSubsystem(i))
        if pBank is not None and not App.IsNull(pBank):
            lLit.append("%s=%d" % (pBank.GetName(), pBank.CanHit(vTarget)))
    Log("lit", pShip.GetName(), pTarget.GetName(), string.join(lLit, ","))


# With the order "alter", one figure of this copy's ship is changed once it flies, as a
# changed data file would have it, after the host has checked the files.
def Alter(pShip, sWhat):
    if sWhat == "shields":
        pKind = pShip.GetShields().GetProperty()
        fWas = pKind.GetMaxShields(0)
        pKind.SetMaxShields(0, fWas * 2.0)
    elif sWhat == "engine":
        pKind = pShip.GetImpulseEngineSubsystem().GetProperty()
        fWas = pKind.GetMaxSpeed()
        pKind.SetMaxSpeed(fWas * 2.0)
    else:
        pKind = pShip.GetPowerSubsystem().GetProperty()
        fWas = pKind.GetMainBatteryLimit()
        pKind.SetMainBatteryLimit(fWas * 2.0)
    Log("altered", sWhat, "%.2f" % fWas)


def Distance(pA, pB):
    vDiff = pB.GetWorldLocation()
    vDiff.Subtract(pA.GetWorldLocation())
    return vDiff.Length()


def PickTarget(pShip):
    sWanted = Order("target", "nearest")
    pBest = None
    fBest = 0.0
    for pOther in Ships(pShip):
        if pOther.GetObjID() == pShip.GetObjID():
            continue
        if pOther.IsDead() or pOther.IsDying():
            continue
        if sWanted != "nearest" and pOther.GetName() != sWanted:
            continue
        fDistance = Distance(pShip, pOther)
        if pBest is None or fDistance < fBest:
            pBest = pOther
            fBest = fDistance
    return pBest


def InWarp(pShip):
    global g_sWarpFrom
    pSet = pShip.GetContainingSet()
    if pSet is None or App.IsNull(pSet):
        return g_sWarpFrom != ""
    sAt = pSet.GetName()
    if sAt == "warp":
        return 1
    # arrived elsewhere, or the warp never began
    if sAt != g_sWarpFrom or g_iTicks > g_iWarpUntil:
        g_sWarpFrom = ""
    return g_sWarpFrom != ""


# volley WEAPON HOLD [HEADING DX DY DZ DELAY]: the trigger held for HOLD seconds of
# game time on the target, the same in every run. With a HEADING (degrees, of the
# target as this game shows it, falling past it) the ship is first put DX DY DZ from
# the target at that moment, and fires DELAY seconds later. What the tubes hold is
# written down at the trigger and at its release.
def Volley(pShip):
    global g_lVolley
    if g_lVolley is None:
        return None
    pTarget = PickTarget(pShip)
    if pTarget is None:
        return None
    fNow = App.g_kUtopiaModule.GetGameTime()
    sPhase, sWeapon, fHold = g_lVolley[0], g_lVolley[1], g_lVolley[2]
    vFwd = pTarget.GetWorldForwardTG()
    fHeading = math.atan2(vFwd.y, vFwd.x) * 180.0 / math.pi
    if sPhase == "turning":
        fOff = fHeading - g_lVolley[3]
        while fOff > 180.0:
            fOff = fOff - 360.0
        while fOff < -180.0:
            fOff = fOff + 360.0
        fWas = g_lVolley[6]
        g_lVolley[6] = fOff
        if fWas is not None and fWas > 0.0 and fOff <= 0.0 and fWas - fOff < 20.0:
            vAt, lBy = pTarget.GetWorldLocation(), g_lVolley[4]
            pShip.SetTranslateXYZ(vAt.x + lBy[0], vAt.y + lBy[1], vAt.z + lBy[2])
            pShip.UpdateNodeOnly()
            g_lVolley[0], g_lVolley[5] = "set", fNow + g_lVolley[5]
        return None
    if sPhase == "set":
        if fNow < g_lVolley[5]:
            return None
        Face(pShip, pTarget)
        g_lVolley[0], g_lVolley[5] = "held", fNow + fHold
        VolleyLog(pShip, pTarget, "trigger", fNow, fHeading)
    elif fNow >= g_lVolley[5]:
        VolleyLog(pShip, pTarget, "released", fNow, fHeading)
        g_lVolley = None
        return None
    return sWeapon


def VolleyLog(pShip, pTarget, sWhat, fNow, fHeading):
    lReady, lLeft = [], []
    pTorpedoes = pShip.GetTorpedoSystem()
    if Is(pTorpedoes):
        for iType in range(pTorpedoes.GetNumAmmoTypes()):
            lLeft.append(str(pTorpedoes.GetNumAvailableTorpsToType(iType)))
        for iTube in range(pTorpedoes.GetNumChildSubsystems()):
            pTube = App.TorpedoTube_Cast(pTorpedoes.GetChildSubsystem(iTube))
            if Is(pTube):
                lReady.append(str(pTube.GetNumReady()))
    Log("volley", sWhat, "%.3f" % fNow, "%.1f" % fHeading,
        "%.2f" % Distance(pShip, pTarget), string.join(lLeft, ","), string.join(lReady, ","))


def Fly(pShip):
    global g_sFiring, g_fImpulse
    sDo = Order("do", "hold")
    sVolley = Volley(pShip)
    if sVolley is not None:
        sDo = sVolley
    # A person's keys and mouse are off from the Warp button to the arrival.
    bAway = InWarp(pShip) and Order("tunnelfire", "0") != "1"
    if bAway:
        sDo = "hold"
    pTarget = None
    if sDo != "hold":
        pTarget = PickTarget(pShip)
    sWant = ""
    fSpeed = g_fSpeed
    if pTarget is not None:
        pShip.SetTarget(pTarget.GetName())
        pShip.TurnTowardLocation(pTarget.GetWorldLocation())
        if sDo == "ram":
            fSpeed = 1.0
        else:
            sWant = sDo
            if sDo == "attack" and Distance(pShip, pTarget) > 40.0:
                fSpeed = 0.5
    if bAway:
        fSpeed = g_fImpulse             # neither steered nor throttled
    if fSpeed != g_fImpulse:            # once, as a player sets it
        g_fImpulse = fSpeed
        pShip.SetImpulse(fSpeed, App.TGPoint3_GetModelForward(),
                         App.PhysicsObjectClass.DIRECTION_MODEL_SPACE)

    vCentre = App.TGPoint3()
    vCentre.SetXYZ(0, 0, 0)
    for sName, pSystem in (("phasers", pShip.GetPhaserSystem()),
                           ("pulse", pShip.GetPulseWeaponSystem()),
                           ("torpedoes", pShip.GetTorpedoSystem())):
        if pSystem is None or App.IsNull(pSystem):
            continue
        if sWant == sName or sWant == "attack":
            pSystem.StartFiring(pTarget, vCentre)
        elif g_sFiring == sName or g_sFiring == "attack":
            pSystem.StopFiring()
    if sWant != g_sFiring:
        g_sFiring = sWant
        Log("firing", sWant)


# A ship, or anything else in the own ship's set, by its name; for a planet also the
# place and radius this game has for it.
def Thing(pShip, sName):
    for pOther in Ships(pShip):
        if pOther.GetName() == sName:
            return pOther
    pThing = App.ObjectClass_GetObject(pShip.GetContainingSet(), sName)
    if pThing is None or App.IsNull(pThing):
        return None
    vAt = pThing.GetWorldLocation()
    Log("thing", sName, "%.3f" % vAt.x, "%.3f" % vAt.y, "%.3f" % vAt.z,
        "%.3f" % pThing.GetRadius())
    return pThing


def TryAct():
    global g_sActed
    sAct = Order("act", "")
    if sAct == g_sActed or sAct == "":
        return
    g_sActed = sAct
    pGame = App.Game_GetCurrentGame()
    pShip = None
    if pGame is not None and not App.IsNull(pGame):
        pShip = pGame.GetPlayer()
    lWords = string.split(sAct)
    if len(lWords) < 2:
        return
    try:
        Log("act", string.join(lWords[1:], " "), Act(pShip, lWords[1], lWords[2:]))
    except:
        Error()
        Log("act", string.join(lWords[1:], " "), "failed")


def Send(kStream):
    pMessage = App.TGMessage_Create()
    pMessage.SetGuaranteed(1)
    pMessage.SetDataFromStream(kStream)
    pNetwork = App.g_kUtopiaModule.GetNetwork()
    if App.g_kUtopiaModule.IsHost():
        pNetwork.SendTGMessage(0, pMessage)             # everybody
    else:
        pNetwork.SendTGMessage(pNetwork.GetHostID(), pMessage)
    kStream.CloseBuffer()


def Named(pShip, sName):
    for pSystem in pShip.GetSubsystems():
        if string.replace(pSystem.GetName(), " ", "_") == sName:
            return pSystem
        for i in range(pSystem.GetNumChildSubsystems()):
            pPart = pSystem.GetChildSubsystem(i)
            if string.replace(pPart.GetName(), " ", "_") == sName:
                return pPart
    return None


# The bow on the other ship, the top as near the map's up as that allows, and no spin
# left over from an earlier turn.
def Face(pShip, pOther):
    vTo = pOther.GetWorldLocation()
    vTo.Subtract(pShip.GetWorldLocation())
    fLong = vTo.Length()
    fX, fY, fZ = vTo.x / fLong, vTo.y / fLong, vTo.z / fLong
    fUp = (0.0, 0.0, 1.0)
    if fZ > 0.9 or fZ < -0.9:
        fUp = (0.0, 1.0, 0.0)
    fDot = fX * fUp[0] + fY * fUp[1] + fZ * fUp[2]
    vAhead = App.TGPoint3()
    vAhead.SetXYZ(fX, fY, fZ)
    vUp = App.TGPoint3()
    vUp.SetXYZ(fUp[0] - fDot * fX, fUp[1] - fDot * fY, fUp[2] - fDot * fZ)
    vUp.Unitize()
    vStill = App.TGPoint3()
    vStill.SetXYZ(0.0, 0.0, 0.0)
    pShip.SetTargetAngularVelocityDirect(vStill)
    pShip.SetAngularVelocity(vStill, App.PhysicsObjectClass.DIRECTION_WORLD_SPACE)
    pShip.AlignToVectors(vAhead, vUp)
    pShip.UpdateNodeOnly()


# Stands for the menu a button's handler is called by: the handler only passes it on.
class NoMenu:
    def CallNextHandler(self, pEvent):
        pass


# One thing a player can do, done as the game's own keys and menus do it.
#   fire primary|secondary|tertiary 0|1       the fire keys, pressed or let go
#   target NAME        aim NAME_OF_SYSTEM     (spaces as _)
#   power NAME_OF_SYSTEM PERCENT              the power sliders
#   phasers 0|1|2                             low, medium or high
#   ammo N                                    torpedo type
#   spread 0|1                                torpedoes one by one, or spread
#   cloak 0|1          tractor MODE_NUMBER    alert 0|1|2
#   repair NAME_OF_SYSTEM                     a click in the repair list
#   chat TEXT          teamchat TEXT          selfdestruct
#   restart            a new round           quit    leave as a player does
#   fly PERCENT        turn PITCH ROLL YAW    percent of the most it can do
#   place X Y Z        beside NAME X Y Z      there at once, or that far from a ship
#   face NAME                                 pointed at that ship at once, and still
#   hull NAME VALUE    the host only: what is left of a ship's hull
#   charge NAME [MAIN BACKUP]                 that ship's batteries in this copy of the
#                      game, in percent of full; without them, only written down
#   end                the host only: the round is over, as at a limit
#   boot NAME          the host only: that player is put out, as by its menu
#   cycle next|prev|nearest|clear|enemy|attacker     the target keys; attacker: the
#                      nearest ship that has the own target as its target
#   hand PERCENT|left|right|up|down|stop      the throttle and steering keys: whoever
#                      flies the ship on an order loses it, as when a player touches them
#   warp NAME|off      the helm's Intercept button, in-system warp and all; a ship or
#                      any other thing in the set, a planet by its name ("Planet 2")
#   orbit NAME         the helm's Orbit Planet entry for that planet
#   probe              the science menu's Launch Probe button (greyed out in
#                      multiplayer, which this goes past: for mods and the lab)
#   course [SET]       Set Course: the map's system and then the set in it, as clicks;
#                      SET one of the system's places ("Albirea1"), else the own one;
#                      of another system by its script ("Systems.Multi1.Multi1")
#   warpbutton         the helm's Warp button; "disabled" while it is greyed out
# What this game has at Starbase 12 and Vesuvi: the sets loaded by hand where they are
# not there, the objects in them, and, with no server, what arriving at Starbase 12 does
# to the dock button. Both as a single player game would run them.
def Look():
    import sys
    Log("look", "multiplayer", App.g_kUtopiaModule.IsMultiplayer())
    for sModule, sMark in (("Systems.Starbase12.Starbase12_S", "OpenBC_stations"),
                           ("Systems.Vesuvi.Vesuvi5_S", "OpenBC_stations"),
                           ("Multiplayer.SpeciesToSystem", "OpenBC_systems")):
        pModule = sys.modules.get(sModule)
        Log("look", "module", sModule, pModule is not None,
            pModule is not None and pModule.__dict__.has_key(sMark))
    for sSystem, sSet in (("Starbase12", "Starbase12"), ("Vesuvi", "Vesuvi5"),
                          ("Vesuvi", "Vesuvi6")):
        pSet = App.g_kSetManager.GetSet(sSet)
        if pSet is None or App.IsNull(pSet):
            sRegion = "Systems." + sSystem + "." + sSet
            __import__(sRegion)
            sys.modules[sRegion].Initialize()
            pSet = App.g_kSetManager.GetSet(sSet)
        lNames = []
        for pObject in pSet.GetClassObjectList(App.CT_SHIP):
            lNames.append(pObject.GetName())
        Log("look", "set", sSet, string.join(lNames, ","))
    if App.g_kUtopiaModule.IsMultiplayer():
        return
    import Systems.Starbase12.Starbase12_S
    Systems.Starbase12.Starbase12_S.SetupGraffSet()
    pControls = App.TacticalControlWindow_GetTacticalControlWindow()
    pNames = App.g_kLocalizationManager.Load("data/TGL/Bridge Menus.tgl")
    pHelm = pControls.FindMenu(pNames.GetString("Helm"))
    pButton = None
    if pHelm is not None:
        pButton = pHelm.GetButtonW(pNames.GetString("Dock"))
    App.g_kLocalizationManager.Unload(pNames)
    sEnabled = "no button"
    if pButton is not None and not App.IsNull(pButton):
        sEnabled = "%d" % pButton.IsEnabled()
    pRoom = App.g_kSetManager.GetSet("FedOutpostSet_Graff")
    Log("look", "dock", sEnabled, "room", pRoom is not None and not App.IsNull(pRoom))


# The helm menu's Dock button, or None.
def DockButton():
    pControls = App.TacticalControlWindow_GetTacticalControlWindow()
    pNames = App.g_kLocalizationManager.Load("data/TGL/Bridge Menus.tgl")
    pHelm = pControls.FindMenu(pNames.GetString("Helm"))
    pButton = None
    if pHelm is not None:
        pButton = pHelm.GetButtonW(pNames.GetString("Dock"))
    App.g_kLocalizationManager.Unload(pNames)
    if pButton is None or App.IsNull(pButton):
        return None
    return pButton


# How a docking stands: the button, where the ship is and how far from Starbase 12,
# whether an AI flies it, whether it is docked, which set is on the screen.
def DockState(pShip):
    pButton = DockButton()
    sButton = "no button"
    if pButton is not None:
        sButton = "%d" % pButton.IsEnabled()
    pShown = App.g_kSetManager.GetRenderedSet()
    sShown = "-"
    if pShown is not None and not App.IsNull(pShown):
        sShown = pShown.GetName()
    if pShip is None or App.IsNull(pShip):
        Log("dockstate", sButton, "no ship", sShown)
        return
    sSet, sFar = "-", "-"
    pSet = pShip.GetContainingSet()
    if pSet is not None and not App.IsNull(pSet):
        sSet = pSet.GetName()
        pBase = pSet.GetObject("Starbase 12")
        if pBase is not None and not App.IsNull(pBase):
            vAt, v = pShip.GetWorldLocation(), pBase.GetWorldLocation()
            x, y, z = v.x - vAt.x, v.y - vAt.y, v.z - vAt.z
            sFar = "%.1f" % ((x * x + y * y + z * z) ** 0.5)
    pAI = pShip.GetAI()
    Log("dockstate", sButton, sSet, sFar, "ai", pAI is not None and not App.IsNull(pAI),
        "docked", pShip.IsDocked(), "shown", sShown)


# From the press of the Dock button on: what is on the screen and whether the game's own
# docking has counted itself done, written whenever either changes.
g_sDockSeen = None


def DockWatch():
    global g_sDockSeen
    if g_sDockSeen is None:
        return
    import sys
    pShown = App.g_kSetManager.GetRenderedSet()
    sShown = "-"
    if pShown is not None and not App.IsNull(pShown):
        sShown = pShown.GetName()
    iDone = 0
    pModule = sys.modules.get("AI.Compound.DockWithStarbase")
    if pModule is not None:
        iDone = pModule.__dict__.get("g_bPlayerDockedOnce", 0)
    sNow = "%s %d" % (sShown, iDone)
    if sNow != g_sDockSeen:
        g_sDockSeen = sNow
        Log("dockmark", "shown", sShown, "done", iDone)


# What the round's countdown calls, counted: every tick written down, with whether the
# clock's pane was there and whether the game's own handler failed. The failure is
# caught here, so that the game stands to be read and not at its error console.
g_fTickOld = None


def CountTick(pObject, pEvent):
    import Multiplayer.MissionMenusShared
    iPane = Multiplayer.MissionMenusShared.g_pEndTimePane is not None
    try:
        g_fTickOld(pObject, pEvent)
        Log("tick", "pane", iPane, "fine")
    except:
        import sys
        Log("tick", "pane", iPane, "error", "%s" % sys.exc_info()[1])


# What a player's file of ours caught (see client_fix.c), once each.
g_iFileErrors = 0


def FileErrors():
    global g_iFileErrors
    import sys
    lErrors = sys.__dict__.get("OpenBC_errors", [])
    while g_iFileErrors < len(lErrors):
        Log("fileerror", lErrors[g_iFileErrors])
        g_iFileErrors = g_iFileErrors + 1


# Kept, so that the game does not take the condition away again.
g_lGone = []


class GoneCode:
    def SetStatus(self, iStatus):
        self.iStatus = iStatus

    def GetStatus(self):
        return self.iStatus

    def GetObjID(self):
        return 0


# A condition of the game's own, sent the notice that an object of its group left
# a set, with no object in it: as when the object was deleted before the notice
# arrived. It goes through the game's events, so that an error in the handler is
# the game's to show. Logged first: a game that stops says nothing after it.
def Gone(pShip):
    import Conditions.ConditionInRange
    pModule = Conditions.ConditionInRange
    pCondition = pModule.ConditionInRange(GoneCode(), 400, pShip.GetName(), "OpenBC nobody")
    g_lGone.append(pCondition)
    pEvent = App.TGObjPtrEvent_Create()
    pEvent.SetEventType(App.ET_OBJECT_GROUP_OBJECT_EXITED_SET)
    pEvent.SetDestination(pCondition.pObjects)
    Log("gone", "sending", pModule.__dict__.has_key("OpenBC_near"))
    App.g_kEventManager.AddEvent(pEvent)
    return "done"


def Act(pShip, sWhat, lArgs):
    global g_fSpeed, g_iJoin, g_iWait, g_iSettle, g_sPressed, g_lVolley
    if sWhat == "collisions":           # 0 or 1, the host only: as its options menu does
        App.ProximityManager_SetMultiplayerPlayerCollisionsEnabled(string.atoi(lArgs[0]))
        return "done"
    if sWhat == "forget":               # this copy alone loses another ship, as if never told
        for pOther in Ships(pShip):
            if pOther.GetName() == lArgs[0]:
                pOther.GetContainingSet().DeleteObjectFromSet(pOther.GetName())
                return "done"
        return "no such ship"
    if sWhat == "volley":               # see Volley
        if len(lArgs) > 2:
            g_lVolley = ["turning", lArgs[0], string.atof(lArgs[1]), string.atof(lArgs[2]),
                         (string.atof(lArgs[3]), string.atof(lArgs[4]), string.atof(lArgs[5])),
                         string.atof(lArgs[6]), None]
        else:
            g_lVolley = ["set", lArgs[0], string.atof(lArgs[1]), 0.0, None, 0.0, None]
        return "done"
    if sWhat == "gone":                 # the distance check, told of a ship that is no more
        if pShip is None or App.IsNull(pShip):
            return "no ship"
        return Gone(pShip)
    if sWhat == "musicstate":           # whether the combat music hears an enemy near
        import DynamicMusic
        pMachine = DynamicMusic.pStateMachine
        Log("musicstate", pMachine.sCurrentState, pMachine.pEnemiesInRange.GetStatus())
        return "done"
    if sWhat == "tomenu":               # out of the server, to stay out
        import Multiplayer.MultiplayerMenus
        Multiplayer.MultiplayerMenus.ExitMultiplayer(None, None)
        g_iJoin = 100
        return "done"
    if sWhat == "campaign":             # a new single player game, as New Game does
        sName = App.TGString()
        sName.SetString("Player")
        App.g_kUtopiaModule.SetCaptainName(sName)
        App.Game_SetDifficulty(1)
        import MainMenu.mainmenu
        sMission = "E1M1"
        if lArgs:
            sMission = lArgs[0]
        MainMenu.mainmenu.RunOverrideMission("Episode" + sMission[1], sMission)
        return "done"
    if sWhat == "dockbutton":           # the helm's Dock button, as a click
        pButton = DockButton()
        if pButton is None:
            return "no button"
        if not pButton.IsEnabled():
            return "disabled"
        global g_sDockSeen
        g_sDockSeen = ""
        DockWatch()
        pButton.SendActivationEvent()
        return "done"
    if sWhat == "dockstate":
        if pShip is None or App.IsNull(pShip):
            return "no ship"
        DockState(pShip)
        return "done"
    if sWhat == "latetick":             # the countdown's redraw, once the menus are gone
        import Multiplayer.MissionMenusShared
        pShared = Multiplayer.MissionMenusShared
        try:
            pShared.UpdateTimeLeftDisplay(None, 1)
            Log("latetick", "fine", "pane", pShared.g_pEndTimePane is not None)
        except:
            import sys
            Log("latetick", "error", "%s" % sys.exc_info()[1])
        return "done"
    if sWhat == "countticks":
        global g_fTickOld
        import Multiplayer.MissionShared
        g_fTickOld = Multiplayer.MissionShared.UpdateTimeLeftHandler
        Multiplayer.MissionShared.UpdateTimeLeftHandler = CountTick
        return "done"
    if sWhat == "tomenuslow":           # leaving, held for two seconds inside the leaving
        import Multiplayer.MultiplayerMenus
        import time
        Multiplayer.MultiplayerMenus.ExitMultiplayer(None, None)
        fEnd = time.time() + 2.0
        while time.time() < fEnd:
            pass
        g_iJoin = 100
        Log("left", "held")
        return "done"
    if sWhat == "tomenuqueued":         # leaving with a tick of the countdown already queued
        import Multiplayer.MultiplayerMenus
        import Multiplayer.MissionShared
        import MissionLib
        pEvent = App.TGEvent_Create()
        pEvent.SetEventType(Multiplayer.MissionShared.ET_UPDATE_TIME_LEFT)
        pEvent.SetDestination(MissionLib.GetMission())
        App.g_kEventManager.AddEvent(pEvent)
        Multiplayer.MultiplayerMenus.ExitMultiplayer(None, None)
        g_iJoin = 100
        return "done"
    if sWhat == "atstarbase":         # put beside Starbase 12 and stopped
        if pShip is None or App.IsNull(pShip):
            return "no ship"
        pStarbase = App.ShipClass_GetObject(pShip.GetContainingSet(), "Starbase 12")
        if pStarbase is None:
            return "no Starbase 12 here"
        kAt = pStarbase.GetWorldLocation()
        pShip.SetTranslateXYZ(kAt.x, kAt.y - 150.0, kAt.z)
        pShip.SetSpeed(0.0, App.TGPoint3_GetModelForward(),
                       App.PhysicsObjectClass.DIRECTION_MODEL_SPACE)
        pShip.UpdateNodeOnly()
        return "done"
    if sWhat == "systems":            # each system's health, and whether the game has it working
        if pShip is None or App.IsNull(pShip):
            return "no ship"
        pIterator = pShip.StartGetSubsystemMatch(App.CT_SHIP_SUBSYSTEM)
        pSystem = pShip.GetNextSubsystemMatch(pIterator)
        while pSystem is not None:
            Log("system", pSystem.GetName(), Percent(pSystem), "disabled", pSystem.IsDisabled())
            for i in range(pSystem.GetNumChildSubsystems()):
                pChild = pSystem.GetChildSubsystem(i)
                Log("system", pChild.GetName(), Percent(pChild), "disabled", pChild.IsDisabled())
            pSystem = pShip.GetNextSubsystemMatch(pIterator)
        pShip.EndGetSubsystemMatch(pIterator)
        return "done"
    if sWhat == "alive":              # answered only by a game that still runs
        return "done"
    if sWhat == "look":
        Look()
        return "done"
    if sWhat == "rejoin":
        # Out to the main menu as the results screen's Okay button goes, and in again
        # through the menus, in the same game, half a second a press: the server is to
        # be asked again within a few seconds.
        import Multiplayer.MultiplayerMenus
        Multiplayer.MultiplayerMenus.ExitMultiplayer(None, None)
        if g_sPressed:                  # the next server's box is to be pressed too
            g_dOrders["dialog"] = g_sPressed
            g_sPressed = ""
        g_iJoin = 0
        g_iWait = 0
        if lArgs:                       # seconds more at the menu before the first press
            g_iWait = -int(10 * string.atof(lArgs[0]))
        g_iSettle = 5
        return "sent"
    if sWhat in ("chat", "teamchat"):
        kStream = App.TGBufferStream()
        kStream.OpenBuffer(256)
        kStream.WriteChar(chr(App.MAX_MESSAGE_TYPES + 1 + (sWhat == "teamchat")))
        kStream.WriteLong(App.g_kUtopiaModule.GetNetwork().GetLocalID())
        sText = string.join(lArgs, " ")
        kStream.WriteShort(len(sText))
        kStream.Write(sText, len(sText))
        Send(kStream)
        return "sent"
    if sWhat == "restart":
        import Multiplayer.MissionShared
        kStream = App.TGBufferStream()
        kStream.OpenBuffer(16)
        kStream.WriteChar(chr(Multiplayer.MissionShared.RESTART_GAME_MESSAGE))
        Send(kStream)
        # A host that does not play is not sent its own messages.
        if App.g_kUtopiaModule.IsHost() and not App.g_kUtopiaModule.IsClient():
            import MissionLib
            pMission = MissionLib.GetMission()
            sName = pMission.GetScript()
            __import__(sName)
            import sys
            sys.modules[sName].RestartGame()
        return "sent"
    if sWhat == "quit":
        # The game quits from its options only, and with 0 asks whether you are sure.
        pTop = App.TopWindow_GetTopWindow()
        if not pTop.FindMainWindow(App.MWT_OPTIONS).IsVisible():
            pTop.ToggleOptionsMenu()
        pQuit = App.TGIntEvent_Create()
        pQuit.SetEventType(App.ET_QUIT)
        pQuit.SetInt(1)
        pQuit.SetDestination(pTop.FindMainWindow(App.MWT_OPTIONS))
        App.g_kEventManager.AddEvent(pQuit)
        return "sent"
    if sWhat == "scores":               # the score list, as its key opens and shuts it
        import Multiplayer.MissionMenusShared
        Multiplayer.MissionMenusShared.DoScoreWindow()
        return "done"
    if sWhat == "hull":                 # for a test that is to see a starbase die
        # "Attacker*" is every ship whose name begins so; a hull of 0 ends the ship
        sEnd = lArgs[0][-1:]
        iDone = 0
        for pOther in Ships(None):
            sName = pOther.GetName()
            if sName == lArgs[0] or (sEnd == "*" and sName[:len(lArgs[0]) - 1] == lArgs[0][:-1]):
                if pOther.IsDying() or pOther.IsDead():
                    continue
                if string.atof(lArgs[1]) > 0.0:
                    pOther.GetHull().SetCondition(string.atof(lArgs[1]))
                else:
                    pOther.DestroySystem(pOther.GetHull())
                iDone = iDone + 1
                if sEnd != "*":
                    break
        if iDone:
            return "done"
        return "no ship"
    if sWhat == "charge":               # every copy of the game counts its own
        for pOther in Ships(None):
            if pOther.GetName() == lArgs[0]:
                pPower = pOther.GetPowerSubsystem()
                Power(pOther)           # as it was
                if len(lArgs) > 2:
                    pPower.SetMainBatteryPower(
                        pPower.GetMainBatteryLimit() * string.atof(lArgs[1]) / 100.0)
                    pPower.SetBackupBatteryPower(
                        pPower.GetBackupBatteryLimit() * string.atof(lArgs[2]) / 100.0)
                    Power(pOther)
                return "done"
        return "no ship"
    if sWhat == "boot":                 # the host only: what its menu's Boot button does
        pList = App.g_kUtopiaModule.GetNetwork().GetPlayerList()
        for i in range(pList.GetNumPlayers()):
            pPlayer = pList.GetPlayerAtIndex(i)
            if not pPlayer.IsDisconnected() and pPlayer.GetName().GetCString() == lArgs[0]:
                pTop = App.TopWindow_GetTopWindow()
                pWindow = pTop.FindMainWindow(App.MWT_MULTIPLAYER)
                pEvent = App.TGPlayerEvent_Create()
                pEvent.SetEventType(App.ET_PLAYER_BOOT_EVENT)
                pEvent.SetDestination(App.MultiplayerWindow_Cast(pWindow))
                pEvent.SetPlayerID(pPlayer.GetNetID())
                App.g_kEventManager.AddEvent(pEvent)
                return "done"
        return "no player"
    if sWhat == "end":                  # the host only: the round is over, as at a limit
        import Multiplayer.MissionShared
        Multiplayer.MissionShared.EndGame(Multiplayer.MissionShared.END_TIME_UP)
        return "done"
    if sWhat == "condition":            # ship, value, system name: for the host
        for pOther in Ships(None):
            if pOther.GetName() == lArgs[0]:
                pSystem = Named(pOther, string.join(lArgs[2:], " "))
                if pSystem is None:
                    return "no such system"
                pSystem.SetCondition(string.atof(lArgs[1]))
                return "done"
        return "no ship"
    if pShip is None or App.IsNull(pShip):
        return "no ship"
    if sWhat == "fire":
        import TacticalInterfaceHandlers
        eGroup = {"primary": App.ShipClass.WG_PRIMARY,
                  "secondary": App.ShipClass.WG_SECONDARY,
                  "tertiary": App.ShipClass.WG_TERTIARY}[lArgs[0]]
        TacticalInterfaceHandlers.FireWeapons(pShip, string.atoi(lArgs[1]), eGroup)
    elif sWhat == "place":              # moves the own ship there at once
        pShip.SetTranslateXYZ(string.atof(lArgs[0]), string.atof(lArgs[1]),
                              string.atof(lArgs[2]))
        pShip.UpdateNodeOnly()
    elif sWhat == "beside":             # the same, from where another ship is
        for pOther in Ships(pShip):
            if pOther.GetName() == lArgs[0]:
                vAt = pOther.GetWorldLocation()
                pShip.SetTranslateXYZ(vAt.x + string.atof(lArgs[1]),
                                      vAt.y + string.atof(lArgs[2]),
                                      vAt.z + string.atof(lArgs[3]))
                pShip.UpdateNodeOnly()
                return "done"
        return "no such ship"
    elif sWhat == "face":
        for pOther in Ships(pShip):
            if pOther.GetName() == lArgs[0]:
                Face(pShip, pOther)
                return "done"
        return "no such ship"
    elif sWhat == "fly":
        g_fSpeed = string.atof(lArgs[0]) / 100.0
    elif sWhat == "turn":
        vTurn = App.TGPoint3()
        vTurn.SetXYZ(string.atof(lArgs[0]) / 100.0, string.atof(lArgs[1]) / 100.0,
                     string.atof(lArgs[2]) / 100.0)
        vTurn.Scale(pShip.GetImpulseEngineSubsystem().GetMaxAngularVelocity())
        pShip.SetTargetAngularVelocityDirect(vTurn)
    elif sWhat == "target":
        pShip.SetTarget(lArgs[0])
    elif sWhat == "cycle":              # the target keys: next, prev, nearest, clear
        import TacticalInterfaceHandlers
        if lArgs[0] == "next" or lArgs[0] == "prev":
            TacticalInterfaceHandlers.CycleTarget(lArgs[0] == "next")
        elif lArgs[0] == "nearest":
            TacticalInterfaceHandlers.TargetAttacker(pShip, 0)
        elif lArgs[0] == "clear":
            pShip.SetTarget(None)
        elif lArgs[0] == "enemy":
            TacticalInterfaceHandlers.TargetNextEnemy(Silent(), None)
        elif lArgs[0] == "attacker":
            TacticalInterfaceHandlers.TargetTargetsAttacker(Silent(), None)
        else:
            return "unknown"
    elif sWhat == "hand":
        import TacticalInterfaceHandlers
        lKeys = ["left", "right", "up", "down", "stop"]
        if lArgs[0] in lKeys:
            lDown = [0, 0, 0, 0, 0]
            lDown[lKeys.index(lArgs[0])] = 1
            TacticalInterfaceHandlers.TurnShip(pShip, lDown[0], lDown[1], lDown[2], lDown[3], 0, 0)
        else:
            pEvent = App.TGFloatEvent_Create()
            pEvent.SetFloat(string.atof(lArgs[0]) / 100.0)
            TacticalInterfaceHandlers.SetImpulse(Silent(), pEvent)
        Log("hand", lArgs[0], "order left %d" % (pShip.GetAI() is not None))
    elif sWhat == "probe":              # the science menu's Launch Probe button
        import Bridge.ScienceMenuHandlers
        iWere = pShip.GetSensorSubsystem().GetNumProbes()
        Bridge.ScienceMenuHandlers.LaunchProbe(NoMenu(), None)
        Log("probes", pShip.GetName(), iWere, pShip.GetSensorSubsystem().GetNumProbes())
    elif sWhat == "coursemenu":         # the helm's Set Course list on screen, for a picture
        pControls = App.TacticalControlWindow_GetTacticalControlWindow()
        pNames = App.g_kLocalizationManager.Load("data/TGL/Bridge Menus.tgl")
        pHelm = pControls.FindMenu(pNames.GetString("Helm"))
        pCourse = pHelm.GetSubmenuW(pNames.GetString("Set Course"))
        App.g_kLocalizationManager.Unload(pNames)
        import BridgeHandlers
        BridgeHandlers.TalkToHelm()     # as the key for the helm does it
        pCourse.Open()
        Log("course menu open", pCourse.GetNumChildren())
    elif sWhat == "course" or sWhat == "warpbutton":
        pButton = App.SortedRegionMenu_GetWarpButton()
        if sWhat == "course":
            pControls = App.TacticalControlWindow_GetTacticalControlWindow()
            pNames = App.g_kLocalizationManager.Load("data/TGL/Bridge Menus.tgl")
            pHelm = pControls.FindMenu(pNames.GetString("Helm"))
            pCourse = pHelm.GetSubmenuW(pNames.GetString("Set Course"))
            App.g_kLocalizationManager.Unload(pNames)
            # "Systems.Multi3.Multi3" is listed as the system "MRegion3".
            sModule = pShip.GetContainingSet().GetRegionModule()
            sSet = pShip.GetContainingSet().GetName()
            if lArgs:
                sSet = lArgs[0]
                if string.find(sSet, ".") >= 0:
                    sModule = sSet
                    sSet = string.split(sSet, ".")[-1]
            pNames = App.g_kLocalizationManager.Load("data/TGL/Systems.TGL")
            sSystem = string.split(sModule, ".")[1]     # "Albirea", "Poseidon"
            if sSystem[:5] == "Multi":
                sSystem = "MRegion" + sModule[-1]
            if pNames.HasString(sSystem):
                pName = pNames.GetString(sSystem)
            else:
                pName = App.TGString()
                pName.SetString(sSystem)
            pSystem = pCourse.GetSubmenuW(pName)
            App.g_kLocalizationManager.Unload(pNames)
            Log("course menu", sModule, sSystem, pName.GetCString(), pCourse.GetNumChildren(),
                pSystem is not None)
            if pSystem is None or App.IsNull(pSystem):
                return "no such system"
            bWas = pSystem.IsOpenable()
            pSystem.SendActivationEvent()
            Log("course entry", "openable", bWas, pSystem.IsOpenable(), "warp armed", pButton.IsEnabled())
            # An entry that opens a list is followed by a click on the set in it.
            pSet = pSystem.GetSubmenuW(App.SetClass_MakeDisplayName(sSet))
            if pSet is not None and not App.IsNull(pSet):
                pSet.SendActivationEvent()
                Log("course set", sSet, "warp armed", pButton.IsEnabled())
            # A system of one set (Starbase 12) has no list: its own entry set the course,
            # and the course button says to which set.
            elif lArgs:
                sTo = pButton.GetDestination()
                Log("course to", sTo)
                if pSystem.GetNumChildren() > 0 or not sTo or string.split(sTo, ".")[-1] != sSet:
                    return "no such set"
        else:
            if not pButton.IsEnabled():
                return "disabled"
            global g_sWarpFrom, g_iWarpUntil
            g_sWarpFrom = pShip.GetContainingSet().GetName()
            g_iWarpUntil = g_iTicks + 900
            pButton.SendActivationEvent()
        Log("course", pShip.GetName(), pButton.IsEnabled(), pShip.IsDoingInSystemWarp())
    elif sWhat == "warp":               # the helm's Intercept button: NAME, or off
        import MissionLib
        if lArgs[0] == "off":
            MissionLib.SetPlayerAI("Helm", None)
            return "done"
        pOther = Thing(pShip, string.join(lArgs, " "))
        if pOther is None:
            return "no such ship"
        import AI.Player.InterceptTarget
        MissionLib.SetPlayerAI("Helm", AI.Player.InterceptTarget.CreateAI(pShip, pOther))
        return "done"
    elif sWhat == "maneuver":           # a button of tactical's orders, by its number
        pMenu = App.TacticalControlWindow_GetTacticalControlWindow().GetTacticalMenu()
        if pMenu is None or App.IsNull(pMenu):
            return "no tactical menu"
        pEvent = App.TGIntEvent_Create()
        pEvent.SetEventType(App.ET_MANEUVER)
        pEvent.SetInt(string.atoi(lArgs[0]))
        pEvent.SetDestination(pMenu)
        App.g_kEventManager.AddEvent(pEvent)
        return "done"
    elif sWhat == "allstop":            # the helm's All Stop button
        import Bridge.HelmMenuHandlers
        Bridge.HelmMenuHandlers.AllStop(Silent(), None)
        return "done"
    elif sWhat == "orbit":              # the helm's Orbit Planet menu
        import MissionLib
        pPlanet = App.Planet_Cast(Thing(pShip, string.join(lArgs, " ")))
        if pPlanet is None:
            return "no such planet"
        import AI.Player.OrbitPlanet
        MissionLib.SetPlayerAI("Helm", AI.Player.OrbitPlanet.CreateAI(pShip, pPlanet))
        return "done"
    elif sWhat == "aim":
        pTarget = App.ShipClass_Cast(pShip.GetTarget())
        if pTarget is None:
            return "no target"
        pShip.SetTargetSubsystem(Named(pTarget, lArgs[0]))
    elif sWhat == "power":
        pSystem = App.PoweredSubsystem_Cast(Named(pShip, lArgs[0]))
        if pSystem is None:
            return "no such system"
        pSystem.SetPowerPercentageWanted(string.atof(lArgs[1]) / 100.0)
    elif sWhat == "switch":             # NAME 0 or 1; no key does it for every system
        pSystem = App.PoweredSubsystem_Cast(Named(pShip, lArgs[0]))
        if pSystem is None:
            return "no such system"
        if string.atoi(lArgs[1]):
            pSystem.TurnOn()
        else:
            pSystem.TurnOff()
    elif sWhat == "phasers":
        pShip.GetPhaserSystem().SetPowerLevel(string.atoi(lArgs[0]))
    elif sWhat == "ammo":
        pShip.GetTorpedoSystem().SetAmmoType(string.atoi(lArgs[0]), 0)
    elif sWhat == "spread":             # the toggle of the weapons panel
        pShip.GetTorpedoSystem().SetGroupFireMode(string.atoi(lArgs[0]))
    elif sWhat == "cloak":
        pCloak = pShip.GetCloakingSubsystem()
        if pCloak is None or App.IsNull(pCloak):
            return "no cloak"
        if lArgs[0] == "1":
            pCloak.StartCloaking()
        else:
            pCloak.StopCloaking()
    elif sWhat == "tow":                # as the button for the beam does it
        pTractors = pShip.GetTractorBeamSystem()
        if string.atoi(lArgs[0]):
            pTractors.StartFiring(pShip.GetTarget(), pShip.GetTargetOffsetTG())
        else:
            pTractors.StopFiring()
    elif sWhat == "battery":
        pPower = pShip.GetPowerSubsystem()
        return "%.0f %.0f" % (pPower.GetMainBatteryPower(), pPower.GetBackupBatteryPower())
    elif sWhat == "tractorheard":        # start alike: see below
        # Whether a ship tells the other games of its own tractor beam is a flag
        # the original never sets when it makes the ship, only once a message about
        # the beam has been handled. Handle a "stop firing" of our own: the beam is
        # off, nothing is sent, and from here on the flag is set in every game.
        pEvent = App.TGEvent_Create()
        pEvent.SetDestination(pShip.GetTractorBeamSystem())
        pEvent.SetEventType(App.ET_STOP_FIRING)
        App.g_kEventManager.AddEvent(pEvent)
    elif sWhat == "tractor":
        pShip.GetTractorBeamSystem().SetMode(string.atoi(lArgs[0]))
    elif sWhat == "alert":
        pEvent = App.TGIntEvent_Create()
        pEvent.SetDestination(pShip)
        pEvent.SetEventType(App.ET_SET_ALERT_LEVEL)
        pEvent.SetInt((pShip.GREEN_ALERT, pShip.YELLOW_ALERT,
                       pShip.RED_ALERT)[string.atoi(lArgs[0])])
        App.g_kEventManager.AddEvent(pEvent)
    elif sWhat == "repair":
        pEvent = App.TGObjPtrEvent_Create()
        pEvent.SetDestination(pShip.GetRepairSubsystem())
        pEvent.SetObjPtr(Named(pShip, lArgs[0]))
        pEvent.SetEventType(App.ET_REPAIR_INCREASE_PRIORITY)
        App.g_kEventManager.AddEvent(pEvent)
    elif sWhat == "selfdestruct":
        kStream = App.TGBufferStream()
        kStream.OpenBuffer(16)
        kStream.WriteChar(chr(App.SELF_DESTRUCT_REQUEST_MESSAGE))
        Send(kStream)
    else:
        return "unknown"
    return "done"


def Is(pSystem):
    return pSystem is not None and not App.IsNull(pSystem)


# gear: name, then what the player has set, whenever that changes: cloak, phaser
# level, torpedo type, tractor mode, alert, target and power of each system
def Gear(pOther):
    lGear = []
    pCloak = pOther.GetCloakingSubsystem()
    if Is(pCloak):
        lGear.append("cloak=%d%d%d%d" % (pCloak.IsTryingToCloak(), pCloak.IsCloaking(),
                                         pCloak.IsCloaked(), pCloak.IsDecloaking()))
    pPhasers = pOther.GetPhaserSystem()
    if Is(pPhasers):
        lGear.append("phasers=%d/%d" % (pPhasers.GetPowerLevel(), pPhasers.IsFiring()))
    pTorpedoes = pOther.GetTorpedoSystem()
    if Is(pTorpedoes):
        lGear.append("ammo=%d" % pTorpedoes.GetCurrentAmmoTypeNumber())
    pTractors = pOther.GetTractorBeamSystem()
    if Is(pTractors):
        lGear.append("tractor=%d/%d" % (pTractors.GetMode(), pTractors.IsFiring()))
    lGear.append("alert=%d" % pOther.GetAlertLevel())
    pTarget = pOther.GetTarget()
    if Is(pTarget):
        lGear.append("target=%s" % pTarget.GetName())
    lPower = []
    for pSystem in pOther.GetSubsystems():
        pPowered = App.PoweredSubsystem_Cast(pSystem)
        if Is(pPowered):
            iPower = int(pPowered.GetPowerPercentageWanted() * 100.0 + 0.5)
            if not pPowered.IsOn():
                iPower = -iPower
            lPower.append(str(iPower))
        else:
            lPower.append("-")
    lGear.append("power=" + string.join(lPower, ","))
    sGear = string.join(lGear, " ")
    if not g_dGear.has_key(pOther.GetObjID()) or g_dGear[pOther.GetObjID()] != sGear:
        sBefore = g_dGear.get(pOther.GetObjID(), "")
        if Is(pTractors) and sBefore and \
           (string.find(sBefore, "/1 alert") < 0) != (string.find(sGear, "/1 alert") < 0):
            Power(pOther)               # the batteries as a beam starts or ends
        g_dGear[pOther.GetObjID()] = sGear
        Log("gear", pOther.GetName(), sGear)


# tubes: name, then the torpedoes left of each type and the loaded count of each tube,
# whenever that changes (the projectile inventory's depletion column)
def Tubes(pOther):
    pTorpedoes = pOther.GetTorpedoSystem()
    if not Is(pTorpedoes):
        return
    lLeft = []
    for iType in range(pTorpedoes.GetNumAmmoTypes()):
        lLeft.append(str(pTorpedoes.GetNumAvailableTorpsToType(iType)))
    lReady = []
    for iTube in range(pTorpedoes.GetNumChildSubsystems()):
        pTube = App.TorpedoTube_Cast(pTorpedoes.GetChildSubsystem(iTube))
        if Is(pTube):
            lReady.append(str(pTube.GetNumReady()))
    sTubes = "ammo=%d left=%s ready=%s" % (pTorpedoes.GetCurrentAmmoTypeNumber(),
                                           string.join(lLeft, ","), string.join(lReady, ","))
    if g_dTubes.get(pOther.GetObjID(), "") != sTubes:
        g_dTubes[pOther.GetObjID()] = sTubes
        Log("tubes", pOther.GetName(), sTubes)


# scores: player number, kills, deaths and score of everybody, when they change; in a
# team game also everybody's team, and kills and score of the teams
def Scores():
    global g_sScores
    import sys
    pMenus = MissionMenus()
    if pMenus is None:
        return
    sMission = pMenus.__name__[:-5]
    if not sys.modules.has_key(sMission):
        return
    pMission = sys.modules[sMission]
    lAll = []
    for sName in ("g_kKillsDictionary", "g_kDeathsDictionary", "g_kScoresDictionary",
                  "g_kTeamDictionary", "g_kTeamKillsDictionary",
                  "g_kTeamScoreDictionary"):
        if hasattr(pMission, sName):
            lItems = getattr(pMission, sName).items()
            lItems.sort()
            lAll.append(string.join(map(lambda k: "%d:%d" % (k[0], k[1]), lItems), ","))
    sScores = string.join(lAll, " ")
    if sScores != g_sScores:
        g_sScores = sScores
        # A long one is cut by Log(): then each table is said first, in parts that fit,
        # as "table", which table, and a part of it that ends where the next begins.
        if len(sScores) > 180:
            for i in range(len(lAll)):
                sPart = ""
                for sOne in string.split(lAll[i], ","):
                    if len(sPart) + len(sOne) > 180:
                        Log("table", i, sPart)
                        sPart = ""
                    sPart = sPart + sOne + ","
                Log("table", i, sPart)
        Log("scores", sScores)


# players: number and name of everybody in the game, when that changes
def Players():
    global g_sPlayers
    pNetwork = App.g_kUtopiaModule.GetNetwork()
    if pNetwork is None or App.IsNull(pNetwork):
        return
    lAll = []
    pList = pNetwork.GetPlayerList()
    for i in range(pList.GetNumPlayers()):
        pPlayer = pList.GetPlayerAtIndex(i)
        if not pPlayer.IsDisconnected():
            lAll.append("%d:%s" % (pPlayer.GetNetID(), pPlayer.GetName().GetCString()))
    lAll.sort()
    sPlayers = string.join(lAll, ",")
    if sPlayers != g_sPlayers:
        g_sPlayers = sPlayers
        Log("players", sPlayers)


def Percent(pSystem):
    if pSystem is None or App.IsNull(pSystem):
        return "-"
    fPercent = 100.0 * pSystem.GetConditionPercentage()
    if fPercent > 99.995:
        return "*"
    return "%.2f" % fPercent


# part: ship group index name id-counted-from-the-ship's most-condition
# With the order "census": what this game built of each ship, once.
def Census(pShip):
    global LINES
    LINES = 2000                        # one ship is some fifty lines at once
    iGroup = 0
    for pSystem in pShip.GetSubsystems():
        lParts = [pSystem]
        for i in range(pSystem.GetNumChildSubsystems()):
            lParts.append(pSystem.GetChildSubsystem(i))
        for i in range(len(lParts)):
            pPart = lParts[i]
            if pPart is not None and not App.IsNull(pPart):
                Log("part", pShip.GetName(), iGroup, i, pPart.GetName(),
                    pPart.GetObjID() - pShip.GetObjID(), "%.2f" % pPart.GetMaxCondition())
        iGroup = iGroup + 1


# ship: name id player x y z vx vy vz hull six-facings dead
# parts: id last health,... health of each system and its parts, in the order of
#        the game's own messages, * for 100%; over several lines, the last has 1
def Report():
    pShip = None
    pGame = App.Game_GetCurrentGame()
    if pGame is not None and not App.IsNull(pGame):
        pShip = pGame.GetPlayer()
    else:
        return
    Scores()
    Players()
    Places(pShip)
    if Order("bodies", "0") == "1":
        Bodies()
    for pOther in Ships(pShip):
        Gear(pOther)
        Tubes(pOther)
        if Order("trace", "") == "1":
            Power(pOther)
        if Order("banks", "0") == "1":
            Banks(pOther)
        if not g_dMeasured.has_key(pOther.GetObjID()):
            g_dMeasured[pOther.GetObjID()] = 1
            Log("size", pOther.GetName(), pOther.GetObjID(),
                "%.4f" % pOther.GetRadius(), "%.3f" % pOther.GetMass())
            if Order("census", "0") == "1":
                Census(pOther)
        # The radius is the model's bounding sphere, which damage may change
        sRadius = "%.4f" % pOther.GetRadius()
        if g_dRadius.get(pOther.GetObjID()) != sRadius:
            g_dRadius[pOther.GetObjID()] = sRadius
            Log("radius", pOther.GetName(), pOther.GetObjID(), sRadius, pOther.GetHull().GetCondition())
        if pOther.IsDoingInSystemWarp():
            Log("warping", pOther.GetName())
        vAt = pOther.GetWorldLocation()
        vGo = pOther.GetVelocityTG()
        vFace = pOther.GetWorldForwardTG()
        pShields = pOther.GetShields()
        lFacings = []
        if pShields is not None and not App.IsNull(pShields):
            for i in range(6):
                fMost = pShields.GetMaxShields(i)
                if fMost > 0.0:
                    lFacings.append("%.2f" % (100.0 * pShields.GetCurShields(i) / fMost))
                else:
                    lFacings.append("0")
        Log("ship", pOther.GetName(), pOther.GetObjID(), pOther.GetNetPlayerID(),
            "%.3f" % vAt.x, "%.3f" % vAt.y, "%.3f" % vAt.z,
            "%.3f" % vGo.x, "%.3f" % vGo.y, "%.3f" % vGo.z,
            Percent(pOther.GetHull()), string.join(lFacings, ","),
            pOther.IsDead() or pOther.IsDying(),
            "%.3f %.3f %.3f" % (vFace.x, vFace.y, vFace.z))
        sParts = ""
        for pSystem in pOther.GetSubsystems():
            lParts = [Percent(pSystem)]
            for i in range(pSystem.GetNumChildSubsystems()):
                lParts.append(Percent(pSystem.GetChildSubsystem(i)))
            sGroup = string.join(lParts, ",")
            if len(sParts) + len(sGroup) > 170:
                Log("parts", pOther.GetObjID(), 0, sParts)
                sParts = ""
            sParts = sParts + sGroup + "|"
        Log("parts", pOther.GetObjID(), 1, sParts)
