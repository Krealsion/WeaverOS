"""hold: programs started such that all of them can be ended, whatever they started, and no other; and how busy this PC
is. With a half for Windows and one for Linux, as kit/system.py has them.

What a program starts is held with it: by a job on Windows, by its session on Linux. What gets out, as the keeper does,
which must end with nobody, is known by the folder that was made for that one run: a path in it is the program's own, or
stands in its command line or, on Linux, in its environment."""
import itertools
import os
import re
import signal
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import system  # noqa: E402


def everybody():
    """{pid: its command line, and under it what else tells whose it is} of all that this account may ask about."""
    return _everybody_windows() if system.WINDOWS else _everybody_linux()


def ended(folder, seconds=15):
    """End every program that has a path in that folder about it, and those that they start meanwhile: what there were."""
    plain = lambda said: re.sub(r"[\\/]+", "/", said).lower()  # noqa: E731 - a path is written in more than one way
    mine = plain(folder + "/")  # and not one that only begins as this does: `linux` is no part of `linux-window`
    names, end = {}, time.monotonic() + seconds
    while time.monotonic() < end:
        there = {pid: said for pid, said in everybody().items() if mine in plain(said) and pid != os.getpid()}
        if not there:
            break
        for pid, said in there.items():
            names[pid] = said.split("\n")[0]
            _kill(pid)
        time.sleep(0.1)
    return list(names.values())


class Alive:
    """A file that is locked for as long as this process lives, and of which another can tell whether it is."""

    def __init__(self, path):
        self.f = open(path, "ab")
        self.mine = _lock(self.f)

    def close(self):
        self.f.close()


def start(args, env, log, cwd):
    """That program, held, and with no window that anybody sees."""
    return (_HeldWindows if system.WINDOWS else _HeldLinux)(args, env, log, cwd)


class Busy:
    """How much of this PC's processors is at work, from 0 to 1, over about the last second."""

    def __init__(self):
        self.before, self.at, self.said = _spent(), time.monotonic(), 0.0

    def now(self):
        if time.monotonic() - self.at > 0.7:  # over less than that it says little
            (was_idle, was_all), (idle, all_) = self.before, _spent()
            self.said = 1 - (idle - was_idle) / max(1, all_ - was_all)
            self.before, self.at = (idle, all_), time.monotonic()
        return self.said


def room():
    """How much memory a program can still ask for, in GB. A compiler that gets none ends in words that name none of this."""
    return _room() / (1 << 30)


# ---- Windows ----

if system.WINDOWS:
    import ctypes as C
    import ctypes.wintypes as W
    import msvcrt

    import apart

    k, nt = C.WinDLL("kernel32", use_last_error=True), C.WinDLL("ntdll")
    for f in ("CreateJobObjectW", "OpenProcess"):
        getattr(k, f).restype = W.HANDLE
    k.SetInformationJobObject.argtypes = [W.HANDLE, C.c_int, C.c_void_p, W.DWORD]
    k.QueryInformationJobObject.argtypes = [W.HANDLE, C.c_int, C.c_void_p, W.DWORD, C.c_void_p]
    k.QueryFullProcessImageNameW.argtypes = [W.HANDLE, W.DWORD, W.LPWSTR, C.POINTER(W.DWORD)]
    k.AssignProcessToJobObject.argtypes = [W.HANDLE, W.HANDLE]
    k.TerminateJobObject.argtypes = [W.HANDLE, W.UINT]
    k.TerminateProcess.argtypes = [W.HANDLE, W.UINT]
    k.WaitForSingleObject.argtypes = [W.HANDLE, W.DWORD]
    k.GetExitCodeProcess.argtypes = [W.HANDLE, C.POINTER(W.DWORD)]
    k.ResumeThread.argtypes = k.CloseHandle.argtypes = [W.HANDLE]
    nt.NtQueryInformationProcess.argtypes = [W.HANDLE, C.c_int, C.c_void_p, C.c_ulong, C.POINTER(C.c_ulong)]

    class _Limits(C.Structure):  # JOBOBJECT_EXTENDED_LIMIT_INFORMATION
        _fields_ = [("_t", C.c_int64 * 2), ("flags", W.DWORD), ("_s", C.c_size_t * 2), ("_n", W.DWORD), ("_a", C.c_size_t),
                    ("_p", W.DWORD * 2), ("_io", C.c_uint64 * 6), ("_m", C.c_size_t * 4)]

    class _Numbers(C.Structure):  # JOBOBJECT_BASIC_PROCESS_ID_LIST
        _fields_ = [("all", W.DWORD), ("here", W.DWORD), ("pids", C.c_size_t * 1000)]

    class _Memory(C.Structure):  # MEMORYSTATUSEX
        _fields_ = [("size", W.DWORD), ("load", W.DWORD)] + [(n, C.c_uint64) for n in ("_all", "_free", "_most", "left", "_a", "_v", "_e")]

    _one_at_a_time, _desks = threading.Lock(), itertools.count(1)

    class _HeldWindows:
        def __init__(self, args, env, log, cwd):
            self.job = k.CreateJobObjectW(None, None)
            k.SetInformationJobObject(self.job, 9, C.byref(_Limits(flags=0x2000)), C.sizeof(_Limits))  # it ends with its last handle
            # A desktop that is not shown, so that a window nobody thought of is seen by nobody. Its own, as each has only so
            # much room for what the programs on it have open.
            self.desktop = apart.Desktop("weaveros-test-%d-%d" % (os.getpid(), next(_desks)))
            s, p = apart._Startup(), apart._Process()
            block = "\0".join("%s=%s" % kv for kv in sorted(env.items(), key=lambda kv: kv[0].upper())) + "\0\0"
            with _one_at_a_time, open(log, "ab") as out, open(os.devnull, "rb") as none:  # what one is given, another that is started now would be given too
                for f in (out, none):
                    os.set_handle_inheritable(msvcrt.get_osfhandle(f.fileno()), True)
                s.cb, s.desktop, s.flags = C.sizeof(s), self.desktop.name, 0x100
                s.i, s.o = msvcrt.get_osfhandle(none.fileno()), msvcrt.get_osfhandle(out.fileno())
                s.e = s.o
                # Suspended, until the job holds it; with no console window, and so with no part in this one's Ctrl+C.
                if not k.CreateProcessW(None, C.create_unicode_buffer(subprocess.list2cmdline(args)), None, None, True, 0x4 | 0x400 | 0x08000000,
                                        C.create_unicode_buffer(block), cwd, C.byref(s), C.byref(p)):
                    raise OSError("%s could not be started: Windows' error %d" % (args[0], C.get_last_error()))
            self.process, self.pid = p.process, p.pid
            if not k.AssignProcessToJobObject(self.job, p.process):
                k.TerminateProcess(p.process, 1)
                raise OSError("%s could not be held: Windows' error %d" % (args[0], C.get_last_error()))
            k.ResumeThread(p.thread)
            k.CloseHandle(p.thread)

        def wait(self, seconds):
            """How it ended, or None when it did not within that."""
            if k.WaitForSingleObject(self.process, int(seconds * 1000)) != 0:
                return None
            code = W.DWORD()
            k.GetExitCodeProcess(self.process, C.byref(code))
            return code.value

        def end(self):
            """All of it, now: what of it still ran."""
            said, there = _Numbers(), everybody()
            k.QueryInformationJobObject(self.job, 3, C.byref(said), C.sizeof(said), None)
            left = [there.get(p, "").split("\n")[0] for p in said.pids[:said.here]]
            k.TerminateJobObject(self.job, 1)
            end = time.monotonic() + 15
            while time.monotonic() < end:  # its files are let go once it is gone
                k.QueryInformationJobObject(self.job, 3, C.byref(said), C.sizeof(said), None)
                if not said.here:
                    break
                time.sleep(0.02)
            k.CloseHandle(self.job)
            k.CloseHandle(self.process)
            self.desktop.close()
            return [x for x in left if x and "\\conhost.exe" not in x.lower()]  # Windows' own, one for each

    def _everybody_windows():
        out, name, line = {}, C.create_unicode_buffer(32768), C.create_string_buffer(66000)
        for pid in system.processes():
            h = k.OpenProcess(0x1000, False, pid)
            if not h:
                continue
            size, got = W.DWORD(len(name)), C.c_ulong()
            program, said = name.value if k.QueryFullProcessImageNameW(h, 0, name, C.byref(size)) else "", ""
            if nt.NtQueryInformationProcess(h, 60, line, len(line), C.byref(got)) == 0:  # its command line, as a UNICODE_STRING
                bytes_, at = C.c_ushort.from_buffer(line).value, C.c_void_p.from_buffer(line, 8).value
                said = C.string_at(at, bytes_).decode("utf-16-le", "replace")
            k.CloseHandle(h)
            out[pid] = said + "\n" + program
        return out

    def _kill(pid):
        h = k.OpenProcess(0x1 | 0x100000, False, pid)
        if h:
            k.TerminateProcess(h, 1)
            k.WaitForSingleObject(h, 5000)
            k.CloseHandle(h)

    def _lock(f):
        try:
            msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
            return True
        except OSError:
            return False

    def _room():
        m = _Memory(size=C.sizeof(_Memory))
        k.GlobalMemoryStatusEx(C.byref(m))
        return m.left  # with what it has on the disk for that

    def _spent():
        t = [W.FILETIME() for _ in range(3)]
        k.GetSystemTimes(*map(C.byref, t))
        idle, kernel, user = (x.dwHighDateTime << 32 | x.dwLowDateTime for x in t)
        return idle, kernel + user  # the kernel's has the idle in it


# ---- Linux ----

else:
    import fcntl

    class _HeldLinux:
        def __init__(self, args, env, log, cwd):
            with open(log, "ab") as out:
                self.p = subprocess.Popen(args, env=env, cwd=cwd, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, start_new_session=True)
            self.pid = self.p.pid

        def wait(self, seconds):
            try:
                return self.p.wait(seconds)
            except subprocess.TimeoutExpired:
                return None

        def end(self):
            left = [said.split("\n")[0] for pid, said in everybody().items() if pid != self.pid and _session(pid) == self.pid]
            for pid in [p for p in everybody() if _session(p) == self.pid]:
                _kill(pid)
            self.p.wait()
            return left

    def _session(pid):
        try:
            return os.getsid(pid)
        except OSError:
            return 0

    def _everybody_linux():
        out = {}
        for pid in system.processes():
            said = []
            for part in ("cmdline", "environ"):
                try:
                    with open("/proc/%d/%s" % (pid, part), "rb") as f:
                        said.append(f.read().replace(b"\0", b" ").replace(b"\n", b" ").decode("utf-8", "replace"))
                except OSError:
                    said.append("")  # it has ended, or is another account's
            out[pid] = "\n".join(said)
        return out

    def _kill(pid):
        try:
            os.kill(pid, signal.SIGKILL)
            os.waitpid(pid, 0)
        except OSError:
            pass  # it is no child of this one, or has gone

    def _lock(f):
        try:
            fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return True
        except OSError:
            return False

    def _room():
        with open("/proc/meminfo") as f:
            return next(int(line.split()[1]) * 1024 for line in f if line.startswith("MemAvailable:"))

    def _spent():
        with open("/proc/stat") as f:
            n = list(map(int, f.readline().split()[1:9]))
        return n[3] + n[4], sum(n)
