#!/usr/bin/env python3
"""Read the game's compiled scripts (Python 1.5 .pyc) without running them.

    python tools/pyc15.py FILE.pyc

The game's ship and weapon files are straight lines of calls and assignments, and
most mods ship them compiled only. This gives those lines back as source text, for
scrape_bc.py and for comparing a mod with the game. What it cannot say as source
(a branch, a loop) becomes a comment "# not read: OPCODE", never a guess: the
lines around it are kept.
"""
import decimal
import struct
import sys

MAGIC = b"\x99\x4e\r\n"                 # Python 1.5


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


class _Function:
    def __init__(self, code):
        self.code = code


def _text(value):
    if isinstance(value, tuple):
        return "(" + ", ".join(map(_text, value)) + ("," if len(value) == 1 else "") + ")"
    if isinstance(value, str):
        return '"' + value.encode("unicode_escape").decode("ascii").replace('"', '\\"') + '"'
    if isinstance(value, float):        # written out: the scripts' readers take no exponent
        text = format(decimal.Decimal(repr(value)), "f")
        return text if "." in text else text + ".0"
    return repr(value)


def lines(code, indent=""):
    """The source lines of a code object, functions and classes inside it included."""
    out, stack, at, extra = [], [], 0, 0
    raw = code.code

    def emit(text):
        out.append(indent + text)

    def pop():
        return stack.pop() if stack else "?"

    def many(count):
        items = [pop() for _ in range(count)]
        return items[::-1]

    while at < len(raw):
        op = raw[at]
        at += 1
        arg = None
        if op >= 90:
            arg = raw[at] | raw[at + 1] << 8 | extra
            at += 2
        extra = 0
        if op == 143:                                   # EXTENDED_ARG
            extra = arg << 16
        elif op == 127:                                 # SET_LINENO
            stack.clear()
        elif op == 100:                                 # LOAD_CONST
            value = code.consts[arg]
            stack.append(value if isinstance(value, Code) else _text(value))
        elif op in (101, 116):                          # LOAD_NAME, LOAD_GLOBAL
            stack.append(code.names[arg])
        elif op == 124:                                 # LOAD_FAST
            stack.append(code.varnames[arg])
        elif op == 105:                                 # LOAD_ATTR
            stack.append(f"{pop()}.{code.names[arg]}")
        elif op in (90, 97, 125):                       # STORE_NAME, _GLOBAL, _FAST
            name = code.varnames[arg] if op == 125 else code.names[arg]
            value = pop()
            if isinstance(value, _Function):
                args = value.code.varnames[:value.code.argcount]
                emit(f"def {name}({', '.join(args)}):")
                out.extend(lines(value.code, indent + "\t"))
            elif value != f"import {name}":
                emit(f"{name} = {value}")
        elif op == 95:                                  # STORE_ATTR
            owner = pop()
            emit(f"{owner}.{code.names[arg]} = {pop()}")
        elif op == 60:                                  # STORE_SUBSCR
            key, owner = pop(), pop()
            emit(f"{owner}[{key}] = {pop()}")
        elif op == 25:                                  # BINARY_SUBSCR
            key = pop()
            stack.append(f"{pop()}[{key}]")
        elif op in BINARY:
            right = pop()
            stack.append(f"({pop()} {BINARY[op]} {right})")
        elif op == 11:                                  # UNARY_NEGATIVE
            stack.append(f"-{pop()}")
        elif op == 106:                                 # COMPARE_OP
            right = pop()
            stack.append(f"{pop()} {COMPARE[arg]} {right}")
        elif op == 102:                                 # BUILD_TUPLE
            items = many(arg)
            stack.append("(" + ", ".join(map(str, items)) + ("," if arg == 1 else "") + ")")
        elif op == 103:                                 # BUILD_LIST
            stack.append("[" + ", ".join(map(str, many(arg))) + "]")
        elif op == 104:                                 # BUILD_MAP
            stack.append("{}")
        elif op == 4:                                   # DUP_TOP
            stack.append(stack[-1] if stack else "?")
        elif op == 2:                                   # ROT_TWO
            stack[-2:] = stack[-2:][::-1]
        elif op == 3:                                   # ROT_THREE
            if len(stack) >= 3:
                stack[-3:] = [stack[-1], stack[-3], stack[-2]]
        elif op == 131:                                 # CALL_FUNCTION
            named = [pop() for _ in range(2 * (arg >> 8))][::-1]
            args = [str(a) for a in many(arg & 255)]
            args += [f"{k.strip(chr(34))}={v}" for k, v in zip(named[::2], named[1::2])]
            stack.append(f"{pop()}({', '.join(args)})")
        elif op == 1:                                   # POP_TOP
            value = pop()
            if not str(value).startswith("import "):
                emit(str(value))
        elif op == 107:                                 # IMPORT_NAME
            emit(f"import {code.names[arg]}")
            stack.append(f"import {code.names[arg].split('.')[0]}")
        elif op == 108:                                 # IMPORT_FROM
            emit(f"# imports {code.names[arg]}")
        elif op == 132:                                 # MAKE_FUNCTION
            function = pop()
            many(arg)
            stack.append(_Function(function))
        elif op == 89:                                  # BUILD_CLASS
            body, bases, name = pop(), pop(), pop()
            emit(f"# class {name}{bases}")
            stack.append(name.strip('"'))
        elif op == 83:                                  # RETURN_VALUE
            value = pop()
            if value not in ("None", "?"):
                emit(f"return {value}")
        elif op in (87, 88):                            # POP_BLOCK, END_FINALLY
            pass
        else:
            emit(f"# not read: {op}")
            stack.clear()
    return out


def source(path):
    """A .pyc file as source text."""
    return "\n".join(lines(load(path))) + "\n"


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.stdout.write(source(sys.argv[1]))


if __name__ == "__main__":
    main()
