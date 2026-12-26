"""try_installer: the installer's whole life on this account: put in, opened, a newer one over it while all runs, back, mended,
taken out. Whoever makes a release runs it on the files in dist/:

    python release/windows/try_installer.py dist/weaveros-<v>-windows-x64-setup.exe --newer <another version's, with a file less>

It really installs, with no window, for the account that it runs in: into a folder with blanks and umlauts that it makes,
and with a data folder of its own, so that nobody's WeaverOS is touched. It writes down first what an installer may change in
that account (its start menu, its PATH, what starts at the sign-in, what is installed), and says at the end whether all of
it is as it was. It refuses to begin where WeaverOS is installed. The terminal is opened on a desktop that is not shown.

When a virus scanner takes one of the programs away, it stops there and says so: that is for a person to look at.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import winreg

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(REPO, "kit", "checks"))
import apart  # noqa: E402
from trial import Check, build_of, until  # noqa: E402

ID = "{6B0F6E0E-6E0B-4C0B-9A53-7B1C3C6C2B51}_is1"
UNINSTALL = r"Software\Microsoft\Windows\CurrentVersion\Uninstall"
RUN = r"Software\Microsoft\Windows\CurrentVersion\Run"
STARTUP = r"Programs\Startup\WeaverOS.lnk"
QUIET = {"creationflags": 0x08000000}


def key(path):
    """The values of a key of this account, with their kinds."""
    out = {}
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, path) as k:
            for i in range(winreg.QueryInfoKey(k)[1]):
                name, value, kind = winreg.EnumValue(k, i)
                out[name] = (value, kind)
    except OSError:
        pass
    return out


def keys(path):
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, path) as k:
            return sorted(winreg.EnumKey(k, i) for i in range(winreg.QueryInfoKey(k)[0]))
    except OSError:
        return []


def files(folder):
    return sorted(os.path.relpath(os.path.join(d, n), folder) for d, _, names in os.walk(folder) for n in names)


def account():
    """What an installer may change in it."""
    menu, programs = os.path.join(os.environ["APPDATA"], r"Microsoft\Windows\Start Menu"), os.path.join(os.environ["LOCALAPPDATA"], "Programs")
    desk = key(r"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders").get("Desktop", (r"%USERPROFILE%\Desktop", 0))[0]
    ours = lambda names: [n for n in names if "weaveros" in n.lower() and "(rel-" not in n]  # noqa: E731 others are put in meanwhile
    return {"path": key("Environment").get("Path"), "run": key(RUN), "installed": keys(UNINSTALL), "menu": ours(files(menu)),
            "desktop": sorted(os.listdir(os.path.expandvars(desk))) if os.path.isdir(os.path.expandvars(desk)) else [],
            "programs": sorted(os.listdir(programs)) if os.path.isdir(programs) else [], "software": keys("Software")}


def quit(t):
    t.type("quit"), t.until(lambda: t.row().startswith("quit")), t.key(apart.ENTER), t.until(lambda: not t.running(), 8)


def scanner_said(since):
    """What Windows' own virus scanner has written down since then, about any of our programs."""
    r = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-MpThreatDetection -ErrorAction SilentlyContinue | Where-Object { $_.InitialDetectionTime -gt (Get-Date).AddSeconds(-%d) } | ForEach-Object { $_.Resources }" % (time.time() - since + 1)],
                       capture_output=True, text=True, **QUIET)
    return [line for line in r.stdout.splitlines() if "weaveros" in line.lower() or "living-" in line.lower()]


class Life:
    """One installed WeaverOS: where it is, where its data is, and what is done to it."""

    def __init__(self, top, port, windows=False):
        """`windows`: what is opened in its session has a window, on the desktop that is not shown."""
        self.top, self.app, self.data = top, os.path.join(top, "Programme für Ünal", "WeaverOS"), os.path.join(top, "Was ich mache")
        self.home = os.path.join(self.data, "session")
        self.env = {**os.environ, "WEAVEROS_DATA": self.data, "WEAVEROS_HOME": self.home, "SDL_AUDIO_DRIVER": "dummy", "WEAVEROS_MAY_END_WITH_ME": "1"}
        os.makedirs(self.home)
        with open(os.path.join(self.home, "guests.json"), "w") as f:
            json.dump({"listen": str(port), "guests": []}, f)
        with open(os.path.join(self.home, "session.args"), "w") as f:
            f.write("--developer\n" if windows else "--headless\n--developer\n")
        if windows:  # nobody's speakers: the keeper gives a session the person's own environment, and SDL_AUDIO_DRIVER does not come through
            with open(os.path.join(self.data, "config.txt"), "w") as f:
                f.write("sound = no\n")
        self.desktop = apart.Desktop("weaveros-installer-%d" % os.getpid())
        self.seat = apart.Seat(os.path.join(self.app, "weaveros.exe"), self.data, self.home, self.desktop)
        self.seat.env["WEAVEROS_MAY_END_WITH_ME"] = "1"

    def put_in(self, setup, *more, log="setup.log"):
        r = subprocess.run([setup, "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/DIR=" + self.app, "/LOG=" + os.path.join(self.top, log), *more], env=self.env, **QUIET)
        return r.returncode

    def take_out(self):
        """The uninstaller goes on from a copy of itself, and is over when its folder is gone. It is on the terminal's desktop,
        as a person's is: from another one it does not see that a terminal is open."""
        process, _, _ = self.desktop.start([os.path.join(self.app, "unins000.exe"), "/VERYSILENT", "/SUPPRESSMSGBOXES", "/LOG=" + os.path.join(self.top, "out.log")], self.env)
        code = apart.W.DWORD(1)
        if apart.k.WaitForSingleObject(apart.W.HANDLE(process), 90_000) == 0:
            apart.k.GetExitCodeProcess(apart.W.HANDLE(process), apart.C.byref(code))
        until(lambda: not os.path.exists(os.path.join(self.app, "unins000.exe")), 30)
        return code.value

    def listed(self):
        """The files that the installer says it has put in."""
        with open(os.path.join(self.app, "files.txt"), encoding="utf-8-sig") as f:
            return [n for n in f.read().split("\n") if n]

    def whole(self):
        """Those of them that are not there."""
        return [n for n in self.listed() if not os.path.isfile(os.path.join(self.app, n))]

    def taken_away(self):
        """What a virus scanner has made away with: a program that was there and is not, or that nobody may read."""
        gone = []
        for f in (os.path.join(self.app, "weaveros.exe"), os.path.join(self.app, "parts", "weaveros-keeper.exe"), os.path.join(self.app, "parts", "weaveros-root.exe"), os.path.join(self.app, "session", "living-session.exe"), os.path.join(self.home, "weaveros-keeper.exe")):
            try:
                with open(f, "rb") as g:
                    g.read(2)
            except OSError as e:
                gone.append("%s: %s" % (os.path.basename(f), e.strerror))
        return gone

    def keeper(self):
        r = subprocess.run([os.path.join(self.home, "weaveros-keeper.exe"), "status", "--home", self.home], capture_output=True, text=True, encoding="utf-8", **QUIET)
        said = dict(line.split(": ", 1) for line in r.stdout.splitlines() if ": " in line)
        return said.get("session", "")

    def runs(self, name):
        """How many of our programs of this name run from anywhere in here."""
        r = subprocess.run(["powershell", "-NoProfile", "-Command", "[Console]::OutputEncoding = [Text.Encoding]::UTF8; Get-CimInstance Win32_Process -Filter \"Name='%s'\" | ForEach-Object ExecutablePath" % name], capture_output=True, text=True, encoding="utf-8", **QUIET)
        return sum(os.path.normcase(line).startswith(os.path.normcase(self.top)) for line in r.stdout.splitlines())

    def end(self):
        self.seat.end()
        if os.path.exists(os.path.join(self.app, "unins000.exe")):
            self.take_out()
        for f in ("weaveros-keeper.exe", "living-session.exe"):
            if self.runs(f):
                subprocess.run(["powershell", "-NoProfile", "-Command", "Get-CimInstance Win32_Process -Filter \"Name='%s'\" | Where-Object { $_.ExecutablePath -like '%s*' } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }" % (f, self.top.replace("'", "''"))], **QUIET)
        self.desktop.close()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("setup")
    p.add_argument("--newer", required=True, help="the installer of a newer version")
    p.add_argument("--port", type=int, default=8203)
    p.add_argument("--in", dest="top", default=None, help="the folder to make its own folder in (default: the one for what is temporary)")
    a = p.parse_args()
    setup, newer = os.path.abspath(a.setup), os.path.abspath(a.newer)
    if ID in keys(UNINSTALL):
        print("WeaverOS is installed for this account: this would take it out")
        return 2
    began = time.time()
    c, before, top = Check(), account(), os.path.realpath(tempfile.mkdtemp(prefix="weaveros-installer-", dir=a.top))
    life = Life(top, a.port)
    t = life.seat
    try:
        # ---- put in ----
        c.that("it goes in, into a folder with blanks and umlauts", life.put_in(setup) == 0 and not life.whole(), life.whole()[:5])
        now = account()
        c.that("one entry in the start menu, and nothing on the desktop, at the sign-in or on the PATH that was not ticked",
               set(now["menu"]) - set(before["menu"]) == {r"Programs\WeaverOS.lnk"} and all(now[k] == before[k] for k in ("path", "run", "desktop", "software")), now)
        version = key(UNINSTALL + "\\" + ID).get("DisplayVersion", ("", 0))[0]
        c.that("Windows knows it, and its version", version and version in os.path.basename(setup), version)
        # ---- opened ----
        t.start()
        t.until(lambda: "What is your name?" in t.shows().get("card", "") and "(waits)" not in t.shows()["card"], 10)
        t.send(1, "maria"), t.until(lambda: "you are maria" in t.shows()["card"]), t.key(apart.ENTER)
        t.until(lambda: "Shall I tell you" in t.shows()["card"] and "(waits)" not in t.shows()["card"], 10), t.send(1, "no"), t.until(lambda: "Enter: no." in t.shows()["card"]), t.key(apart.ENTER)
        c.that("two questions, and then what there is to begin with, the tour first", t.until(lambda: "Where do you want to begin? | tour" in t.shows()["card"] and "(waits)" not in t.shows()["card"], 10), t.shows())
        t.key(apart.TAB), t.until(lambda: "| first-steps |" in t.shows()["card"])
        t.key(apart.ENTER)
        c.that("Enter has the tutorial, and the terminal makes room for it", t.until(lambda: "'first-steps'" in t.said() and " open" in t.said(), 40) and t.until(lambda: not t.shown(), 10), t.said()[-500:])
        t.hotkey(), t.until(t.shown)
        # ---- a newer one over it, while all of it runs ----
        session, pid, older = life.keeper(), t.pid, set(life.listed())
        with open(os.path.join(life.app, "docs", "mine.txt"), "w") as f:
            f.write("a person's own")
        c.that("a newer one goes over it while a session and the terminal run", life.put_in(newer, "/TASKS=desktop,signin,path", log="newer.log") == 0 and not life.whole(), life.whole()[:5])
        c.that("which both go on as they were", session.startswith("pid") and life.keeper() == session and t.running() and t.pid == pid, (session, life.keeper()))
        gone = older - set(life.listed())
        c.that("what the newer has no more is gone (%d files), and what is not of the installer stays" % len(gone),
               gone and not [f for f in gone if os.path.exists(os.path.join(life.app, f))] and os.path.isfile(os.path.join(life.app, "docs", "mine.txt")), (sorted(gone)[:5], files(os.path.join(life.app, "docs"))))
        now = account()
        c.that("what was ticked is there: the desktop, the sign-in and the PATH", "WeaverOS.lnk" in now["desktop"] and STARTUP in now["menu"] and now["run"] == before["run"] and
               now["path"][0].endswith(life.app) and now["path"][1] == (before["path"] or (0, winreg.REG_SZ))[1], (now["desktop"], now["run"], now["path"]))
        c.that("the terminal says that a newer one is there", t.until(lambda: "A newer WeaverOS is here" in t.said(), 10), t.said()[-300:])
        theirs = build_of(os.path.join(life.app, "session", "living-core.dll"))
        t.enter("restart", "began")
        until(lambda: t.shows().get("process") not in (None, t.pid), 45)
        if life.taken_away():
            c.that("no virus scanner has taken one of its programs away", False, life.taken_away())
            return c.done()
        c.that("`restart` opens it, and the session is the newer one's", t.became_another(60) and t.until(t.let_in, 30) and build_of(os.path.join(life.home, "program", "living-core.dll")) == theirs, t.said()[-400:])
        c.that("with what there was in it", t.enter("apps", "first-steps", 10), t.said()[-300:])
        c.that("the one before it is cleared away as the next is opened", (quit(t), t.start(), until(lambda: not os.path.exists(os.path.join(life.app, "aside")), 5))[-1], files(os.path.join(life.app, "aside")))
        # ---- back, and mended ----
        c.that("the older one goes over the newer", life.put_in(setup, log="older.log") == 0 and not life.whole() and key(UNINSTALL + "\\" + ID)["DisplayVersion"][0] == version, key(UNINSTALL + "\\" + ID).get("DisplayVersion"))
        c.that("and there is one of it, not two", account()["installed"].count(ID) == 1)
        quit(t)
        os.remove(os.path.join(life.app, "session", "wasmtime.dll")), os.remove(os.path.join(life.app, "weaveros.exe"))
        c.that("put in once more, it has each of its files again", life.whole() != [] and life.put_in(setup, log="again.log") == 0 and not life.whole(), life.whole())
        # ---- taken out ----
        t.start(), t.until(t.let_in, 30)
        c.that("it is taken out while it runs, and leaves only what somebody else put there", life.take_out() == 0 and until(lambda: files(life.app) == [r"docs\mine.txt"], 20), files(life.app)[:9])
        c.that("and nothing of it runs any more", until(lambda: not sum(map(life.runs, ("weaveros.exe", "living-session.exe", "weaveros-keeper.exe"))), 20))
        left = files(life.data)
        c.that("what was made is there, and none of its programs", any("first-steps" in f for f in left) and "session\\guests.json" in left and not [f for f in left if f.endswith((".exe", "living-core.dll"))], [f for f in left if f.endswith((".exe", ".dll"))])
        c.that("no virus scanner has said anything of its programs", not scanner_said(began), scanner_said(began))
        after = account()
        c.that("the account is as it was, to the letter", after == before, {k: (before[k], after[k]) for k in before if before[k] != after[k]})
    finally:
        life.end()
        time.sleep(0.5)
        shutil.rmtree(top, ignore_errors=True)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
