#!/usr/bin/env python3
"""Where does a lab game wait? Samples the first thread of each stbc.exe and prints the
stacks it was found in most often, as module!export+offset. For finding what a game that
stalls is blocked in. It reads the game's memory and pauses the thread for a moment; it
changes nothing. Windows, with a 32-bit Python, as the farm's workers have; run it as the
user the games run as, or as an administrator.

    python stall_stack.py [--seconds 20] [--name stbc.exe] [--pid N]

The stack is guessed from every value on it that points just behind a call, so an old
entry may be among them; what stays the same from sample to sample is what counts.
"""
import argparse
import bisect
import collections
import ctypes
import os
import struct
import sys
import time

WAIT_DEEP = 0x3000          # bytes of stack read
SHOWN = 14                  # frames of a stack


def exports(path):
    """[(offset, name)] of a 32-bit DLL's exported functions, sorted."""
    try:
        with open(path, "rb") as f:
            data = f.read()
        pe = struct.unpack_from("<I", data, 0x3c)[0]
        count, size = struct.unpack_from("<H", data, pe + 6)[0], \
            struct.unpack_from("<H", data, pe + 20)[0]
        sections = [struct.unpack_from("<8sIIII", data, pe + 24 + size + 40 * i)
                    for i in range(count)]

        def at(rva):
            for _, virtual, start, raw, where in sections:
                if start <= rva < start + max(virtual, raw):
                    return where + rva - start
            raise ValueError("outside the file")

        table = struct.unpack_from("<I", data, pe + 24 + 96)[0]
        if not table:
            return []
        # Base, NumberOfFunctions, NumberOfNames, then where the three lists lie.
        _, _, names, addresses, pointers, ordinals = \
            struct.unpack_from("<6I", data, at(table) + 16)
        found = []
        for i in range(names):
            text = data[at(struct.unpack_from("<I", data, at(pointers) + 4 * i)[0]):]
            number = struct.unpack_from("<H", data, at(ordinals) + 2 * i)[0]
            offset = struct.unpack_from("<I", data, at(addresses) + 4 * number)[0]
            found.append((offset, text[:text.index(b"\0")].decode("ascii", "replace")))
        return sorted(found)
    except (OSError, ValueError, struct.error):
        return []


def name_of(address, modules, cache):
    """module!export+offset of an address inside one of modules [(base, size, name, path)]."""
    for base, size, name, path in modules:
        if base <= address < base + size:
            if path not in cache:
                cache[path] = exports(path)
            table, offset = cache[path], address - base
            i = bisect.bisect_right(table, (offset, "\U0010ffff")) - 1
            if i >= 0 and offset - table[i][0] < 0x4000:
                return f"{name}!{table[i][1]}+{offset - table[i][0]:#x}"
            return f"{name}+{offset:#x}"
    return None


def after_call(before):
    """Whether the bytes before an address end in a call."""
    return len(before) >= 6 and (before[-5] == 0xE8 or
                                 before[-6] == 0xFF and before[-5] == 0x15 or
                                 before[-2] == 0xFF and 0xD0 <= before[-1] <= 0xD7 or
                                 before[-3] == 0xFF and 0x50 <= before[-2] <= 0x57)


class Windows:
    def __init__(self):
        from ctypes import wintypes
        self.w = wintypes
        k = self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        for name in ("CreateToolhelp32Snapshot", "OpenProcess", "OpenThread"):
            getattr(k, name).restype = wintypes.HANDLE
        k.ReadProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p,
                                        ctypes.c_size_t, ctypes.c_void_p]
        for name in ("SuspendThread", "ResumeThread", "CloseHandle"):
            getattr(k, name).argtypes = [wintypes.HANDLE]
        k.GetThreadContext.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
        k.GetThreadTimes.argtypes = [wintypes.HANDLE] + [ctypes.c_void_p] * 4

    def walk(self, flags, of, kind, first, following):
        snapshot = self.k.CreateToolhelp32Snapshot(flags, of)
        entry = kind(size=ctypes.sizeof(kind))
        more = getattr(self.k, first)(snapshot, ctypes.byref(entry))
        while more:
            yield entry
            more = getattr(self.k, following)(snapshot, ctypes.byref(entry))
        self.k.CloseHandle(snapshot)

    def processes(self, name):
        w = self.w

        class Entry(ctypes.Structure):
            _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("pid", w.DWORD),
                        ("heap", ctypes.c_size_t), ("module", w.DWORD), ("threads", w.DWORD),
                        ("parent", w.DWORD), ("priority", w.LONG), ("flags", w.DWORD),
                        ("name", ctypes.c_wchar * 260)]
        return [e.pid for e in self.walk(2, 0, Entry, "Process32FirstW", "Process32NextW")
                if e.name.lower() == name.lower()]

    def modules(self, pid):
        w = self.w

        class Entry(ctypes.Structure):
            _fields_ = [("size", w.DWORD), ("module", w.DWORD), ("pid", w.DWORD),
                        ("use", w.DWORD), ("count", w.DWORD), ("base", ctypes.c_void_p),
                        ("bytes", w.DWORD), ("handle", w.HMODULE),
                        ("name", ctypes.c_wchar * 256), ("path", ctypes.c_wchar * 260)]
        return [(e.base, e.bytes, e.name.lower(), e.path)
                for e in self.walk(0x18, pid, Entry, "Module32FirstW", "Module32NextW")]

    def first_thread(self, pid):
        """A handle of the thread of the process that was made first."""
        w = self.w

        class Entry(ctypes.Structure):
            _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("thread", w.DWORD),
                        ("owner", w.DWORD), ("base", w.LONG), ("delta", w.LONG),
                        ("flags", w.DWORD)]
        best = None
        for e in self.walk(4, 0, Entry, "Thread32First", "Thread32Next"):
            if e.owner != pid:
                continue
            handle = self.k.OpenThread(0x0002 | 0x0008 | 0x0040, False, e.thread)
            times = [ctypes.c_uint64() for _ in range(4)]
            if handle and self.k.GetThreadTimes(handle, *[ctypes.byref(x) for x in times]):
                if not best or times[0].value < best[0]:
                    if best:
                        self.k.CloseHandle(best[1])
                    best = times[0].value, handle
                    continue
            if handle:
                self.k.CloseHandle(handle)
        return best and best[1]

    def read(self, process, address, length):
        buffer, got = ctypes.create_string_buffer(length), ctypes.c_size_t()
        self.k.ReadProcessMemory(process, address, buffer, length, ctypes.byref(got))
        return buffer.raw[:got.value]

    def stack(self, process, thread, look=None):
        """([the address it is at, return addresses guessed from its stack], what look said
        of those values while the thread was still paused and its memory as they say)."""
        context = (ctypes.c_uint32 * 179)()     # an x86 CONTEXT, 716 bytes
        context[0] = 0x10001                    # its control registers
        if self.k.SuspendThread(thread) == 0xFFFFFFFF:
            return [], None
        try:
            if not self.k.GetThreadContext(thread, context):
                return [], None
            at, pointer = context[46], context[49]      # Eip, Esp
            data, deep = b"", WAIT_DEEP
            while not data and deep >= 0x100:           # the stack may end before
                data = self.read(process, pointer, deep)
                data = data if len(data) == deep else b""
                deep //= 2
            values = [at, *struct.unpack(f"<{len(data) // 4}I", data[:len(data) // 4 * 4])]
            return values, look and look(values)
        finally:
            self.k.ResumeThread(thread)


def file_of(system, process, values):
    """The file an open that is under way asks for: the third argument of NtCreateFile and
    NtOpenFile is an OBJECT_ATTRIBUTES, whose third word points to the name. None where
    what lies there is not such a thing or not a file's name."""
    def words(address, count):
        data = system.read(process, address, 4 * count)
        return struct.unpack(f"<{count}I", data) if len(data) == 4 * count else None

    if len(values) < 5:
        return None
    attributes = words(values[4], 3)        # [at, return, argument 1, 2, 3]
    if not attributes or attributes[0] != 24:       # OBJECT_ATTRIBUTES.Length, 32 bits
        return None
    name = words(attributes[2], 2)
    if not name:
        return None
    length, room = name[0] & 0xFFFF, name[0] >> 16     # UNICODE_STRING
    if not length or length % 2 or length > min(room, 2048):
        return None
    data = system.read(process, name[1], length)
    if len(data) != length:
        return None
    try:
        text = data.decode("utf-16-le")
    except UnicodeDecodeError:
        return None
    return text if text.isprintable() and not set(text) & set('<>"|*') else None


def sample(seconds, pids, system, every=0.5, opens=None):
    """{pid: Counter of stacks}, a stack as a tuple of names. opens: a dict to fill with
    {pid: {file: [samples it was being opened in, most of them in a row]}}."""
    found, watched, cache = {}, [], {}
    for pid in pids:
        process = system.k.OpenProcess(0x0410, False, pid)     # read, and ask about
        thread = process and system.first_thread(pid)
        if thread:
            watched.append((pid, process, thread, system.modules(pid)))
            found[pid] = collections.Counter()
        else:
            print(f"{pid}: may not be looked into (error {ctypes.get_last_error()})")
    end, last = time.monotonic() + seconds, {}
    def asked_for(values, process, modules):
        """(whether an open is under way, the file it names)."""
        at = values and (name_of(values[0], modules, cache) or "")
        if not at or not at.split("!")[-1].startswith(("ZwCreateFile", "NtCreateFile",
                                                       "ZwOpenFile", "NtOpenFile")):
            return None
        return file_of(system, process, values)

    while watched and time.monotonic() < end:
        for pid, process, thread, modules in watched:
            values, name = system.stack(
                process, thread,
                opens is not None and (lambda v: asked_for(v, process, modules)) or None)
            if not values:
                continue
            frames = [name_of(values[0], modules, cache) or "?"]
            for value in values[1:]:
                text = name_of(value, modules, cache)
                if text and after_call(system.read(process, value - 6, 6)):
                    frames.append(text)
                    if len(frames) == SHOWN:
                        break
            found[pid][tuple(frames)] += 1
            if opens is None:
                continue
            row = last.get(pid)
            last[pid] = [name, row[1] + 1 if row and row[0] == name else 1]
            if name:
                one = opens.setdefault(pid, {}).setdefault(name, [0, 0])
                one[0] += 1
                one[1] = max(one[1], last[pid][1])
        time.sleep(every)
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seconds", type=float, default=20)
    ap.add_argument("--name", default="stbc.exe")
    ap.add_argument("--pid", type=int, action="append")
    ap.add_argument("--every", type=float, default=0.1, help="seconds between samples")
    args = ap.parse_args()
    if os.name != "nt" or sys.maxsize > 2 ** 32:
        sys.exit("needs Windows and a 32-bit Python")
    system = Windows()
    pids = args.pid or system.processes(args.name)
    if not pids:
        sys.exit(f"no {args.name} is running")
    opens = {}
    for pid, stacks in sample(args.seconds, pids, system, args.every, opens).items():
        total = sum(stacks.values())
        print(f"== {pid}: {total} samples")
        for frames, n in stacks.most_common(3):
            print(f" {n} of {total}:", *frames, sep="\n    ")
        for name, (n, row) in sorted(opens.get(pid, {}).items(), key=lambda x: -x[1][0])[:8]:
            print(f" being opened in {n} of {total}, {row * args.every:.1f} s or more at "
                  f"a stretch: {name}")


if __name__ == "__main__":
    main()
