"""persons: what only a person may say to the session, each of it said by an agent, by one from another account, and by a person; and
in a session whose guests file names no person at all. An agent is refused, and told why and what to do instead; the person is not refused
for that reason. It is the proof that a change to how that is asked changed nothing for anybody.

For core/who, the desk's gate in session/gate.hpp and desk.hpp, and what the rest of the session asks of it.
"""
CHECK = {"seconds": 60}

import hashlib
import json
import os
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402
from trial import PIECE, REPO, Check, Trial, client, own, system, until  # noqa: E402
import apps  # noqa: E402 - its .zips

DESK = "living.desk"
ELSEWHERE = "\\\\.\\pipe\\weaveros-check-nobody-is-here"  # a path that is on no disk of this PC, and leads to nobody
NOT_HERE = "only a person names another"


def rows(s, zips):
    """{what is said: (its shape and fields, the words by which an agent is refused)}, for those that are asked before anything is done."""
    out = {
        "drop": ("Drop", dict(name="nothing", keep=False, delete_kept=False), "only a person of this session takes an application out"),
        "change live": ("ChangeLive", dict(name="runs", path="count", to="7", sure=True), "only a person changes what an application keeps while it runs"),
        "end live": ("EndLive", dict(name="runs", n=0, keep=False, sure=False, all=False), "only a person takes back or keeps what was changed live"),
        "look at a text": ("LookText", dict(name="runs"), "only a person is told the text of 'runs' as it is by now"),
        "change a text": ("ChangeText", dict(name="runs", text="another"), "only a person changes the text of an application"),
        "keep a text": ("KeepText", dict(name="runs"), "only a person makes the next version of an application out of its text"),
        "give settings": ("GiveSettings", dict(name="runs", **{"as": "spring"}, only=""), "only a person hands on what they set of an application"),
        "lay settings": ("LaySettings", dict(name="runs", path="spring.txt"), "only a person lays a file of settings on an application"),
        "back as it was": ("Back", dict(name="nothing", as_it_was=True), "so a person of this session says it"),
        "move now": ("Move", dict(name="runs", to=os.path.join(own.folder("there"), "runs"), now=True), "that is a person's to say"),
        "get an address": ("Get", dict(name="https://example.invalid/ada/garden"), "a person of this session names an address that is not in the list"),
        "hand over to the core that runs": ("HandOver", dict(why="", core=core_of(s)), "that core runs already; to begin it anew is for a person of this session"),
        "hold": ("Hold", dict(name="nobody", why=""), "only a person of this session holds an agent"),
        "open root": ("OpenRoot", {}, "root is for a person of this session"),
        "trust": ("Trust", dict(name="nothing", back=False), "out of its box: a guest with"),
    }
    if system.WINDOWS:
        out.update({
            "load from elsewhere": ("Load", dict(name="a", path=ELSEWHERE, assets="", watch=False), NOT_HERE),
            "load with files from elsewhere": ("Load", dict(name="a", path=PIECE, assets=ELSEWHERE, watch=False), NOT_HERE),
            "reload from elsewhere": ("Reload", dict(name="runs", path=ELSEWHERE), NOT_HERE),
            "load a weave from elsewhere": ("LoadWeave", dict(name="b", path=ELSEWHERE, role="check.b", watch=False), NOT_HERE),
            "hand over to one elsewhere": ("HandOver", dict(why="", core=ELSEWHERE), NOT_HERE),
            "take from elsewhere": ("Take", dict(path=ELSEWHERE), NOT_HERE),
        })
    else:
        out["lift"] = ("Lift", dict(name="nobody"), "only a person of this session lifts a hold or a denial")
        out["presses"] = ("Presses", dict(how="refuse"), "only a person of this session says that")
    return out


#: Those that ask for somebody whom the guests file calls a person, also where it names none. All others are anybody's there.
STRICT = {"trust", "hold", "open root", "lift", "presses", "load from elsewhere", "load with files from elsewhere", "reload from elsewhere", "load a weave from elsewhere", "hand over to one elsewhere", "take from elsewhere"}
#: What anybody may say, that stands beside something that only a person may.
ANYBODYS = {"Unload": dict(name="nothing"), "Back": dict(name="nothing", as_it_was=False), "Move": dict(name="runs", to="C:/nowhere/there", now=False), "Get": dict(name="nothing-is-called-this"), "Presses": dict(how=""),
            "Launch": dict(name="nothing"), "LookApps": dict(name=""), "Who": dict(name=""), "LookApprovals": {}, "AskStatus": {}, "ReadNotes": dict(piece="", since=0), "LookWindows": {}, "AwaitApproval": dict(name="nothing")}
A_PERSONS = ("a person", "root is for", "is for a person")
#: Each rule of core/who, and what it is tried by: one of those above, words that are held to further down, or another check.
TRIED = {"trust": "trust", "drop": "drop", "change_live": "change live", "end_live": "end live", "give_settings": "give settings", "lay_settings": "lay settings", "look_text": "look at a text", "change_text": "change a text", "keep_text": "keep a text", "back_as_it_was": "back as it was", "get_an_address": "get an address", "hold": "hold", "open_root": "open root", "lift": "lift", "presses": "presses",
         "load_elsewhere": "load from elsewhere", "reload_elsewhere": "reload from elsewhere", "load_weave_elsewhere": "load a weave from elsewhere", "hand_over_elsewhere": "hand over to one elsewhere", "take_elsewhere": "take from elsewhere",
         "move_now": "move now", "hand_over_to_itself": "hand over to the core that runs", "shut_down": "only a person of this session ends it", "move_from_another_account": "is not for a guest from another account to ask",
         "take_other_files": "only its files are others", "load_other_files": "has the files that it came with", "take_what_was_refused": "the person said no to this build", "look_live": "what stands in them is for a person to see", "look_settings": "settings.py",
         "load_no_library": "there is no library at", "reload_no_library": "paths.py", "load_weave_no_library": "paths.py", "hand_over_no_library": "paths.py", "move_theirs": "moves.py",
         "take_last_place": "", "get_last_place": ""}  # which of two that ask at one moment is the first cannot be held to
WHOSE = {"person": "a person's", "named": "a person's, by name", "this_account": "not for one from another account", "this_account_or_person": "not for one from another account, but a person"}


def table():
    """The rows of core/who as they are written: [(rule, word, when, who, asked, what)]."""
    with open(os.path.join(REPO, "core", "who", "who.hpp"), encoding="utf-8") as f:
        return re.findall(r'\{Rule::(\w+), "([\w.]+)", When::(\w+), Who::(\w+), Asked::(\w+),\s*"((?:[^"\\]|\\.)*)",', f.read())


def written(c):
    """The table, this check and the page say the same."""
    all_ = table()
    c.that("each rule of the table is tried here, or it is said by what", len(all_) > 20 and {r[0] for r in all_} == set(TRIED), {r[0] for r in all_} ^ set(TRIED))
    with open(__file__, encoding="utf-8") as f:
        here = f.read().replace(f.name, "")
    lost = [r for r, by in TRIED.items() if by and not by.endswith(".py") and here.count('"%s' % by) + here.count(by) < 3]
    c.that("and what it is tried by is there", not lost, lost)
    named = {r[0] for r in all_ if r[3] == "named"}
    c.that("those for whom a person has to be named are the ones that are held to that", {r for r, by in TRIED.items() if by in STRICT} == named, {r for r, by in TRIED.items() if by in STRICT} ^ named)
    with open(os.path.join(REPO, "kit", "guest", "README.md"), encoding="utf-8") as f:
        page = re.findall(r"^\| (.*?) \| ((?:a person's|not for one).*?) \|$", f.read().split("## What not everybody may say")[-1], re.M)
    says = list(dict.fromkeys((r[5], WHOSE[r[3]]) for r in all_))
    c.that("the page for guests has each row of it, and no other", page == says, [x for x in page + says if (x in page) != (x in says)])


def piece_of_its_own():
    """A piece in a folder that is called as it is, as `new` makes one: such a folder can be moved."""
    folder = os.path.join(own.folder("things"), "runs")
    os.makedirs(folder)
    return shutil.copy(PIECE, os.path.join(folder, system.library("runs")))


def every_rule(every):
    """The rules that these are about."""
    return {r for r, by in TRIED.items() if by in every}


def core_of(s):
    """The core that this session runs, by its path."""
    return s.guest("status").split("in the core ")[1].split(", running since")[0]


def says(s):
    door = json.loads(s.read("door.json"))["listen"]
    come = {}

    def say(who, shape, seconds=15, **fields):
        if who not in come:
            come[who] = client.Connection(door, "secret-of-" + who, claimed=who + "+compat")
        try:
            return repr(come[who].call("living." + shape, fields, role=DESK, timeout=seconds))
        except Exception as e:  # noqa: BLE001 - what is said is what is looked at
            return "%s: %s" % (type(e).__name__, e)
    return say


def main():
    c, zips = Check(), own.folder("zips")
    written(c)
    s = Trial("persons", guests=("ada", "grace", "joshua"))
    guests = json.loads(s.read("guests.json"))
    guests["guests"][1] = {"name": "grace", "credential_sha256": hashlib.sha256(b"secret-of-grace").hexdigest()}  # by a pass, from another account
    guests["guests"][2]["person"] = True
    s.write("guests.json", guests)
    try:
        c.that("the session starts", s.start(asking=True), s.read("said.txt"))
        say = says(s)
        s.guest("load", "runs", piece_of_its_own(), who="joshua")
        s.answer("runs", "allow")
        until(lambda: s.runs("runs"), 8)
        every = rows(s, zips)
        for what, (shape, fields, words) in every.items():
            for who in ("ada", "grace"):
                said = say(who, shape, **fields)
                # One from another account is told less of what is where on this PC, and that comes first.
                other = {"move now": "is not for a guest from another account to ask"}.get(what) if who == "grace" else None
                c.that("%s says `%s`, and is refused with why" % (who, what), said.startswith("Refused") and (other or words) in said, said)
        c.that("nothing came of any of it", s.runs("runs") and s.asked() == ["runs"] and "held by" not in s.guest("who"), (s.guest("status"), s.asked()))
        log = s.read("session.log")
        lost = [r for r in table() if r[4] == "first" and r[0] in every_rule(every) and "refused ada's %s: to %s is a person's" % (r[1], r[5]) not in log]
        c.that("each stands in the shared log, with the rule", not lost, (lost, log[-600:]))
        root = s.read(os.path.join("private", "root.log"))
        c.that("that an agent asked for root stands in root's own log", "TURNED AWAY" in root and "ada" in root, root[-300:])
        for what, (shape, fields, words) in every.items():
            if what != "hand over to the core that runs":  # which ends all that is here: last of all
                said = say("joshua", shape, **fields)
                c.that("the person says `%s`, and is not refused for that" % what, words not in said and not said.startswith("DispatchRefused"), said)
        for shape, fields in ANYBODYS.items():
            said = say("ada", shape, **fields)
            c.that("`%s` is an agent's to say too" % shape, not (said.startswith("Refused") and any(x in said for x in A_PERSONS)) and not said.startswith("DispatchRefused"), said)

        # ---- who is given another answer ----
        said = {who: say(who, "LookLive", name="runs", seen="", colour="") for who in ("ada", "joshua")}
        c.that("an agent sees which things an application keeps, and not what stands in them", "what stands in them is for a person to see" in said["ada"], said["ada"])
        c.that("the person sees that too", "what stands in them is for a person to see" not in said["joshua"] and "value" in said["joshua"], said["joshua"])
        said = say("grace", "Load", name="z", path=os.path.join(s.home, "guests.json"), assets="", watch=False), say("grace", "Load", name="z", path=os.path.join(s.home, "nothing.txt"), assets="", watch=False)
        c.that("one from another account is told the same of a file that is no library as of nothing", all("there is no library at" in x and "that can be loaded" in x for x in said), said)

        # ---- about an application that is installed ----
        code = apps.another("native", "1.0")
        take = lambda who, version, of: say(who, "Take", seconds=40, path=apps.make(zips, version, kind="native", code=of))  # noqa: E731
        take("joshua", "1.0", code)
        s.answer("garden", "allow")
        until(lambda: s.runs("garden"), 10)
        said = take("ada", "1.1", code)
        c.that("an agent does not put in the same code with other files, about which nobody would be asked", "only its files are others" in said and "a person of this session has to" in said, said)
        said = take("joshua", "1.1", code)
        c.that("the person does", "goes from 1.0 to 1.1" in said, said)
        library = os.path.join(s.home, "apps", "garden", "2", system.library("garden"))
        other = os.path.join(s.home, "other")
        os.makedirs(other)
        s.guest("close", "garden")
        said = say("ada", "Load", name="garden", path=library, assets=other, watch=False)
        c.that("nor does an agent load it with other files", "has the files that it came with" in said and not s.runs("garden"), said)
        said = say("joshua", "Load", name="garden", path=library, assets=other, watch=False)
        c.that("the person does that too", s.runs("garden"), said)
        denied = apps.another("native", "2.0")
        take("joshua", "2.0", denied)
        s.answer("garden", "deny")
        until(lambda: "waits for" not in s.guest("apps"), 8)
        said = take("ada", "2.0", denied)
        c.that("an agent does not ask again for a build that was refused", "the person said no to this build" in said, said)
        said = take("joshua", "2.0", denied)
        c.that("the person may", "waits for the person's answer" in said, said)
        s.answer("garden", "notnow")

        # ---- the end of it ----
        said = say("ada", "Shutdown", why="to see"), say("grace", "Shutdown", why="to see")
        c.that("nobody but a person ends the session", all("only a person of this session ends it" in x for x in said) and s.proc.poll() is None, said)
        shape, fields, words = every["hand over to the core that runs"]
        said = say("joshua", shape, **fields)
        c.that("the person may have the core that runs begun anew, once they allow it as any other", words not in said and "'core' waits for the person's decision" in said, said)
        began = lambda: s.guest("status").partition("running since ")[2].partition(")")[0]  # noqa: E731
        was = began()
        time.sleep(1.1)  # it is said to the second
        s.answer("core", "allow")
        c.that("and so it is", until(lambda: began() not in ("", was), 30), s.read("session.log")[-900:])
        said = says(s)("joshua", "Shutdown", why="to see")
        c.that("and ends it", "the session ends after this turn" in said, said)
    finally:
        s.stop()

    # ---- where nobody is called a person ----
    s = Trial("nobody", guests=("ada", "grace"))
    try:
        s.start()
        say = says(s)
        s.guest("load", "runs", piece_of_its_own())
        for what, (shape, fields, words) in rows(s, zips).items():
            if what == "hand over to the core that runs":
                continue
            said = say("ada", shape, **fields)
            c.that("where the guests file names no person, `%s` is %s" % (what, "nobody's" if what in STRICT else "anybody's"), (words in said) == (what in STRICT), said)
        c.that("what stands in what an application keeps, too", "is for a person to see" not in say("ada", "LookLive", name="runs", seen="", colour=""))
        c.that("and so is the end of the session", "the session ends after this turn" in say("ada", "Shutdown", why="to see"))
    finally:
        s.stop()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
