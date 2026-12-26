"""alerts: an agent calls the person. A letter with a mark on it has a red button at the top of the terminal, in each of its windows,
until the person saw that letter, and whoever wrote it hears that they did. For core/mail, session/mail.cpp, terminal/alerts and
alerts_here, and what the guest tool and the agents' tools say of it. On a desktop that is not shown (apart.py)."""
CHECK = {"seconds": 45, "needs": ["desk"], "parts": {"letter": {"needs": []}, "button": {}, "whose": {}, "places": {}, "stands": {}, "windows": {"needs": ["desk", "windows"]}, "sign": {"needs": ["desk", "windows"]}, "held": {"needs": ["desk", "windows"]}, "below": {"needs": ["desk", "windows"]}, "pulse": {"needs": ["desk", "windows"], "alone": True}}}

import os
import re
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import face  # noqa: E402
from terminal import Part, apart  # noqa: E402
from trial import GUEST, REPO, Check, Trial, own, until  # noqa: E402

A, F2, F3, F11 = 4, 59, 60, 68
FIRST, LARGE = "0 0 1920 1080 100 DEL40F4-1", "1920 0 2560 1440 150 GSM5B7F-2"


def call(p, words, who="vision", to="joshua", *more):
    """One alert, sent as an agent sends it: its number."""
    said = p.s.guest("post", to, words, "--alert", *more, who=who)
    n = re.search(r"letter (\d+) kept", said)
    return int(n.group(1)) if n else said


def alerts(p, who="vision"):
    return p.s.guest("alerts", who=who)


def button(t):
    return t.shows()["alert"][0]


def press(t):
    _, x, y, *_ = t.shows()["alert"]
    t.click(x, y)


class Tools(Check):
    """A session with four guests, and no terminal."""

    def __init__(self, name):
        super().__init__()
        self.s = Trial(name)

    def end(self):
        self.s.stop()


def letter(c):
    """What the session and the tools say, with no terminal."""
    s = c.s
    sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
    import agent
    s.write("guests.json", {"listen": s.port, "guests": [{"name": n, "credential": "secret-of-" + n, "person": n == "joshua"} for n in ("joshua", "vision", "ada", "grace")]})
    c.that("a session", s.start(), s.read("said.txt"))
    said = s.guest("post", "joshua,ada", "Please don't push WeaverOS yet.", "--alert", who="vision")
    c.that("a letter with a mark is kept, and whoever wrote it is told where to look", "letter 1 kept, as an alert; `alerts` says when it was seen" in said, said)
    c.that("it is a letter like any other for who knows nothing of alerts", "vision -> joshua,ada: Please don't push WeaverOS yet." in s.guest("mail", who="ada"), s.guest("mail", who="ada"))
    s.guest("post", "joshua", "no mark on this one", who="vision")
    one = s.guest("alerts", who="vision")
    c.that("each whom it names has a row, and a letter without the mark has none", one.count("[not seen yet]") == 2 and "#1" in one and "#2" not in one, one)
    c.that("nobody else is told that there is one", "(no alerts)" in s.guest("alerts", who="grace"), s.guest("alerts", who="grace"))
    c.that("an alert to all is refused, in words", "refused: an alert calls somebody by name, and never all" in s.guest("post", "all", "everybody!", "--alert", who="vision"), "")
    way = agent.Loom(s.home, "ada", credential="secret-of-ada")
    seen = way.call("living.mail.SeeAlert", {"n": 1, "tag": 0}, "living.mail")
    c.that("who is named says that they saw it", seen["ok"] and "vision hears" in seen["words"], seen)
    two = s.guest("alerts", who="vision")
    c.that("and that is known of them, with when, and of nobody else", two.count("[seen 20") == 1 and two.count("[not seen yet]") == 1 and re.search(r"-> ada: .*\[seen 20", two), two)
    no = way.call("living.mail.SeeAlert", {"n": 2, "tag": 0}, "living.mail")
    c.that("a letter that is no alert is not seen as one", not no["ok"] and "letter 2 is no alert" in no["words"], no)
    other = agent.Loom(s.home, "grace", credential="secret-of-grace").call("living.mail.SeeAlert", {"n": 1, "tag": 0}, "living.mail")
    c.that("nor can anybody say it for somebody else", not other["ok"] and "only they can have seen it" in other["words"], other)
    # A program from before there were alerts would take word of one for somebody's words.
    quiet, asks = (agent.Loom(s.home, n, credential="secret-of-" + n) for n in ("grace", "ada"))
    quiet.call("living.mail.Listen", {"wakes": False, "tag": 0}, "living.mail")
    asks.call("living.mail.LookAlerts", {"hears": True, "tag": 0}, "living.mail")
    s.guest("post", "grace,ada", "for you two", "--alert", who="vision")

    def came(way):
        c_ = way.connection()
        c_.poll(1.0)
        return [c_.decode(e.payload)[0] for e in c_.unsolicited]
    c.that("who asked to hear of alerts is told of one, and who did not hears of a letter alone", until(lambda: came(asks) == ["living.mail.AlertCame"], 5) and came(quiet) == ["living.mail.Arrived"], (came(asks), came(quiet)))
    # Whoever waits is told as it is seen.
    waits = subprocess.Popen([sys.executable, "-B", GUEST, "--home", s.home, "--as", "vision", "--timeout", "12", "alerts", "--wait", "1"], stdout=subprocess.PIPE, text=True, encoding="utf-8")
    time.sleep(1.5)
    c.that("who waits for that goes on waiting", waits.poll() is None, waits.poll())
    began = time.monotonic()
    agent.Loom(s.home, "joshua", credential="secret-of-joshua").call("living.mail.SeeAlert", {"n": 1, "tag": 0}, "living.mail")
    out = waits.communicate(timeout=20)[0]
    c.that("and hears it at once, with who and when", waits.returncode == 0 and "alert 1: joshua saw it, 20" in out and time.monotonic() - began < 3 * own.PATIENCE, (out, time.monotonic() - began))
    s.guest("post", "joshua", "one more", "--alert", who="vision")
    late = s.guest("alerts", "--wait", "4", who="vision", more=("--timeout", "2"))
    c.that("one that nobody saw in that time is said to be so", "alert 4: joshua has not seen it yet" in late, late)
    s.stop()
    c.that("a session that begins anew knows all of it", s.start() and re.search(r"#1 .*-> joshua: .*\[seen 20", s.guest("alerts", who="vision")) and "#4" in s.guest("alerts", who="vision"), s.guest("alerts", who="vision"))
    line = agent.Agent("vision", REPO, shared=s.home, own=own.folder("alerts-own"))
    said = line.send("tell joshua --alert on the gate: It is red.")
    c.that("the agents' tools send one by a word in `tell`, with the talk it is in", "letter 5 kept, as an alert" in said and "vision -> joshua on the gate: It is red." in s.guest("mail", who="joshua"), said)
    # A session from before knows no such letter. Whoever has to be heard now is to know that they were not.
    ways, real = [], agent.Loom.call

    def older(self, shape, *rest, **more):
        if shape in ("living.mail.PostAlert", "living.mail.LookAlerts"):
            raise agent.client.UnknownShape("the host resolves no shape %s v1" % shape)
        return real(self, shape, *rest, **more)
    agent.Loom.call = older
    for each in ("tell joshua --alert Now, please.", "alerts"):
        try:
            ways.append(line.send(each))
        except agent.Said as e:
            ways.append(str(e))
    agent.Loom.call = real
    c.that("a session from before there were alerts: it is said that nothing was sent, and what does as well", "nothing was sent" in ways[0] and "Without `--alert` it goes as a letter" in ways[0] and ways[1].startswith("the session that runs is from before there were alerts"), ways)
    c.that("and list them", re.search(r"#5 .*vision -> joshua: It is red\.  \[not seen yet\]", line.send("alerts")), line.send("alerts"))


def button_(p):
    t = p.begin()
    p.that("while nobody calls there is no button", button(t) == "" and not t.shows()["alerts"], t.shows()["alert"])
    tops = t.shows()["places"][0]["box"][1]
    t.type("half a line")
    n = call(p, "Please don't push WeaverOS yet.")
    p.that("it stands at the top of the strip at once, with from whom", t.until(lambda: button(t) == "1 alert \u00b7 vision", 3), (n, t.shows()["alert"]))
    p.that("it covers nothing and moves nothing: the places begin where they began, and the line is as it was", t.shows()["places"][0]["box"][1] == tops and t.shows()["line"] == "half a line" and t.shows()["at"] == "you", (tops, t.shows()["places"][0]["box"], t.shows()["line"]))
    p.that("and takes no key: what is typed goes on where it was", (t.send(1, " more"), t.until(lambda: t.shows()["line"] == "half a line more"))[1], t.shows()["line"])
    p.that("the agent sees that it was not seen yet", "[not seen yet]" in alerts(p), alerts(p))
    press(t)
    p.that("a click shows the letter whole", t.until(lambda: t.shows()["at"] == "shown" and "Please don't push WeaverOS yet." in face.words(t, "shown")), (t.shows()["at"], face.words(t, "shown")))
    p.that("then the button is gone", t.until(lambda: button(t) == ""), t.shows()["alert"])
    p.that("and the agent hears that it was seen", until(lambda: "[seen 20" in alerts(p), 6), alerts(p))
    t.key(apart.ESCAPE)
    p.that("Escape goes back to the line, as it was", t.until(lambda: t.shows()["at"] == "you" and t.shows()["line"] == "half a line more"), (t.shows()["at"], t.shows()["line"]))
    t.clear()
    # By its key, and more than one.
    for i in range(3):
        call(p, "The gate is red, %d." % i)
    p.that("three are said in one button", t.until(lambda: button(t) == "3 alerts \u00b7 vision"), button(t))
    t.key(A, apart.CTRL, apart.SHIFT)
    p.that("its key shows the first of them", t.until(lambda: "The gate is red, 0." in face.words(t, "shown") and button(t) == "2 alerts \u00b7 vision"), (button(t), face.words(t, "shown")))
    t.key(A, apart.CTRL, apart.SHIFT)
    p.that("the same key right after it opens no other: a second press was meant for the first", own.stays(lambda: button(t) == "2 alerts \u00b7 vision", 0.4), button(t))
    time.sleep(0.6)
    t.key(A, apart.CTRL, apart.SHIFT)
    p.that("and then the next", t.until(lambda: "The gate is red, 1." in face.words(t, "shown") and button(t) == "1 alert \u00b7 vision"), (button(t), face.words(t, "shown")))
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    t.enter("show last letter")
    p.that("a letter that is shown by its command was seen as well", t.until(lambda: "The gate is red, 2." in face.words(t, "shown") and button(t) == "") and until(lambda: "[not seen yet]" not in alerts(p), 6), (button(t), alerts(p)))
    t.key(apart.ESCAPE)
    # In the other looks of that row.
    t.until(lambda: t.shows()["at"] == "you")
    for full in (False, True):
        for buttons in (False, True):
            t.until(lambda: t.shows()["full"] == full and t.shows()["buttons"] == buttons)  # noqa: B023
            time.sleep(0.3)
            before = t.shows()["places"][0]["box"][1]
            call(p, "Look here.")
            p.that("%s, with %s: it is there, and the places stay where they are" % ("over the whole screen" if full else "in the strip", "buttons" if buttons else "rows"),
                   t.until(lambda: button(t) == "1 alert \u00b7 vision" and t.shows()["alert"][3] > 0) and own.stays(lambda: t.shows()["places"][0]["box"][1] == before, 0.3), (before, t.shows()["places"][0]["box"], t.shows()["alert"]))  # noqa: B023
            press(t)
            p.that("and a click there does it", t.until(lambda: button(t) == "" and "Look here." in face.words(t, "shown")), (button(t), t.shows()["at"]))
            t.key(apart.ESCAPE)
            t.until(lambda: t.shows()["at"] == "you")
            t.key(F2)
        t.key(F11) if not full else None
    # While something else is there.
    t.key(F3)
    t.until(lambda: t.shows()["at"] == "help")
    call(p, "While you read help.")
    t.until(lambda: button(t))
    t.key(A, apart.CTRL, apart.SHIFT)
    p.that("over help it opens too", t.until(lambda: "While you read help." in face.words(t, "shown")), (t.shows()["at"], face.words(t, "shown")[:200]))
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    call(p, "You were away.\n\n# With a second row")
    t.until(lambda: button(t))
    t.end()
    p.that("a terminal that is opened anew has it", t.start() and t.until(lambda: button(t) == "1 alert \u00b7 vision", 12), t.shows().get("alert"))
    press(t)
    p.that("until it is seen", t.until(lambda: button(t) == "" and "With a second row" in face.words(t, "shown")), (button(t), face.words(t, "shown")[:200]))


def whose(p):
    t = p.begin()
    call(p, "From ada, whom nobody asked for.", who="ada")
    n = call(p, "From vision.")
    p.that("to begin with it is the one to whom plain words go", t.until(lambda: button(t) == "1 alert \u00b7 vision"), button(t))
    p.that("and everybody else's is a letter: it stands in what was said", t.until(lambda: "From ada, whom nobody asked for." in t.said()), t.said()[-300:])

    def config(words):
        with open(os.path.join(p.data, "config.txt"), "w", encoding="utf-8") as f:
            f.write(words + "\n")
    config("alerts = Ada, grace")
    p.that("whom the file names counts at once, also for what came before", t.until(lambda: button(t) == "1 alert \u00b7 ada"), button(t))
    config("alerts = ada, vision")
    p.that("two of them", t.until(lambda: button(t) == "2 alerts \u00b7 ada, vision"), button(t))
    config("alerts = nobody")
    p.that("`nobody` ends it", t.until(lambda: button(t) == "") and (call(p, "Again."), own.stays(lambda: button(t) == "", 1.2))[1], button(t))
    p.that("and nothing is said to be seen that was not", alerts(p).count("[not seen yet]") == 2, alerts(p))
    config("alerts = vision")
    t.until(lambda: button(t) == "2 alerts \u00b7 vision")
    t.enter("show letter %d" % n)
    p.that("one that was seen stays so", t.until(lambda: button(t) == "1 alert \u00b7 vision") and until(lambda: alerts(p).count("[not seen yet]") == 1, 6), (button(t), alerts(p)))
    call(p, "For ada alone.", to="ada")
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    t.enter("call-me ada")
    p.that("under another name one has the alerts of that one, and no others", t.until(lambda: [a[2] for a in t.shows()["alerts"]] == ["For ada alone."]), t.shows()["alerts"])
    p.s.stop()
    t.until(lambda: "connected" not in t.shows()["standing"])
    p.that("they stay while no session is up", own.stays(lambda: button(t) == "1 alert \u00b7 vision", 0.5), button(t))
    t.enter("call-me grace")
    p.that("but not under a name whose they are not", t.until(lambda: "grace" in t.shows()["standing"] and button(t) == ""), (t.shows()["standing"], button(t)))


def places_(p):
    """Letters and Decisions, which have them too."""
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"])])
    first = call(p, "It waited since before you came.")
    t = p.begin()
    t.until(lambda: t.shows()["full"] and "Boxed or native?" in face.words(t, "decisions"))
    rows = lambda: face.words(t, "decisions")  # noqa: E731
    p.that("one that has waited for long stands first in Decisions as well", t.until(lambda: "vision calls you:  It waited since before you came." in rows() and rows().index("calls you") < rows().index("Boxed or native?")), rows())
    call(p, "This one is new.")
    p.that("one that came just now does not, and the button has both", t.until(lambda: button(t) == "2 alerts \u00b7 vision") and own.stays(lambda: "This one is new." not in rows(), 1.5), (button(t), rows()))
    face.click(t, "decisions", "It waited since")
    p.that("a click on it there shows the letter", t.until(lambda: "It waited since before you came." in face.words(t, "shown") and button(t) == "1 alert \u00b7 vision"), (button(t), face.words(t, "shown")[:200]))
    p.that("and it is gone there too", t.until(lambda: "calls you" not in rows()), rows())
    t.key(apart.ESCAPE)
    p.that("the agent hears of that one alone", until(lambda: re.search(r"#%d .*\[seen 20" % first, alerts(p)), 6) and alerts(p).count("[not seen yet]") == 1, alerts(p))


def stands(p):
    """A letter that only stands there was not seen, wherever the keys are: whoever left the PC with the keys in Letters saw none."""
    t = p.begin()
    t.key(F11)
    t.until(lambda: t.shows()["full"])
    t.key(face.digit([x["what"] for x in t.shows()["places"]].index("letters") + 1), apart.ALT)
    p.that("the keys are in Letters", t.until(lambda: t.shows()["at"] == "letters"), t.shows()["at"])
    here = lambda: face.words(t, "letters")  # noqa: E731
    call(p, "Please don't push yet.\n\nThe gate is red, and I am mending it.")
    p.that("the newest stands there whole, by itself", t.until(lambda: "The gate is red, and I am mending it." in here()), here())
    p.that("its button is there all the same, and stays", t.until(lambda: button(t) == "1 alert \u00b7 vision", 3) and own.stays(lambda: button(t) == "1 alert \u00b7 vision", 4), button(t))
    p.that("and the agent does not hear that it was seen", "[not seen yet]" in alerts(p), alerts(p))
    p.s.guest("post", "joshua", "A letter after it.", who="vision")
    t.until(lambda: "A letter after it." in here())
    t.key(81), t.key(82), t.key(81)  # down, up, down
    p.that("nor by going through the rows", own.stays(lambda: button(t) == "1 alert \u00b7 vision", 1) and "[not seen yet]" in alerts(p), (button(t), here()))
    face.click(t, "letters", "Please don't push yet.")
    if button(t) and t.shows()["at"] != "shown":  # the first click chooses, as in the other lists
        time.sleep(0.6)
        t.key(apart.ENTER)
    p.that("opened, it is", t.until(lambda: t.shows()["at"] == "shown" and button(t) == "") and until(lambda: "[seen 20" in alerts(p), 6), (t.shows()["at"], button(t), alerts(p)))


def windows_(p):
    """In a window of its own: a row over its places, which comes and goes while no hand is there."""
    face.outbox(p, [face.asks(7, "Boxed or native?", ["boxed", "native"]), face.asks(8, "Larger letters?", ["yes", "no"])])
    t = p.begin()
    with open(os.path.join(p.data, "screens.txt"), "w") as f:
        f.write(FIRST + "\n" + LARGE + "\n")
    time.sleep(0.8)
    t.until(lambda: t.shows()["full"] and "Boxed or native?" in face.words(t, "decisions"))
    t.key(face.digit([x["what"] for x in t.shows()["places"]].index("decisions") + 1), apart.ALT)
    t.until(lambda: t.shows()["at"] == "decisions")
    t.key(apart.ENTER, apart.ALT, apart.SHIFT)
    w = lambda: t.shows()["windows"].get("2", {})  # noqa: E731
    p.that("a place has a window of its own, with no button in it", t.until(lambda: w().get("id")) and t.until(lambda: w()["alert"][0] == ""), w())
    top = lambda: next(x for x in t.shows()["places"] if x["what"] == "decisions")["box"][1]  # noqa: E731
    before = top()
    t.send(4, str(w()["id"]))
    stirs = [True]

    def stir():
        i = 0
        while stirs[0]:
            i += 1
            t.point(300 + i % 7, 200)
            time.sleep(0.2)
    hand = threading.Thread(target=stir)
    hand.start()
    call(p, "Please don't push yet.")
    p.that("while a hand is in it nothing moves under that: the first window has the button, and this one waits", t.until(lambda: button(t)) and own.stays(lambda: not w()["room"] and top() == before, 2), (w(), before, top()))
    stirs[0] = False
    hand.join()
    p.that("then it has it too, in a row of its own over what stands there", t.until(lambda: w()["alert"][0] == "1 alert \u00b7 vision" and top() > before, 6), (w(), before, top()))
    t.send(4, str(w()["id"]))
    t.click(*w()["alert"][1:3])
    t.send(4, "0")
    p.that("a click there shows the letter, in the first", t.until(lambda: "Please don't push yet." in face.words(t, "shown") and t.shows()["keys_in"] == 0), (t.shows()["at"], t.shows()["keys_in"]))
    p.that("and it is gone in both", t.until(lambda: button(t) == "" and w()["alert"][0] == ""), (button(t), w()))
    p.that("with its row, once the hand has gone", t.until(lambda: not w()["room"] and top() == before, 6), (w(), before, top()))


def signs(t):
    """The signs that it has in the taskbar for an alert, each with whether it stands there and nowhere else: (words, only there)."""
    small = lambda h: bool(t.desktop.there.submit(lambda: apart.u.IsIconic(apart.W.HWND(h))).result())  # noqa: E731
    return [(w[1], small(w[0])) for w in t.desktop.windows(t.pid) if w[2] and " alert" in w[1]]


def with_a_sign(p, seconds=0):
    """Before the terminal begins: it is to have its sign, which Windows holds for so long, at the least. In all other checks it has
    none, as each of them asks Windows to make a window minimized, and all who ask for that at this PC wait for one another."""
    with open(os.path.join(p.data, "sign.txt"), "w") as f:
        f.write(str(int(seconds * 1000)))


def made(t):
    """The sign is ready, and not to be seen yet: it takes as long as Windows likes, once, as the terminal is put away the first time.
    The window is there from the first moment of that. What its thread puts on it as soon as it has it says that it is through."""
    has = apart.u.GetWindowLongPtrW
    has.restype, has.argtypes = apart.C.c_ssize_t, [apart.W.HWND, apart.C.c_int]

    def one():
        what = apart.C.create_unicode_buffer(40)
        return any(apart.u.GetClassNameW(apart.W.HWND(w[0]), what, 40) and what.value == "WeaverOS sign" and has(w[0], -21) for w in t.desktop.windows(t.pid))
    began, there = time.monotonic(), own.until(one, 90)
    print("the sign was ready after %.1f s" % (time.monotonic() - began))
    return there


def tell_sign(t, message, a=0):
    """What Windows says to it: 0x112 with 0xF120, that it was clicked, and 0x10, its cross."""
    w = next(w[0] for w in t.desktop.windows(t.pid) if w[2] and " alert" in w[1])
    t.desktop.there.submit(lambda: apart.u.PostMessageW(apart.W.HWND(w), message, a, 0)).result()


ONE, TWO = [("1 alert \u00b7 vision  \u00b7  WeaverOS", True)], [("2 alerts \u00b7 vision  \u00b7  WeaverOS", True)]


def sign(p):
    """While the terminal is put away: its sign in the taskbar, and nothing else is anywhere."""
    sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
    import agent
    with_a_sign(p)
    t = p.begin()
    t.key(apart.ESCAPE)
    p.that("Escape puts it away, and it has no sign", t.until(lambda: not t.shown()) and signs(t) == [], signs(t))
    made(t)
    p.s.guest("post", "joshua", "a letter without a mark", who="vision")
    call(p, "From ada, whom nobody asked for.", who="ada")
    p.that("a letter lights none, nor does an alert of somebody whom the person did not name", own.stays(lambda: signs(t) == [], 1.5), signs(t))
    first = call(p, "Please don't push yet.")
    p.that("an alert has its sign in the taskbar, at once and in the button's words", t.until(lambda: signs(t) == ONE, 3), signs(t))
    p.that("and nothing comes up", own.stays(lambda: not t.shown() and signs(t) == ONE, 1), (t.shown(), signs(t)))
    told = os.path.getmtime(t.told)
    p.that("nor does the terminal work on for it, unseen", own.stays(lambda: os.path.getmtime(t.told) == told, 4), time.time() - told)
    second = call(p, "It is still red.")
    p.that("a second one is said by the same sign", t.until(lambda: signs(t) == TWO, 3), signs(t))
    elsewhere = agent.Loom(p.s.home, "joshua", credential="secret-of-joshua")
    elsewhere.call("living.mail.SeeAlert", {"n": first, "tag": 0}, "living.mail")
    p.that("one that was seen at another terminal is not on it any more", t.until(lambda: signs(t) == ONE, 3), signs(t))
    elsewhere.call("living.mail.SeeAlert", {"n": second, "tag": 0}, "living.mail")
    p.that("and with the last of them it goes", t.until(lambda: signs(t) == [], 3) and not t.shown(), signs(t))
    elsewhere.close()

    call(p, "Now, please.")
    t.until(lambda: signs(t) == ONE)
    tell_sign(t, 0x112, 0xF120)
    p.that("a click on it brings the terminal, with the button in it, and the sign is gone", t.until(t.shown) and t.until(lambda: button(t) == "1 alert \u00b7 vision") and signs(t) == [], (t.shown(), t.shows()["alert"], signs(t)))
    time.sleep(0.6)
    t.key(apart.ESCAPE)
    p.that("put away without having seen it, one has the sign again", t.until(lambda: not t.shown() and signs(t) == ONE), (t.shown(), signs(t)))
    tell_sign(t, 0x10)
    p.that("its cross takes the sign away, and not what it stands for", t.until(lambda: signs(t) == []) and "[not seen yet]" in alerts(p), signs(t))
    call(p, "And one more.")
    p.that("the next one has it there again", t.until(lambda: signs(t) == TWO, 3), signs(t))
    t.hotkey()
    p.that("the hotkey brings the terminal as ever", t.until(t.shown) and t.until(lambda: signs(t) == []), (t.shown(), signs(t)))
    for _ in range(2):
        t.until(lambda: button(t))
        press(t)
        t.until(lambda: t.shows()["at"] == "shown")
        time.sleep(0.8)
    p.that("both are seen", button(t) == "", button(t))
    t.key(apart.ESCAPE)
    t.until(lambda: t.shows()["at"] == "you")
    time.sleep(0.6)
    t.key(apart.ESCAPE)
    p.that("then there is none any more", t.until(lambda: not t.shown()) and own.stays(lambda: signs(t) == [], 1), signs(t))

    # It takes no step while it is away. Whoever comes and goes meanwhile is looked after beside it.
    p.s.stop()
    time.sleep(1)
    p.that("a session that began anew meanwhile", p.s.start(), p.s.read("said.txt"))
    until(lambda: "joshua" in p.s.guest("who", who="vision").split("not here")[0], 10, 0.5)
    time.sleep(4)  # it asks to be told, at the next look around
    call(p, "The other session is up.")
    p.that("has its alerts there too", t.until(lambda: signs(t) == ONE, 3), signs(t))
    p.that("asked to quit it does, sign and all", t.again("--chore", "quit") == 0 and until(lambda: not t.running(), 5), (t.running(), signs(t)))

    # As it comes with the sign-in: it was never seen.
    t.more = ["--out-of-sight"]
    t.start()
    p.that("one that began out of sight has the sign for what waits, and does not come up", made(t) and t.until(lambda: signs(t) == ONE, 3) and not t.shown(), (t.shown(), signs(t)))


def desk_of():
    import below
    return below.Desk


def below_(p):
    """Over the whole screen the terminal is the desk, and goes and comes with all that lies over it."""
    import below
    with_a_sign(p)
    t = below.begin(p)
    there = lambda: [w for w in p.order() if " alert" not in w]  # noqa: E731
    p.opens("one")
    p.another(90, 80, *below.MOST)
    p.has_keys(below.OTHERS)
    p.lies(below.OTHERS, "one", "desk")
    box = p.box(below.OTHERS)
    p.key()
    p.lies("one", "desk", below.OTHERS)
    p.key()
    p.that("all of it is put away", t.until(lambda: p.order() == [below.OTHERS]), p.order())
    made(t)
    call(p, "Please don't push yet.")
    p.that("an alert has its sign, and brings up neither the desk nor a game, nor does it touch another program's window", t.until(lambda: signs(t) == ONE, 3) and own.stays(lambda: there() == [below.OTHERS] and p.box(below.OTHERS) == box, 1.5), (p.order(), signs(t)))
    tell_sign(t, 0x112, 0xF120)
    p.that("a click on it brings the desk with the game over it, as the hotkey does", p.lies("one", "desk", below.OTHERS) and signs(t) == [], (p.order(), signs(t)))
    p.that("and the button is there", t.until(lambda: button(t) == "1 alert \u00b7 vision"), button(t))
    p.key()
    p.that("put away once more, unseen: the sign, and nothing else of ours", t.until(lambda: signs(t) == ONE and there() == [below.OTHERS]), (p.order(), signs(t)))
    p.key()
    p.that("and the hotkey brings all of it back as it lay", p.lies("one", "desk", below.OTHERS) and signs(t) == [] and p.box(below.OTHERS) == box, (p.order(), signs(t)))
    # Somebody plays, over the whole screen, and the terminal is put away: once a game of another program's, and once one of ours.
    x0, y0, x1, y1 = p.box("desk")
    p.key()
    t.until(lambda: there() == [below.OTHERS])
    tell_sign(t, 0x10)
    t.until(lambda: signs(t) == [])
    t.put_window(p.handle(below.OTHERS), x0, y0, x1 - x0, y1 - y0)
    p.rises(below.OTHERS)
    p.has_keys(below.OTHERS)
    whole = t.until(lambda: p.box(below.OTHERS) == (x0, y0, x1, y1))
    call(p, "While you play.")
    small = lambda h: bool(p.there(lambda: apart.u.IsIconic(apart.W.HWND(h))))  # noqa: E731
    p.that("over a game that has the whole screen nothing comes, and the game stays as it is", whole and t.until(lambda: signs(t) == TWO, 3) and own.stays(lambda: there() == [below.OTHERS] and p.box(below.OTHERS) == (x0, y0, x1, y1) and not small(p.handle(below.OTHERS)), 1.5), (p.order(), p.box(below.OTHERS)))
    t.put_window(p.handle(below.OTHERS), *box[:2], box[2] - box[0], box[3] - box[1])
    p.key()
    p.lies("one", "desk", below.OTHERS)
    one, was = p.handle("one"), p.box("one")
    t.put_window(one, x0, y0, x1 - x0, y1 - y0)
    t.until(lambda: p.box("one") == (x0, y0, x1, y1))
    p.rises("one")
    p.has_keys("one")
    p.key()
    t.until(lambda: p.order()[0] == "desk")  # fetched from under it
    p.key()
    t.until(lambda: there() == [below.OTHERS])
    call(p, "And now?")
    p.that("a game of ours that went away with the desk stays away with it", t.until(lambda: signs(t) and signs(t)[0][0].startswith("3 alerts"), 3) and own.stays(lambda: there() == [below.OTHERS], 1.5), (p.order(), signs(t)))
    tell_sign(t, 0x112, 0xF120)
    p.that("and is there again once somebody clicks the sign", t.until(lambda: sorted(there()) == sorted(["one", "desk", below.OTHERS])) and not small(one) and signs(t) == [], (p.order(), signs(t)))
    t.put_window(one, *was[:2], was[2] - was[0], was[3] - was[1])
    p.rises("one")
    p.rises(below.OTHERS)
    p.has_keys(below.OTHERS)
    p.lies(below.OTHERS, "one", "desk")
    call(p, "And another one.")
    p.that("while it is up behind something it has its button, and no sign", t.until(lambda: button(t) == "4 alerts \u00b7 vision") and own.stays(lambda: signs(t) == [] and p.order() == [below.OTHERS, "one", "desk"], 1), (button(t), p.order(), signs(t)))


def pulse(p):
    """At rest a window with an alert takes no more steps than one without, and shows a few pictures in some seconds."""
    t = p.begin()

    def measured(seconds=14):
        t.until(lambda: t.shows()["rests"], 12)
        time.sleep(4)  # both ends of it are at rest
        a, pa = t.shows()["steps"], t.shows()["pulses"]
        time.sleep(seconds)
        b, pb = t.shows()["steps"], t.shows()["pulses"]
        spent = max(b[1] - a[1], 0.001)
        return (b[0] - a[0]) / spent, (pb - pa) / spent
    t.point(5, 5)
    without, _ = measured()
    call(p, "Please don't push yet.")
    t.until(lambda: button(t))
    with_, pictures = measured()
    print("steps a second: %.1f without an alert, %.1f with one; pictures of the pulse: %.2f a second" % (without, with_, pictures))
    p.that("a window at rest takes some steps now and then, and not sixty in a second", 0 < without < 30, without)
    p.that("with an alert it takes no more of them", with_ < without * 1.25 + 2, (without, with_))
    p.that("and its pulse is a few pictures in some seconds, and does go on", 0.5 < pictures < 4, pictures)
    p.that("the letter is there as before", (press(t), t.until(lambda: "Please don't push yet." in face.words(t, "shown")))[1], t.shows()["at"])


def held(p):
    """Windows may hold whoever makes a window minimized, for many seconds, and a sign is one. Only the sign may wait for that."""
    sys.path.insert(0, os.path.join(REPO, "kit", "mcp"))
    import agent
    long = 8 + 4 * own.PATIENCE  # more than all that is asked of it meanwhile may take
    with_a_sign(p, long)
    t = p.begin()
    t.key(apart.ESCAPE)
    t.until(lambda: not t.shown())
    began = time.monotonic()  # the sign is made as it is put away for the first time
    first = call(p, "Please don't push yet.")
    p.that("while the sign is held it is not there", own.stays(lambda: signs(t) == [], 1), signs(t))
    a = time.monotonic()
    t.hotkey()
    up = t.until(lambda: t.shown() and button(t) == "1 alert \u00b7 vision")
    p.that("and nothing else is: the hotkey brings the terminal at once, and it has heard the alert", up and own.soon(a, 2), (time.monotonic() - a, t.shown(), button(t)))
    time.sleep(0.6)
    t.key(apart.ESCAPE)
    t.until(lambda: not t.shown())
    elsewhere = agent.Loom(p.s.home, "joshua", credential="secret-of-joshua")
    elsewhere.call("living.mail.SeeAlert", {"n": first, "tag": 0}, "living.mail")
    elsewhere.close()
    p.that("all of that was while it was held", time.monotonic() - began < long, time.monotonic() - began)
    p.that("a sign that would come late does not come for an alert that was seen meanwhile", own.stays(lambda: signs(t) == [], began + long + 2 - time.monotonic()), signs(t))
    call(p, "It is still red.")
    made(t)
    p.that("the next one has its sign", t.until(lambda: signs(t) == ONE, 3), signs(t))
    tell_sign(t, 0x112, 0xF120)
    p.that("and a click on it brings the terminal", t.until(t.shown) and t.until(lambda: button(t) == "1 alert \u00b7 vision") and t.until(lambda: signs(t) == []), (t.shown(), button(t), signs(t)))
    t.end()
    t.start()
    t.until(t.let_in)
    t.key(apart.ESCAPE)
    t.until(lambda: not t.shown())
    time.sleep(0.5)
    a, ear = time.monotonic(), t.ear()
    t.desktop.there.submit(lambda: apart.u.PostMessageW(apart.W.HWND(ear), 0x8002, 0, 0)).result()  # as an installer asks it to end
    p.that("told to end while the sign is held, the terminal ends at once", own.until(lambda: not t.running(), 10, 0.02) and own.soon(a, 3), time.monotonic() - a)


PARTS = {"letter": (letter, {}), "button": (button_, {}), "whose": (whose, {}), "places": (places_, {}), "stands": (stands, {}), "windows": (windows_, {}), "sign": (sign, {}), "held": (held, {}), "below": (below_, {}), "pulse": (pulse, {})}

if __name__ == "__main__":
    sys.exit(own.tried(lambda name, **how: (Tools if name == "letter" else desk_of() if name == "below" else Part)(name, **how), PARTS))
