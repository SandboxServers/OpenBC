#!/usr/bin/env python3
"""tools/script_values.py and the scraper on a made-up ship: values a script computes or
sets twice, and a system it creates and never registers."""
import json
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import scrape_bc  # noqa: E402
import script_values  # noqa: E402

SCRIPT = '''import App
import GlobalPropertyTemplates
Spare = App.RepairSubsystemProperty_Create("Spare Repair")
Spare.SetMaxCondition(100.000000)
Spare.SetMaxRepairPoints(15.000000)
Spare.SetNumRepairTeams(3)
App.g_kModelPropertyManager.RegisterLocalTemplate(Spare)
Hull = App.HullProperty_Create("Hull")
Hull.SetMaxCondition(1000.000000)
Repair = App.RepairSubsystemProperty_Create("Repair")
Repair.SetMaxCondition(200.000000)
Repair.SetMaxRepairPoints(2.000000)
Repair.SetNumRepairTeams(1)
Engines = App.ImpulseEngineProperty_Create("Impulse Engines")
Engines.SetMaxCondition(300.000000)
Engines.SetNormalPowerPerSecond(5 * 2.000000)
Sensors = App.SensorProperty_Create("Sensors")
Sensors.SetMaxCondition(400.000000)
Sensors.SetNormalPowerPerSecond(1.000000)
Sensors.SetNormalPowerPerSecond(20.000000)
Star = App.EngineProperty_Create("Star Impulse")
Star.SetMaxCondition(150.000000)

def LoadPropertySet(pObj):
    for name in ("Hull", "Repair", "Impulse Engines", "Sensors"):
        pass
    prop = App.g_kModelPropertyManager.FindByName("Hull", App.TGModelPropertyManager.LOCAL_TEMPLATES)
    prop = App.g_kModelPropertyManager.FindByName("Repair", App.TGModelPropertyManager.LOCAL_TEMPLATES)
    prop = App.g_kModelPropertyManager.FindByName("Impulse Engines", App.TGModelPropertyManager.LOCAL_TEMPLATES)
    prop = App.g_kModelPropertyManager.FindByName("Sensors", App.TGModelPropertyManager.LOCAL_TEMPLATES)
    prop = App.g_kModelPropertyManager.FindByName("Star Impulse", App.TGModelPropertyManager.LOCAL_TEMPLATES)
'''


def system(var, name, kind, *lines):
    return "".join([f'{var} = App.{kind}_Create("{name}")\n'] + [f"{var}.{x}\n" for x in lines])


ARMED = (
    system("Beams", "Beams", "WeaponSystemProperty", "SetWeaponSystemType(Beams.WST_PHASER)",
           "SetSingleFire(0)")
    + system("Cannons", "Cannons", "WeaponSystemProperty",
             "SetWeaponSystemType(Cannons.WST_PULSE)", "SetSingleFire(0)", "SetAimedWeapon(1)")
    + system("Tubes", "Tubes", "TorpedoSystemProperty", "SetMaxTorpedoes(0, 8)",
             "SetWeaponSystemType(Tubes.WST_TORPEDO)", "SetAimedWeapon(0)",
             'SetTorpedoScript(0, "Tactical.Projectiles.Right")')
    + system("OldBeams", "Old Beams", "WeaponSystemProperty",
             "SetWeaponSystemType(OldBeams.WST_PHASER)", "SetSingleFire(1)")
    + system("OldCannons", "Old Cannons", "WeaponSystemProperty",
             "SetWeaponSystemType(OldCannons.WST_PULSE)", "SetSingleFire(1)", "SetAimedWeapon(0)")
    + system("OldTubes", "Old Tubes", "TorpedoSystemProperty", "SetMaxTorpedoes(0, 99)",
             "SetWeaponSystemType(OldTubes.WST_TORPEDO)", "SetAimedWeapon(1)",
             "SetMaxTorpedoes(1, 9)", 'SetTorpedoScript(0, "Tactical.Projectiles.Wrong")')
    + "\ndef LoadPropertySet(pObj):\n"
    + "".join(f'    App.g_kModelPropertyManager.FindByName("{n}", 0)\n'
              for n in ("Beams", "Cannons", "Tubes")))


def part(name, kind, condition, **more):
    return dict(name=name, type=kind, max_condition=condition, is_critical=False,
                is_targetable=False, repair_complexity=0.0, disabled_pct=0.0, radius=0.0, **more)


def write(folder, name, content):
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
        f.write(content if isinstance(content, str) else json.dumps(content))


def data(root, engines_draw, spare, star=True, star_condition=150, name="Star Impulse"):
    ship = os.path.join(root, "ships", "toy")
    write(root, "manifest.json", {"ships": ["toy"]})
    write(ship, "ship.json", {"hull_hp": 1000, "shield_hp": [0] * 6, "shield_recharge": [0] * 6,
                              "max_repair_points": 2.0, "num_repair_teams": 1})
    write(ship, "power.json", {})
    parts = [part("Hull", "hull", 1000), part("Repair", "repair", 200, max_repair_points=2.0,
                                              num_repair_teams=1),
             part("Impulse Engines", "impulse_engine", 300), part("Sensors", "sensor", 400)]
    if spare:
        parts.insert(0, part("Spare Repair", "repair", 100))
    write(ship, "subsystems.json", parts)
    write(ship, "serialization.json",
          [{"name": "Impulse Engines", "normal_power": engines_draw,
            "children": [{"name": name,
                          "max_condition": star_condition}] if star else []},
           {"name": "Sensors", "normal_power": 20}])


PARENT = '''import App
Phasers = App.WeaponSystemProperty_Create("Phasers")
Phasers.SetWeaponSystemType(Phasers.WST_PHASER)
Bank = App.PhaserProperty_Create("Bank")
BankForward = App.TGPoint3()
BankForward.SetXYZ(0.000000, 1.000000, 0.000000)
BankUp = App.TGPoint3()
BankUp.SetXYZ(0.000000, 0.000000, 1.000000)
Hull = App.HullProperty_Create("Hull")
Hull.SetMaxCondition(1000.000000)

def LoadPropertySet(pObj):
	prop = App.g_kModelPropertyManager.FindByName("Hull", App.TGModelPropertyManager.LOCAL_TEMPLATES)
	prop = App.g_kModelPropertyManager.FindByName("Phasers", App.TGModelPropertyManager.LOCAL_TEMPLATES)
	prop = App.g_kModelPropertyManager.FindByName("Bank", App.TGModelPropertyManager.LOCAL_TEMPLATES)
'''

CHILD = '''import App
ParentPropertyScript = "ships.Hardpoints.parent"
Bank = App.PhaserProperty_Create("Bank")
BankForward = App.TGPoint3()
BankForward.SetXYZ(0.000000, -1.000000, 0.000000)
Sensors = App.SensorProperty_Create("Sensors")
Sensors.SetMaxCondition(400.000000)

def LoadPropertySet(pObj):
	if 1:
		ParentModule.LoadPropertySet(pObj)
	prop = App.g_kModelPropertyManager.FindByName("Bank", App.TGModelPropertyManager.LOCAL_TEMPLATES)
	prop = App.g_kModelPropertyManager.FindByName("Sensors", App.TGModelPropertyManager.LOCAL_TEMPLATES)
'''


def built_on_another():
    """A ship built on another: its own directions count, the parent's do not stay with
    a property it replaces, and what it adds is in the list the ship is sent by."""
    with tempfile.TemporaryDirectory() as folder:
        write(folder, "parent.py", PARENT)
        write(folder, "child.py", CHILD)
        ship = scrape_bc.scrape_hardpoint(os.path.join(folder, "child.py"))
    bank = next(s for s in ship["subsystems"] if s["name"] == "Bank")
    listed = [n for e in ship["serialization_list"]
              for n in [e["name"]] + [c["name"] for c in e.get("children", [])]]
    results = [bank.get("forward") == [0.0, -1.0, 0.0] and "up" not in bank,
               sorted(listed) == ["Bank", "Hull", "Phasers", "Sensors"]]
    if not all(results):
        print("built on another:", bank.get("forward"), bank.get("up"), listed)
    return results


def main():
    results = []
    with tempfile.TemporaryDirectory() as root:
        scripts = os.path.join(root, "scripts")
        write(os.path.join(scripts, "ships", "Hardpoints"), "toy.py", SCRIPT)
        for case, draw, spare, wanted in (
                ("right data", 10, False, []),
                ("a draw typed wrong", 50, False, ["Impulse Engines normal_power (serialization)"]),
                ("a system never registered", 10, True, ["Spare Repair"]),
                ("a system we lack", 10, False, ["Star Impulse"]),
                ("an engine typed wrong", 10, False,
                 ["Star Impulse max_condition (serialization)"]),
                ("a name written out", 10, False,
                 ["Star Impulse", "Starboard Impulse (serialization)"])):
            folder = os.path.join(root, case.replace(" ", "_"))
            data(folder, draw, spare, star=case != "a system we lack",
                 star_condition=151 if case == "an engine typed wrong" else 150,
                 name="Starboard Impulse" if case == "a name written out" else "Star Impulse")
            checked, bad, _ = script_values.compare(scripts, folder)
            found = [row[1] for row in bad]
            results.append(checked > 0 and found == wanted)
            if not results[-1]:
                print(case, "wanted", wanted, "found", bad)
        scraped = scrape_bc.scrape_hardpoint(
            os.path.join(scripts, "ships", "Hardpoints", "toy.py"))
        names = [s["name"] for s in scraped["subsystems"]]
        results.append(names == ["Hull", "Repair", "Impulse Engines", "Sensors", "Star Impulse"]
                       and scraped["max_repair_points"] == 2.0)
        if not results[-1]:
            print("scraped", names, scraped["max_repair_points"])
        # Weapon systems and a torpedo store the ship never takes must not count,
        # though the script defines them after its own.
        write(os.path.join(scripts, "ships", "Hardpoints"), "armed.py", ARMED)
        scraped = scrape_bc.scrape_hardpoint(
            os.path.join(scripts, "ships", "Hardpoints", "armed.py"))
        wanted = (False, False, True, False, [8], ["Right"])
        found = tuple(scraped[k] for k in ("phasers_single", "pulses_single", "pulses_aimed", "torpedoes_aimed",
                                           "torpedo_store", "torpedo_scripts"))
        results.append(found == wanted)
        if not results[-1]:
            print("an unused definition counted", found)
    results += built_on_another()
    # A mod's ship with the stock ship's checksum would have its own players put out.
    results.append(scrape_bc.stock_checksum(1, False) == {}
                   and scrape_bc.stock_checksum(1, True)
                   == {"data_checksum": scrape_bc.DATA_CHECKSUMS[1]})
    if not results[-1]:
        print("checksums of ships not said to be stock")
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
