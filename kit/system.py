"""system: what the kit asks of the system it runs on, with a half for Windows and one for Linux. What is the
same on both stands where it is used, and nothing else in the kit asks which of the two it is on."""

import os
import re
import subprocess
import sys

WINDOWS = os.name == "nt"
#: For a program that would open a window of its own while it works.
NO_WINDOW = {"creationflags": 0x08000000} if WINDOWS else {}


def name():
    """This system, as a report says it."""
    import platform
    if WINDOWS:
        return "Windows %s" % platform.version()
    try:
        return platform.freedesktop_os_release()["PRETTY_NAME"]
    except (OSError, KeyError):
        return "Linux " + platform.release()


def program(name):
    """What a program of ours is called as a file."""
    return name + ".exe" if WINDOWS else name


def library(name):
    """What a library is called as a file: a piece, a weave or a core."""
    return name + (".dll" if WINDOWS else ".so")


def is_library(file):
    return file.lower().endswith(library(""))


def private_folder(folder):
    """That folder, and those above it that are not there yet, made so that no other account looks into them: what is
    said, done and kept in them is this one's. On Windows a person's own folder sees to that; on Linux many a system
    lets every account read there."""
    before = None if WINDOWS else os.umask(0o077)
    try:
        os.makedirs(folder, exist_ok=True)
    finally:
        if before is not None:
            os.umask(before)


def made_private(path, text):
    """Written so that no other account can read it, not for a moment. On Windows that is what the folder it goes
    into says, and a person's own folder says so; on Linux a file says it of itself."""
    private_folder(os.path.dirname(os.path.abspath(path)))
    beside = "%s.%d.next" % (path, os.getpid())
    with open(os.open(beside, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    os.replace(beside, path)


# ---- processes ----

def processes():
    """{pid: (parent pid, its program's name in small letters)} of this machine, now."""
    return _windows_processes() if WINDOWS else _linux_processes()


def _linux_processes():
    out = {}
    for name in os.listdir("/proc"):
        if not name.isdigit():
            continue
        try:
            with open("/proc/%s/stat" % name, encoding="utf-8", errors="replace") as f:
                said = f.read()
        except OSError:
            continue  # it ended meanwhile
        # 12 (its name) S 1 ...: and a name may hold anything, a bracket too.
        end = said.rindex(")")
        state, parent = said[end + 2:].split()[:2]
        if state not in "ZX":  # one that has ended, and only waits for its parent to look, runs no more
            out[int(name)] = (int(parent), said[said.index("(") + 1:end].lower())
    return out


def _windows_processes():
    import ctypes
    import ctypes.wintypes as wt

    class Entry(ctypes.Structure):  # PROCESSENTRY32W
        _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD), ("th32ProcessID", wt.DWORD),
                    ("th32DefaultHeapID", ctypes.c_void_p), ("th32ModuleID", wt.DWORD),
                    ("cntThreads", wt.DWORD), ("th32ParentProcessID", wt.DWORD),
                    ("pcPriClassBase", ctypes.c_long), ("dwFlags", wt.DWORD),
                    ("szExeFile", ctypes.c_wchar * 260)]
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateToolhelp32Snapshot.restype = wt.HANDLE
    snap = k.CreateToolhelp32Snapshot(0x2, 0)
    out = {}
    e = Entry()
    e.dwSize = ctypes.sizeof(e)
    ok = k.Process32FirstW(snap, ctypes.byref(e))
    while ok:
        out[e.th32ProcessID] = (e.th32ParentProcessID, e.szExeFile.lower())
        ok = k.Process32NextW(snap, ctypes.byref(e))
    k.CloseHandle(snap)
    return out


def who_listens(port):
    """Who listens on this port of this machine's own address, as the system tells it of any account's program: on Windows
    the number of the process, on Linux the number of the account. None when nobody does, or it cannot be told."""
    return _windows_listener(port) if WINDOWS else _linux_listener(port)


def who_took(connection):
    """Who has the other end of this connection of ours to this machine: a process on Windows, an account on Linux, as
    above. None when nobody took it within two seconds, or it cannot be told."""
    port, own = connection.getpeername()[1], connection.getsockname()[1]
    if WINDOWS:  # whose the listener is, also before it has taken it
        return next((process for address, here, there, process in _windows_sockets(4) if (here, there) == (port, own) and address == b"\x7f\0\0\1" and process), None)
    import time
    for tries in range(400):  # until a program has taken it, it is nobody's: a session does at once
        if tries:
            time.sleep(0.005)
        for address, here, there, state, account, number in _linux_sockets():
            if state != "0A" and (here, there) == (port, own) and number != "0":
                return account
    return None


def _linux_sockets():
    """(address, port, the other end's port, state, account, the number that Linux gives it) of each socket of TCP."""
    for table in ("/proc/net/tcp", "/proc/net/tcp6"):
        try:
            with open(table, encoding="ascii") as f:
                rows = [line.split() for line in f][1:]
        except OSError:
            continue
        for row in rows:
            address, _, port = row[1].partition(":")
            yield address, int(port, 16), int(row[2].partition(":")[2], 16), row[3], int(row[7]), row[9]


def _linux_listener(port):
    here = ("0100007F", "0" * 8, "0" * 32, "0" * 16 + "FFFF00000100007F")  # 127.0.0.1, all of them, and both once more in IPv6's
    return next((account for address, own, _, state, account, _ in _linux_sockets() if state == "0A" and own == port and address in here), None)


def _windows_sockets(which):
    """(address, port, the other end's port, process) of those that listen (3) or those that are connected (4)."""
    import ctypes
    import socket
    import struct
    ask, size, room = ctypes.WinDLL("iphlpapi").GetExtendedTcpTable, ctypes.c_ulong(0), None
    for _ in range(6):  # it may have grown since it was asked how large it is
        room = ctypes.create_string_buffer(size.value + 4096)
        size.value = len(room)
        got = ask(room, ctypes.byref(size), False, socket.AF_INET, which, 0)
        if got != 122:  # ERROR_INSUFFICIENT_BUFFER
            break
    if got == 0:
        for n in range(struct.unpack_from("<I", room)[0]):  # MIB_TCPROW_OWNER_PID: state, address, port, its peer's two, process
            address, port, there, process = struct.unpack_from("<4x4sI4xII", room, 4 + n * 24)
            yield address, socket.ntohs(port & 0xFFFF), socket.ntohs(there & 0xFFFF), process


def _windows_listener(port):
    at = {address: process for address, here, _, process in _windows_sockets(3) if here == port}
    return at.get(b"\x7f\0\0\1", at.get(b"\0\0\0\0"))  # who comes to 127.0.0.1 is given to the first, whoever listens on all


def began(pid):
    """When this process began, as Windows has it, to a part of a second that no later one with its number shares: as the
    session writes it of itself (core/door). It is told of any account's, in the list that the Task Manager's is made of.
    None when there is none."""
    import ctypes
    import struct
    size, got = 1 << 20, 0xC0000004
    while got == 0xC0000004 and size < 1 << 26:  # STATUS_INFO_LENGTH_MISMATCH: there are more than that
        room = ctypes.create_string_buffer(size)
        got = ctypes.WinDLL("ntdll").NtQuerySystemInformation(5, room, size, None) & 0xFFFFFFFF
        size *= 2
    at, wide = 0, ctypes.sizeof(ctypes.c_void_p) == 8
    while got == 0:
        # SYSTEM_PROCESS_INFORMATION: how far it is to the next, when it began, and its number.
        after, when, number = struct.unpack_from("<I", room, at)[0], struct.unpack_from("<q", room, at + 32)[0], struct.unpack_from("<Q" if wide else "<I", room, at + (80 if wide else 68))[0]
        if number == pid:
            return str(when)
        if after == 0:
            return None
        at += after
    return None


def ours(pid):
    """Whether this process is one of the account that asks. Windows opens no other's to it."""
    import ctypes
    k, a = ctypes.WinDLL("kernel32"), ctypes.WinDLL("advapi32")
    k.OpenProcess.restype = k.GetCurrentProcess.restype = ctypes.c_void_p

    def user(process):
        token, room, size = ctypes.c_void_p(), ctypes.create_string_buffer(512), ctypes.c_ulong()
        if not process or not a.OpenProcessToken(ctypes.c_void_p(process), 8, ctypes.byref(token)):  # TOKEN_QUERY
            return None
        ok = a.GetTokenInformation(token, 1, room, len(room), ctypes.byref(size))  # TokenUser: where its SID is, in the same room
        k.CloseHandle(token)
        return (room, ctypes.c_void_p.from_buffer(room)) if ok else None
    process = k.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
    mine, its = user(k.GetCurrentProcess()), user(process)
    if process:
        k.CloseHandle(ctypes.c_void_p(process))
    return bool(mine and its and a.EqualSid(mine[1], its[1]))


def account_name(number):
    """What an account is called."""
    try:
        import pwd
        return pwd.getpwuid(number).pw_name
    except (ImportError, KeyError):
        return "number %d" % number


def start_apart(args):
    """This Python with these words, in a process that goes on when whoever asked has ended. What came of it, in words:
    also when it may not, as what holds them does not let go."""
    return _windows_apart(args) if WINDOWS else _linux_apart(args)


def _windows_apart(args):
    """As any program starts another, out of the job it is held in where that lets go. An agent's own program may hold on
    to all that is started in it: then this ends with that program, at the latest."""
    quiet = os.path.join(os.path.dirname(sys.executable), "pythonw.exe")
    line, n = [quiet if os.path.isfile(quiet) else sys.executable, *args], subprocess.DEVNULL
    flags = 0x00000008 | 0x00000200  # with no console, and no Ctrl+C from this one's
    for more, words in ((0x01000000, ""), (0, ", and ends with what started it at the latest")):  # CREATE_BREAKAWAY_FROM_JOB
        try:
            return "0 %d%s" % (subprocess.Popen(line, stdin=n, stdout=n, stderr=n, close_fds=True, env=_windows_environment(), cwd=os.path.expanduser("~"), creationflags=flags | more).pid, words)
        except PermissionError as e:
            why = e
    return "1 %s" % why


def _windows_environment():
    """The person's own, as Windows has it, and not what this program was given: an agent's has words in it that are for
    that agent alone."""
    import ctypes
    from ctypes import wintypes
    k, env, user = ctypes.windll.kernel32, ctypes.windll.userenv, ctypes.windll.advapi32
    k.GetCurrentProcess.restype = wintypes.HANDLE
    token, block, out = wintypes.HANDLE(), ctypes.c_void_p(), {}
    if not user.OpenProcessToken(wintypes.HANDLE(k.GetCurrentProcess()), 0x0008 | 0x0002, ctypes.byref(token)):
        return None
    try:
        if not env.CreateEnvironmentBlock(ctypes.byref(block), token, False):
            return None
        at = block.value
        while row := ctypes.wstring_at(at):
            name, _, value = row[1:].partition("=")
            out[row[0] + name] = value
            at += 2 * (len(row) + 1)
        env.DestroyEnvironmentBlock(block)
        return out
    finally:
        k.CloseHandle(token)


def _linux_apart(args):
    """By the person's own systemd; where there is none, in a session of its own, its parent gone at once."""
    try:
        got = subprocess.run(["systemd-run", "--user", "--collect", "--quiet", "--", sys.executable, *args],
                             capture_output=True, text=True, stdin=subprocess.DEVNULL)
        if got.returncode == 0:
            return "0 by systemd"
    except OSError:
        pass
    between = subprocess.run([sys.executable, "-c", "import subprocess, sys\nn = subprocess.DEVNULL\n"
                              "print(subprocess.Popen(sys.argv[1:], stdin=n, stdout=n, stderr=n, start_new_session=True).pid)",
                              sys.executable, *args], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    return "%d %s" % (between.returncode, (between.stdout or between.stderr).strip())


def is_apart(pid):
    """Whether this process, which was started from here, ends with nobody: on Windows it is in no job, on Linux in a
    session of its own, and not in this one's part of systemd's tree where that has parts."""
    if not WINDOWS:
        def part(of):
            with open("/proc/%s/cgroup" % of) as f:
                return f.read()
        try:
            return os.getsid(pid) != os.getsid(0) and (part(pid) != part("self") or not os.path.isdir("/run/systemd/system"))
        except OSError:
            return False
    import ctypes
    import ctypes.wintypes as wt
    k = ctypes.WinDLL("kernel32")
    k.OpenProcess.restype = wt.HANDLE
    h = k.OpenProcess(0x1000, False, pid)
    inside = wt.BOOL()
    ok = h and k.IsProcessInJob(h, None, ctypes.byref(inside))
    if h:
        k.CloseHandle(h)
    return bool(ok) and not inside.value


def say_into(inbox, words):
    """Put these bytes into another program's inbox, by the name it handed out: a pipe on Windows, a socket on Linux.
    What goes wrong is an OSError. So is that another account's program has that name: whoever it was handed out by may
    be gone, and there is a secret among the words."""
    if WINDOWS:
        import ctypes
        import msvcrt
        with open(inbox, "r+b", buffering=0) as f:
            its = ctypes.c_ulong()
            if not ctypes.WinDLL("kernel32").GetNamedPipeServerProcessId(ctypes.c_void_p(msvcrt.get_osfhandle(f.fileno())), ctypes.byref(its)) or not ours(its.value):
                raise PermissionError("it is no program of this account that has the inbox now")
            f.write(words)
        return
    import socket
    import struct
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(10)
        s.connect(inbox)
        if struct.unpack("iII", s.getsockopt(socket.SOL_SOCKET, socket.SO_PEERCRED, 12))[1] != os.getuid():
            raise PermissionError("it is no program of this account that has the inbox now")
        s.sendall(words)


# ---- a terminal ----

def console():
    """The terminal this runs in, each key as it is pressed, and put back as it was: `with console() as c`, and then
    `c.listen(tell)`, which tells ("keys", letters) from a thread of its own."""
    return _WindowsConsole() if WINDOWS else _LinuxConsole()


class _Screen:
    def __enter__(self):
        self.take()
        sys.stdout.write("\x1b[?1049h\x1b[?25l")
        return self

    def __exit__(self, *_):
        sys.stdout.write("\x1b[m\x1b[?25h\x1b[?1049l")
        sys.stdout.flush()
        self.give_back()

    def listen(self, tell):
        import threading
        threading.Thread(target=self.reads, args=(tell,), daemon=True).start()


class _WindowsConsole(_Screen):
    def take(self):
        import ctypes
        self.c, self.k = ctypes, ctypes.WinDLL("kernel32", use_last_error=True)
        k = self.k
        k.GetStdHandle.restype = ctypes.c_void_p
        self.sides = [(ctypes.c_void_p(k.GetStdHandle(-10)), lambda m: m & ~0x16 | 0x201), (ctypes.c_void_p(k.GetStdHandle(-11)), lambda m: m | 0x5)]
        self.was = []
        for h, how in self.sides:
            m = ctypes.c_ulong()
            if not k.GetConsoleMode(h, ctypes.byref(m)):
                raise OSError("this is no console")
            self.was.append(m.value)
            k.SetConsoleMode(h, how(m.value))

    def reads(self, tell):
        text, n = self.c.create_unicode_buffer(256), self.c.c_ulong()
        while self.k.ReadConsoleW(self.sides[0][0], text, 255, self.c.byref(n), None):
            tell(("keys", text[:n.value]))

    def give_back(self):
        for (h, _how), m in zip(self.sides, self.was):
            self.k.SetConsoleMode(h, m)


class _LinuxConsole(_Screen):
    def take(self):
        import termios
        import tty
        self.termios, self.keys = termios, sys.stdin.fileno()
        self.was = termios.tcgetattr(self.keys)
        tty.setcbreak(self.keys)  # Ctrl+C is Ctrl+C still

    def reads(self, tell):
        import codecs
        letters = codecs.getincrementaldecoder("utf-8")("replace")  # a letter may come in two halves
        while True:
            some = os.read(self.keys, 1024)
            if not some:
                return
            tell(("keys", letters.decode(some)))

    def give_back(self):
        self.termios.tcsetattr(self.keys, self.termios.TCSADRAIN, self.was)


# ---- Claude Code ----

def newest_claude():
    """The newest of the Claude Codes that Claude's desktop app keeps on Windows, else the one on the PATH; else
    None. Never claude.cmd: what a wake says would pass through a shell."""
    import glob
    import shutil
    if not WINDOWS:
        return shutil.which("claude")
    found = glob.glob(os.path.join(glob.escape(os.environ.get("LOCALAPPDATA") or os.path.expanduser("~")), "Claude-Data", "*", "claude-code", "*", "*", "claude.exe"))

    def version(path):
        return [int(n) for n in re.findall(r"\d+", path.replace("\\", "/").split("/")[-3])]
    return max(found, key=version) if found else shutil.which("claude.exe")
