#!/usr/bin/env python3
"""Read the game's compiled scripts (Python 1.5 .pyc) without running them.

    python tools/pyc15.py FILE.pyc

The game's ship and weapon files are straight lines of calls and assignments, and
most mods ship them compiled only. This gives those lines back as source text, for
scrape_bc.py and for comparing a mod with the game. Branches, loops and tries come
back too, for reading what a mod's rules do. What it cannot say as source becomes a
comment "# not read: OPCODE", never a guess: the lines around it are kept.
"""
import decimal
import struct
import sys

MAGIC = b"\x99\x4e\r\n"                 # Python 1.5
MOST_WRITTEN = 20_000_000       # letters; the longest script of three games takes 3.4 million


class Code:
    def __init__(self, **fields):
        self.__dict__.update(fields)


class _Reader:
    def __init__(self, data):
        self.data, self.at = data, 0

    def take(self, count):
        piece = self.data[self.at:self.at + count]
        if len(piece) != count:
            raise ValueError("the file ends early")
        self.at += count
        return piece

    def number(self, form):
        return struct.unpack(form, self.take(struct.calcsize(form)))[0]

    def object(self):
        kind = self.take(1)
        if kind == b"N":
            return None
        if kind == b"i":
            return self.number("<i")
        if kind == b"I":
            return self.number("<q")
        if kind == b"f":
            return float(self.take(self.number("<B")))
        if kind == b"l":
            size = self.number("<i")
            value = sum(self.number("<H") << 15 * i for i in range(abs(size)))
            return value if size >= 0 else -value
        if kind == b"s":
            return self.take(self.number("<i")).decode("latin-1")
        if kind in (b"(", b"["):
            items = [self.object() for _ in range(self.number("<i"))]
            return tuple(items) if kind == b"(" else items
        if kind == b"c":
            fields = {n: self.number("<h") for n in ("argcount", "nlocals", "stacksize", "flags")}
            for name in ("code", "consts", "names", "varnames", "filename", "name"):
                fields[name] = self.object()
            fields["firstline"] = self.number("<h")
            fields["lnotab"] = self.object()
            fields["code"] = fields["code"].encode("latin-1")
            return Code(**fields)
        raise ValueError(f"unknown kind {kind!r}")


def load(path):
    """The code object of a .pyc file."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != MAGIC:
        raise ValueError(f"{path}: not compiled by Python 1.5")
    reader = _Reader(data)
    reader.at = 8
    return reader.object()


BINARY = {19: "**", 20: "*", 21: "/", 22: "%", 23: "+", 24: "-",
          62: "<<", 63: ">>", 64: "&", 65: "^", 66: "|"}
COMPARE = ("<", "<=", "==", "!=", ">", ">=", "in", "not in", "is", "is not", "exception")


UNARY = {10: "+", 11: "-", 12: "not ", 15: "~"}


class _Room:
    """How much may be written for one file, over all steps. A value can be doubled again and
    again in a few bytes, so whatever is copied is taken from this before it is."""
    def __init__(self, left=MOST_WRITTEN):
        self.left = left

    def take(self, *copied):
        for piece in copied:
            self.left -= piece if isinstance(piece, int) else (
                len(piece) if isinstance(piece, str) else 1)
        if self.left < 0:
            raise ValueError("it says too much for its size")


class _Dict:
    """A dictionary being written out: its items are stored one by one after it is made."""
    def __init__(self, room):
        self.items, self.room = [], room

    def __str__(self):
        out = []
        self.room.take(20)
        for k, v in self.items:
            k, v = str(k), str(v)
            self.room.take(k, v, 4)
            out.append(f"{k}: {v}")
        return "{" + ", ".join(out) + "}"


class _Function:
    def __init__(self, code, defaults, room):
        self.code, self.defaults, self.room = code, tuple(map(str, defaults)), room

    def signature(self):
        self.room.take(20, *self.defaults)
        args = self.code.varnames[:self.code.argcount]
        plain = len(args) - len(self.defaults)
        args = args[:plain] + tuple(f"{a}={d}" for a, d in zip(args[plain:], self.defaults))
        more = self.code.varnames[self.code.argcount:]
        stars = [s for s, flag in (("*", 4), ("**", 8)) if self.code.flags & flag]
        return ", ".join(args + tuple(s + n for s, n in zip(stars, more)))

    def __str__(self):                  # one without a name, inside an expression
        body = lines(self.code, room=self.room)
        if len(body) == 1 and body[0].startswith("return "):
            return f"(lambda {self.signature()}: {body[0][7:]})".replace("lambda :", "lambda:")
        return "(# not read: a function)"


class _Loose(str):
    """A comparison or a "not": in brackets when it becomes a part of something."""


class _Signed(str):
    """-a: in brackets only before something that binds closer, as ** and a dot do."""


def _tight(value, closer=False):
    kinds = (_Loose, _Signed) if closer else _Loose
    return f"({value})" if isinstance(value, kinds) else value


def _text(value):
    if isinstance(value, tuple):
        return "(" + ", ".join(map(_text, value)) + ("," if len(value) == 1 else "") + ")"
    if isinstance(value, str):
        return '"' + value.encode("unicode_escape").decode("ascii").replace('"', '\\"') + '"'
    if isinstance(value, float):        # written out: the scripts' readers take no exponent
        text = format(decimal.Decimal(repr(value)), "f")
        return text if "." in text else text + ".0"
    return repr(value)


def _steps(raw):
    """Where each opcode is: {place: (opcode, argument, the next one's place)}, in order."""
    steps, at, extra = {}, 0, 0
    while at < len(raw):
        first, op, arg = at, raw[at], None
        at += 1
        if op >= 90:
            arg = raw[at] | raw[at + 1] << 8 | extra
            at += 2
        extra = arg << 16 if op == EXTENDED_ARG else 0
        steps[first] = (op, arg, at)
    return steps


class _Part(str):
    """One of the parts a value is taken into; they are told of together."""


class _Row(str):
    """The names on the left of a, b = ...: in brackets when it is one of such itself."""


POP_TOP, ROT_TWO, POP_BLOCK, END_FINALLY, EXTENDED_ARG = 1, 2, 87, 88, 143
JUMP_FORWARD, JUMP_IF_FALSE, JUMP_IF_TRUE, JUMP_ABSOLUTE = 110, 111, 112, 113
NAMED = (90, 91, 95, 96, 97, 105, 107)  # these write a name into the text
QUIET = ("@", "import ")                # what is on the stack and no statement


class _Body:
    """The lines of one code object. A branch, a loop and a try are read as the
    compiler lays them out; anything else is marked and passed over."""

    def __init__(self, code, room):
        self.code, self.steps, self.room = code, _steps(code.code), room
        self.order = list(self.steps)
        self.before = dict(zip(self.order[1:], self.order))
        self.globals = []
        self.ends = []                                  # of the loops begun, inside out

    def op(self, at):
        return self.steps[at][0] if at in self.steps else None

    def copies(self, op, arg, stack):
        """What a step writes once more: the values it takes, or a name."""
        if op in (92, 93):                              # each part names the whole
            return [arg * (8 + len(stack[-1]) if stack and isinstance(stack[-1], str) else 8)]
        count = {102: arg, 103: arg, 130: arg, 132: arg, 131: 1 + ((arg or 0) & 255) + 2 * (
            (arg or 0) >> 8)}.get(op, 3)
        named = [self.code.names[arg]] if op in NAMED else []
        return [4 + count, *(stack[-count:] if count else ()), *named]

    def branch(self, at, end, stack):
        """JUMP_IF_FALSE or _TRUE at `at`. Returns its lines and where to go on."""
        op, arg, after = self.steps[at]
        target = after + arg
        test = str(stack.pop() if stack else "?")
        self.room.take(test, 4)
        last = self.before.get(target)
        if target > end or target not in self.steps and target != len(self.code.code):
            return [f"# not read: {op}"], after
        body = self.steps[after][2] if self.op(after) == POP_TOP else after
        if op == JUMP_IF_FALSE and self.op(target) == ROT_TWO and stack:    # a < b < c
            middle = str(stack.pop())
            inner = [middle]
            out = self.block(body, target, inner)       # a longer chain jumps there too
            whole = str(inner[-1]) if inner else ""
            done = self.steps[self.steps[target][2]][2]
            if out or not test.endswith(middle) or not whole.startswith(middle):
                out.append("# not read: a chain of comparisons")
            stack.append(_Loose(test + whole[len(middle):]))
            return out, done
        if self.op(target) != POP_TOP:                  # "and", "or" inside an expression
            inner = []
            out = self.block(body, target, inner)
            word = "and" if op == JUMP_IF_FALSE else "or"
            stack.append(f"({test} {word} {inner[-1] if inner else '?'})")
            return out, target
        rest = self.steps[target][2]
        if self.op(last) == JUMP_ABSOLUTE and self.steps[last][1] <= at:
            loop_end = self.ends.pop() if self.ends else None
            return self.otherwise([f"while {test}:"] + self.inside(body, last), rest,
                                  loop_end, end)
        if op == JUMP_IF_TRUE:
            return [f"if not {test}:"] + self.inside(body, target), rest
        if self.op(last) != JUMP_FORWARD:
            return [f"if {test}:"] + self.inside(body, target), rest
        done = min(self.steps[last][2] + self.steps[last][1], end)
        out = [f"if {test}:"] + self.inside(body, last)
        other = self.block(rest, done, [])
        if other:
            top = [line for line in other if not line.startswith("\t")]
            if other[0].startswith("if ") and all(
                    line.startswith(("elif ", "else:")) for line in top[1:]):
                out += ["el" + other[0]] + other[1:]
            else:
                out += ["else:"] + ["\t" + line for line in other]
        return out, done

    def inside(self, at, end, stack=None):
        out = self.block(at, end, [] if stack is None else stack)
        self.room.take(*out)
        return ["\t" + line for line in out or ["pass"]]

    def otherwise(self, out, at, loop_end, end):
        """A loop's lines and, if it has one, its else: what is between its last
        POP_BLOCK, at `at`, and the place a break goes to."""
        if self.op(at) != POP_BLOCK or loop_end is None:
            return out, at
        at = self.steps[at][2]
        if at < loop_end <= end:
            return out + ["else:"] + self.inside(at, loop_end), loop_end
        return out, at

    def closing(self, at):
        """The END_FINALLY of the try whose handlers begin at `at`, past those inside."""
        depth = 0
        while at in self.steps:
            if self.op(at) == END_FINALLY:
                if not depth:
                    break
                depth -= 1
            depth += self.op(at) in (121, 122)
            at = self.steps[at][2]
        return at

    def loop(self, at, stack, end):
        """FOR_LOOP at `at`."""
        _, arg, after = self.steps[at]
        loop_end = self.ends.pop() if self.ends else None
        done = after + arg
        if stack:
            stack.pop()                                 # the count so far
        over = str(stack.pop()) if stack else "?"
        self.room.take(over, 4)
        body = self.block(after, self.before[done], ["@item"])
        name = body.pop(0)[:-len(" = @item")] if body and body[0].endswith(" = @item") else "?"
        return self.otherwise([f"for {name} in {over}:"] + ["\t" + x for x in body or ["pass"]],
                              done, loop_end, end)

    def attempt(self, at, end):
        """SETUP_EXCEPT or SETUP_FINALLY at `at`."""
        op, arg, after = self.steps[at]
        handler = after + arg
        if op == 122:
            stop = self.closing(handler)
            out = ["try:"] + self.inside(after, handler) + ["finally:"]
            return out + self.inside(handler, stop), self.steps[stop][2] if stop in self.steps else end
        leave = self.before[handler]                    # JUMP_FORWARD past the handlers
        out = ["try:"] + self.inside(after, leave)
        done = at = handler
        while at in self.steps and self.op(at) != END_FINALLY:
            kind, stack = "", ["@", "@", "@"]
            here = at
            while self.op(here) not in (POP_TOP, JUMP_IF_FALSE, None):
                here = self.steps[here][2]
            following = None
            if self.op(here) == JUMP_IF_FALSE:
                self.block(at, here, stack)
                kind = " " + str(stack.pop()).split(" exception ")[-1]
                following = self.steps[here][2] + self.steps[here][1]
                here = self.steps[self.steps[here][2]][2]
                stack = ["@", "@", "@"]
                stop = self.before[following]
            else:
                stop = self.before[self.closing(here)]
            body = self.block(here, stop, stack)
            if body and body[0].endswith(" = @"):       # except Error, caught
                caught = body.pop(0)[:-len(" = @")]
                kind += ", " + (f"({caught})" if ", " in caught else caught)
            out += [f"except{kind}:"] + ["\t" + line for line in body or ["pass"]]
            if self.op(stop) == JUMP_FORWARD:
                done = max(done, self.steps[stop][2] + self.steps[stop][1])
            at = self.steps[following][2] if following else self.steps[stop][2]
        after = self.steps[at][2] if at in self.steps else end
        if after < done <= end:
            out += ["else:"] + self.inside(after, done)
            after = done
        return out, after

    def block(self, at, end, stack):
        """The lines from one place to another; what is left over stays on `stack`."""
        code, out, names = self.code, [], []            # names: a = b = ..., so far

        def pop():
            return stack.pop() if stack else "?"

        def many(count):
            return [pop() for _ in range(count)][::-1]

        def assign(target, value):
            if isinstance(value, _Part):                # a, b = ...: with the last of them
                value.group[value.place] = f"({target})" if isinstance(target, _Row) else target
                self.room.take(1 + len(value.group) // 16)
                if None in value.group:
                    return
                self.room.take(str(value.whole), *value.group)
                row = ", ".join(value.group)
                row += "," if len(value.group) == 1 else ""
                return assign(f"[{row}]" if value.a_list else _Row(row), value.whole)
            names.append(target)
            if stack and stack[-1] is value and not str(value).startswith("@"):
                return                                  # DUP_TOP: another name comes
            out.append(" = ".join(names + [str(value)]))
            names.clear()

        def store(name, value):
            if isinstance(value, _Function):
                out.append(f"def {name}({value.signature()}):")
                out.extend(lines(value.code, "\t", self.room) or ["\tpass"])
            elif value != f"import {name}":
                assign(name, value)

        while at < end and at in self.steps:
            op, arg, after = self.steps[at]
            if op in (JUMP_IF_FALSE, JUMP_IF_TRUE):
                piece, at = self.branch(at, end, stack)
                out += piece
                continue
            if op == 114:                               # FOR_LOOP
                piece, at = self.loop(at, stack, end)
                out += piece
                continue
            if op in (121, 122):                        # SETUP_EXCEPT, SETUP_FINALLY
                piece, at = self.attempt(at, end)
                out += piece
                continue
            self.room.take(*self.copies(op, arg, stack))
            here, at = at, after
            if op == 120:                               # SETUP_LOOP
                self.ends.append(after + arg)
            elif op in (127, POP_BLOCK, END_FINALLY, EXTENDED_ARG, 82, JUMP_FORWARD):
                pass                    # line numbers, a loop's or a class's frame
            elif op == 100:                             # LOAD_CONST
                value = code.consts[arg]
                stack.append(value if isinstance(value, Code) else _text(value))
                self.room.take(stack[-1])
            elif op in (101, 116):                      # LOAD_NAME, LOAD_GLOBAL
                stack.append(code.names[arg])
            elif op == 124:                             # LOAD_FAST
                stack.append(code.varnames[arg])
            elif op == 105:                             # LOAD_ATTR
                stack.append(f"{_tight(pop(), True)}.{code.names[arg]}")
            elif op in (90, 97):                        # STORE_NAME, STORE_GLOBAL
                if op == 97 and code.names[arg] not in self.globals:
                    self.globals.append(code.names[arg])
                store(code.names[arg], pop())
            elif op == 125:                             # STORE_FAST
                store(code.varnames[arg], pop())
            elif op == 95:                              # STORE_ATTR
                owner = pop()
                assign(f"{owner}.{code.names[arg]}", pop())
            elif op == 60:                              # STORE_SUBSCR
                key, owner = pop(), pop()
                if isinstance(owner, _Dict) and stack[-2:-1] == [owner]:
                    owner.items.append((key, pop()))    # {key: ...}, still being made
                else:
                    assign(f"{owner}[{key}]", pop())
            elif op in (91, 126, 96, 61):               # DELETE_...
                if op == 61:
                    key = pop()
                    out.append(f"del {pop()}[{key}]")
                elif op == 96:
                    out.append(f"del {pop()}.{code.names[arg]}")
                else:
                    out.append(f"del {(code.varnames if op == 126 else code.names)[arg]}")
            elif op == 25:                              # BINARY_SUBSCR
                key = pop()
                stack.append(f"{_tight(pop(), True)}[{key}]")
            elif 30 <= op <= 33 or 40 <= op <= 43 or 50 <= op <= 53:    # slices
                high = pop() if op % 10 >= 2 else ""
                low = pop() if op % 2 else ""
                piece = f"{_tight(pop(), True)}[{low}:{high}]"
                if op < 40:
                    stack.append(piece)
                else:
                    assign(piece, pop()) if op < 50 else out.append(f"del {piece}")
            elif op in BINARY:
                right, left = pop(), pop()
                stack.append(f"({_tight(left, op == 19)} {BINARY[op]} {_tight(right)})")
            elif op in UNARY:
                value = f"{UNARY[op]}{pop() if op == 12 else _tight(pop())}"
                stack.append(_Loose(value) if op == 12 else _Signed(value))
            elif op == 13:                              # UNARY_CONVERT
                stack.append(f"`{pop()}`")
            elif op == 106:                             # COMPARE_OP
                right = pop()
                stack.append(_Loose(f"{_tight(pop())} {COMPARE[arg]} {_tight(right)}"))
            elif op == 102:                             # BUILD_TUPLE
                items = many(arg)
                stack.append("(" + ", ".join(map(str, items)) + ("," if arg == 1 else "") + ")")
            elif op == 103:                             # BUILD_LIST
                stack.append("[" + ", ".join(map(str, many(arg))) + "]")
            elif op == 104:                             # BUILD_MAP
                stack.append(_Dict(self.room))
            elif op in (92, 93):                        # UNPACK_TUPLE, UNPACK_LIST
                value, group = pop(), [None] * arg
                for i in reversed(range(arg)):
                    part = _Part(f"{value}[{i}]")
                    part.whole, part.group, part.place, part.a_list = value, group, i, op == 93
                    stack.append(part)
            elif op == 4:                               # DUP_TOP
                stack.append(stack[-1] if stack else "?")
            elif op == 2:                               # ROT_TWO
                stack[-2:] = stack[-2:][::-1]
            elif op == 3:                               # ROT_THREE
                if len(stack) >= 3:
                    stack[-3:] = [stack[-1], stack[-3], stack[-2]]
            elif op == 131:                             # CALL_FUNCTION
                named = [pop() for _ in range(2 * (arg >> 8))][::-1]
                args = [str(a) for a in many(arg & 255)]
                args += [f"{k.strip(chr(34))}={v}" for k, v in zip(named[::2], named[1::2])]
                called = pop()
                stack.append(called if isinstance(called, _Function)    # a class's body
                             else f"{called}({', '.join(args)})")
            elif op == POP_TOP:
                value = str(pop())
                if not value.startswith(QUIET):
                    out.append(value)
            elif op == 107:                             # IMPORT_NAME
                taken = []                              # IMPORT_FROM, one for each name
                while self.op(at) == 108:
                    taken.append(code.names[self.steps[at][1]])
                    self.room.take(taken[-1], 4)
                    at = self.steps[at][2]
                out.append(f"from {code.names[arg]} import {', '.join(taken)}" if taken
                           else f"import {code.names[arg]}")
                stack.append(f"import {code.names[arg].split('.')[0]}")
            elif op == 132:                             # MAKE_FUNCTION
                function = pop()
                stack.append(_Function(function, many(arg), self.room))
            elif op == 89:                              # BUILD_CLASS
                body, bases, name = pop(), pop(), pop()
                name = str(name).strip('"')
                out.append(f"class {name}{bases}:")
                if isinstance(body, _Function):
                    out.extend([line for line in lines(body.code, "\t", self.room)
                                if not line.startswith("\treturn")] or ["\tpass"])
                stack.append(f"import {name}")
            elif op == 80:
                out.append("break")
            elif op == JUMP_ABSOLUTE:
                out.append("continue")
            elif op == 71:                              # PRINT_ITEM
                out.append(f"print {pop()},")
            elif op == 72:                              # PRINT_NEWLINE
                out.append("print")
            elif op == 130:                             # RAISE_VARARGS
                out.append("raise " + ", ".join(map(str, many(arg))))
            elif op == 85:                              # EXEC_STMT
                spaces, names, text = pop(), pop(), pop()
                out.append(f"exec {text} in {names}, {spaces}")
            elif op == 83:                              # RETURN_VALUE
                value = pop()
                if value not in ("None", "?"):
                    out.append(f"return {value}")
                elif here != self.order[-1]:
                    out.append("return")
            else:
                out.append(f"# not read: {op}")
        return out


def lines(code, indent="", room=None):
    """The source lines of a code object, functions and classes inside it included."""
    body = _Body(code, room or _Room())
    out = body.block(0, len(code.code), [])
    if body.globals:
        out.insert(0, "global " + ", ".join(body.globals))
    body.room.take(*out)
    return [indent + line for line in out]


def source(path):
    """A .pyc file as source text."""
    try:
        return "\n".join(lines(load(path))) + "\n"
    except KeyError:
        raise ValueError(f"{path}: a jump to nowhere") from None


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.stdout.write(source(sys.argv[1]))


if __name__ == "__main__":
    main()
