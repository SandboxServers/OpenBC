"""What the scripts of a modded game say about its missions and its timings: how a mission's
start message is laid out, which starbase it puts there, whether it has ships of its own, how
long a cloak takes and a wreck burns. The scripts are read and never run."""
import ast
import contextlib
import math

from script_reader import Unreadable

# What InitNetwork writes, the message that starts a mission for a player who joins: its
# number, the seats, the map, the time limit with the end if there is one, the kill limit.
LIMITS = ("if g_iTimeLimit == -1 (byte 255) else (byte g_iTimeLimit, "
          "int GetGameTime() + g_iTimeLeft)",
          "if g_iFragLimit == -1 (byte 255) else (byte g_iFragLimit)")
STARTS = ("byte 53", "byte g_iPlayerLimit", "byte g_iSystem", *LIMITS)
ORIGINAL = ", ".join((*STARTS, "sent"))
# Several maps at once: where one starts, all there are, and a 0 at the end of the list.
SYSTEMS = ", ".join((*STARTS[:2], *LIMITS, "int lastSystem", "for each in g_iSystem (int it)",
                     "int 0", "sent"))
# First which ships the host lets the players have, and a longer number for the last limit.
DEFENDERS = ", ".join((STARTS[0], "int g_iDefenders", *STARTS[1:4],
                       LIMITS[1].replace("byte", "int"), "sent"))
SPECTATORS = ", ".join((*STARTS, "byte g_SpecMode", "sent"))    # may players only watch?
OWN_MESSAGES = 43                   # the game's: App.MAX_MESSAGE_TYPES, see opcodes.h
MOST_SECONDS = 60                   # what the server takes for a timing


def dotted(node):
    """a.b.c as ["a", "b", "c"], or [] when it is something else."""
    parts = []
    while isinstance(node, ast.Attribute):
        parts.append(node.attr)
        node = node.value
    return parts[::-1] if not isinstance(node, ast.Name) else [node.id] + parts[::-1]


def function(tree, name):
    return next((n for n in tree.body
                 if isinstance(n, ast.FunctionDef) and n.name == name), None)


def calls(node):
    return [n for n in ast.walk(node) if isinstance(n, ast.Call)]


def fixed_number(files, tree, node):
    """The number a script fixes under this name, or None: 53, or App.MAX_MESSAGE_TYPES + 10
    under a name of its own."""
    if isinstance(node, ast.Constant):
        return node.value if type(node.value) is int else None
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
        both = [fixed_number(files, None, n) for n in (node.left, node.right)]
        return None if None in both else sum(both)
    name = dotted(node)
    if name == ["App", "MAX_MESSAGE_TYPES"]:
        return OWN_MESSAGES
    if not name or tree is None:        # a name for a name is not followed
        return None
    if name[:-1]:
        with contextlib.suppress(Unreadable):
            tree = files.tree(*name[:-1])
            name = name[-1:]
    given = [n for n in ast.walk(tree) if isinstance(n, ast.Name) and n.id == name[-1]
             and isinstance(n.ctx, (ast.Store, ast.Del))]
    fixed = [n for n in tree.body if isinstance(n, ast.Assign) and n.targets == given]
    return fixed_number(files, None, fixed[0].value) if len(name) == len(fixed) == 1 else None


def start_message(files, tree):
    """What the start message is made of, in the words of ORIGINAL, "" for a mission without
    one. A "?" is in it where it cannot be told."""
    start = function(tree, "InitNetwork")
    if not start:
        return ""
    whole = {}                          # by a name's last part, the ways it is reached
    changed = {n.id if isinstance(n, ast.Name) else n.attr for n in ast.walk(start)
               if isinstance(n, (ast.Name, ast.Attribute)) and not isinstance(n.ctx, ast.Load)}

    def meaning(node):
        if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
            return " + ".join(sorted((meaning(node.left), meaning(node.right))))
        if isinstance(node, ast.Call):
            name = dotted(node.func)
            if name == ["int"] and len(node.args) == 1:
                return meaning(node.args[0])
            return f"{name[-1]}()" if name and not node.args and not node.keywords else "?"
        name = dotted(node)
        if name:
            whole.setdefault(name[-1], set()).add(".".join(name))
            return "?" if name[-1] in changed or len(whole[name[-1]]) > 1 else name[-1]
        with contextlib.suppress(ValueError, TypeError):
            return str(ast.literal_eval(node))
        return "?"

    def written(name, args, first):
        if name == "WriteInt" and len(args) == 1:
            return f"int {meaning(args[0])}"
        if name == "WriteChar" and len(args) == 1 and isinstance(args[0], ast.Call) and dotted(
                args[0].func) == ["chr"] and len(args[0].args) == 1:
            what = args[0].args[0]
            return f"byte {fixed_number(files, tree, what) if first else meaning(what)}"
        return "?"

    def said(node):
        return any(dotted(c.func)[-1:] and dotted(c.func)[-1].startswith(("Write", "SetData"))
                   for c in calls(node))

    def one_each(node):
        """Is this a loop that writes each of a list as an int, and does nothing else?"""
        if not isinstance(node, ast.For) or node.orelse or len(node.body) != 1 or not (
                isinstance(node.target, ast.Name) and isinstance(node.body[0], ast.Expr)):
            return False
        call = node.body[0].value
        return (isinstance(call, ast.Call) and dotted(call.func)[-1:] == ["WriteInt"]
                and len(call.args) == 1 and dotted(call.args[0]) == [node.target.id])

    def layout(body, first):
        found = []
        for node in body:
            if not said(node):
                continue
            call = node.value if isinstance(node, ast.Expr) else None
            name = dotted(call.func)[-1:] if isinstance(call, ast.Call) else []
            if name == ["SetDataFromStream"]:
                return [*found, "sent"]
            if name:
                found.append(written(name[0], call.args, first and not found))
            elif isinstance(node, ast.If) and isinstance(node.test, ast.Compare) and isinstance(
                    node.test.ops[0], ast.Eq) and len(node.test.ops) == 1:
                ways = [", ".join(layout(way, False)) for way in (node.body, node.orelse)]
                found.append(f"if {meaning(node.test.left)} == "
                             f"{meaning(node.test.comparators[0])} ({ways[0]}) else ({ways[1]})")
            elif one_each(node):
                found.append(f"for each in {meaning(node.iter)} (int it)")
            else:
                found.append("?")       # in a loop: as many as there happen to be
        return found
    return ", ".join(layout(start.body, True))


def makers_of_ships(tree):
    """The functions that put ships into the game, but for the one starbase."""
    return [n.name for n in tree.body if isinstance(n, ast.FunctionDef)
            and n.name != "CreateStarbase"
            and any(dotted(c.func)[-1:] == ["CreateShip"] for c in calls(n))]


def starbase(files, tree, folder=()):
    """The name of the ship a mission makes its starbase of, or None if it has none. Which
    one may hang on a setting in another script, in the mission's own `folder` if it is there:
    that is where the game looks first."""
    words, ships = {}, []

    def word(node):
        if isinstance(node, ast.Constant) and isinstance(node.value, str):
            return node.value
        if isinstance(node, ast.Name):
            return words.get(node.id)
        name = dotted(node)
        if len(name) != 2:
            return None
        with contextlib.suppress(Unreadable):
            beside = folder and files.script(*folder, name[0])
            body = files.tree(*(folder if beside else ()), name[0]).body
            given = [n for n in body if gives(n, name[1])]
            if given and isinstance(given[-1], ast.Assign) and isinstance(
                    given[-1].value, ast.Constant) and dotted(given[-1].targets[0]) == name[1:]:
                return given[-1].value.value
        return None

    def gives(node, name):
        """Does this statement, or one within it, give the name a value?"""
        return not isinstance(node, (ast.FunctionDef, ast.ClassDef)) and any(
            isinstance(n, ast.Name) and n.id == name and isinstance(n.ctx, (ast.Store, ast.Del))
            for n in ast.walk(node))

    def either(*ways):
        """One of these runs, and nobody can say which: what they leave different is not
        known afterwards."""
        before, after = dict(words), []
        for body in ways:
            words.clear()
            words.update(before)
            follow(body)
            after.append(dict(words))
        words.clear()
        for name in {n for a in after for n in a}:
            left = {a.get(name) for a in after}
            words[name] = left.pop() if len(left) == 1 else None

    def follow(body, trying=False):
        """In a try, what cannot be found ends it: gives False."""
        for node in body:
            if isinstance(node, ast.If):
                t = node.test
                known = isinstance(t, ast.Compare) and isinstance(t.ops[0], ast.Eq) and (
                    word(t.left) is not None) and word(t.comparators[0]) is not None
                if not known:
                    either(node.body, node.orelse)
                else:
                    follow(node.body if word(t.left) == word(t.comparators[0])
                           else node.orelse)
            elif isinstance(node, (ast.For, ast.While)):
                for name in {n.id for n in ast.walk(node) if isinstance(n, ast.Name)
                             and isinstance(n.ctx, ast.Store)}:
                    words[name] = None
                either(node.body, node.orelse)
            elif isinstance(node, ast.Try):
                if not follow(node.body, True):
                    for handler in node.handlers:
                        follow(handler.body)
            elif isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and (
                    isinstance(node.value, (ast.Constant, ast.Attribute))):
                words[node.targets[0].id] = word(node.value)
                if trying and word(node.value) is None:
                    return False
            else:
                ships.extend(word(c.args[0]) for c in calls(node) if c.args and
                             dotted(c.func)[-1:] == ["CreateShip"])
                for n in ast.walk(node):
                    if isinstance(n, ast.Name) and isinstance(n.ctx, ast.Store):
                        words[n.id] = None
        return True

    maker = function(tree, "CreateStarbase")
    if not maker:
        return None
    follow(maker.body)
    if len(set(ships)) != 1 or not ships[0]:
        raise Unreadable("it does not say plainly which ship its starbase is")
    return ships[0]


def sound(seconds):
    return isinstance(seconds, (int, float)) and math.isfinite(seconds) and (
        0 <= seconds <= MOST_SECONDS)


def cloak_timings(files):
    """What the scripts that every start of the game runs set for all cloaks."""
    found = {}
    wanted = {"CloakingSubsystem_SetCloakTime": "cloak_seconds",
              "CloakingSubsystem_SetShieldDelay": "shields_after_cloak_seconds"}
    folder = files.path("Custom", "Autoload")
    names = files.entries(folder).values() if folder else ()
    for name in sorted({n.rpartition(".")[0] for n in names if n.endswith((".py", ".pyc"))}):
        try:
            body = files.tree("Custom", "Autoload", name).body
        except Unreadable:
            continue
        numbers = {}
        for node in body:
            if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
                numbers[node.targets[0].id] = getattr(node.value, "value", None)
            elif isinstance(node, ast.Expr) and isinstance(node.value, ast.Call):
                call = dotted(node.value.func)
                if call[:1] == ["App"] and call[-1] in wanted and node.value.args:
                    given = node.value.args[0]
                    value = numbers.get(given.id) if isinstance(given, ast.Name) else (
                        getattr(given, "value", None))
                    if not sound(value):
                        raise Unreadable(f"{name} gives {call[-1]} no plain number")
                    found[wanted[call[-1]]] = float(value)
    return found


def wreck_timings(files):
    """The least a wreck burns and how much longer at most, from Effects.ObjectExploding,
    which draws a number and reckons with it."""
    explode = function(files.tree("Effects"), "ObjectExploding")
    drawn = [n for n in ast.walk(explode or ast.Module([], [])) if isinstance(n, ast.If) and
             any(dotted(c.func)[-1:] == ["GetLifeTime"] for c in calls(n.test))]
    if len(drawn) != 1:
        raise Unreadable("ObjectExploding is written another way")

    def reckon(node, luck, known):
        if isinstance(node, ast.Constant) and isinstance(node.value, (int, float)):
            return node.value
        if isinstance(node, ast.Name) and node.id in known:
            return known[node.id]
        if isinstance(node, ast.Call) and len(node.args) == 1:
            if dotted(node.func) == ["float"]:
                return float(reckon(node.args[0], luck, known))
            if dotted(node.func)[-1:] == ["GetRandomNumber"]:
                return luck * reckon(node.args[0], luck, known)
        if isinstance(node, ast.BinOp):
            a, b = reckon(node.left, luck, known), reckon(node.right, luck, known)
            if isinstance(node.op, ast.Add):
                return a + b
            if isinstance(node.op, ast.Sub):
                return a - b
            if isinstance(node.op, ast.Mult):
                return a * b
            if isinstance(node.op, ast.Div) and b and isinstance(a + b, float):
                return a / b
        raise Unreadable("ObjectExploding reckons another way")

    ends = []
    for luck in (0, 1):
        known = {}
        for node in drawn[0].body:
            if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
                known[node.targets[0].id] = reckon(node.value, luck, known)
            else:
                ends += [reckon(c.args[0], luck, known) for c in calls(node)
                         if dotted(c.func)[-1:] == ["SetLifeTime"] and c.args]
    if len(ends) != 2 or not sound(ends[0]) or not sound(ends[1] - ends[0]):
        raise Unreadable("ObjectExploding gives no plain time")
    return {"wreck_burns_seconds": ends[0], "wreck_burns_longer_seconds": ends[1] - ends[0]}
