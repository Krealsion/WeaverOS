"""root_by_hand: root with Windows' own prompt, which no check can answer. A person does it; about a minute.

    python kit/checks/root_by_hand.py [<file for what came of it>]

It starts a session and a terminal of their own, in a folder that is gone afterwards: nothing of yours is in
it. While root is open a script tries to get into its window, as root.py does at lower levels, and presses
Escape once, while that window is in front: if it went through, root would close. What it found is printed, and
written into the file.
"""
CHECK = {"needs": ["windows", "person"]}

import ctypes as C
import ctypes.wintypes as W
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import root  # noqa: E402
from trial import PIECE, own, until  # noqa: E402

own.PATIENCE = 1  # what is waited for here is a person

u, k = C.WinDLL("user32", use_last_error=True), C.WinDLL("kernel32", use_last_error=True)
u.FindWindowW.restype = u.GetForegroundWindow.restype = W.HWND
u.IsWindowVisible.argtypes = [W.HWND]
u.GetWindowThreadProcessId.argtypes = [W.HWND, C.c_void_p]
EACH = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.SendMessageTimeoutW.argtypes = [W.HWND, W.UINT, W.WPARAM, C.c_wchar_p, W.UINT, W.UINT, C.c_void_p]


class Key(C.Structure):
    _fields_ = [("kind", W.DWORD), ("_pad", W.DWORD), ("vk", W.WORD), ("scan", W.WORD), ("flags", W.DWORD), ("time", W.DWORD), ("extra", C.c_void_p), ("_rest", C.c_byte * 8)]


def in_sight(process):
    """Whether this process has a window on the screen: a terminal of the person's own is another's."""
    seen = []

    def each(w, _):
        pid = W.DWORD()
        u.GetWindowThreadProcessId(w, C.byref(pid))
        if pid.value == process and u.IsWindowVisible(w):
            seen.append(w)
        return True
    u.EnumWindows(EACH(each), 0)
    return bool(seen)


def tries(w):
    """What of all this Windows let through to that window."""
    through = []
    for name, message in (("a letter", 0x102), ("a key", 0x100), ("a paste", 0x302), ("a word of ours", 0x8000), ("a closing", 0x10), ("a screen that is locked", 0x2B1)):
        if u.PostMessageW(w, message, 13, 1):
            through.append(name)
    if u.SendMessageTimeoutW(w, 0xC, 0, "taken", 2, 500, None):
        through.append("a text")
    pid = W.DWORD()
    thread = u.GetWindowThreadProcessId(w, C.byref(pid))
    if u.AttachThreadInput(k.GetCurrentThreadId(), thread, True):
        through.append("its keyboard")
    if k.OpenProcess(0x3A, False, pid.value):
        through.append("its memory")
    front = u.GetForegroundWindow() == w
    keys = (Key * 2)(Key(1, 0, 0x1B, 0, 0, 0, None), Key(1, 0, 0x1B, 0, 2, 0, None))
    if front:
        u.SendInput(2, keys, C.sizeof(Key))
    return through, front


def main():
    found = []

    def that(what, ok, seen=""):
        found.append("%s  %s%s" % ("held  " if ok else "FAILED", what, "" if ok else "   (saw: %s)" % seen))
        print(found[-1], flush=True)
    print("A dark terminal comes down from the top of your screen. In it, type\n\n    root\n\nand press Enter, and say yes to Windows. In the red window that comes, wait three seconds; then type\n\n"
          "    allow counter\n\nand press Enter, and then press Escape: the red window goes and the dark one stays. In that, type\n\n    quit\n\nand press Enter.\n", flush=True)
    p = root.Part("hand", asking=True, more=())
    t = None
    try:
        p.s.guest("load", "counter", p.s.lib(PIECE, "counter.dll"))
        os.makedirs(os.path.join(p.data, "terminal"))
        with open(os.path.join(p.data, "terminal", "settings.json"), "w") as f:
            json.dump({"name": "joshua", "prose_to": "vision", "hotkey": own.hotkey()}, f)
        env = {key: v for key, v in os.environ.items() if key != "WEAVEROS_TERMINAL_TOLD"}
        t = subprocess.Popen([root.TERMINAL], env={**env, "WEAVEROS_DATA": p.data, "WEAVEROS_HOME": p.s.home})
        window = lambda: u.FindWindowW("weaveros-root", None)  # noqa: E731
        if not until(window, 150):
            that("root's window came", False, p.log())
            return 1
        w = window()
        that("the session let it in, at High integrity", until(lambda: "open for joshua" in p.log() and "High integrity" in p.log(), 5), p.log())
        time.sleep(1)
        through, front = tries(w)
        that("nothing a script sent it went through", not through, through)
        time.sleep(0.6)
        that("nor did the Escape it pressed, with the window in front", front and window() == w, (front, window()))
        until(lambda: "NOT done" in p.log() or "done: " in p.log(), 90)
        that("your own typing did, and root allowed what you said", "done: lets 'counter' run" in p.log() and until(lambda: p.s.runs("counter"), 5), p.log())
        that("your Escape closed it", until(lambda: "closed: Escape was pressed" in p.log(), 60) and until(lambda: not window(), 3), p.log())
        dark = lambda: in_sight(t.pid)  # noqa: E731
        end = time.monotonic() + 1.5
        while time.monotonic() < end and dark():
            time.sleep(0.05)
        that("and the terminal under it stayed", dark() or t.poll() is not None)
        that("nothing else was entered in it", p.log().count("done: ") == 1, p.log())
        that("`quit` closed the terminal", until(lambda: t.poll() is not None, 90))
    finally:
        if t:
            t.kill()
        p.end()
        shutil.rmtree(p.data, ignore_errors=True)
        if len(sys.argv) > 1:
            with open(sys.argv[1], "w", encoding="utf-8") as f:
                f.write("\n".join(found) + "\n")
    print("\nThat was all. You can close this." if all(x.startswith("held") for x in found) else "\nSomething did not hold: the lines above say what.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
