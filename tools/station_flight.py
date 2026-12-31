#!/usr/bin/env python3
"""Puts still stations on map 3 for the scenes outpostshot, base12shot, baseblast(far, down) and stationgap.

    python tools/station_flight.py
    python tools/farm/farm.py submit ... --new-pilot TAG 1:stationgap:ours:client
    git checkout data/vanilla-1.1/maps/system-3.json tools/stock_pilot/Local.py

No map of the stock game has these stations, so both sides get them for one flight: our
server from the map file, the original's host from an order added to the test pilot. The
farm copies both when a job is handed in. Not to be committed: the changed pilot's runs
do not count for the reference tables.
"""
import json
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
AHEAD, UP = (0, 1, 0), (0, 0, 1)
# The starbase of stationgap lies so that its openings run along the map's Y axis.
LYING = ((0, 0, 1), (0, -1, 0))
# script, species, name, place, share of the hull, forward, up
STATIONS = [
    ("CardOutpost", 26, "Outpost", (0, 600, 0), 1.0, AHEAD, UP),
    ("CardOutpost", 26, "Weakpost", (0, -900, 0), 0.02, AHEAD, UP),
    ("FedStarbase", 30, "Base", (1500, 0, 0), 1.0, AHEAD, UP),
    ("FedStarbase", 30, "Weakbase", (-1500, 0, 0), 0.001, AHEAD, UP),
    # for baseblast: beyond the blast's reach, and one for an attacker with a facing down
    ("FedStarbase", 30, "Farbase", (-1500, 1800, 0), 0.001, AHEAD, UP),
    ("FedStarbase", 30, "Downbase", (-1500, -1800, 0), 0.001, AHEAD, UP),
    ("CardStarbase", 27, "Ring", (3000, 600, 0), 1.0) + LYING,
    # behind the ring: one seen through an opening, one behind solid hull
    ("CardOutpost", 26, "Behind", (3002.05, 660, -11.7), 1.0, AHEAD, UP),
    ("CardOutpost", 26, "Hidden", (3002.05, 660, 0), 1.0, AHEAD, UP),
]
# For the gun scenes: these fire back. Our map says "when shot at"; the original's host gives
# one the starbase's own attack AI the moment it is first hit.
GUNS = [("CardOutpost", 26, "Gunpost", (6000, 600, 0)), ("CardStation", 28, "Gunstation", (6000, 3000, 0)),
        ("CardStarbase", 27, "Gunbase", (6000, 5400, 0))]
STATIONS += [(script, species, name, at, 1.0, AHEAD, UP) for script, species, name, at in GUNS]

# --no-cannons: the gun starbase fights with its phasers alone, and every bank is written down.
# Ours needs the same from the data the flown server reads: see the scene note in station-fire.md.
PILOT = '''NO_CANNONS = %d
NO_PHASERS = %d
g_bStations = 0
g_lQuiet = []


def Held(pShip):
    f = pShip.GetHull().GetCondition()
    for i in range(6):
        f = f + pShip.GetShields().GetCurShields(i)
    return f


def Arm():
    import AI.Compound.StarbaseAttack
    for i in range(len(g_lQuiet) - 1, -1, -1):
        sName, pShip, fWhole = g_lQuiet[i]
        if Held(pShip) < fWhole - 1.0:
            pShip.SetAI(AI.Compound.StarbaseAttack.CreateAI(pShip, "Alpha", "Beta"))
            Log("armed", sName, "%%.3f" %% App.g_kUtopiaModule.GetGameTime())
            del g_lQuiet[i]


def Stations():
    global g_bStations
    if g_bStations or g_sState != "hosting":
        return
    import Multiplayer.MissionShared
    pSet = Multiplayer.MissionShared.g_pStartingSet
    if pSet is None or App.IsNull(pSet):
        return
    g_bStations = 1
    import loadspacehelper
    for sScript, sName, lAt, fHull, lAhead, lUp in (%s):
        pNew = loadspacehelper.CreateShip(sScript, pSet, sName, "")
        pNew.SetTranslateXYZ(lAt[0], lAt[1], lAt[2])
        vAhead = App.TGPoint3()
        vAhead.SetXYZ(lAhead[0], lAhead[1], lAhead[2])
        vUp = App.TGPoint3()
        vUp.SetXYZ(lUp[0], lUp[1], lUp[2])
        pNew.AlignToVectors(vAhead, vUp)
        pNew.UpdateNodeOnly()
        if fHull < 1.0:
            pNew.GetHull().SetCondition(fHull * pNew.GetHull().GetMaxCondition())
        Log("station", sName, pNew.GetObjID(), pNew.GetHull().GetCondition())
        if sName[:3] == "Gun":
            g_lQuiet.append((sName, pNew, Held(pNew)))
        if NO_CANNONS and sName == "Gunbase":
            pGuns = pNew.GetPulseWeaponSystem()
            for i in range(pGuns.GetNumChildSubsystems()):
                pGuns.GetChildSubsystem(i).SetCondition(0.0)
            Log("station", sName, "cannons destroyed", pGuns.GetNumChildSubsystems())
        if NO_PHASERS and sName == "Gunbase":
            pBanks = pNew.GetPhaserSystem()
            for i in range(pBanks.GetNumChildSubsystems()):
                pBanks.GetChildSubsystem(i).SetCondition(0.0)
            Log("station", sName, "phasers destroyed", pBanks.GetNumChildSubsystems())


def Tick(pObject, pEvent):
'''


def replace(path, pairs):
    with open(path, "rb") as f:
        text = f.read()
    end = b"\r\n" if b"\r\n" in text else b"\n"
    for old, new in pairs:
        old, new = (s.encode().replace(b"\n", end) for s in (old, new))
        if text.count(old) != 1:
            raise SystemExit(f"{path}: not once: {old!r}")
        text = text.replace(old, new)
    with open(path, "wb") as f:
        f.write(text)


# An order to the flying player: point the own ship that way, to cross in front of a gun.
HEADING = '''    elif sWhat == "heading":
        vAhead = App.TGPoint3()
        vAhead.SetXYZ(string.atof(lArgs[0]), string.atof(lArgs[1]), string.atof(lArgs[2]))
        vUp = App.TGPoint3()
        vUp.SetXYZ(0.0, 0.0, 1.0)
        pShip.AlignToVectors(vAhead, vUp)
        pShip.UpdateNodeOnly()
    elif sWhat == "fly":
'''


def main():
    path = os.path.join(ROOT, "data", "vanilla-1.1", "maps", "system-3.json")
    with open(path, encoding="utf-8") as f:
        world = json.load(f)
    world["ships"] = [dict({"name": name, "species": species, "position": list(at),
                            "forward": list(ahead), "up": list(up), "fires": "never"},
                           **({"hull": hull} if hull < 1 else {}),
                           **({"fires": "when shot at"} if name.startswith("Gun") else {}))
                      for _, species, name, at, hull, ahead, up in STATIONS]
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(world, f, indent=1)
    rows = ", ".join('("%s", "%s", %r, %r, %r, %r)' % (s, n, at, h, a, u)
                     for s, _, n, at, h, a, u in STATIONS)
    replace(os.path.join(ROOT, "tools", "stock_pilot", "Local.py"), [
        ('def Order(sName, sDefault):\n',
         'def Order(sName, sDefault):\n    if sName in ("often", "shots", "banks"):\n        return "1"\n'),
        ('        Pilot()\n        if Order("bare"',
         '        Pilot()\n        if g_iTicks % 10 == 5:\n            Stations()\n        if g_lQuiet:\n            Arm()\n'
         '        if Order("bare"'),
        ('def Tick(pObject, pEvent):\n', PILOT % ("--no-cannons" in sys.argv, "--no-phasers" in sys.argv, rows)),
        ('    elif sWhat == "fly":\n', HEADING)])


if __name__ == "__main__":
    main()
