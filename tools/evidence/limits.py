"""A run of the evidence tool takes no more than its share of the computer: the system
holds it to a size, and runs that read everything go one after another."""
import contextlib
import os
import sys
import time

LOCK = os.path.join(os.path.expanduser('~'), '.openbc', 'evidence.lock')


def cap(gigabytes):
    """From here on the system refuses this process, and each it starts, more memory than
    this: Python raises MemoryError. A thread that watches could not stop a long load.
    False where the system has no such limit."""
    size = int(gigabytes * 2 ** 30)
    if sys.platform != 'win32':
        try:
            import resource
            resource.setrlimit(resource.RLIMIT_AS, (size, resource.getrlimit(resource.RLIMIT_AS)[1]))
            return True
        except (ImportError, OSError, ValueError):     # macOS refuses this one
            return False
    import ctypes
    from ctypes import wintypes

    class Basic(ctypes.Structure):
        _fields_ = [('PerProcessUserTimeLimit', ctypes.c_int64), ('PerJobUserTimeLimit', ctypes.c_int64),
                    ('LimitFlags', wintypes.DWORD), ('MinimumWorkingSetSize', ctypes.c_size_t),
                    ('MaximumWorkingSetSize', ctypes.c_size_t), ('ActiveProcessLimit', wintypes.DWORD),
                    ('Affinity', ctypes.c_size_t), ('PriorityClass', wintypes.DWORD),
                    ('SchedulingClass', wintypes.DWORD)]

    class Extended(ctypes.Structure):
        _fields_ = [('BasicLimitInformation', Basic), ('IoInfo', ctypes.c_uint64 * 6),
                    ('ProcessMemoryLimit', ctypes.c_size_t), ('JobMemoryLimit', ctypes.c_size_t),
                    ('PeakProcessMemoryUsed', ctypes.c_size_t), ('PeakJobMemoryUsed', ctypes.c_size_t)]

    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.CreateJobObjectW.restype = wintypes.HANDLE
    kernel.CreateJobObjectW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
    kernel.GetCurrentProcess.restype = wintypes.HANDLE
    kernel.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
    kernel.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
    job = kernel.CreateJobObjectW(None, None)
    info = Extended()
    info.BasicLimitInformation.LimitFlags = 0x100          # a limit on each process's memory
    info.ProcessMemoryLimit = min(size, ctypes.c_size_t(-1).value)
    return bool(job and kernel.SetInformationJobObject(job, 9, ctypes.byref(info), ctypes.sizeof(info))
                and kernel.AssignProcessToJobObject(job, kernel.GetCurrentProcess()))


def _try_lock(file):
    try:
        if sys.platform == 'win32':
            import msvcrt
            file.seek(0)
            msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        return True
    except OSError:
        return False


@contextlib.contextmanager
def alone(path=LOCK, every=5, say=lambda words: print(words, file=sys.stderr, flush=True)):
    """Held while this run works; another waits here, small, until it is let go. The system
    lets it go when a process ends, however it ends."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'a+b') as file:
        told = False
        while not _try_lock(file):
            if not told:
                say('waiting for another evidence run to end')
                told = True
            time.sleep(every)
        try:
            yield
        finally:
            if sys.platform == 'win32':
                import msvcrt
                file.seek(0)
                msvcrt.locking(file.fileno(), msvcrt.LK_UNLCK, 1)
