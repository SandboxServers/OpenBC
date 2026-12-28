"""The processes of this machine with their command lines, without starting a shell for it:
{pid: {'pid', 'parent', 'name', 'cmd', 'since'}}. Windows, Linux and macOS."""
import os
import subprocess
import sys
import time

_known = {}     # (pid, created) -> command line: it never changes, so it is asked once


def _windows():
    import ctypes
    from ctypes import wintypes as w
    k, nt = ctypes.WinDLL('kernel32', use_last_error=True), ctypes.WinDLL('ntdll')

    class Entry(ctypes.Structure):
        _fields_ = [('size', w.DWORD), ('usage', w.DWORD), ('pid', w.DWORD), ('heap', ctypes.c_size_t),
                    ('module', w.DWORD), ('threads', w.DWORD), ('parent', w.DWORD), ('priority', w.LONG),
                    ('flags', w.DWORD), ('name', ctypes.c_wchar * 260)]

    class Text(ctypes.Structure):
        _fields_ = [('length', w.USHORT), ('room', w.USHORT), ('text', ctypes.c_void_p)]

    k.CreateToolhelp32Snapshot.restype = k.OpenProcess.restype = w.HANDLE
    k.CloseHandle.argtypes = [w.HANDLE]
    k.GetProcessTimes.argtypes = [w.HANDLE] + [ctypes.c_void_p] * 4
    k.Process32FirstW.argtypes = k.Process32NextW.argtypes = [w.HANDLE, ctypes.c_void_p]
    nt.NtQueryInformationProcess.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.ULONG, ctypes.c_void_p]
    snap, e, out = k.CreateToolhelp32Snapshot(2, 0), Entry(), {}
    e.size = ctypes.sizeof(e)
    buf = ctypes.create_string_buffer(70000)
    ok = k.Process32FirstW(snap, ctypes.byref(e))
    while ok:
        pid, cmd, since = e.pid, '', 0.0
        h = k.OpenProcess(0x1000, False, pid)           # query limited information
        if h:
            times = [ctypes.c_ulonglong() for _ in range(4)]
            if k.GetProcessTimes(h, *[ctypes.byref(t) for t in times]):
                since = times[0].value / 1e7 - 11644473600
            key = (pid, since)
            if key in _known:
                cmd = _known[key]
            elif nt.NtQueryInformationProcess(h, 60, buf, len(buf), None) == 0:     # its command line
                s = ctypes.cast(buf, ctypes.POINTER(Text)).contents
                cmd = _known[key] = ctypes.wstring_at(s.text, s.length // 2) if s.text else ''
            k.CloseHandle(h)
        out[pid] = {'pid': pid, 'parent': e.parent, 'name': e.name.lower(), 'cmd': cmd, 'since': since}
        ok = k.Process32NextW(snap, ctypes.byref(e))
    k.CloseHandle(snap)
    for key in [x for x in _known if x[0] not in out]:
        del _known[key]
    return out


def _linux():
    out, hz = {}, os.sysconf('SC_CLK_TCK')
    with open('/proc/stat') as f:
        boot = next(int(line.split()[1]) for line in f if line.startswith('btime'))
    for name in os.listdir('/proc'):
        if not name.isdigit():
            continue
        try:
            with open(f'/proc/{name}/stat', 'rb') as f:
                raw = f.read().decode('utf-8', 'replace')
            with open(f'/proc/{name}/cmdline', 'rb') as f:
                cmd = f.read().replace(b'\0', b' ').decode('utf-8', 'replace').strip()
        except OSError:
            continue
        comm = raw[raw.index('(') + 1:raw.rindex(')')]
        rest = raw[raw.rindex(')') + 2:].split()
        out[int(name)] = {'pid': int(name), 'parent': int(rest[1]), 'name': comm.lower(), 'cmd': cmd,
                          'since': boot + int(rest[19]) / hz}
    return out


def _ps():
    text = subprocess.run(['ps', '-axo', 'pid=,ppid=,etime=,command='], capture_output=True, text=True,
                          errors='replace', timeout=20).stdout
    out, now = {}, time.time()
    for line in text.splitlines():
        parts = line.split(None, 3)
        if len(parts) < 4:
            continue
        days, _, clock = parts[2].rpartition('-')
        sec = 0
        for p in clock.split(':'):
            sec = sec * 60 + int(p)
        out[int(parts[0])] = {'pid': int(parts[0]), 'parent': int(parts[1]), 'cmd': parts[3],
                              'name': os.path.basename(parts[3].split()[0]).lower(),
                              'since': now - sec - 86400 * int(days or 0)}
    return out


def processes():
    if os.name == 'nt':
        return _windows()
    return _linux() if sys.platform.startswith('linux') else _ps()


def ancestors(ps, p, depth=15):
    """The parents, nearest first. A parent younger than its child is a reused number."""
    for _ in range(depth):
        q = ps.get(p['parent'])
        if not q or q['since'] > p['since'] + 1 or q is p:
            return
        yield q
        p = q
