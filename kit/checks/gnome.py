"""gnome: the terminal and the session's dialog on GNOME itself, which most Linux desktops are. Its shell runs without a
screen, on a bus and in a home of its own, and gets its keys by its own interface for a hand from afar. What is tried is
what GNOME alone decides: which window has the keyboard, and which may come forward.

    python3 kit/checks/gnome.py [--port 7748] [--pictures <folder>]

It wants gnome-shell and python3-gi: apt install --no-install-recommends gnome-shell python3-gi
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import PIECE, PROGRAM, REPO, system, until  # noqa: E402

WEAVEROS = os.path.join(REPO, "build", "weaveros", "weaveros")
TAB, ENTER, CTRL, SHIFT = 15, 28, 29, 42
CODES = {**{letter: first + i for first, row in ((16, "qwertyuiop"), (30, "asdfghjkl"), (44, "zxcvbnm")) for i, letter in enumerate(row)}, " ": 57}


class Gnome:
    HANDS, SHELL = "org.gnome.Mutter.RemoteDesktop", "org.gnome.Shell"

    def __init__(self, size="1280x900"):
        from gi.repository import Gio, GLib
        self.GLib = GLib
        self.folder = tempfile.mkdtemp(prefix="weaveros-gnome-")
        home = os.path.join(self.folder, "home")
        self.env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY", "PULSE_SERVER")}
        self.env.update(XDG_RUNTIME_DIR=self.folder, HOME=home, XDG_CONFIG_HOME=home + "/.config", XDG_CACHE_HOME=home + "/.cache", XDG_DATA_HOME=home + "/.local/share", LIBGL_ALWAYS_SOFTWARE="1",
                        VK_DRIVER_FILES="/dev/null", XDG_CURRENT_DESKTOP="GNOME", XDG_SESSION_TYPE="wayland", GSETTINGS_BACKEND="keyfile", LANG="C.UTF-8")
        os.makedirs(home)
        address, pid = subprocess.run(["dbus-daemon", "--session", "--fork", "--print-address=1", "--print-pid=1"], env=self.env, capture_output=True, text=True).stdout.split()
        self.env["DBUS_SESSION_BUS_ADDRESS"], self.bus = address, int(pid)
        self.said = os.path.join(self.folder, "said.txt")
        with open(self.said, "wb") as said:
            self.shell = subprocess.Popen(["gnome-shell", "--headless", "--unsafe-mode", "--no-x11", "--virtual-monitor", size], env=self.env, stdin=subprocess.DEVNULL, stdout=said, stderr=said)
        found = lambda: [n for n in os.listdir(self.folder) if n.startswith("wayland-") and not n.endswith(".lock")]  # noqa: E731
        if not until(found, 30):
            raise RuntimeError("GNOME did not come up: " + open(self.said, errors="replace").read()[-800:])
        self.env["WAYLAND_DISPLAY"] = found()[0]
        self.line = Gio.DBusConnection.new_for_address_sync(address, Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, None, None)
        self.session = None
        until(self.takes_hands, 20)
        self.hand("Start")
        time.sleep(1)
        self.does("Main.overview.hide(); 1")
        self.key(SHIFT)  # there is a keyboard from its first key on
        time.sleep(0.8)

    def call(self, name, path, face, what, args=None):
        return self.line.call_sync(name, path, face, what, args, None, 0, 15000, None).unpack()

    def takes_hands(self):
        try:
            self.session = self.call(self.HANDS, "/org/gnome/Mutter/RemoteDesktop", self.HANDS, "CreateSession")[0]
        except self.GLib.Error:
            return False
        return True

    def hand(self, what, args=None):
        return self.call(self.HANDS, self.session, self.HANDS + ".Session", what, args)

    def does(self, code):
        """The shell's own language, which it takes from others in its unsafe mode alone."""
        ok, said = self.call(self.SHELL, "/org/gnome/Shell", self.SHELL, "Eval", self.GLib.Variant("(s)", (code,)))
        if not ok:
            raise RuntimeError(said)
        return json.loads(said) if said else None

    def key(self, code, *held):
        for down, keys in ((True, (*held, code)), (False, (code, *reversed(held)))):
            for each in keys:
                self.hand("NotifyKeyboardKeycode", self.GLib.Variant("(ub)", (each, down)))
                time.sleep(0.04)

    def type(self, words):
        for letter in words:
            self.key(CODES[letter])

    def front(self):
        """The title of the window that has the keyboard."""
        return self.does("(global.display.focus_window || {get_title: () => ''}).get_title()")

    def titles(self):
        return self.does("global.get_window_actors().map(a => a.meta_window.get_title())")

    def picture(self, to):
        self.call(self.SHELL + ".Screenshot", "/org/gnome/Shell/Screenshot", self.SHELL + ".Screenshot", "Screenshot", self.GLib.Variant("(bbs)", (False, False, os.path.abspath(to))))

    def end(self):
        self.shell.terminate()
        try:
            self.shell.wait(8)
        except subprocess.TimeoutExpired:
            self.shell.kill()
            self.shell.wait()
        os.kill(self.bus, 15)
        shutil.rmtree(self.folder, ignore_errors=True)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--port", type=int, default=7748)
    p.add_argument("--pictures", default="")
    a = p.parse_args()
    if system.WINDOWS:
        return print("gnome: there is none on Windows") or 2
    c = trial.Check()
    try:
        import gi  # noqa: F401
    except ImportError:
        gi = None
    if not shutil.which("gnome-shell") or not gi:
        c.that("GNOME can be tried here", False, "not installed: gnome-shell or python3-gi")
        return c.done()
    g, s = Gnome(), trial.Trial(a.port, "gnome", guests=("joshua", "vision", "ada"))
    data, more = s.home + ".data", []

    def shows(name):
        try:
            with open(os.path.join(data, name), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            return {}
    told, asks = (lambda: shows("told.json")), (lambda: shows("asked.json"))
    try:
        rows = json.loads(s.read("guests.json"))
        rows["guests"][0]["person"] = True
        s.write("guests.json", rows)
        os.makedirs(os.path.join(data, "terminal"))
        with open(os.path.join(data, "terminal", "settings.json"), "w") as f:
            json.dump({"name": "joshua", "prose_to": "vision"}, f)
        plain = dict(g.env, WEAVEROS_DATA=data, WEAVEROS_HOME=s.home)
        env = dict(plain, WEAVEROS_TERMINAL_TOLD=os.path.join(data, "told.json"), WEAVEROS_ASK_TOLD=os.path.join(data, "asked.json"))

        def begin(*words, env=env):
            more.append(subprocess.Popen(words, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
            return more[-1]

        def show():
            return subprocess.run([WEAVEROS, "--show"], env=env, capture_output=True, timeout=20).returncode
        s.proc = begin(PROGRAM, "--home", s.home, "--headless")
        until(lambda: os.path.exists(os.path.join(s.home, "door.json")), 20)
        t = begin(WEAVEROS, "--silent")
        c.that("the terminal comes up and has the keyboard", until(lambda: "connected" in told().get("standing", "") and g.front() == "WeaverOS", 15), (told(), g.titles()))
        time.sleep(0.5)
        g.type("status")
        until(lambda: "AskStatus" in told().get("row", ""), 5)
        g.key(ENTER)
        c.that("a line goes to the session and is answered", until(lambda: "guests connected: joshua" in told().get("said", ""), 5), told())

        # ---- a question, while the person types ----
        s.guest("load", "counter", s.lib(PIECE, "counter.so"))
        c.that("the dialog comes up over it with the keyboard", until(lambda: asks().get("ready") and "asks you" in g.front(), 10) and asks()["driver"] == "wayland", (g.titles(), g.front(), asks()))
        if a.pictures:
            time.sleep(0.5)
            g.picture(os.path.join(a.pictures, "gnome-asks.png"))
        g.key(TAB)
        g.key(ENTER)
        c.that("and is answered by the keyboard alone", until(lambda: s.runs("counter"), 5) and s.rules()["counter"]["may_run"], (asks(), s.rules()))
        c.that("after which the terminal has it again", until(lambda: g.front() == "WeaverOS", 3) and not told().get("line"), (g.front(), told().get("line")))

        # ---- the key that brings it up ----
        show()
        c.that("`--show` puts away the one in front", until(lambda: "WeaverOS" not in g.titles(), 5), g.titles())
        show()
        c.that("and brings it back, with the keyboard", until(lambda: g.front() == "WeaverOS", 5), (g.titles(), g.front()))
        begin(WEAVEROS, "--silent", "--run", "cat", env=plain)
        c.that("a program in a window of its own comes up over it", until(lambda: g.front() == "WeaverOS: cat", 10), g.front())
        time.sleep(1)
        show()
        c.that("and from behind that one `--show` brings the terminal to the front", until(lambda: g.front() == "WeaverOS", 5), g.front())
        if a.pictures:
            time.sleep(0.5)
            g.picture(os.path.join(a.pictures, "gnome-terminal.png"))
        t.terminate()
        c.that("it ends when the system asks", t.wait(8) == 0, t.returncode)
    finally:
        s.stop()
        for each in more:
            if each.poll() is None:
                each.kill()
            each.wait()
        g.end()
        shutil.rmtree(data, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
