#!/usr/bin/env python3
"""Hold our ship data against what the game's hardpoint scripts really set.

    python tools/script_values.py SCRIPTS_DIR [DATA_DIR]

Each script is run against a stand-in App that records every Set call, so values a
script computes, sets twice or gives a system it never registers come out as the game
has them, which reading the text for numbers does not. It runs the scripts it is given:
point it at your own game's. Exit 1 if anything differs.
"""
import collections
import json
import math
import os
import sys
import types

class Const:
    def __init__(self, name):
        self.name = name

    def __repr__(self):
        return self.name


REGISTERED = []


class Manager:
    """The game keeps templates by name; only those a ship looks up are its own."""

    def __getattr__(self, attr):
        def call(*args):
            if attr == "FindByName":
                REGISTERED.append(args[0])
                return Thing("found", args[0])
        return call


class Thing:
    """A property, a point or anything else: it remembers what was set on it."""

    def __init__(self, kind, name=""):
        self.__dict__.update(kind=kind, name=name, calls={}, xyz=None)

    def __call__(self, *args):
        return Thing(self.kind)

    def __getattr__(self, attr):
        if attr.startswith("__"):
            raise AttributeError(attr)
        if attr.isupper() or (attr[:1].isupper() and "_" in attr and attr.split("_")[0].isupper()):
            return Const(attr)

        def call(*args):
            if attr == "SetXYZ":
                self.__dict__["xyz"] = [float(a) for a in args]
            elif attr.startswith("Set"):
                key = attr
                if args and isinstance(args[0], Const):     # per facing
                    key, args = attr + ":" + args[0].name, args[1:]
                elif attr in ("SetTorpedoScript", "SetMaxTorpedoes", "SetAmmoType"):
                    key, args = "%s:%d" % (attr, args[0]), args[1:]
                self.calls[key] = args
            return None
        return call


class App(types.ModuleType):
    def __init__(self):
        super().__init__("App")
        self.made = []
        self.g_kModelPropertyManager = Manager()

    def __getattr__(self, attr):
        if attr.startswith("__"):
            raise AttributeError(attr)
        if attr == "TGPoint3" or attr == "NiColorA" or attr == "TGColorA":
            return lambda *a: Thing(attr)
        if attr.endswith("_Create"):
            def create(*args):
                thing = Thing(attr[:-7], args[0] if args else "")
                self.made.append(thing)
                return thing
            return create
        return Thing(attr)


def run(scripts, name):
    saved = {m: sys.modules.get(m) for m in ("App", "GlobalPropertyTemplates")}
    app = App()
    sys.modules["App"] = app
    sys.modules["GlobalPropertyTemplates"] = types.ModuleType("GlobalPropertyTemplates")
    path = os.path.join(scripts, "ships", "Hardpoints", name + ".py")
    scope = {"__name__": name}
    with open(path, encoding="utf-8", errors="replace") as f:
        exec(compile(f.read(), path, "exec"), scope)
    del REGISTERED[:]
    scope["LoadPropertySet"](Thing("set"))
    for module, was in saved.items():
        if was is None:
            sys.modules.pop(module, None)
        else:
            sys.modules[module] = was
    return [t for t in app.made if t.name in REGISTERED]


def value(x):
    if isinstance(x, Thing):
        return x.xyz
    if isinstance(x, (int, float)):
        return float(x)
    return x


def same(a, b):
    if isinstance(a, list):
        return isinstance(b, list) and len(a) == len(b) and all(map(same, a, b))
    return math.isclose(float(a), float(b), rel_tol=1e-6, abs_tol=1e-9)


# field in subsystems.json: the setter, and what of its arguments
FIELDS = {
    "max_condition": "SetMaxCondition", "is_critical": "SetCritical",
    "is_targetable": "SetTargetable", "repair_complexity": "SetRepairComplexity",
    "disabled_pct": "SetDisabledPercentage", "radius": "SetRadius",
    "normal_power": "SetNormalPowerPerSecond", "position": "SetPosition",
    "max_damage": "SetMaxDamage", "max_charge": "SetMaxCharge",
    "min_firing_charge": "SetMinFiringCharge", "recharge_rate": "SetRechargeRate",
    "discharge_rate": "SetNormalDischargeRate",
    "max_damage_distance": "SetMaxDamageDistance", "weapon_id": "SetWeaponID",
    "damage_radius_factor": "SetDamageRadiusFactor", "length": "SetLength",
    "width": "SetWidth", "forward": "SetOrientation:0", "up": "SetOrientation:1",
    "arc_width": "SetArcWidthAngles", "arc_height": "SetArcHeightAngles",
    "reload_delay": "SetReloadDelay", "max_ready": "SetMaxReady",
    "immediate_delay": "SetImmediateDelay", "direction": "SetDirection",
    "cloak_strength": "SetCloakStrength", "max_repair_points": "SetMaxRepairPoints",
    "num_repair_teams": "SetNumRepairTeams",
}
POWER = {"power_output": "SetPowerOutput", "main_battery_limit": "SetMainBatteryLimit",
         "backup_battery_limit": "SetBackupBatteryLimit",
         "main_conduit_capacity": "SetMainConduitCapacity",
         "backup_conduit_capacity": "SetBackupConduitCapacity"}
SHIP = {"max_speed": "SetMaxSpeed", "max_accel": "SetMaxAccel",
        "max_angular_accel": "SetMaxAngularAccel",
        "max_angular_velocity": "SetMaxAngularVelocity", "mass": "SetMass",
        "rotational_inertia": "SetRotationalInertia", "sensor_range": "SetBaseSensorRange",
        "max_repair_points": "SetMaxRepairPoints", "num_repair_teams": "SetNumRepairTeams"}
FACINGS = ["FRONT", "REAR", "TOP", "BOTTOM", "LEFT", "RIGHT"]

# Registered properties that are the ship's own or mere places, not systems with health.
NOT_SYSTEMS = {"ShipProperty", "PositionOrientationProperty", "ObjectEmitterProperty"}


def names(entries, out):
    """Every system name in a list of ours, children included."""
    for entry in entries:
        out.add(entry["name"])
        names(entry.get("children", []), out)
    return out


def missing(made, subs, ser):
    """Systems the script registers that neither of our two lists has. Our engine
    lists write out "Starboard" where the scripts say "Star"."""
    ours = names(subs, set()) | names(ser, set())
    ours |= {n.replace("Starboard ", "Star ", 1) for n in ours}
    return [t.name for t in made if t.kind not in NOT_SYSTEMS and t.name not in ours]


def compare(scripts, data):
    """(number of values compared, [(ship, what, the script, ours)], setters not read)"""
    used, set_by_scripts = set(), collections.Counter()
    checked, bad = [], []
    ships = json.load(open(os.path.join(data, "manifest.json")))["ships"]


    def check(ship, what, ours, theirs):
        checked.append(what)
        if theirs is None:
            if ours not in (0, 0.0, False, [0.0, 0.0, 0.0], [0.0, 0.0], None):
                bad.append((ship, what, "script sets nothing", ours))
        elif not same(ours, theirs):
            bad.append((ship, what, theirs, ours))


    for ship in ships:
        made = run(scripts, ship)
        head = json.load(open(os.path.join(data, "ships", ship, "ship.json")))
        power = json.load(open(os.path.join(data, "ships", ship, "power.json")))
        subs = json.load(open(os.path.join(data, "ships", ship, "subsystems.json")))
        by_name = {t.name: t for t in made}
        anywhere = {}
        for t in made:
            for key, args in t.calls.items():
                set_by_scripts[key.split(":")[0]] += 1
                anywhere.setdefault(key, args)

        def one(t, setter):
            if t is None:
                return None
            if setter.startswith("SetOrientation:"):
                args = t.calls.get("SetOrientation")
                return value(args[int(setter[-1])]) if args else None
            args = t.calls.get(setter)
            if args is None:
                return None
            used.add(setter.split(":")[0])
            if len(args) == 1:
                return value(args[0])
            return [value(a) for a in args]

        used.add("SetOrientation")
        for field, setter in SHIP.items():
            holder = next((t for t in made if setter in t.calls), None)
            check(ship, field, head.get(field, 0), one(holder, setter))
        for field, setter in POWER.items():
            holder = next((t for t in made if setter in t.calls), None)
            check(ship, field, power.get(field, 0), one(holder, setter))
        shield = next((t for t in made if t.kind == "ShieldProperty"), None)
        for i, facing in enumerate(FACINGS):
            for field, setter in (("shield_hp", "SetMaxShields"),
                                  ("shield_recharge", "SetShieldChargePerSecond")):
                check(ship, "%s %s" % (field, facing), head[field][i],
                      one(shield, "%s:%s_SHIELDS" % (setter, facing)))
        hull = by_name.get("Hull")
        check(ship, "hull_hp", head["hull_hp"], one(hull, "SetMaxCondition"))

        def walk(entries):
            for s in entries:
                t = by_name.get(s["name"])
                if t is None:
                    bad.append((ship, s["name"], "not registered by its script", "listed"))
                    continue
                for field, setter in FIELDS.items():
                    theirs = one(t, setter)
                    if field == "normal_power" and field not in s:
                        continue            # held against serialization.json below
                    if field == "damage_radius_factor" and field not in s:
                        continue            # not a phaser: its projectile's counts, or none
                    if field == "damage_radius_factor" and theirs is None and field in s:
                        theirs = 0.25       # the class's own start
                    if field in s or theirs not in (None, 0.0):
                        if field not in s:
                            bad.append((ship, s["name"] + " " + field, theirs, "not in our data"))
                        else:
                            check(ship, s["name"] + " " + field, s[field], theirs)
                walk(s.get("children", []))
        walk(subs)
        ser = json.load(open(os.path.join(data, "ships", ship, "serialization.json")))
        for name in missing(made, subs, ser):
            bad.append((ship, name, "registered by its script", "not in our data"))
        # The list the health goes out in repeats the groups' and engines' own values.
        # (Its damage_point is surveyed from the hull, not set by a script.)
        def listed(entries):
            for s in entries:
                t = by_name.get(s["name"]) or by_name.get(s["name"].replace("Starboard ", "Star ", 1))
                if t is None:
                    bad.append((ship, s["name"] + " (serialization)",
                                "not registered by its script", "listed"))
                    continue
                for field, setter in FIELDS.items():
                    if field in s and field != "normal_power":
                        check(ship, s["name"] + " " + field + " (serialization)",
                              s[field], one(t, setter))
                listed(s.get("children", []))
        listed(ser)
        # The power a system draws is kept with the list the health goes out in.
        for entry in ser:
            theirs = one(by_name.get(entry["name"]), "SetNormalPowerPerSecond")
            check(ship, entry["name"] + " normal_power (serialization)",
                  entry.get("normal_power", 0), theirs)
    unread = sorted((key, n) for key, n in set_by_scripts.items() if key not in used)
    return len(checked), bad, unread


def main(argv):
    if not argv or argv[0].startswith("-"):
        print(__doc__)
        return 2
    data = argv[1] if len(argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "data", "vanilla-1.1")
    checked, bad, unread = compare(argv[0], data)
    print(checked, "values held against what the scripts set;", len(bad), "differ")
    for row in bad:
        print("  ", *row)
    print("setters the scripts call that nothing compared reads:",
          ", ".join(key for key, _ in unread))
    return 1 if bad or not checked else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
