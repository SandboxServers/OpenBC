"""Works out what a mod's script says without running it.

A mod's scripts come from strangers, so nothing of them is handed to Python: not
imported, not executed. They are taken apart into their statements, and the Reader here
goes through those itself. It knows numbers, texts, lists, conditions, loops, functions
and the other scripts of the game's folder. It has no way to a file, a program or the
network, and stops after a set amount of work. What it does not know makes it give up on
that script (Unreadable) and never guess.

Files finds a script by its dotted name, as source or compiled (tools/pyc15.py).
"""
import ast
import os
import re
import warnings

import pyc15
from scrape_maps import Anything

MOST_TEXT = 2_000_000       # characters of one script
MOST_WORK = 3_000_000       # steps of one reading
MOST_DEPTH = 30             # functions within functions


class Unreadable(Exception):
    """This script says something the reader does not know."""


class Files:
    """The scripts of one game folder. `first` is the kind taken when a script is there
    both as source and compiled, "py" or "pyc"."""
    def __init__(self, folder, first="py"):
        self.folder, self.first = folder, first
        self.both = set()               # scripts there twice that were read
        self.listed, self.trees, self.names = [], {}, {}

    def entries(self, path):
        """What is in a folder by lower-case name; the game does not mind the case."""
        if path not in self.names:
            found = sorted(os.listdir(path)) if os.path.isdir(path) else []
            self.names[path] = {name.lower(): name for name in found}
        return self.names[path]

    def path(self, *parts):
        """A file or folder below the game's scripts, or None."""
        path = self.folder
        for part in parts:
            name = self.entries(path).get(part.lower())
            if name is None:
                return None
            path = os.path.join(path, name)
        return path

    def script(self, *parts):
        """The file of a script, or None."""
        kinds = ["py", "pyc"] if self.first == "py" else ["pyc", "py"]
        found = [self.path(*parts[:-1], f"{parts[-1]}.{kind}") for kind in kinds]
        if all(found):
            self.both.add(".".join(parts))
        return found[0] or found[1]

    def text(self, *parts):
        path = self.script(*parts)
        if not path:
            raise Unreadable(f"there is no script {'.'.join(parts)}")
        if os.path.getsize(path) > MOST_TEXT:
            raise Unreadable(f"{os.path.basename(path)} is too large")
        if not path.lower().endswith(".pyc"):
            with open(path, encoding="latin-1") as f:
                return f.read()
        try:
            text = pyc15.source(path)
            if len(text) > MOST_TEXT:
                raise ValueError("it is too large")
            return named_imports(text)
        except Exception as e:      # whatever a damaged file leads to, it is this one file's
            raise Unreadable(f"{os.path.basename(path)} cannot be read: {e}") from None

    def tree(self, *parts):
        key = ".".join(parts).lower()
        if key not in self.trees:
            self.trees[key] = parsed(self.text(*parts), parts[-1])
        return self.trees[key]

    def listing(self, asked):
        """A folder as the game's scripts see it, "scripts/..." from the game's own. In
        alphabetical order: so Windows gives it on the disks the game is played from."""
        parts = asked.replace("\\", "/").strip("/").split("/")
        folder = self.path(*parts[1:]) if ".." not in parts else None
        if parts[0].lower() != "scripts" or not folder or not os.path.isdir(folder):
            raise Unreadable(f"it lists a folder that is not there: {asked}")
        self.listed.append("/".join(parts))
        return sorted(self.entries(folder).values(), key=str.upper)


def named_imports(text):
    """`from a import b` as pyc15 gives it back, made one line again."""
    def join(match):
        names = re.findall(r"# imports ([\w*]+)", match[3])
        return f"{match[1]}from {match[2]} import {', '.join(names)}\n"
    return re.sub(r"^([ \t]*)import ([\w.]+)\n((?:[ \t]*# imports [\w*]+\n)+)", join, text,
                  flags=re.M)


def parsed(text, name):
    """A script of Python 1.5 as statements of today's."""
    lines, last = [], ""
    for line in text.replace("\r\n", "\n").replace("\r", "\n").split("\n") + ["end"]:
        code = line.lstrip(" \t")
        room = line[:len(line) - len(code)].expandtabs(8)
        if code and code[0] != "#":
            # A compiled function that does nothing comes back without a line.
            if re.match(r"\s*def .*:\s*$", last) and (
                    len(room) <= len(last) - len(last.lstrip())):
                lines.append(room + " pass")
            last = room + code
        lines.append(room + code)
    del lines[-1]
    text = "\n".join(lines) + "\n"
    for change in (lambda t: t, old_words):
        try:
            with warnings.catch_warnings():
                warnings.simplefilter("ignore")
                return ast.parse(change(text))
        except SyntaxError as e:
            problem = f"{name}: line {e.lineno}: {e.msg}"
        except (ValueError, RecursionError, MemoryError) as e:
            problem = f"{name}: {type(e).__name__}"
    raise Unreadable(problem)


TEXTS = re.compile(r"""'''.*?'''|\"\"\".*?\"\"\"|'(?:\\.|[^'\\\n])*'|"(?:\\.|[^"\\\n])*"|\#[^\n]*""",
                   re.S)


def old_words(text):
    """What Python 1.5 wrote differently, outside of texts and remarks."""
    kept = []

    def put_away(match):
        kept.append(match[0])
        return f"\ue000{len(kept) - 1}\ue000"       # no letter, and in no script

    text = TEXTS.sub(put_away, text.replace("\ue000", "?"))
    for old, new in ((r"^(\s*)(?:print|exec)\b.*$", r"\1pass"),
                     (r"^(\s*except\s+[\w.]+)\s*,\s*(\w+)\s*:", r"\1 as \2:"),
                     (r"^(\s*raise\s+[\w.]+)\s*,.*$", r"\1"),
                     (r"<>", "!="), (r"`([^`\n]*)`", r"str(\1)"),
                     (r"(?<![\w.])0(\d+)(?![\w.])", r"0o\1")):
        text = re.sub(old, new, text, flags=re.M)
    return re.sub("\ue000(\\d+)\ue000", lambda match: kept[int(match[1])], text)


class Module:
    def __init__(self, parts):
        self.parts, self.names, self.open_end = parts, {}, False


class Folder:
    """A package: its scripts are read when they are asked for."""
    def __init__(self, parts):
        self.parts = parts


class Function:
    def __init__(self, node, module, defaults):
        self.node, self.module, self.defaults = node, module, defaults


class Method:
    """append and the like, of a list or a dictionary."""
    def __init__(self, holder, name):
        self.holder, self.name = holder, name


class Texts(Anything):
    """The game's module `string`."""
    def split(self, text, at=None):
        return text.split(at)

    def upper(self, text):
        return text.upper()

    def lower(self, text):
        return text.lower()

    def strip(self, text):
        return text.strip()

    def join(self, words, between=" "):
        if sum(map(len, words)) + len(words) * len(between) > 100_000:
            raise Unreadable("a text that is too long")
        return between.join(words)


class Folders(Anything):
    """The game's module `nt` or `os`: folders below scripts/ can be listed."""
    def __init__(self, files):
        self._files = files

    def listdir(self, path):
        return self._files.listing(path)


PLAIN = (int, float, str, type(None))
LIST_METHODS = {"append", "sort", "reverse", "insert"}
DICT_METHODS = {"keys", "values", "items", "has_key", "get"}


class Ship(Anything):
    """A ship a map's script makes, and all its figures, with which the script may reckon.
    Nothing is known of them, so a body that is placed by one leaves its map out."""
    def __getattr__(self, name):
        super().__getattr__(name)
        return Ship()

    def __call__(self, *args):
        return Ship()


class Share(Ship):
    """So much of a ship's figure as it is when the ship is whole."""
    def __init__(self, of, share=1.0):
        self.of, self.share = of, share


class Known(Anything):
    """Something a script may ask whether it is there: it is."""


class Reader:
    """Goes through scripts. `known` are the stand-ins by module name; scripts are read
    in the packages named in `within`, every other module stands for nothing."""
    def __init__(self, files, known, within, most=MOST_WORK):
        self.files, self.within = files, {name.lower() for name in within}
        self.known = {"string": Texts(), "nt": Folders(files), "os": Folders(files)}
        self.known.update(known)
        self.left, self.depth, self.modules = most, 0, {}

    def work(self, amount=1):
        self.left -= amount
        if self.left < 0:
            raise Unreadable("it does more than a script of its kind should")

    # --- the scripts ---

    def unsure(self):
        """What a condition gives that turns on something not known: it is there."""
        return True

    def alike(self):
        """Whether something not known is the same as something else: it is not."""
        return False

    def ours(self, _):
        """Whether this went wrong for want of knowledge, not in the game."""
        return False

    def yes(self, value):
        """Whether a condition holds."""
        if isinstance(value, Anything) and not isinstance(value, Known):
            return self.unsure()
        return bool(value)

    def ask(self, *parts, call=None):
        """What a script has, or gives when the function `call` of it is called."""
        try:
            module = self.module(list(parts))
            return module if call is None else self.call(self.attribute(module, call), [], {})
        except Unreadable:
            raise
        except Exception as e:          # pylint: disable=broad-except
            # Whatever a stranger's script makes go wrong is its own fault.
            raise Unreadable(f"{'.'.join(parts)}: {type(e).__name__} {e}"[:200]) from None

    def module(self, parts):
        name = ".".join(parts)
        if name in self.known:
            return self.known[name]
        if parts[0].lower() not in self.within:
            if self.files.path(parts[0]) or self.files.script(parts[0]):
                return Anything()
            raise ImportError(name)
        if name not in self.modules:
            if self.files.script(*parts):
                module = self.modules[name] = Module(parts)
                self.block(self.files.tree(*parts).body, module, None)
            elif os.path.isdir(self.files.path(*parts) or ""):
                self.modules[name] = Folder(parts)
            else:
                raise ImportError(name)
        return self.modules[name]

    def bring(self, name, here):
        """`import name` in the script `here`: the full name of what it means."""
        parts = name.split(".")
        beside = here.parts[:-1] + parts
        if name not in self.known and (self.files.script(*beside[:len(here.parts)]) or
                                       self.files.path(*beside[:len(here.parts)])):
            parts = beside
        return parts, self.module(parts)

    # --- statements ---

    def block(self, body, module, own):
        """Goes through statements. Gives None, or how they were left: ("return", what),
        ("break",) or ("continue",)."""
        for node in body:
            self.work()
            step = getattr(self, "do_" + type(node).__name__, None)
            if not step:
                raise Unreadable(f"{'.'.join(module.parts)}: line {node.lineno}: "
                                 f"{type(node).__name__}")
            left = step(node, module, own)
            if left:
                return left
        return None

    def do_Pass(self, *_):
        return None

    def do_Break(self, *_):
        return ("break",)

    def do_Continue(self, *_):
        return ("continue",)

    def do_Return(self, node, module, own):
        return ("return", self.value(node.value, module, own) if node.value else None)

    def do_Expr(self, node, module, own):
        self.value(node.value, module, own)

    def do_Global(self, node, module, own):
        if own is not None:
            own.setdefault("global", set()).update(node.names)

    def do_ClassDef(self, node, module, own):
        self.store(ast.Name(node.name), Anything(), module, own)

    def do_FunctionDef(self, node, module, own):
        given = [self.value(d, module, own) for d in node.args.defaults]
        self.store(ast.Name(node.name), Function(node, module, given), module, own)

    def do_Assign(self, node, module, own):
        value = self.value(node.value, module, own)
        for target in node.targets:
            self.store(target, value, module, own)

    def do_Delete(self, node, module, own):
        for target in node.targets:
            if isinstance(target, ast.Name):
                (own if own and target.id in own else module.names).pop(target.id, None)
            elif isinstance(target, ast.Subscript):
                holder = self.value(target.value, module, own)
                if isinstance(holder, (list, dict)):
                    del holder[self.value(target.slice, module, own)]

    def do_If(self, node, module, own):
        return self.block(node.body if self.true(node.test, module, own) else node.orelse,
                          module, own)

    def do_While(self, node, module, own):
        while self.true(node.test, module, own):
            self.work()
            left = self.block(node.body, module, own)
            if left and left[0] == "break":
                return None
            if left and left[0] == "return":
                return left
        return self.block(node.orelse, module, own)

    def do_For(self, node, module, own):
        over = self.value(node.iter, module, own)
        if not isinstance(over, (list, tuple, str)):
            raise Unreadable(f"{'.'.join(module.parts)}: line {node.lineno}: a loop over "
                             "what is not known")
        at = 0
        while at < len(over):           # as 1.5 does it: the list may grow meanwhile
            self.store(node.target, over[at], module, own)
            at += 1
            self.work()
            left = self.block(node.body, module, own)
            if left and left[0] == "break":
                return None
            if left and left[0] == "return":
                return left
        return self.block(node.orelse, module, own)

    def do_Try(self, node, module, own):
        try:
            left = self.block(node.body, module, own)
            if not left:
                left = self.block(node.orelse, module, own)
        except (Unreadable, RecursionError, MemoryError):
            raise
        except Exception as e:          # pylint: disable=broad-except
            if self.ours(e):
                raise Unreadable(f"{'.'.join(module.parts)}: line {node.lineno}: a try around "
                                 "what is not known") from None
            kinds = {k.__name__ for k in type(e).__mro__} | {"StandardError"}
            for handler in node.handlers:
                name = ast.unparse(handler.type) if handler.type else None
                if name is None or name.split(".")[-1] in kinds:
                    left = self.block(handler.body, module, own)
                    break
            else:
                raise
        return self.block(node.finalbody, module, own) or left

    def do_Raise(self, *_):
        raise RuntimeError("raised by the script")

    def do_Import(self, node, module, own):
        for alias in node.names:
            parts, found = self.bring(alias.name, module)
            first = parts[:len(parts) - alias.name.count(".")]
            if len(first) < len(parts):
                found = (self.known.get(first[0]) if len(first) == 1 else None) or (
                    Folder(first) if first[0].lower() in self.within else Anything())
            self.store(ast.Name(first[-1]), found, module, own)

    def do_ImportFrom(self, node, module, own):
        _, found = self.bring(node.module or "", module)
        for alias in node.names:
            if alias.name != "*":
                self.store(ast.Name(alias.name), self.attribute(found, alias.name),
                           module, own)
            elif isinstance(found, Module):
                module.names.update(found.names)
                module.open_end = module.open_end or found.open_end
            else:
                module.open_end = True      # any name may come from there

    # --- values ---

    def store(self, target, value, module, own):
        if isinstance(target, ast.Name):
            inside = own is not None and target.id not in own.get("global", ())
            (own if inside else module.names)[target.id] = value
        elif isinstance(target, (ast.Tuple, ast.List)):
            if not isinstance(value, (list, tuple)) or len(value) != len(target.elts):
                raise ValueError("unpacked into another number of names")
            for one, part in zip(target.elts, value):
                self.store(one, part, module, own)
        elif isinstance(target, ast.Subscript):
            holder = self.value(target.value, module, own)
            key = self.value(target.slice, module, own)
            if isinstance(holder, (list, dict)) and isinstance(key, PLAIN):
                holder[key] = value
            elif not isinstance(holder, Anything):
                raise TypeError("not a list")
        elif isinstance(target, ast.Attribute):
            holder = self.value(target.value, module, own)
            if isinstance(holder, Module):
                holder.names[target.attr] = value
        else:
            raise Unreadable("a kind of assignment that is not known")

    def true(self, node, module, own):
        return self.yes(self.value(node, module, own))

    def value(self, node, module, own):
        self.work()
        find = getattr(self, "of_" + type(node).__name__, None)
        if not find:
            raise Unreadable(f"{'.'.join(module.parts)}: {type(node).__name__}")
        return find(node, module, own)

    def of_Constant(self, node, *_):
        if not isinstance(node.value, PLAIN):
            raise Unreadable("a value that is not known")
        return node.value

    def of_Name(self, node, module, own):
        for names in (own or {}, module.names):
            if node.id in names and node.id != "global":
                return names[node.id]
        if node.id in BUILT_IN:
            return BUILT_IN[node.id]
        if module.open_end:
            return Anything()
        raise NameError(node.id)

    def of_Tuple(self, node, module, own):
        return tuple(self.value(n, module, own) for n in node.elts)

    def of_List(self, node, module, own):
        return [self.value(n, module, own) for n in node.elts]

    def of_Dict(self, node, module, own):
        found = {}
        for key, value in zip(node.keys, node.values):
            key = self.value(key, module, own) if key else Anything()
            if not isinstance(key, PLAIN):
                raise TypeError("a key that is no text and no number")
            found[key] = self.value(value, module, own)
        return found

    def of_Lambda(self, *_):
        return Anything()

    def of_Attribute(self, node, module, own):
        return self.attribute(self.value(node.value, module, own), node.attr)

    def attribute(self, holder, name):
        if name.startswith("_"):
            raise Unreadable(f"it asks for {name}")
        if isinstance(holder, Folder):
            return self.module(holder.parts + [name])
        if isinstance(holder, Module):
            if name in holder.names:
                return holder.names[name]
            if holder.open_end:
                return Anything()
        elif isinstance(holder, Anything):
            return getattr(holder, name)
        elif (isinstance(holder, list) and name in LIST_METHODS or
              isinstance(holder, dict) and name in DICT_METHODS):
            return Method(holder, name)
        raise AttributeError(name)

    def of_Subscript(self, node, module, own):
        holder = self.value(node.value, module, own)
        if isinstance(holder, Anything):
            return Anything()
        if isinstance(node.slice, ast.Slice):
            ends = [self.value(n, module, own) if n else None
                    for n in (node.slice.lower, node.slice.upper)]
            if not isinstance(holder, (list, tuple, str)):
                raise TypeError("not a list")
            self.work(len(holder) // 16)
            return holder[ends[0]:ends[1]]
        key = self.value(node.slice, module, own)
        if not isinstance(holder, (list, tuple, str, dict)) or not isinstance(key, PLAIN):
            raise TypeError("not a list")
        return holder[key]

    def of_BoolOp(self, node, module, own):
        ends = isinstance(node.op, ast.Or)
        for part in node.values:
            found = self.value(part, module, own)
            if self.yes(found) == ends:
                break
        return found

    def of_UnaryOp(self, node, module, own):
        found = self.value(node.operand, module, own)
        if isinstance(node.op, ast.Not):
            return int(not self.yes(found))
        if not isinstance(found, (int, float)):
            raise TypeError("not a number")
        if isinstance(node.op, ast.Invert):
            return ~found
        return -found if isinstance(node.op, ast.USub) else found

    def of_BinOp(self, node, module, own):
        a, b = self.value(node.left, module, own), self.value(node.right, module, own)
        op = type(node.op)
        if isinstance(a, (int, float)) and isinstance(b, (int, float)):
            return self.number(op, a, b)
        if op is ast.Add and type(a) is type(b) and isinstance(a, (str, list, tuple)):
            self.work((len(a) + len(b)) // 16)
            return a + b
        if op is ast.Mod and isinstance(a, str):
            many = b if isinstance(b, tuple) else (b,)
            if re.search(r"%[-+ #0]*(\*|\d{3}|\d*\.(\*|\d{3}))", a) or not all(
                    isinstance(x, PLAIN + (Anything,)) for x in many):
                raise Unreadable("a text put together in a way that is not known")
            self.work((len(a) + sum(len(x) for x in many if isinstance(x, str))) // 4)
            return a % many
        if isinstance(a, Anything) and op is ast.Mod:
            return a
        if op is ast.Mult and isinstance(a, Share) and isinstance(b, (int, float)):
            return Share(a.of, a.share * b)
        if op is ast.Mult and isinstance(b, Share) and isinstance(a, (int, float)):
            return Share(b.of, a * b.share)
        if isinstance(a, Ship) and isinstance(b, (int, float, Ship)) or isinstance(
                b, Ship) and isinstance(a, (int, float)):
            return Ship()
        raise TypeError("reckons with what is no number")

    def number(self, op, a, b):
        whole = isinstance(a, int) and isinstance(b, int)
        if op is ast.Div:
            found = a // b if whole else a / b          # Python 1.5 divides so
        elif op is ast.Pow:
            if abs(a) > 1e6 or abs(b) > 10:
                raise Unreadable("a number that is too large")
            found = a ** b
        elif op in NUMBERS:
            found = NUMBERS[op](a, b)
        elif op in BITS and whole:
            found = BITS[op](a, b)
        else:
            raise TypeError("reckons in a way that is not known")
        if isinstance(found, complex) or isinstance(found, int) and abs(found) > 1 << 64:
            raise Unreadable("a number that is too large")
        return found

    def of_Compare(self, node, module, own):
        a = self.value(node.left, module, own)
        for op, right in zip(node.ops, node.comparators):
            b = self.value(right, module, own)
            if not self.holds(type(op), a, b):
                return 0
            a = b
        return 1

    def holds(self, op, a, b):
        if op is ast.Eq:
            return self.same(a, b)
        if op is ast.NotEq:
            return not self.same(a, b)
        if op in (ast.Is, ast.IsNot):
            is_it = a is b or not isinstance(a, (list, tuple, dict)) and self.same(a, b)
            return is_it == (op is ast.Is)
        if op in (ast.In, ast.NotIn):
            if isinstance(a, str) and isinstance(b, str):
                self.work(len(b) // 16)
                inside = a in b
            elif isinstance(b, (list, tuple, dict)):
                inside = any(self.same(a, x) for x in b)
            else:
                raise TypeError("not a list")
            return inside == (op is ast.In)
        if not (isinstance(a, (int, float)) and isinstance(b, (int, float)) or
                isinstance(a, str) and isinstance(b, str)):
            raise TypeError("compares what is not known")
        self.work(len(a) // 64 if isinstance(a, str) else 0)
        return ORDER[op](a, b)

    def same(self, a, b):
        self.work(1 + (len(a) // 64 if isinstance(a, str) else 0))
        if isinstance(a, (list, tuple)) and type(a) is type(b):
            return a is b or len(a) == len(b) and all(self.same(x, y) for x, y in zip(a, b))
        if isinstance(a, PLAIN) and isinstance(b, PLAIN):
            return a == b
        if a is not b and any(isinstance(x, Anything) and not isinstance(x, Known) for x in (a, b)):
            return self.alike()
        return a is b

    # --- calls ---

    def of_Call(self, node, module, own):
        if isinstance(node.func, ast.Name) and node.func.id in ("globals", "__import__",
                                                                "reload"):
            return self.special(node, module, own)
        called = self.value(node.func, module, own)
        given = []
        for argument in node.args:
            if isinstance(argument, ast.Starred):
                raise Unreadable("a call with an unknown number of values")
            given.append(self.value(argument, module, own))
        named = {k.arg: self.value(k.value, module, own) for k in node.keywords}
        if None in named:
            raise Unreadable("a call with an unknown number of values")
        return self.call(called, given, named)

    def special(self, node, module, own):
        given = [self.value(a, module, own) for a in node.args]
        if node.func.id == "globals":
            return module.names
        if node.func.id == "reload":
            if isinstance(given[0], Module):
                self.modules.pop(".".join(given[0].parts), None)
                return self.module(given[0].parts)
            return given[0]
        if not isinstance(given[0], str):
            raise ImportError("a script whose name is not known")
        return self.bring(given[0], module)[1]          # the game gives the last part

    def call(self, called, given, named):
        self.work()
        if isinstance(called, Function):
            return self.call_function(called, given, named)
        if isinstance(called, Method):
            return self.call_method(called.holder, called.name, given)
        if called in BUILT_IN.values():
            if named or not all(isinstance(g, PLAIN + (list, tuple, Anything))
                                for g in given):
                raise TypeError("a call that is not known")
            found = called(*given)
            self.work(len(found) // 16 if isinstance(found, (str, list)) else 0)
            return found
        owner = called if isinstance(called, Anything) else getattr(called, "__self__", None)
        if not isinstance(owner, Anything):
            raise TypeError("calls what is no function")
        flat = isinstance(owner, (Texts, Folders))
        given = [g if flat or not isinstance(g, (list, tuple, dict)) else Anything()
                 for g in given]
        if flat and any(isinstance(g, list) and not all(isinstance(x, str) for x in g)
                        for g in given):
            raise TypeError("a list of other things than texts")
        found = called(*given, **named)
        if isinstance(found, (str, list)):
            self.work(len(found) // 16)
        return found

    def call_function(self, function, given, named):
        names = [a.arg for a in function.node.args.args]
        own = dict(zip(names[len(names) - len(function.defaults):], function.defaults))
        own.update(zip(names, given))
        own.update(named)
        if (len(given) > len(names) or set(names) != set(own) or
                function.node.args.vararg or function.node.args.kwarg):
            raise TypeError("a call that does not fit the function")
        if self.depth >= MOST_DEPTH:
            raise Unreadable("functions that call each other without end")
        self.depth += 1
        try:
            left = self.block(function.node.body, function.module, own)
        finally:
            self.depth -= 1
        return left[1] if left and left[0] == "return" else None

    def call_method(self, holder, name, given):
        self.work(len(holder) // 16)
        if name == "append":
            holder.append(given[0] if len(given) == 1 else tuple(given))    # as in 1.5
        elif name == "insert":
            holder.insert(int(given[0]), given[1])
        elif name == "reverse":
            holder.reverse()
        elif name == "sort":
            if given or not all(isinstance(x, (int, float)) for x in holder) and not all(
                    isinstance(x, str) for x in holder):
                raise TypeError("sorts what is not known")
            self.work(len(holder) * 4)
            holder.sort()
        elif name in ("has_key", "get") and isinstance(given[0], Anything):
            has = self.alike()
            if has and name == "get":
                raise Unreadable("it looks something up that is not known")
            return int(has) if name == "has_key" else (given[1:2] or [None])[0]
        elif name == "has_key":
            return int(isinstance(given[0], PLAIN) and given[0] in holder)
        elif name == "get":
            return holder.get(given[0], *given[1:2]) if isinstance(given[0], PLAIN) else None
        else:
            return list(getattr(holder, name)())
        return None


def _range(*ends):
    found = range(*ends)
    if len(found) > 100_000:
        raise Unreadable("a loop that is too long")
    return list(found)


def _plain(made):
    def turn(value):
        if not isinstance(value, PLAIN) or isinstance(value, str) and len(value) > 300:
            raise TypeError("not a number or text")
        return made(value)
    return turn


BUILT_IN = {"range": _range, "len": len, "abs": abs, "str": _plain(str), "int": _plain(int),
            "float": _plain(float)}
NUMBERS = {ast.Add: lambda a, b: a + b, ast.Sub: lambda a, b: a - b,
           ast.Mult: lambda a, b: a * b, ast.Mod: lambda a, b: a % b}
BITS = {ast.BitAnd: lambda a, b: a & b, ast.BitOr: lambda a, b: a | b,
        ast.BitXor: lambda a, b: a ^ b}
ORDER = {ast.Lt: lambda a, b: a < b, ast.LtE: lambda a, b: a <= b,
         ast.Gt: lambda a, b: a > b, ast.GtE: lambda a, b: a >= b}
