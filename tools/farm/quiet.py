"""Keep the games a worker starts silent: mute, in Windows's volume mixer, every audio
session of a program that lies in one of the worker's own folders. A lab copy's settings
have its sound off and the game opens a sound device all the same, so the settings alone
do not make it quiet. Other people's programs, and their games, are left as they are.

Windows only; stdlib only (COM through ctypes).
"""
import ctypes
import os
import threading
import time
from ctypes import wintypes

EVERY = 0.2     # seconds between looks: a new game is heard no longer than this
UNHEARD = 90    # seconds of flying without a game to mute before it is said

CLSID_ENUMERATOR = "BCDE0395-E52F-467C-8E3D-C4579291692E"
IID_ENUMERATOR = "A95664D2-9614-4F35-A746-DE8DB63617E6"
IID_MANAGER2 = "77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"
IID_CONTROL2 = "BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D"
IID_VOLUME = "87CE5498-68D6-44E5-9215-6DA47EF883D8"


class GUID(ctypes.Structure):
    _fields_ = [("a", wintypes.DWORD), ("b", wintypes.WORD), ("c", wintypes.WORD),
                ("d", ctypes.c_ubyte * 8)]


def guid(text):
    out = GUID()
    ctypes.oledll.ole32.CLSIDFromString("{" + text + "}", ctypes.byref(out))
    return out


def call(thing, index, types, *args):
    """Method number index of a COM object; raises OSError if it fails."""
    table = ctypes.cast(thing, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p)))[0]
    method = ctypes.WINFUNCTYPE(ctypes.HRESULT, ctypes.c_void_p, *types)(table[index])
    return method(thing, *args)


def release(thing):
    if thing:
        table = ctypes.cast(thing, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p)))[0]
        ctypes.WINFUNCTYPE(ctypes.c_ulong, ctypes.c_void_p)(table[2])(thing)


def got(thing, index, types, *args):
    """A method whose last argument is where it puts a COM object."""
    out = ctypes.c_void_p()
    call(thing, index, (*types, ctypes.POINTER(ctypes.c_void_p)), *args, ctypes.byref(out))
    return out


def image(pid):
    """The path of a process's program, "" if it may not be asked."""
    kernel = ctypes.windll.kernel32
    kernel.OpenProcess.restype = wintypes.HANDLE
    handle = kernel.OpenProcess(0x1000, False, pid)     # query limited information
    if not handle:
        return ""
    try:
        path = ctypes.create_unicode_buffer(1024)
        size = wintypes.DWORD(len(path))
        ok = kernel.QueryFullProcessImageNameW(wintypes.HANDLE(handle), 0, path,
                                               ctypes.byref(size))
        return path.value if ok else ""
    finally:
        kernel.CloseHandle(wintypes.HANDLE(handle))


def within(path, folders):
    """Whether the program at path lies in one of the folders."""
    path = os.path.normcase(os.path.abspath(path)) if path else ""
    # join: one separator at the end, also for a folder that is a drive's root.
    return any(path.startswith(os.path.join(os.path.normcase(os.path.abspath(x)), ""))
               for x in folders)


def sessions():
    """Every audio session of every output device that is in use, as COM objects the
    caller releases. The calling thread has initialised COM."""
    enumerator = ctypes.c_void_p()
    ctypes.oledll.ole32.CoCreateInstance(
        ctypes.byref(guid(CLSID_ENUMERATOR)), None, 23,
        ctypes.byref(guid(IID_ENUMERATOR)), ctypes.byref(enumerator))
    devices = None
    try:
        devices = got(enumerator, 3, (ctypes.c_int, wintypes.DWORD), 0, 1)  # render, active
        count = ctypes.c_uint()
        call(devices, 3, (ctypes.POINTER(ctypes.c_uint),), ctypes.byref(count))
        for number in range(count.value):
            device = manager = found = None
            try:
                device = got(devices, 4, (ctypes.c_uint,), number)
                manager = got(device, 3, (ctypes.POINTER(GUID), wintypes.DWORD,
                                          ctypes.c_void_p),
                              ctypes.byref(guid(IID_MANAGER2)), 23, None)
                found = got(manager, 5, ())
                many = ctypes.c_int()
                call(found, 3, (ctypes.POINTER(ctypes.c_int),), ctypes.byref(many))
                for index in range(many.value):
                    yield got(found, 4, (ctypes.c_int,), index)
            finally:
                for thing in (found, manager, device):
                    release(thing)
    finally:
        release(devices)
        release(enumerator)


def mute(folders):
    """Mute what plays from the folders; returns [(pid, was muted already)]."""
    out = []
    for session in sessions():
        control = volume = None
        try:
            control = got(session, 0, (ctypes.POINTER(GUID),),
                          ctypes.byref(guid(IID_CONTROL2)))
            pid = wintypes.DWORD()
            call(control, 14, (ctypes.POINTER(wintypes.DWORD),), ctypes.byref(pid))
            if not pid.value or not within(image(pid.value), folders):
                continue
            volume = got(session, 0, (ctypes.POINTER(GUID),),
                         ctypes.byref(guid(IID_VOLUME)))
            was = wintypes.BOOL()
            call(volume, 6, (ctypes.POINTER(wintypes.BOOL),), ctypes.byref(was))
            if not was.value:
                call(volume, 5, (wintypes.BOOL, ctypes.c_void_p), True, None)
            out.append((pid.value, bool(was.value)))
        except OSError:
            pass        # a session that ended while it was looked at
        finally:
            for thing in (volume, control, session):
                release(thing)
    return out


class Muter(threading.Thread):
    """Mutes the games of the folders for as long as the program runs. ok is False once
    Windows could not be asked, and why says so: then no game is to be started."""

    def __init__(self, folders, log=print, flying=lambda: False):
        super().__init__(daemon=True)
        self.folders, self.log, self.flying = folders, log, flying
        self.since = None       # fights run and no game's sound has been found since
        self.told = False
        self.ok, self.why = False, "not looked yet"
        self.looked = threading.Event()

    def heard(self, found, now):
        """Say once if fights run for long and no sound of their games is found to mute:
        then either they have none, or the folders do not match them."""
        if found or not self.flying():
            self.since, self.told = None, False
            return
        self.since = self.since or now
        if not self.told and now - self.since > UNHEARD:
            self.told = True
            self.log(f"fights have run for {UNHEARD} s and no game of theirs was found to "
                     f"mute in the {len(self.folders())} lab folders: they may be heard")

    def run(self):
        try:
            ctypes.oledll.ole32.CoInitializeEx(None, 0)
        except OSError as error:
            self.why = str(error)
            self.looked.set()
            return
        while True:
            try:
                self.heard(mute(self.folders()), time.monotonic())
                self.ok, self.why = True, ""
            except OSError as error:
                if self.ok or not self.looked.is_set():
                    self.log(f"cannot mute games: {error}")
                self.ok, self.why = False, str(error)
            self.looked.set()
            time.sleep(EVERY)
