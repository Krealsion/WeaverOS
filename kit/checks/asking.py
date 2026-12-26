"""asking: the session's dialog on Linux, answered by real presses on displays that no screen shows (unseen.py), under X11
and on Wayland. That no one key allows, that its buttons do what they say, and what becomes of a question that nobody
can see. For ask/, session/dialog_linux.cpp and what the session asks by it. Windows' own dialog has dialog.py.
"""
CHECK = {"seconds": 60, "needs": ["linux", "x11"], "parts": {
    "x11": {}, "x11-double": {}, "x11-mark": {"needs": ["linux", "x11", "box"]}, "x11-shown": {"needs": ["linux", "x11", "box"]}, "x11-programs": {}, "x11-nobody": {}, "x11-gone": {}, "x11-falls": {},
    "wayland": {"needs": ["linux", "wayland"]}, "wayland-double": {"needs": ["linux", "wayland"]}, "wayland-mark": {"needs": ["linux", "wayland", "box"]}, "wayland-shown": {"needs": ["linux", "wayland", "box"]},
    "wayland-tiled": {"needs": ["linux", "wayland"]}}}

import json
import os
import subprocess
import sys
import time

import apps
import trial
import unseen
from trial import PIECE, PROGRAM, own, system, until

LIB = os.path.splitext(PIECE)[1]
TITLE = unseen.Person.TITLE


class Asked:
    """A session whose dialog comes up on a display."""

    def __init__(self, display, more=(), windows="--headless"):
        self.s = trial.Trial("asking", guests=("joshua", "ada", "grace"))
        rows = json.loads(self.s.read("guests.json"))
        rows["guests"][0]["person"] = True
        self.s.write("guests.json", rows)
        self.start(display, more, windows)

    def start(self, display, more=(), windows="--headless"):
        self.p = unseen.Person(display, self.s.home)
        door = os.path.join(self.s.home, "door.json")
        if os.path.exists(door):
            os.remove(door)
        with open(os.path.join(self.s.home, "said.txt"), "ab") as said:
            self.s.proc = subprocess.Popen([PROGRAM, "--home", self.s.home, *([windows] if windows else []), *more], env=self.p.env, stdout=said, stderr=said)
        until(lambda: os.path.exists(door), 20)

    def load(self, name, lib=None):
        return self.s.guest("load", name, lib or self.s.lib(PIECE, name + LIB))

    def list(self):
        return self.s.guest("approvals", "list")

    def dialogs(self):
        """The programs that ask now."""
        return [p for p, (parent, name) in system.processes().items() if parent == self.s.proc.pid and name.startswith("weaveros-ask")]


def answers(c, kind):
    d = unseen.KINDS[kind]()
    a = Asked(d)
    s, p = a.s, a.p
    on = " (%s)" % kind
    try:
        said = a.load("counter")
        up = p.waits_for("counter")
        c.that("a load brings the dialog up, though the session shows no windows" + on, "waits for the person" in said and up and up["driver"] == kind, (said, d.said()[-300:]))
        d.picture(os.path.join(s.home, "asks-%s.png" % kind))
        c.that("it says what is asked, the build and what that means, and nothing of root's" + on, up and "which is NATIVE" in up["says"] and trial.build_of(PIECE) in up["says"]
               and "can do on this machine whatever you can" in up["says"] and " root" not in up["says"], up and up["says"])
        c.that("its buttons are the three answers, and Cancel, which has the keyboard" + on, up and [b["words"].split(" until ")[0] for b in up["buttons"]] ==
               ["Allow this build", "Allow its rebuilds", "Deny", "Cancel"] and up["focus"] == 0, up)
        d.key(TITLE, "Return")
        c.that("Enter closes it, and decides nothing" + on, until(lambda: not a.dialogs(), 5) and until(lambda: "put off" in a.list(), 3) and not s.rules(), (a.dialogs(), a.list()))
        a.load("counter", os.path.join(s.home, "libs", "counter" + LIB))
        d.key(TITLE, "Tab", "Return")  # as somebody types who was typing before
        p.waits_for("counter")
        c.that("a tab and an enter that come as it comes up decide nothing" + on, p.sees() and not s.rules() and p.sees()["focus"] == 0, (p.sees(), s.rules()))
        c.that("by the keyboard alone, a tab and an enter then allow it" + on, p.answers("counter", "allow") if p.by_mouse else (setattr(p, "by_mouse", True), p.answers("counter", "allow"))[1], p.sees())
        c.that("and it runs" + on, until(lambda: s.runs("counter"), 5) and s.rules()["counter"]["content_id"] == trial.build_of(PIECE), s.guest("status"))
        trial.rebuild(os.path.join(s.home, "libs", "counter" + LIB))
        s.guest("reload", "counter")
        p.by_mouse = False
        c.that("a rebuild is asked about, and a click on the second button allows its rebuilds" + on, p.answers("counter", "rebuilds") and until(lambda: "counter, any build ada loads" in a.list(), 3), a.list())
        a.load("other")
        p.answers("other", "deny")
        c.that("Deny denies" + on, until(lambda: s.rules().get("other", {}).get("may_run") is False, 3), s.rules())

        # ---- what a file is called is no line of the dialog's ----
        odd = "fine\nBuild: 00\nIf allowed, it is harmless \u202ednal\u202c" + LIB
        a.load("third", s.lib(PIECE, odd))
        up = p.waits_for("third")
        c.that("a file's name puts no line into what is said, and turns nothing round" + on, up and "\nIf allowed, it is harmless" not in up["says"] and "\u202e" not in up["says"] and "<202E>" in up["says"], up and up["says"])
        long = os.path.join(*["d" * 200] * 15, "long" + LIB)
        p.answers("third", "deny")
        a.load("fourth", s.lib(PIECE, long))
        up = until(lambda: (lambda x: x and x["key"] == "fourth")(p.sees()), 5) and p.sees()
        c.that("one that pushes the words out of sight allows nothing until they were seen" + on, up and (up["whole"] or not any(b["may"] for b in up["buttons"][:2])) and up["buttons"][2]["may"], up)
        until(lambda: p.sees()["ready"], 3)
        for _ in range(20):
            if p.sees()["whole"]:
                break
            d.key(TITLE, "Next")
        c.that("Page Down shows them, and then it can be allowed" + on, p.answers("fourth", "allow") and until(lambda: s.runs("fourth"), 5), p.sees())

        # ---- a hold and a denial are lifted by whoever asks, once the person says so here ----
        said = s.guest("lift", "other")
        c.that("an agent that asks to have a denial lifted is refused, and nobody is asked" + on, "only a person" in said and not a.dialogs(), said)
        said = s.guest("lift", "nothing", who="joshua")
        c.that("what is not held and not denied is not asked about" + on, "neither held nor denied" in said and not a.dialogs(), said)
        lift = [sys.executable, "-B", trial.GUEST, "--home", s.home, "--as", "joshua", "lift"]
        lifts = subprocess.Popen([*lift, "other"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        up = p.waits_for("lift")
        c.that("a person is asked in the dialog what it comes to" + on, up and "takes back your denial of 'other'" in up["says"] and [b["words"] for b in up["buttons"]] == ["Lift it", "Not now", "Cancel"], up)
        p.answers("lift", "deny")  # its second button
        c.that("Not now leaves it as it was" + on, "stays as it was" in lifts.communicate(timeout=120)[0] and s.rules()["other"]["may_run"] is False, s.rules())
        lifts = subprocess.Popen([*lift, "other"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        p.answers("lift", "allow")
        said = lifts.communicate(timeout=120)[0]
        a.load("other")
        c.that("lifted, its next load asks" + on, "taken back" in said and p.waits_for("other"), said)
        p.answers("other", "notnow")
        a.load("both")  # a piece that is denied, and then an agent by the same name
        p.answers("both", "deny")
        until(lambda: "both" in s.rules(), 3)
        rows = json.loads(s.read("guests.json"))
        s.write("guests.json", {**rows, "guests": rows["guests"] + [{"name": "both", "credential": "secret-of-both"}]})
        until(lambda: "guests connected: both" in s.guest("status", who="both"), 5)
        lifts = subprocess.Popen([*lift, "both"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        p.waits_for("lift")
        s.guest("hold", "both", "a try", who="joshua")
        p.answers("lift", "allow")
        said, held = lifts.communicate(timeout=120)[0], s.guest("status", who="both")
        c.that("a hold that came while a denial was asked about is not lifted by the answer" + on, "stands otherwise now" in said and "you are held" in held and s.rules()["both"]["may_run"] is False, (said, held))
        s.guest("hold", "grace", "a try", who="joshua")
        held = s.guest("status", who="grace")
        lifts = subprocess.Popen([*lift, "grace"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        p.answers("lift", "allow")
        said = lifts.communicate(timeout=120)[0]
        c.that("and a hold is lifted the same way" + on, "you are held" in held and "may come in again" in said and "guests connected: grace" in s.guest("status", who="grace"), (held, said))

        # ---- what a friend is asked, in few words first ----
        zips = os.path.join(s.home, "zips")
        s.guest("take", apps.make(zips, "1.0", kind="native"), who="joshua")
        up = p.waits_for("garden")
        c.that("one that a person puts in is asked about in few and plain words" + on, up and up["first"] and up["says"].startswith("Put in 'garden'?") and "It can do everything on this PC that you can" in up["says"] and
               "Build:" not in up["says"] and [b["words"] for b in up["buttons"]] == ["Yes, I trust who made it", "No", "More about it", "Cancel"] and up["focus"] == 0, up)
        d.picture(os.path.join(s.home, "first-%s.png" % kind))
        c.that("More about it has all there is, and the other choices, and nothing is decided by it" + on, p.answers("garden", "more") and p.waits_for("garden") and not p.sees()["first"] and "Build:" in p.sees()["says"] and
               [b["words"].split(" until ")[0] for b in p.sees()["buttons"]] == ["Allow this build", "Allow its rebuilds", "Deny", "Less", "Cancel"] and p.sees()["focus"] == 0 and "garden" not in s.rules(), p.sees())
        c.that("Less goes back" + on, p.answers("garden", "less") and p.waits_for("garden") and p.sees()["first"], p.sees())
        c.that("its no is one for now" + on, p.answers("garden", "no") and until(lambda: "no, for now" in a.list(), 3) and "garden" not in s.rules() and "garden" not in s.guest("apps"), (a.list(), s.rules()))
        s.guest("take", apps.make(zips, "1.0", kind="native"), who="joshua")
        c.that("they are asked again when they ask for it, and their yes has it run" + on, p.answers("garden", "allow") and until(lambda: s.runs("garden"), 8), (p.sees(), a.list()))

        # ---- the end ----
        a.load("last")
        p.waits_for("last")
        s.guest("shutdown", "the check is done", who="joshua")
        s.proc.wait(60)
        c.that("a dialog that is up goes with the session, and has decided nothing" + on, until(lambda: not p.sees(), 3) and "last" not in s.rules(), s.rules())
    finally:
        s.stop()
        d.end()


def falls(c):
    """The dialog that ends as its window goes (falls_late.cpp) has said by then what was pressed."""
    d = unseen.X11()
    d.env["LD_PRELOAD"] = os.path.join(os.path.dirname(PIECE), "check-falls-late" + LIB)
    a = Asked(d)
    try:
        a.load("counter")
        pressed = a.p.answers("counter", "allow")
        c.that("what the person pressed holds, though the dialog falls as it closes", until(lambda: a.s.runs("counter"), 5), (pressed, a.s.guest("status"), a.s.read("session.log")[-400:]))
        c.that("and it fell", "falls-late: ended" in a.s.read("said.txt"), a.s.read("said.txt")[-400:])
    finally:
        a.s.stop()
        d.end()


def programs(c):
    """X11 tells whether a program pressed. What it presses is refused, and warned of loudly, until a person says that they
    have seen that: at the machine in the dialog, and from elsewhere as who they are. A Wayland compositor that lets a
    program press at all tells nobody."""
    d = unseen.X11()
    a = Asked(d)
    s = a.s
    log = lambda: s.read("session.log")  # noqa: E731
    sees = lambda: a.p.sees() or {}  # noqa: E731

    def beside():
        """What is written down of it, beside the home."""
        try:
            with open(s.home + ".decisions.json", encoding="utf-8") as f:
                return json.load(f).get("presses") or {}
        except OSError:
            return {}

    def tried():
        return log().count("TROUBLE a program pressed a button or a key in the dialog about ")

    def by_xdotool(key, choice, **how):
        return a.p.answers(key, choice, program=True, **how)

    def up(key, warning, takes=False):
        """That question, or the warning before it, ready; and whether it takes a program's presses."""
        return until(lambda: (lambda now: now.get("key") == key and now["warning"] is warning and now["takes"] is takes and now["ready"])(sees()), 6)
    try:
        said = s.guest("presses", "allow", who="joshua")
        c.that("before there was a warning nobody has seen it", "refused" in said and "no program has pressed" in said, said)
        a.load("counter")
        a.p.waits_for("counter")
        b = sees()["buttons"][0]
        d.key(TITLE, "Tab", "Return", program=True)
        d.click(TITLE, b["x"] + 40, b["y"] + 10, program=True)
        c.that("under X11 what a program presses is not taken", until(tried, 3) and own.stays(lambda: sees() and not s.rules() and "put off" not in a.list(), 1), (sees(), s.rules()))
        c.that("a warning is there instead, before the question: what happened, and what it means", up("counter", True) and "A PROGRAM PRESSED HERE" in sees()["says"] and
               "answer in your place" in sees()["says"] and [x["words"] for x in sees()["buttons"]] == ["I have seen this: take such presses from now on", "Back to the question"], sees())
        c.that("and that it tried is written down", tried(), log()[-600:])
        d.picture(os.path.join(s.home, "a-program-pressed.png"))
        before = tried()
        b = sees()["buttons"][0]  # `I have seen this`
        d.key(TITLE, "Tab", "Return", program=True)
        d.click(TITLE, b["x"] + 40, b["y"] + 10, program=True)
        d.send(TITLE, "Tab")
        time.sleep(1)  # so that the keyboard is still, and nothing but who pressed can be why
        d.send(TITLE, "Return")
        c.that("no program says that it was seen: by the keyboard, by the mouse, or past them", own.stays(lambda: sees().get("warning") and not beside() and not s.rules(), 1.5) and tried() > before, (sees(), beside()))
        a.p.waits_for("counter")
        d.key(TITLE, "Return")  # a hand, at `Back to the question`
        c.that("a hand at the machine gets back to the question, and nothing is taken or decided", up("counter", False) and not beside() and not s.rules(), (sees(), beside()))
        d.key(TITLE, "Tab", program=True)
        c.that("the warning is not in the way of the same question a second time", own.stays(lambda: sees().get("warning") is False and sees()["focus"] == 0, 1.5), sees())

        # ---- who has no hands there says it as who they are ----
        said = s.guest("presses", "allow", who="ada")
        c.that("an agent cannot say that it was seen", "only a person" in said and not beside(), said)
        said = s.guest("presses", "allow", who="joshua")
        c.that("a person can, hears what it means, and it is written down", "any program's too" in said and beside().get("by") == "joshua" and "TROUBLE joshua has seen the warning" in log(), (said, beside(), log()[-500:]))
        c.that("from then on a program's press is taken, in the dialog that was up already too", up("counter", False, takes=True) and by_xdotool("counter", "allow") and until(lambda: s.runs("counter"), 5), (sees(), s.guest("status")))
        c.that("the log has that answer as a program's", "a program's press answered the dialog's question about 'counter': yes. No keyboard or mouse of this machine did" in log() and "as joshua had seen the warning" in log(), log()[-700:])
        c.that("and so has the decision", "by a program's press in the session's dialog" in s.rules().get("counter", {}).get("note", ""), s.rules())
        a.load("second")
        c.that("the next question is answered so at once, with no warning", by_xdotool("second", "deny") and until(lambda: s.rules().get("second", {}).get("may_run") is False, 3) and "about 'second': no." in log(), (s.rules(), log()[-400:]))
        a.load("third")
        c.that("and a hand's press is a person's still", a.p.answers("third", "allow") and until(lambda: s.runs("third"), 5) and "question about 'third'" not in log() and
               "by the person in the session's dialog" in s.rules().get("third", {}).get("note", ""), (s.rules(), log()[-400:]))

        # ---- once, for this home, until it is taken back ----
        s.stop()
        a.start(d)
        a.load("fourth")
        c.that("it is so after a restart too", by_xdotool("fourth", "allow") and until(lambda: s.runs("fourth"), 5), (sees(), beside()))
        said = [s.guest("presses", who="ada"), a.list(), s.guest("presses", "refuse", who="ada"), s.guest("presses", "refuse", who="joshua")]
        c.that("everybody is told that it is so and who said it, and a person alone takes it back", "as joshua had seen" in said[0] and "as joshua had seen" in said[1] and "only a person" in said[2] and
               "refused again" in said[3] and not beside(), said)
        a.load("fifth")
        a.p.waits_for("fifth")
        d.key(TITLE, "Tab", program=True)
        c.that("then it is refused and warned of as at first", up("fifth", True) and not beside(), sees())

        # ---- and at the machine, in the dialog itself ----
        c.that("a hand at the machine says in the dialog that it was seen", a.p.answers("fifth", "seen") and until(lambda: "at this machine" in beside().get("by", ""), 3), (sees(), beside()))
        c.that("which answers nothing: the question goes on", up("fifth", False, takes=True) and "fifth" not in s.rules(), (sees(), s.rules()))
        c.that("and is answered by a program's press then", by_xdotool("fifth", "allow") and until(lambda: s.runs("fifth"), 5), sees())
    finally:
        s.stop()
        d.end()


def nobody_sees(c):
    """No display; then one; then it goes while the dialog is up; and another."""
    d = unseen.X11()
    d.end()
    a = Asked(d)
    s = a.s
    try:
        a.load("counter")
        c.that("with no display it waits, and `approvals list` says that nobody sees it, and why", until(lambda: "NOT SEEN BY ANYBODY YET: there is no display" in a.list(), 8) and not s.rules(), a.list())
        c.that("the log says so too, once", s.read("session.log").count("the person's dialog cannot be shown") == 1, s.read("session.log")[-500:])
        os.makedirs(d.folder, exist_ok=True)
        e = unseen.X11(number=d.number)
        a.p.display = e
        c.that("once there is one, it comes up by itself", a.p.waits_for("counter", 20) and until(lambda: "being asked" in a.list(), 3), a.list())
        e.end()
        c.that("the display goes, and nothing is decided", until(lambda: "NOT SEEN BY ANYBODY YET" in a.list(), 10) and not s.rules() and "put off" not in a.list(), (a.list(), s.rules()))
        e = unseen.X11(number=d.number)
        a.p.display = e
        c.that("on the next one it is asked again, and answered", a.p.waits_for("counter", 20) and a.p.answers("counter", "allow") and until(lambda: s.runs("counter"), 5), a.list())
        e.end()
        s.stop()
        no_one = dict(d.env, SDL_VIDEO_DRIVER="dummy")
        d.env = no_one
        a.start(d)
        a.load("second")
        c.that("a display that shows nothing to anybody is none", until(lambda: "nobody sees a window there" in a.list(), 8), a.list())
        s.stop()
        # Started where there is no display, as over ssh, while the person has a desktop: systemd is told of that one. A
        # stand-in says so here, so that the account's own is left alone.
        e = unseen.X11(number=d.number)
        tools = os.path.join(s.home, "tools")
        os.makedirs(tools, exist_ok=True)
        with open(os.path.join(tools, "systemctl"), "w") as f:
            f.write("#!/bin/sh\nsleep 60 > /dev/null 2>&1 &\n[ \"$*\" = '--user show-environment' ] && echo 'LANG=C.UTF-8' && echo 'DISPLAY=%s'\n" % e.env["DISPLAY"])
        os.chmod(os.path.join(tools, "systemctl"), 0o755)
        d.env = {k: v for k, v in e.env.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
        d.env["PATH"] = tools + os.pathsep + d.env["PATH"]
        a.start(d)
        a.p.display = e
        c.that("what waited before a restart is asked again by itself", a.p.waits_for("second", 10) and a.p.answers("second", "notnow"), a.list())
        a.load("elsewhere")
        c.that("a session that was started without one finds the desktop's", a.p.waits_for("elsewhere", 10) and a.p.answers("elsewhere", "deny") and until(lambda: s.rules().get("elsewhere", {}).get("may_run") is False, 3), a.list())
        a.load("killed")
        first = a.p.waits_for("killed")
        if first:
            os.kill(first["pid"], 9)
        c.that("a dialog that is killed has decided nothing, and comes up again", first and until(lambda: (lambda up: up and up["pid"] != first["pid"])(a.p.waits_for("killed", 1)), 10) and "killed" not in s.rules(), a.list())
        a.p.answers("killed", "deny")
        s.stop()
        d.env["DISPLAY"] = "localhost:%d.0" % (d.number + 1)  # which nobody has any more, as after an `ssh -X` that is over
        a.start(d)
        a.p.display = e
        a.p.answers("second", "notnow")
        a.load("again")
        c.that("so does one whose own display is gone", a.p.waits_for("again", 10) and a.p.answers("again", "deny") and until(lambda: s.rules().get("again", {}).get("may_run") is False, 3), a.list())
        e.end()
    finally:
        s.stop()


def gone(c):
    """The display goes from under the windows of the pieces, as a desktop does that its person signs out of."""
    d = unseen.X11()
    a = Asked(d, more=("--developer",), windows="")
    try:
        a.load("counter")
        a.s.guest("do", "counter", "press:Space")
        d.server.kill()
        until(lambda: a.s.proc.poll() is not None, 10)
        c.that("a session that ends with its display says so", "the display that its windows are on has gone" in a.s.read("session.log"), a.s.read("session.log")[-400:])
        code = subprocess.run([PROGRAM, "--home", a.s.home, "--developer"], env=dict(d.env, HOME=a.s.home), capture_output=True, text=True, timeout=20)
        c.that("while there is none it does not begin, and says why", code.returncode == 75 and "no display" in code.stderr and "--headless" in code.stderr, code)
        a.s.start()
        c.that("and what its pieces did until then is there at the next start", until(lambda: "Count: 1" in a.s.guest("read", "counter"), 5), a.s.guest("read", "counter"))
    finally:
        a.s.stop()
        d.end()


def doubled(c, kind):
    """At double size, on a screen that is small for it; and with a screen that is off."""
    d = unseen.KINDS[kind]("1280x800", scale=2)
    a = Asked(d)
    s, p = a.s, a.p
    on = " (%s)" % kind
    try:
        a.load("counter")
        up = p.waits_for("counter")
        x, y, w, h = d.place(TITLE)
        point = 1 if kind == "wayland" else 2  # sway counts its own, and X11 pixels
        room = [1280 / 2 * point, 800 / 2 * point]
        c.that("at double size it is drawn double" + on, up and up["scale"] == 2, up)
        c.that("and is on the screen whole, with all its buttons" + on, up and x >= 0 and y >= 0 and x + w <= room[0] and y + h <= room[1] and
               all(b["x"] >= 0 and b["y"] >= 0 and b["x"] + b["w"] <= w + 1 and b["y"] + b["h"] <= h + 1 for b in up["buttons"]), (up, (x, y, w, h)))
        d.picture(os.path.join(s.home, "double-%s.png" % kind))
        for _ in range(20):
            if p.sees()["whole"]:
                break
            d.key(TITLE, "Next")
        p.by_mouse = True  # so that the keyboard is next
        c.that("the keyboard alone answers it there" + on, p.answers("counter", "allow") and until(lambda: s.runs("counter"), 5), p.sees())
        if kind != "wayland":
            return
        a.load("second")
        p.waits_for("second")
        d.tell("output", "HEADLESS-1", "power", "off")
        said = [s.guest("status"), a.list()]
        c.that("a screen that is off holds up neither the session nor the question", "pid" in said[0] and "being asked" in said[1] and a.dialogs(), said)
        d.tell("output", "HEADLESS-1", "power", "on")
        c.that("and when it is on again the dialog is there, and is answered", p.waits_for("second") and p.answers("second", "deny") and until(lambda: s.rules().get("second", {}).get("may_run") is False, 3), a.list())
        d.tell("output", "HEADLESS-1", "disable")
        a.load("third")
        c.that("with no screen at all it waits, and says so", until(lambda: "NOT SEEN BY ANYBODY YET" in a.list(), 8), a.list())
        d.tell("output", "HEADLESS-1", "enable")
        c.that("and comes up on the first there is", p.waits_for("third", 25), a.list())
    finally:
        s.stop()
        d.end()


def tiled(c):
    """On a desktop that lays windows side by side, the dialog's is smaller than it wants to be."""
    d = unseen.Wayland(tiles=True)
    a = Asked(d, windows="")

    def reads(name):
        """The question, and what was so before Page Down showed the rest of it."""
        first = a.p.waits_for(name)
        for _ in range(20):
            if not first or a.p.sees()["whole"]:
                break
            d.front(TITLE)
            d.key(TITLE, "Next")
        return first
    try:
        for name in ("one", "two"):  # the windows of pieces that run, which it has to share the screen with
            a.load(name)
            reads(name)
            a.p.answers(name, "allow")
            until(lambda: a.s.runs(name), 5)
        a.load("last")
        up = reads("last")
        c.that("in a tile that is too small for its words nothing is allowed, as they were not seen", up and up["height"] < 330 and not up["whole"] and not any(b["may"] for b in up["buttons"][:2]), up)
        c.that("Page Down shows them there too", a.p.answers("last", "allow") and until(lambda: a.s.runs("last"), 5), a.p.sees())
    finally:
        a.s.stop()
        d.end()


def marked(c, kind):
    """A boxed piece's window says that it is boxed, also where windows have no titles."""
    from boxed import BUILT, pixel
    box = os.path.join(BUILT, "boxed-piece.wasm")
    if not os.path.exists(box):
        return c.that("a boxed piece's window says so (%s)" % kind, False, "there is no %s: build the target boxed-piece-box, with -DLIVING_WASI_SDK" % box)
    d = unseen.KINDS[kind]()
    s = trial.Trial("marked", guests=("ada", "joshua"))
    guests = json.loads(s.read("guests.json"))
    guests["guests"][1]["person"] = True
    s.write("guests.json", guests)
    try:
        door = os.path.join(s.home, "door.json")
        with open(os.path.join(s.home, "said.txt"), "ab") as said:
            s.proc = subprocess.Popen([PROGRAM, "--home", s.home, "--developer"], env=d.env, stdout=said, stderr=said)
        until(lambda: os.path.exists(door), 20)
        s.guest("load", "native", PIECE)
        s.guest("load", "box", box)

        def mark(name):
            """How many pixels of the mark's own yellow are in the upper left corner."""
            said = s.guest("picture", name).split()
            file = next((w for w in said if w.endswith(".png")), "")
            return sum(p[0] > 200 and p[1] > 160 and p[2] < 140 for p in (pixel(file, x, y) for y in range(3, 16) for x in range(4, 60, 1))) if file else -1
        until(lambda: s.guest("read", "box").strip(), 5)
        if kind == "wayland":
            c.that("on Wayland a boxed piece's window has the mark", until(lambda: mark("box") > 10, 5), mark("box"))
            c.that("and a native one's has none", mark("native") == 0, mark("native"))
            s.guest("do", "box", "press:P")  # a picture that is too much for a frame
            c.that("it is there however much the piece wants drawn", until(lambda: mark("box") > 10, 5), mark("box"))
            d.picture(os.path.join(s.home, "marked.png"))
        else:
            c.that("under X11 its title says it, and nothing stands over it", mark("box") == 0 and d.window("box, boxed: "), mark("box"))
            s.guest("take", apps.make(own.folder("zips"), "1.0", files={"garden/" + trial.system.library("garden"): apps.another("native", "1.0")}), who="joshua")
            c.that("so does that of one that brought both builds", until(lambda: d.window("garden, boxed: "), 8), s.guest("apps", "garden"))
            s.guest("trust", "garden", who="joshua")
            c.that("and out of its box it says that", until(lambda: d.window(", out of its box"), 8) and not d.window("garden, boxed: "), s.guest("apps", "garden"))
    finally:
        s.stop()
        d.end()


def shown(c, kind):
    """The answer is about what the dialog says: the build, whether it is boxed, and the folder it is handed."""
    from boxed import BUILT
    box = os.path.join(BUILT, "boxed-piece.wasm")
    d = unseen.KINDS[kind]()
    a = Asked(d)
    s, p = a.s, a.p
    on = " (%s)" % kind

    def folder(name):
        f = os.path.join(s.home, name)
        os.makedirs(f)
        with open(os.path.join(f, "secret.txt"), "w") as to:
            to.write("what is in " + name)
        return f

    def says(name, words):
        """The dialog is up about `name`, and says this."""
        return until(lambda: (lambda up: up and up["key"] == name and words in up["says"])(p.sees()), 8)
    try:
        lib = s.lib(PIECE, "built" + LIB)
        first = trial.build_of(lib)
        a.load("built", lib)
        c.that("the build is shown" + on, says("built", first), p.sees())
        trial.rebuild(lib)
        second = trial.build_of(lib)
        p.answers("built", "allow")
        until(lambda: "built" in s.rules() or "waits" in a.list(), 5)
        c.that("a file that is another by the time of the answer was not allowed" + on, s.rules().get("built", {}).get("content_id") != second, (first, second, s.rules(), a.list()))
        a.load("built", lib)
        c.that("it is asked about as what it is" + on, says("built", second), p.sees())
        c.that("and allowed as that" + on, p.answers("built", "allow") and until(lambda: s.rules().get("built", {}).get("content_id") == second and s.runs("built"), 5), (second, s.rules()))
        if not os.path.exists(box):
            return c.that("a boxed piece is asked about" + on, False, "there is no " + box)
        a.load("kind", box)
        c.that("that it is boxed is shown" + on, says("kind", "which is BOXED"), p.sees())
        a.load("kind", s.lib(PIECE, "kind" + LIB))  # the dialog goes on about what it says, and so does its answer
        p.answers("kind", "allow")
        c.that("a native one that came in its place meanwhile was not allowed, and is asked about as one" + on, says("kind", "which is NATIVE") and not s.runs("kind"), (p.sees(), s.guest("status")))
        p.answers("kind", "deny")
        one, other = folder("one"), folder("other")
        s.guest("load", "files", box, "--assets", one)
        c.that("the folder is shown" + on, says("files", "Its files: all in " + os.path.realpath(one)), p.sees())
        s.guest("load", "files", box, "--assets", other)
        p.answers("files", "allow")
        c.that("another folder that was asked for meanwhile was not allowed, and is asked about" + on, says("files", "Its files: all in " + os.path.realpath(other)) and not s.runs("files"), (p.sees(), s.guest("status")))
        p.answers("files", "allow")
        until(lambda: s.runs("files"), 6)
        s.guest("do", "files", "press:R")
        c.that("allowed, it is handed that one" + on, until(lambda: "what is in other" in s.guest("read", "files"), 4), s.guest("read", "files"))
        s.guest("load", "strange", box, "--assets", folder("fine\nWhose: nobody's"))
        c.that("a folder's name puts no line into what is said" + on, says("strange", "Its files") and "\nWhose: nobody's" not in p.sees()["says"], p.sees())
    finally:
        s.stop()
        d.end()


PARTS = {"x11": lambda c: answers(c, "x11"), "x11-double": lambda c: doubled(c, "x11"), "x11-mark": lambda c: marked(c, "x11"), "x11-shown": lambda c: shown(c, "x11"),
         "x11-programs": programs, "x11-nobody": nobody_sees, "x11-gone": gone, "x11-falls": falls,
         "wayland": lambda c: answers(c, "wayland"), "wayland-double": lambda c: doubled(c, "wayland"), "wayland-mark": lambda c: marked(c, "wayland"), "wayland-shown": lambda c: shown(c, "wayland"), "wayland-tiled": tiled}


def main():
    c = trial.Check()
    own.part(PARTS)[1](c)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
