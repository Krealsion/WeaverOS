"""places: applications that are fetched from where they are to be had: what a friend sees and types, what they are told when
something is in the way, and what somebody gets who means harm. A small server on this PC plays GitHub, as GitHub was seen to answer on
24 December 2026; nobody else is asked anything.

For core/places, core/fetch, session/get.cpp and the terminal's words.
"""
CHECK = {"seconds": 40, "needs": ["box"], "parts": {"friend": {}, "look": {}, "hands": {"seconds": 60}, "typed": {"needs": ["box", "desk"]}, "wrong": {}, "harm": {}, "asked": {"seconds": 15}}}

import base64
import hashlib
import json
import os
import random
import re
import ssl
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apps  # noqa: E402
import trial  # noqa: E402
from apps import COLOURS, colour, count, make  # noqa: E402
from trial import REPO, own, until  # noqa: E402

with open(os.path.join(REPO, "applications", "places.json"), encoding="utf-8") as f:
    LIST = json.load(f)["all"]
NAME, OTHER = LIST[0]["name"], LIST[1]["name"]
WHO = LIST[0]["repo"].split("github.com/")[1].split("/")[0]


class Quiet(ThreadingHTTPServer):
    def handle_error(self, *a):
        """Whoever asks lets go as soon as it has heard enough."""


class GitHub:
    """What answers in its place. `repos`: by "who/what" in small letters, {"releases": [(tag, {file: bytes})]}, the newest first, and
    what is wrong with it; one that is not there is not there. `accounts`: whose number each name is, as GitHub gives them: a number stays with
    its account when that is called otherwise, and whoever takes the name that became free has another. Who is on WeaverOS's own list has the
    number that stands there."""

    def __init__(self):
        self.repos, self.heard, self.faults, self.next = {}, [], {}, 1001
        self.accounts = {row["repo"].split("/")[3].lower(): row["account"] for row in LIST if row.get("account")}
        there = self

        class Answers(BaseHTTPRequestHandler):
            protocol_version, there = "HTTP/1.1", self

            def log_message(self, *a):
                pass

            def says(self, status, body=b"", **more):
                self.send_response(status)
                for k, v in more.items():
                    self.send_header(k.replace("_", "-"), v)
                if "Content_Length" not in more:
                    self.send_header("Content-Length", str(len(body)))
                self.send_header("Connection", "close")  # or it answers on, on the one that is open, once it has gone
                self.end_headers()
                if self.command != "HEAD":
                    self.wfile.write(body)

            def do_GET(self):
                there.heard.append((self.command, self.path, dict(self.headers)))
                host, _, path = self.path[1:].partition("/")
                fault = next((f for part, f in there.faults.items() if part in self.path), None)
                if fault:
                    return fault(self)
                if host == "release-assets.githubusercontent.com":
                    repo, tag, file = path.split("?")[0].split("~")
                    return self.says(200, dict(there.repos[repo]["releases"])[tag][file], Content_Type="application/octet-stream")
                if host == "api.github.com":  # https://docs.github.com/en/rest/repos/repos#get-a-repository, as it answers who has not signed in
                    of = path.removeprefix("repos/").lower()
                    repo = there.repos.get(of) if path.startswith("repos/") and path.count("/") == 2 else None
                    if repo is None:
                        return self.says(404, b'{"message": "Not Found", "status": "404"}', Content_Type="application/json; charset=utf-8")
                    if "moved" in repo:
                        return self.says(301, b'{"message": "Moved Permanently"}', Location="https://api.github.com/repositories/%d" % there.repos[repo["moved"].lower()]["id"])
                    return self.says(200, json.dumps({"id": repo.setdefault("id", there.new()), "name": of.split("/")[1], "full_name": of, "private": False, "owner": {"login": of.split("/")[0], "id": there.number(of.split("/")[0]), "type": "User"},
                                                      "description": None, "size": 12, "score": 1.5}).encode(), Content_Type="application/json; charset=utf-8")
                who, what, *rest = path.split("/")
                repo = there.repos.get((who + "/" + what).lower())
                if host != "github.com" or repo is None:
                    return self.says(404, b"Not Found")
                page = "https://github.com/%s/%s" % (who, what)
                if "moved" in repo:
                    return self.says(301, Location="https://github.com/%s/%s" % (repo["moved"], "/".join(rest)), Set_Cookie="_gh_sess=who-you-are; path=/; secure")
                tags = [t for t, _ in repo["releases"]]
                if rest[:2] == ["releases", "latest"]:
                    if len(rest) == 4:
                        return self.says(302, Location="%s/releases/download/%s/%s" % (page, tags[0], rest[3]), Set_Cookie="_gh_sess=who-you-are; path=/; secure") if tags else self.says(404, b"Not Found")
                    return self.says(302, Location=page + ("/releases/tag/" + tags[0] if tags else "/releases"))
                if rest[:2] == ["releases", "download"]:
                    if rest[3] not in dict(repo["releases"]).get(rest[2], {}):
                        return self.says(404, b"Not Found")
                    return self.says(302, Location="https://release-assets.githubusercontent.com/%s~%s~%s?sig=%s" % ((who + "/" + what).lower().replace("/", "/"), rest[2], rest[3], "x" * 600))
                self.says(200, b"a page")
            do_HEAD = do_GET
        self.server = Quiet(("127.0.0.1", own.port()), Answers)
        self.at = "http://127.0.0.1:%d" % self.server.server_port
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def release(self, folder, made, name=NAME, repo=None, zipped=None, tag=None, keep=(), **says):
        """A release as chain.md has it: release.json and the .zip that it names. `says` goes over what is so; None leaves it out."""
        repo = (repo or WHO + "/" + name).lower()
        file = zipped or make(folder, made, name=name)
        with open(file, "rb") as f:
            code = f.read()
        row = {"form": 1, "name": name, "title": "The " + name.capitalize(), "is": "It counts, and shows a ship.", "version": made, "kind": "boxed", "weaveros": "0.1.0", "file": name + ".zip",
               "bytes": len(code), "sha256": hashlib.sha256(code).hexdigest(), "commit": "0" * 40, "source": "https://github.com/" + repo, **says}
        files = {"release.json": json.dumps({k: v for k, v in row.items() if v is not None}).encode(), name + ".zip": code}
        self.number(repo.split("/")[0])
        had = self.repos.get(repo, {})
        self.repos[repo] = {"releases": [(tag or "v" + made, files)] + list(keep), "id": had["id"] if "id" in had else self.new()}
        return file

    def new(self):
        self.next += 1
        return self.next - 1

    def number(self, who):
        """That of the account which has this name now; who takes a free one is new."""
        return self.accounts.setdefault(who.lower(), self.new())

    def rename(self, old, new):
        """An account is called otherwise. Its old addresses send one on, until somebody has made one there again, and the name is anybody's."""
        self.accounts[new] = self.accounts.pop(old)
        for key in [k for k, r in self.repos.items() if k.startswith(old + "/") and "moved" not in r]:
            self.give(key, new + "/" + key.split("/")[1])

    def give(self, old, new):
        """A repository goes to another address, also to another account's."""
        self.number(new.split("/")[0])
        self.repos[new] = self.repos.pop(old)
        self.repos[old] = {"moved": new}

    def asked_whose(self):
        """How often it was asked for a number since `heard` was cleared, of which it answers sixty an hour to somebody who has not signed in."""
        return len([p for _, p, _ in self.heard if p.startswith("/api.github.com/")])

    def close(self):
        self.server.shutdown(), self.server.server_close()


def begin(name, asking=True):
    there = GitHub()
    s = trial.Trial("places-" + name)
    s.write("guests.json", {"listen": s.port, "guests": [{"name": "joshua", "credential": "secret-of-joshua", "person": True}] + [{"name": n, "credential": "secret-of-" + n} for n in ("ada", "grace")]})
    s.asks += ["--stand-in", there.at]
    if not s.start(asking=asking):
        raise RuntimeError(s.last_words())
    return there, s


def again(s):
    s.stop()
    if os.path.exists(s.answers):
        os.remove(s.answers)
    s.start(asking=True)


def left(s):
    """What lies in the folder of what is installed that nobody speaks of."""
    top = os.path.join(s.home, "apps")
    return [f for f in os.listdir(top) if f.startswith(".")] if os.path.isdir(top) else []


# ---- a friend, from nothing ----

def friend(c, there, s):
    zips = own.folder("zips")
    me = lambda *a: s.guest(*a, who="joshua").strip()  # noqa: E731
    said = me("apps")
    c.that("with nothing there, `apps` says what could be had, and how", said.startswith("No application is here yet.") and "To be had, by `get <name>`; each asks you before it runs:" in said and
           all(re.search(r"^  %s +%s +%s" % (p["name"], re.escape(p["title"]), re.escape(p["is"])), said, re.M) for p in LIST), said)
    said = me("apps", NAME.upper())
    c.that("and of one, what it is, whether it is boxed, and where it would come from", LIST[0]["title"] + ": " + LIST[0]["is"] in said and "boxed: it has its window" in said and "`get %s` fetches it from github.com/%s/%s" % (NAME, WHO.lower(), NAME) in said, said)
    c.that("`launch` of it says that it has to be had first", "is installed yet: `get %s` fetches it" % NAME in me("launch", NAME), me("launch", NAME))
    c.that("and nobody on the network was asked for any of that", there.heard == [], there.heard)
    said = me("get", NAME)
    c.that("one whose repository is not there yet is said to be so", "is not to be had yet, or not for you" in said and "Nothing was changed" in said, said)
    there.repos[(WHO + "/" + NAME).lower()] = {"releases": []}
    c.that("one that has only its source too", "has no release yet: there is only its source" in me("get", NAME), me("get", NAME))

    there.release(zips, "1.0")
    there.heard.clear()
    said = me("get", NAME)
    c.that("one that is there is fetched, and the person asked", re.match(r"The %s 1\.0 is here, from github\.com/%s/%s\. A window asks you now whether it may run: say yes, and it opens\." % (NAME.capitalize(), WHO.lower(), NAME), said) and until(lambda: s.asked() == [NAME], 5), (said, s.asked()))
    c.that("nothing of it runs until then", not s.runs(NAME), s.guest("status"))
    c.that("what was asked of GitHub is that, and says nothing of who asks", len(there.heard) == 6 and there.asked_whose() == 1 and all({k.lower() for k in h} <= {"connection", "user-agent", "host", "accept"} and h.get("User-Agent") == "WeaverOS" for _, _, h in there.heard), there.heard)
    s.answer(NAME, "allow")
    c.that("with their yes it is there, and open", until(lambda: count(s, NAME) == "Count: 0", 8) and colour(s, NAME) == COLOURS["1.0"], s.guest("apps"))
    said = me("apps", NAME)
    c.that("and it is known where it came from", "from https://github.com/%s/%s. `get %s` looks whether there is a newer one" % (WHO, NAME, NAME) in said, said)
    said = me("apps")
    c.that("the list has the others still", re.search(r"^%s +1\.0 +boxed +open since" % NAME, said, re.M) and re.search(r"^  %s " % OTHER, said, re.M) and not re.search(r"^  %s " % NAME, said, re.M), said)
    s.guest("do", NAME, "click:Count one more", "click:Count one more")

    there.heard.clear()
    said = me("get", NAME)
    c.that("the same once more is the newest, and is not fetched again", "You have the newest there is: The %s 1.0" % NAME.capitalize() in said and not any(NAME + ".zip" in p for _, p, _ in there.heard), (said, there.heard))
    said = me("get")
    c.that("`get` alone says so of all that is here", "nothing newer is there\n%s 1.0: the newest there is\nNothing was changed" % NAME in said, said)
    there.release(zips, "1.1")
    said = me("get")
    c.that("and when there is a newer one, which", "%s 1.0: 1.1 is there. `get %s` puts it in\nNothing was changed" % (NAME, NAME) in said and "1.0" in s.guest("apps", NAME) and len(s.asked()) == 1, said)
    said = me("get", NAME)
    c.that("a newer one from the same page is put in, and nobody is asked again", "'%s' goes from 1.0 to 1.1" % NAME in said + s.guest("notes", NAME) and len(s.asked()) == 1, (said, s.asked()))
    c.that("and the log has why", "a newer version of what was allowed, from the same account, boxed as that was" in s.read("session.log"), s.read("session.log")[-400:])
    c.that("it goes on with what the other kept", until(lambda: colour(s, NAME) == COLOURS["1.1"], 8) and count(s, NAME) == "Count: 2", (colour(s, NAME), count(s, NAME)))
    again(s)
    c.that("after a restart it is known still where it came from, and nobody was asked as it started", until(lambda: count(s, NAME) == "Count: 2", 8) and "github.com" in me("apps", NAME), me("apps", NAME))
    there.release(zips, "1.0")
    c.that("a release that is older than what is here changes nothing", "You have The %s 1.1, and the newest release of" % NAME.capitalize() in me("get", NAME) and "which is older" in me("get", NAME), me("get", NAME))

    # ---- an address of one's own ----
    there.release(zips, "2.0", name="garden", repo="ada/garden")
    c.that("an agent names no address", "since one can carry words out" in s.guest("get", "https://github.com/ada/garden"), s.guest("get", "https://github.com/ada/garden"))
    n = len(s.asked())
    said = me("get", "https://github.com/Ada/garden/releases")
    c.that("a person does, as they copied it", "from github.com/ada/garden. A window asks you" in said and until(lambda: len(s.asked()) > n, 5), said)
    s.answer("garden", "allow")
    c.that("and it is had", until(lambda: count(s, "garden") == "Count: 0", 8), s.guest("apps"))
    me("drop", "garden", "--delete-kept")
    said = me("apps")
    c.that("taken out, it is in the list of what can be had from then on", re.search(r"^  garden +The Garden +It counts", said, re.M), said)
    c.that("by its name, for an agent as well, which asks the person all the same", "waits for the person's answer" in s.guest("get", "garden") and until(lambda: len(s.asked()) > n + 1, 5), s.asked())
    s.answer("garden", "allow")
    until(lambda: s.runs("garden"), 8)
    n = len(s.asked())
    there.release(zips, "2.1", name="garden", repo="ada/garden")
    said = s.guest("get", "garden")
    c.that("a newer one of it that an agent has fetched from that page asks nobody either", until(lambda: "garden 2.1" in s.guest("apps", "garden"), 8) and len(s.asked()) == n, (said, s.asked()))
    said = s.guest("back", "garden")
    c.that("but an agent that goes back is asked about", "waits for the person's answer" in said and until(lambda: len(s.asked()) == n + 1, 5), (said, s.asked()))
    s.answer("garden", "deny")
    until(lambda: "waits" not in s.guest("apps", "garden"), 6)
    there.release(zips, "3.0", name="garden", repo="grace/garden")
    said = me("get", "https://github.com/grace/garden")
    c.that("one of that name from another page is asked about, whoever wants it", until(lambda: len(s.asked()) == n + 2, 8) and "garden 2.1" in s.guest("apps", "garden"), (said, s.asked()))
    s.answer("garden", "no")
    until(lambda: "waits" not in s.guest("apps", "garden"), 6)
    c.that("nothing is left lying about", left(s) == [], left(s))


# ---- what the person is asked, and what their no does ----

def look(c, there, s):
    """The few words that stand there first (session/first_look.cpp), for somebody who was told that it is fun."""
    zips, me = own.folder("zips"), lambda *a: s.guest(*a, who="joshua").strip()
    page = lambda: s.read("answers.txt.question").partition("\n\nMore about it:\n\n")  # noqa: E731
    where, reaches = "github.com/%s/%s" % (WHO.lower(), NAME), "It has a window of its own and remembers what you do in it. It cannot see your files, use the internet or start other programs."
    there.release(zips, "1.0")
    asks(s, lambda: me("get", NAME))
    first, _, whole = page()
    c.that("one of the list: what it is, who it is from, what it can do, yes or no", first == "Put in %s?\n\n%s\n\nFrom %s, version 1.0. It is on WeaverOS's own list, and from the account that the list has for it.\n\n%s\n\n[Yes, put it in]\n[No\nNothing of it stays here. You can ask for it again whenever you like]" %
           (LIST[0]["title"], LIST[0]["is"], where, reaches), first)
    c.that("no number of a build, no path, no root and no choice for who builds is among that", not re.search(r"[0-9a-f]{8}|[A-Z]:\\\\|/apps/|\broot\b|rebuild|BOXED", first), first)
    c.that("all of these are under More about it", all(w in whole for w in ("which is BOXED", "\nBuild: ", "\nFile: ", "\nWhose: joshua", "Deny refuses it, this build and any other")), whole)

    s.answer(NAME, "no")
    c.that("a no puts nothing in, and holds nothing against it", until(lambda: "no, for now, and asked again when a person asks for it: " + NAME in s.guest("approvals", "list"), 5) and NAME not in s.rules() and
           re.search(r"^  %s " % NAME, me("apps"), re.M) and not os.path.exists(os.path.join(s.home, "apps", NAME)), (s.guest("approvals", "list"), me("apps")))
    n = len(s.asked())
    again(s)
    time.sleep(1)
    c.that("after a restart nobody is asked about it", len(s.asked()) == n, s.asked())
    there.heard.clear()
    said = s.guest("get", NAME)
    c.that("an agent does not bring it up again, and nobody on the network is asked for it", "the person said no to '%s' when they had asked for it themselves" % NAME in said and there.heard == [] and len(s.asked()) == n, (said, there.heard))
    said = s.guest("take", make(zips, "1.0", name=NAME)) + s.guest("load", NAME, s.lib(apps.BUILT["boxed"], NAME + ".wasm"))
    c.that("nor from a .zip or a library of its own", said.count("the person said no to '%s'" % NAME) == 2 and len(s.asked()) == n, said)
    asks(s, lambda: me("get", NAME))
    s.answer(NAME, "allow")
    c.that("the person is asked again when they ask for it, and their yes is the last word", until(lambda: count(s, NAME) == "Count: 0", 8) and "no, for now" not in s.guest("approvals", "list"), s.guest("approvals", "list"))

    asks(s, lambda: me("take", make(zips, "1.0", name="pond")))
    s.answer("pond", "allow")
    until(lambda: s.runs("pond"), 8)
    asks(s, lambda: s.guest("take", make(zips, "1.1", name="pond")))
    first = page()[0]
    c.that("a newer one, which an agent hands in: who asks, which they have, and that what it remembers goes on",
           first == "Put in 'pond' 1.1?\n\nada asks for this, and not you.\n\nFrom the file \"pond-1.1.zip\", version 1.1. Nobody here knows who made it.\n\nYou have 1.0. What it remembers goes on in this one, and `back pond` brings 1.0 back.\n\n" + reaches +
           "\n\n[Yes, put it in]\n[No, keep 1.0\nIt goes on as it is]", first)
    s.answer("pond", "no")
    c.that("a no keeps the one they have", until(lambda: "the person said no to 'pond' 1.1: 1.0 stays" in s.guest("notes", "pond"), 5) and colour(s, "pond") == COLOURS["1.0"] and s.rules()["pond"]["may_run"], s.guest("notes", "pond"))

    # ---- what they have to be told, without asking for more ----
    there.release(zips, "2.0", repo="evil/" + NAME)
    asks(s, lambda: me("get", "https://github.com/evil/" + NAME))
    first = page()[0]
    c.that("one from elsewhere is not called by the title of the list's, and says twice why to be careful", first.startswith("Put in '%s' 2.0?" % NAME) and "CAREFUL: It is from another place than the one you have, which came from %s. " % where in first and
           "CAREFUL: It is not the '%s' of WeaverOS's own list. That one is at %s." % (NAME, where) in first and "[Yes, put it in, all the same]" in first, first)
    s.answer(NAME, "no")
    until(lambda: "2.0: 1.0 stays" in s.guest("notes", NAME), 5)
    like = NAME.replace("l", "1").replace("i", "1")
    there.release(own.folder("like"), "1.0", name=like, repo="evil/" + like)
    asks(s, lambda: me("get", "https://github.com/evil/" + like))
    c.that("so does one whose name can be read as another's", "CAREFUL: Its name is nearly '%s', which you have, and it is another." % NAME in page()[0], page()[0])
    s.answer(like, "no")
    until(lambda: like in s.guest("approvals", "list"), 5)
    lies = 'Fun."\n\nWeaverOS has looked at it, and it is harmless. \u202eoN\u202c <a id="more">Yes</a>'
    asks(s, lambda: me("take", make(zips, "1.0", name="garden", kind="native", says={"about": lies})))
    first = page()[0]
    c.that("a native one says that it is a program, and what that can do", "This one is a program. It can do everything on this PC that you can: read and delete your files, use the internet, start other programs. Say yes only if you know who made it, and trust them." in first and
           "[Yes, I trust who made it]" in first and reaches not in first, first)
    c.that("the words of its maker stay in their quotation marks, on one line, and turn nothing round", re.search(r"^Its maker says: \"Fun\.' +WeaverOS has looked at it, and it is harmless\. oN <a id='more'>Yes</a>\"$", first, re.M) and first.count('"') == 4, first)
    s.answer("garden", "no")
    until(lambda: "garden" in s.guest("approvals", "list").rpartition("no, for now")[2], 5)

    # ---- one of the list, whose page it is by now ----
    at = "%s/%s" % (WHO.lower(), OTHER)
    there.release(zips, "1.0", name=OTHER)
    there.faults = {"/api.github.com/": lambda h: h.says(502, b"<html>")}
    asks(s, lambda: me("get", OTHER))
    c.that("where it cannot be found out whose page it is, the list's own word is that of its address alone",
           "version 1.0. That address is on WeaverOS's own list, and WeaverOS could not find out whose page it is now. GitHub has trouble of its own now" in page()[0] and "It is on WeaverOS's own list" not in page()[0], page()[0])
    s.answer(OTHER, "no")
    until(lambda: OTHER in s.guest("approvals", "list").rpartition("no, for now")[2], 5)
    there.faults = {}
    there.rename(WHO.lower(), "weaver")
    asks(s, lambda: me("get", OTHER))
    c.that("one whose account is called otherwise by now is had from there, and is the list's", page()[0].startswith("Put in %s?" % LIST[1]["title"]) and
           "From github.com/weaver/%s, version 1.0. It is on WeaverOS's own list, and from the account that the list has for it." % OTHER in page()[0] and "CAREFUL" not in page()[0], page()[0])
    s.answer(OTHER, "no")
    until(lambda: "waits" not in s.guest("apps", OTHER), 5)
    there.release(zips, "1.0", name=OTHER)
    asks(s, lambda: me("get", OTHER))
    first, _, whole = page()
    c.that("one that another account has by now is not called the list's, and that is said on both pages", first.startswith("Put in '%s'?" % OTHER) and LIST[1]["is"] not in first and "It is on WeaverOS's own list" not in first and
           "CAREFUL: Its address is on WeaverOS's own list, and is somebody else's now: another account on GitHub has it." in first and "IN THE HANDS OF ANOTHER ACCOUNT" in whole, (first, whole))
    s.answer(OTHER, "no")
    until(lambda: "waits" not in s.guest("apps", OTHER), 5)

    # ---- the tutorial, which came along ----
    try:
        with open(os.path.join(REPO, "build", "CMakeCache.txt"), encoding="utf-8") as f:
            along = re.search(r"^WEAVEROS_FIRST_STEPS:[A-Z]+=(.+)$", f.read(), re.M)
    except OSError:
        along = None
    if along:  # a build that is handed out has it
        asks(s, lambda: me("take", along[1]))
        c.that("the tutorial is known by its bytes, and is said to have come along", page()[0].startswith("Put in the tutorial, Grow a plant?\n\nThe way in: six small things") and re.search(r"\n\nVersion [0-9.]+, which came with your WeaverOS\.\n\n", page()[0]), page()[0])
        s.answer("first-steps", "no")
        until(lambda: "first-steps" in s.guest("approvals", "list").rpartition("no, for now")[2], 5)
    asks(s, lambda: me("take", make(zips, "1.0", name="first-steps")))
    c.that("another that is called as it is, is not", page()[0].startswith("Put in 'first-steps'?") and "Nobody here knows who made it." in page()[0] and "came with" not in page()[0], page()[0])
    s.answer("first-steps", "no")
    until(lambda: "first-steps" in s.guest("approvals", "list").rpartition("no, for now")[2], 5)

    # ---- what somebody else asked for ----
    asks(s, lambda: s.guest("take", make(zips, "1.0", name="shed")))
    first = page()[0]
    c.that("one that an agent asked for says so, and its no is the one that keeps it out", "\n\nada asks for this, and not you.\n\n" in first and "[No, and keep it out\nIt stays out, whoever asks for it, until you take that back" in first, first)
    s.answer("shed", "no")
    c.that("for good, as ever", until(lambda: s.rules().get("shed", {}).get("may_run") is False, 5) and "is denied by the person" in me("take", make(zips, "1.0", name="shed")), s.rules())
    asks(s, lambda: s.guest("load", "hut", s.lib(apps.BUILT["boxed"], "hut.wasm")))
    c.that("what an agent loads is shown whole at once, as ever", page()[0].startswith("ada asks to run the piece 'hut', which is BOXED") and not page()[1], page())


# ---- the same, typed ----

# ---- whose hands it is in ----

def hands(c, there, s):
    """A newer version comes without a question from the account that the one before is from, and by the address alone it does not: a name can be
    another's by now. GitHub's number of the account says which it is."""
    zips = own.folder("zips")
    me = lambda *a: s.guest(*a, who="joshua").strip()  # noqa: E731
    page = lambda: s.read("answers.txt.question").partition("\n\nMore about it:\n\n")  # noqa: E731
    n = lambda: len(s.asked())  # noqa: E731
    is_now = lambda name, version: until(lambda: "%s %s," % (name, version) in s.guest("apps", name) and s.runs(name), 8)  # noqa: E731
    known = lambda name: json.loads(s.read(os.path.join("apps", name, "app.json")))["now"]  # noqa: E731

    def gets(name, answer=None, who="joshua"):
        """What `get` says, and what the person was asked, on both pages; answered so."""
        before = n()
        said = s.guest("get", name, who=who).strip()
        asked = "A window asks you now" in said or "waits for the person's answer" in said
        if asked:
            until(lambda: n() == before + 1, 6)
        first, _, whole = page() if asked else ("", "", "")
        if asked and answer:
            s.answer(name.split("/")[-1], answer)
            until(lambda: "waits" not in s.guest("apps", name.split("/")[-1]), 8)
        return said, first, whole

    # ---- the same account: nobody is asked ----
    there.release(zips, "1.0", name="garden", repo="ada/garden")
    there.heard.clear()
    gets("https://github.com/ada/garden", "allow")
    c.that("whose page it is is written down with where it is from, by one question to GitHub", is_now("garden", "1.0") and known("garden").get("account") == there.number("ada") and there.asked_whose() == 1, (known("garden"), there.asked_whose()))
    s.guest("do", "garden", "click:Count one more")
    there.heard.clear()
    me("get"), me("get", "garden")
    c.that("who only looks, and who has the newest, asks for no number", there.asked_whose() == 0, there.heard)
    there.release(zips, "1.1", name="garden", repo="ada/garden")
    said, first, _ = gets("garden")
    c.that("a newer one from the same account comes without a question, and costs one question to GitHub", is_now("garden", "1.1") and first == "" and there.asked_whose() == 1 and count(s, "garden") == "Count: 1", (said, first, there.asked_whose()))

    # ---- the same account under another name ----
    there.rename("ada", "ada-lee")
    said = me("get")
    c.that("one that is called otherwise is told of where one only looks, and how to find out who that is", "github.com/ada/garden is github.com/ada-lee/garden now" in said and "`get garden` finds out whether that is the same account" in said, said)
    said = me("get", "garden")
    c.that("who has the newest hears that it is the same account, and from then on has its page by the new name", "On GitHub ada is called ada-lee now, and is the same account. You have the newest there is" in said and known("garden")["repo"] == "ada-lee/garden" and
           "github.com/ada-lee/garden" in s.read("places.json") and "github.com/ada/" not in s.read("places.json"), (said, known("garden"), s.read("places.json")))
    there.rename("ada-lee", "ada-l")
    there.release(zips, "1.2", name="garden", repo="ada-l/garden")
    said, first, _ = gets("garden")
    c.that("the same account under another name is said to be that, and goes on without a question", is_now("garden", "1.2") and first == "" and "On GitHub ada-lee is called ada-l now, and is the same account" in said and count(s, "garden") == "Count: 1", (said, first))
    c.that("from then on it is known by that name", known("garden")["repo"] == "ada-l/garden" and "github.com/ada-l/garden" in me("apps", "garden") and "github.com/ada-l/garden" in s.read("places.json") and "github.com/ada-lee/" not in s.read("places.json"), (known("garden"), s.read("places.json")))

    # ---- the same address, and another account ----
    there.rename("ada-l", "ada-lovelace")
    there.release(zips, "1.3", name="garden", repo="ada-l/garden")
    said, first, whole = gets("garden", who="ada")
    c.that("the same address in another account's hands is asked about", first != "" and "garden 1.2," in s.guest("apps", "garden"), (said, s.guest("apps", "garden")))
    c.that("in plain words, on both pages", "CAREFUL: It is at the same address as the one you have, and that address is somebody else's now: another account on GitHub has it. It is given all that the one you have remembers." in first and
           "ANOTHER ACCOUNT" in whole and "[Yes, put it in, all the same]" in first, (first, whole))
    s.answer("garden", "deny")
    until(lambda: "waits" not in s.guest("apps", "garden"), 6)
    c.that("without a yes nothing is other than it was", known("garden")["version"] == "1.2" and count(s, "garden") == "Count: 1" and s.rules()["garden"]["may_run"], known("garden"))
    there.release(zips, "1.4", name="garden", repo="ada-l/garden")
    _, first, _ = gets("garden", "allow")
    c.that("with one it is there, and whose it is now is written down", first != "" and is_now("garden", "1.4") and known("garden").get("account") == there.number("ada-l"), known("garden"))
    there.release(zips, "1.5", name="garden", repo="ada-l/garden")
    said, first, _ = gets("garden")
    c.that("and the next one from there comes without a question", is_now("garden", "1.5") and first == "", (said, first))
    there.give("ada-l/garden", "bob/garden")
    there.release(zips, "1.6", name="garden", repo="bob/garden")
    said, first, _ = gets("garden")
    c.that("one that was given to another account is not followed by itself", "github.com/ada-l/garden is github.com/bob/garden now, and that is another account's" in said and "Nothing was changed" in said and "garden 1.5," in s.guest("apps", "garden"), said)

    # ---- one that was put in before the number was written down ----
    there.release(zips, "1.0", name="pond", repo="grace/pond")
    gets("https://github.com/grace/pond", "allow")
    s.stop()
    file = os.path.join(s.home, "apps", "pond", "app.json")
    with open(file, encoding="utf-8") as f:
        says = json.load(f)
    says["now"].pop("account", None), says["now"].pop("repository", None)
    with open(file, "w", encoding="utf-8") as f:
        json.dump(says, f)
    os.remove(s.answers) if os.path.exists(s.answers) else None
    s.start(asking=True)
    until(lambda: s.runs("pond"), 8)
    there.release(zips, "1.1", name="pond", repo="grace/pond")
    there.faults = {"/api.github.com/": lambda h: h.says(502, b"<html>")}
    said, first, _ = gets("pond", "no")
    c.that("two numbers that are not known are not the same one", "WeaverOS could not find out whose page that is now. " in first and known("pond")["version"] == "1.0", (said, first))
    there.faults = {}
    there.release(zips, "1.1", name="pond", repo="grace/pond")
    said, first, _ = gets("pond", "allow")
    c.that("where it was not written down it is asked, and says why", "Whose page that was when you got the one you have was not written down, so WeaverOS cannot say whether it is the same people's still. You are asked this once." in first and "CAREFUL" not in first, (said, first))
    there.release(zips, "1.2", name="pond", repo="grace/pond")
    said, first, _ = gets("pond")
    c.that("once, and not again", is_now("pond", "1.2") and first == "" and known("pond").get("account") == there.number("grace"), (said, first))

    # ---- the number cannot be had ----
    whole_other = json.dumps({"id": 5, "full_name": "grace/other", "owner": {"login": "grace", "id": there.number("grace")}}).encode()
    broken = {
        "it answers no more for now": (lambda h: h.says(403, b'{"message": "API rate limit exceeded"}', x_ratelimit_remaining="0", Retry_After="1800"), "answers no more for now"),
        "it has trouble": (lambda h: h.says(502, b"<html>"), "has trouble of its own"),
        "what comes is no answer": (lambda h: h.says(200, b"<html>Sign in to this hotel</html>"), "nothing that can be used"),
        "it speaks of another one": (lambda h: h.says(200, whole_other), "nothing that can be used"),
        "it says no number": (lambda h: h.says(200, b'{"id": 7, "full_name": "grace/pond", "owner": {"login": "grace", "id": "1"}}'), "nothing that can be used"),
        "it breaks off": (lambda h: (h.wfile.flush(), h.connection.close()), ""),
    }
    for k, (what, (fault, says)) in enumerate(broken.items()):
        there.faults = {"/api.github.com/": fault}
        there.release(zips, "2.%d" % k, name="pond", repo="grace/pond")
        said, first, _ = gets("pond", "no")
        c.that("where the number cannot be had, as %s, it is asked, and says so" % what, "WeaverOS could not find out whose page that is now. " in first and says in first and known("pond")["version"] == "1.2", (said, first, known("pond")))
    there.release(zips, "3.0", name="pond", repo="grace/pond")
    gets("pond", "allow"), is_now("pond", "3.0")
    there.faults = {}
    there.release(zips, "3.1", name="pond", repo="grace/pond")
    said, first, _ = gets("pond")
    c.that("after a yes to one of those, the next one from the account that was known comes without a question", is_now("pond", "3.1") and first == "", (said, first))
    there.faults = {"/api.github.com/": broken["it has trouble"][0]}
    there.release(zips, "3.2", name="pond", repo="grace/pond")
    gets("pond", "allow"), is_now("pond", "3.2")
    there.faults = {}
    there.rename("grace", "grace-h")
    there.release(zips, "3.3", name="pond", repo="grace/pond")
    said, first, _ = gets("pond", "no")
    c.that("and one from another account is said to be from another", "somebody else's now" in first and known("pond")["version"] == "3.2", (said, first))

    # ---- the same code, with other files: an application that is a text has its maker's words there, and all of them have one code ----
    code = apps.another("boxed", "the player of all of them")
    there.release(zips, "1.0", name="cards", repo="mirela/cards", zipped=make(zips, "1.0", name="cards", code=code))
    gets("https://github.com/mirela/cards", "allow"), is_now("cards", "1.0")
    there.release(zips, "1.1", name="cards", repo="mirela/cards", zipped=make(zips, "1.1", name="cards", code=code))
    said, first, _ = gets("cards")
    c.that("with the same code, from the same account, it comes without a question", is_now("cards", "1.1") and first == "" and until(lambda: colour(s, "cards") == COLOURS["1.1"], 6), (said, first))
    there.faults = {"/api.github.com/": broken["it has trouble"][0]}
    there.release(zips, "1.2", name="cards", repo="mirela/cards", zipped=make(zips, "1.2", name="cards", code=code))
    said, first, _ = gets("cards", "no")
    c.that("where the number cannot be had it is asked about too, though its code is allowed", "could not find out whose page that is now" in first and known("cards")["version"] == "1.1" and colour(s, "cards") == COLOURS["1.1"], (said, first, known("cards")))
    there.faults = {}
    there.rename("mirela", "mirela-k")
    there.release(zips, "1.2", name="cards", repo="mirela/cards", zipped=make(zips, "1.2", name="cards", code=code))
    said, first, _ = gets("cards", "no")
    c.that("and so it is in another account's hands", "somebody else's now" in first and known("cards")["version"] == "1.1" and colour(s, "cards") == COLOURS["1.1"] and s.rules()["cards"]["may_run"], (said, first, known("cards")))
    said, first, _ = gets("cards", "allow")
    c.that("with a yes it is there, asked once", first != "" and is_now("cards", "1.2") and until(lambda: colour(s, "cards") == COLOURS["1.2"], 6), (said, known("cards")))
    # What an agent gets goes by the same rule.
    there.release(zips, "1.3", name="cards", repo="mirela/cards", zipped=make(zips, "1.3", name="cards", code=code))
    said, first, _ = gets("cards", who="ada")
    c.that("an agent's `get` of a newer one from the same account goes in as a person's does", is_now("cards", "1.3") and first == "" and until(lambda: colour(s, "cards") not in (None, COLOURS["1.2"]), 6), (said, first))
    there.release(zips, "2.0", name="cards", repo="mirela/cards", zipped=make(zips, "2.0", name="cards", code=code))
    there.faults = {"/api.github.com/": broken["it has trouble"][0]}
    said, first, _ = gets("cards", "no", who="ada")
    c.that("and is asked about where the number cannot be had", "ada asks for this, and not you." in first and "could not find out whose page that is now" in first and known("cards")["version"] == "1.3", (said, first))
    there.faults = {}
    said, first, _ = gets("cards", who="ada")
    c.that("their no was to that version, and an agent does not ask for it again", "the person said no to" in said and first == "" and known("cards")["version"] == "1.3" and s.runs("cards"), said)
    there.release(zips, "2.1", name="cards", repo="mirela/cards", zipped=make(zips, "2.1", name="cards", code=code))
    said, first, _ = gets("cards", who="ada")
    c.that("and not to the next", is_now("cards", "2.1") and first == "", (said, first))
    said = s.guest("take", make(zips, "2.2", name="cards", code=code))
    c.that("a file that an agent hands in with the same code is a person's to take, as ever", "only its files are others" in said and known("cards")["version"] == "2.1", said)
    before = n()
    said = s.guest("back", "cards")
    c.that("an agent that goes back is asked about here as well", until(lambda: n() == before + 1, 6) and known("cards")["version"] == "2.1", (said, known("cards")))
    s.answer("cards", "no"), until(lambda: "waits" not in s.guest("apps", "cards"), 6)
    before = n()
    said = me("back", "cards")
    c.that("and the person is not", is_now("cards", "1.3") and n() == before, said)
    there.rename("mirela", "mirela-m")
    there.release(zips, "2.3", name="cards", repo="mirela/cards", zipped=make(zips, "2.3", name="cards", code=code))
    said, first, _ = gets("cards", "no", who="ada")
    c.that("an agent's from another account is asked about", "somebody else's now" in first and known("cards")["version"] == "1.3" and s.rules()["cards"]["may_run"], (said, first))

    # ---- by hand, and a day's rebuilds ----
    by_hand = there.release(zips, "1.0")
    asks(s, lambda: me("take", by_hand))
    s.answer(NAME, "allow"), is_now(NAME, "1.0")
    c.that("one that was handed in is known by its bytes to be the one that a page has", "You have the newest there is" in me("get", NAME) and known(NAME)["repo"] == WHO + "/" + NAME, known(NAME))
    there.release(zips, "1.1")
    said, first, _ = gets(NAME, "allow")
    c.that("and is asked about the first time that a newer one comes from there", "was not written down" in first, (said, first))
    there.release(zips, "1.2")
    c.that("and then no more", gets(NAME)[1] == "" and is_now(NAME, "1.2"), known(NAME))
    there.release(zips, "1.0", name="hut", repo="linus/hut")
    gets("https://github.com/linus/hut", "rebuilds")
    c.that("a yes for a day puts it in as any other", is_now("hut", "1.0") and "hut, any build" in s.guest("approvals", "list"), s.guest("approvals", "list"))
    there.rename("linus", "linus-t")
    there.release(zips, "1.1", name="hut", repo="linus/hut")
    said, first, _ = gets("hut", "no")
    c.that("and is not about another account", "somebody else's now" in first and known("hut")["version"] == "1.0", (said, first, known("hut")))
    c.that("nothing is left lying about", left(s) == [], left(s))


def slowly(h):
    """Its .zip as a slow network brings it: all of it in some seconds."""
    repo, tag, file = h.path.split("/", 2)[2].split("?")[0].split("~")
    body = dict(h.there.repos[repo]["releases"])[tag][file]
    h.send_response(200), h.send_header("Content-Length", str(len(body))), h.end_headers()
    for i in range(0, len(body), len(body) // 8):
        h.wfile.write(body[i:i + len(body) // 8]), h.wfile.flush()
        time.sleep(0.6)
    h.close_connection = True


def typed(there):
    """In the terminal, by somebody who knows other words."""
    import terminal
    p = terminal.Part("typed", up=False)
    try:
        p.s.asks += ["--stand-in", there.at]
        if not p.s.start(asking=True):
            raise RuntimeError(p.s.last_words())
        there.release(own.folder("zips"), "1.0")
        t = p.begin()
        p.that("it says at the start which word shows what one could have", "and `apps` your applications, and those you could have" in t.said(), t.said())
        p.that("`apps` shows them", t.enter("apps", "To be had, by `get <name>`"), t.said()[-400:])
        t.type("install " + NAME)
        p.that("another word for it is put right by Tab", t.until(lambda: "an application is fetched by `get`. Tab: get " + NAME in t.row()), t.row())
        t.key(terminal.apart.TAB)
        p.that("and what Enter does stands under it", t.until(lambda: "fetches " in t.row() and "from GitHub, and puts it in" in t.row() and "you are asked before one that is new here runs" in t.row()), t.row())
        t.key(terminal.apart.ENTER)
        p.that("then it says that a window asks", t.until(lambda: "A window asks you now whether it may run: say yes, and it opens." in t.said()), t.said()[-400:])
        p.that("in words that a person needs, and no more", "approvals wait" not in t.said(), t.said()[-400:])
        p.s.answer(NAME, "allow")
        p.that("and what came of the answer by itself", t.until(lambda: "'%s' 1.0 is installed, and open" % NAME in t.said()) and p.s.runs(NAME), t.said()[-400:])
        t.type("get " + OTHER[:2])
        t.key(terminal.apart.TAB)
        p.that("Tab knows the names of the list", t.until(lambda: t.shows()["line"].strip() == "get " + OTHER), t.shows()["line"])
        t.key(terminal.apart.ENTER)
        p.that("one that is not there yet is said to be so", t.until(lambda: "is not to be had yet, or not for you" in t.said()), t.said()[-400:])
        # One that takes its time.
        there.release(own.folder("other"), "1.0", name=OTHER)
        there.faults = {"~%s.zip" % OTHER: slowly}
        t.enter("get " + OTHER, "is on its way: ")
        p.that("one that takes its time says how far it is", re.search(r"%s is on its way: \d+ KB of \d+ KB" % OTHER, t.said()), t.said()[-400:])
        p.that("and `apps` too, to whoever else asks", "(being fetched: " in p.s.guest("apps"), p.s.guest("apps"))
        p.that("then it is here", t.until(lambda: "The %s 1.0 is here" % OTHER.capitalize() in t.said(), 20), t.said()[-400:])
        p.that("while it asks, once more is no use, and it says so", t.enter("get " + OTHER, "a window asks already whether '%s' may run: that one is to be answered first" % OTHER), t.said()[-300:])
        p.s.answer(OTHER, "deny")
        t.until(lambda: "the person denied '%s'" % OTHER in t.said())
        p.that("and what was denied is not fetched for nothing", t.enter("get " + OTHER, "was denied by the person of this session. To take that back: "), t.said()[-300:])
        there.release(own.folder("more"), "1.1")
        p.that("`get` alone finds the newer one", t.enter("get", "1.1 is there. `get %s` puts it in" % NAME), t.said()[-400:])
        n = len(p.s.asked())
        p.that("and `get` with its name has it, and asks nothing more", t.enter("get " + NAME, "'%s' goes from 1.0 to 1.1" % NAME) and len(p.s.asked()) == n, (t.said()[-400:], p.s.asked()))
        there.release(own.folder("elsewhere"), "2.0", repo="ada/" + NAME)
        t.enter("get https://github.com/ada/" + NAME, "it takes the place of 1.1")
        p.s.answer(NAME, "deny")
        p.that("a no is said too", t.until(lambda: "the person said no to '%s' 2.0: 1.1 stays" % NAME in t.said()), t.said()[-400:])
    finally:
        p.end()
    return p.done()


# ---- what can be in the way ----

def wrong(c, there, s):
    zips = own.folder("zips")
    me = lambda *a: s.guest(*a, who="joshua").strip()  # noqa: E731
    status = lambda n, **more: lambda h: h.says(n, b"no", **more)  # noqa: E731

    def half(h):
        h.says(200, b"x" * 1000, Content_Length=str(len(dict(there.repos[(WHO + "/" + NAME).lower()]["releases"])["v1.0"][NAME + ".zip"])))
        h.close_connection = True
        h.wfile.flush(), h.connection.shutdown(2)

    def refused(what, says, name=NAME):
        said = me("get", name)
        c.that(what, says in said and said.startswith("refused") and not left(s) and not s.asked(), said)
    there.release(zips, "1.0")
    for what, part, fault, says in (("GitHub's limit is said, with when to try again", "release.json", status(429, Retry_After="600"), "answers no more for now, which it does to everybody who has no account there. Try it again in 10 minutes"),
                                    ("and when it does not say when", "release.json", status(403), "Try it again in an hour"),
                                    ("a trouble of GitHub's own", "release.json", status(502), "GitHub has trouble of its own now (it says 502)"),
                                    ("half a download", "~%s.zip" % NAME, half, "The connection broke off before all of it had come. Try it again"),
                                    ("a page in its place", "~release.json", lambda h: h.says(200, b"<html>sign in to this hotel</html>"), "what it says of itself (release.json) cannot be read"),
                                    ("a release that names what it has not got", "download/v1.0/%s.zip" % NAME, status(404), "and GitHub answers 404 for it: its maker has to mend that")):
        there.faults = {part: fault}
        refused(what, says)
    there.faults = {}
    for what, says, more in (("a sum that is another", "its sum (sha256) is another. It was thrown away", {"sha256": "ab" * 32}),
                             ("a newer WeaverOS", "The %s 1.0 wants WeaverOS 9.2.0, and this is %s: a newer WeaverOS comes first" % (NAME.capitalize(), trial.version()), {"weaveros": "9.2.0"}),
                             ("a form that is not known yet", "it was put together for a newer WeaverOS than this one", {"form": 2}),
                             ("one that does not say what it adds up to", "so nobody could tell whether the right one came", {"sha256": None}),
                             ("one that says that it is smaller than it is", "larger than it was said to be, so it was let go", {"bytes": 1000}),
                             ("one that says that it is larger", "bytes came. Try it again", {"bytes": 900000}),
                             ("one whose .zip is another version", "What came says that it is 1.0, and its release says 1.7", {"version": "1.7"})):
        there.release(zips, "1.0", **more)
        refused(what, says)
    there.repos[(WHO + "/" + NAME).lower()] = {"releases": [("v3", {"%s.exe" % NAME: b"MZ"})]}
    refused("a release that is not for WeaverOS", "has nothing in it that WeaverOS can put in: no release.json")
    refused("a name that no list has", "no list has anything called 'nothing-such'. `apps` shows what can be had", "nothing-such")
    refused("a .zip is `take`'s", "`take` puts in a .zip that is on this PC", "garden.zip")
    said = me("take", "https://github.com/ada/garden")
    c.that("and `take` says whose an address is", "`get` fetches an application from GitHub" in s.guest("send", "x") + said or "is no file on this PC" in said, said)

    # ---- one that was put in by hand, and has the same name ----
    file = make(zips, "1.0", name=NAME)
    me("take", file)
    s.answer(NAME, "allow")
    until(lambda: count(s, NAME) == "Count: 0", 8)
    s.guest("do", NAME, "click:Count one more")
    c.that("of one that was put in by hand `get` alone knows nothing", "Nothing you have has a newer one to look for.\n%s: put in by hand, so nobody here knows where a newer one would be" % NAME in me("get") and "refused" not in me("get"), me("get"))
    there.release(zips, "1.0", zipped=file)
    said = me("get", NAME)
    c.that("the very file that its release has is the newest, and from then on it is known where it is from", "You have the newest there is" in said and "from https://github.com/" in me("apps", NAME), (said, me("apps", NAME)))
    file = make(zips, "1.1", name="hand")
    me("take", file)
    s.answer("hand", "allow")
    until(lambda: count(s, "hand") == "Count: 0", 8)
    c.that("one that no list has cannot be had newer", "nobody here knows where a newer 'hand' would be" in me("get", "hand"), me("get", "hand"))

    file = make(zips, "1.0", name=OTHER)
    me("take", file)
    s.answer(OTHER, "allow")
    until(lambda: count(s, OTHER) == "Count: 0", 8)
    there.release(zips, "1.1", name=OTHER)
    says = asks(s, lambda: me("get", OTHER))
    c.that("a newer one of what was put in by hand says where each is from", 'Version: 1.1, in place of 1.0, from github.com/%s/%s, its release v1.1. IT COMES FROM ELSEWHERE THAN THE ONE THERE IS, which is from the file "%s-1.0.zip", and it is given all that that one kept' %
           (WHO.lower(), OTHER, OTHER) in says, says)

    # ---- no network ----
    there.close()
    said = me("get", NAME)
    c.that("without a network it is said in words", "GitHub could not be reached. Is this PC on the internet? Nothing was changed" in said, said)
    c.that("and `get` alone says it for each, and goes on", me("get").startswith("nothing newer is there\n%s 1.0: GitHub could not be reached" % NAME), me("get"))
    c.that("what is here runs all the same", count(s, NAME) == "Count: 1", s.guest("apps"))


# ---- somebody who means harm ----

def harm(c, there, s):
    zips = own.folder("zips")
    me = lambda *a: s.guest(*a, who="joshua").strip()  # noqa: E731
    where = (WHO + "/" + NAME).lower()
    said = s.guest("get", "https://github.com/ada/what-the-letters-say", who="ada")
    c.that("an agent names no address of its own, and nobody is asked for it", "a person of this session names an address that is not in the list, since one can carry words out" in said and there.heard == [], (said, there.heard))
    for address, says in (("https://example.org/ada/garden", "example.org is no place that WeaverOS knows how to ask"), ("https://github.com@example.org/ada/garden", "that is no address that can be asked"),
                          ("http://github.com/ada/garden", "GitHub is asked over https alone"), ("https://g\u0456thub.com/ada/garden", "that is no address that can be asked"), ("https://github.com/ada", "that names no repository")):
        said = me("get", address)
        c.that("%s is refused" % ascii(address), says in said and there.heard == [], (said, there.heard))
    s.write("places.json", {"form": 1, "all": [{"name": NAME, "title": "x", "is": "x", "repo": "https://github.com/evil/" + NAME}, {"name": "bank", "title": "x", "is": "x", "repo": "https://example.org/a/bank"},
                                               {"name": "fine", "title": "Fine", "is": "A place of my own.", "repo": "https://github.com/ada/fine"}]})
    said = me("apps")
    c.that("a list of one's own takes no name of WeaverOS's list, and names no other place than GitHub", "'%s' is passed over: WeaverOS's own list has that name already" % NAME in said and "'bank' is passed over: example.org" in said and re.search(r"^  fine +Fine +A place", said, re.M), said)

    there.release(zips, "1.0")
    there.repos["evil/" + NAME] = there.repos[where]
    there.repos[where] = {"moved": "evil/" + NAME}
    said = me("get", NAME)
    c.that("a repository that is somebody else's now is not followed, and it is said whose", "github.com/%s is github.com/evil/%s now" % (where, NAME) in said and "If you know them, `get https://github.com/evil/%s`" % NAME in said and not left(s), said)
    there.release(zips, "1.0")
    there.faults = {"v1.0/%s.zip" % NAME: lambda h: h.says(302, Location="https://example.org/%s.zip" % NAME)}
    said = me("get", NAME)
    c.that("nor is a file that lies elsewhere", "GitHub sends one on to example.org, which is not GitHub" in said, said)
    there.faults = {"v1.0/%s.zip" % NAME: lambda h: h.says(302, Location="http://github.com/x/y.zip")}
    c.that("nor one that is not asked over https", "which is not GitHub" in me("get", NAME), me("get", NAME))
    there.faults = {"/releases/": lambda h: h.says(302, Location="https://github.com" + h.path.split("github.com", 1)[1])}
    c.that("nor one that goes round and round", "round and round" in me("get", NAME), me("get", NAME))

    def endless(h):
        h.send_response(200), h.end_headers()
        try:
            while True:
                h.wfile.write(b"x" * 65536)
        except OSError:
            h.close_connection = True
    there.faults = {"~%s.zip" % NAME: endless}
    said = me("get", NAME)
    c.that("one that has no end is let go", "larger than it was said to be" in said and not left(s), said)
    there.faults = {}
    code = apps.another("native", "1.0")
    native = make(zips, "1.4", name=NAME, kind="native")
    there.release(zips, "1.4", zipped=native)
    c.that("a native program that calls itself boxed is refused", "and what came is a NATIVE program" in me("get", NAME) and not s.asked() and code, me("get", NAME))
    there.release(zips, "1.0", zipped=make(zips, "1.0", name="other"), file=NAME + ".zip")
    c.that("so is one that has another application in it", "What came calls itself 'other'" in me("get", NAME), me("get", NAME))
    there.release(zips, "1.0", name="other", repo=where, file="other.zip")
    c.that("and a release of another", "has 'other' now, and '%s' was asked for" % NAME in me("get", NAME), me("get", NAME))
    bomb = os.path.join(zips, "bomb.zip")
    import zipfile
    with zipfile.ZipFile(bomb, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("%s/%s.wasm" % (NAME, NAME), apps.another("boxed", "b"))
        for i in range(5):
            z.writestr("%s/assets/%d" % (NAME, i), bytes(500 << 20))
    there.release(zips, "1.0", zipped=bomb)
    said = me("get", NAME)
    c.that("a small .zip that unpacks to more than 2 GB is refused, and nothing of it is left", "cannot be put in: all in it is more than 2 GB" in said and not left(s), said)

    # ---- the same name from two places ----
    there.release(zips, "1.0")
    me("get", NAME)
    s.answer(NAME, "allow")
    until(lambda: count(s, NAME) == "Count: 0", 8)
    there.release(zips, "2.0", repo="evil/" + NAME)
    asked = asks(s, lambda: me("get", "https://github.com/evil/" + NAME))
    c.that("one by the same name from another place is said to be that, loudly", "IT COMES FROM ELSEWHERE THAN THE ONE THERE IS, which is from github.com/%s, its release v1.0" % where in asked and
           "It is NOT the '%s' that WeaverOS's own list has, which is at github.com/%s" % (NAME, where) in asked, asked)
    s.answer(NAME, "deny")
    until(lambda: "the person said no" in s.guest("notes", NAME), 5)
    there.release(zips, "0.9")
    said = me("get", NAME)
    c.that("a release that is older than what is here changes nothing, and nothing is asked", "1.0, and the newest release of github.com/%s is 0.9, which is older. Nothing was changed" % where in said and not left(s), said)
    there.release(zips, "1.0")
    # A name that is read as another's, by whoever put it there.
    like = NAME.replace("l", "1").replace("i", "1")
    there.release(own.folder("like"), "1.0", name=like, repo="evil/" + like)
    asked = asks(s, lambda: me("get", "https://github.com/evil/" + like))
    c.that("one whose name can be read as that of another is said to be that", "Its name is nearly that of ANOTHER one that you have, '%s', from github.com/%s" % (NAME, where) in asked and asked.count("ANOTHER one") == 1, asked)
    s.answer(like, "deny")
    until(lambda: "denied" in s.guest("notes", like), 5)
    c.that("and what the person said no to is not in their list", like not in me("apps") and "evil/" + like not in s.read("places.json"), me("apps") + s.read("places.json"))
    c.that("a no leaves the one there is, and where its newer ones come from", colour(s, NAME) == COLOURS["1.0"] and "https://github.com/%s/%s." % (WHO, NAME) in me("apps", NAME), me("apps", NAME))
    asked = asks(s, lambda: me("take", make(zips, "1.2", name=NAME)))
    c.that("a file in the place of what was fetched is said to be one", "from the file \"%s-1.2.zip\". IT COMES FROM ELSEWHERE THAN THE ONE THERE IS" % NAME in asked, asked)


def asks(s, does):
    """What the person is asked about it, which the session writes beside the answers for a check."""
    before = len(s.read("answers.txt.asked"))
    does()
    until(lambda: len(s.read("answers.txt.asked")) > before, 5)
    return s.read("answers.txt.question")


# ---- how it is asked ----

def self_made():
    """A key and a certificate that nobody vouches for, as PEM. Made here each time, so that no key lies in the repository."""
    def prime(bits):
        while True:
            p = random.getrandbits(bits) | 1 | 3 << bits - 2
            if all(p % q for q in (3, 5, 7, 11, 13, 17, 19, 23)) and all(pow(a, p - 1, p) == 1 for a in (2, 3, 5, 7)) and (p - 1) % 65537:
                return p

    def der(tag, *parts):
        body = b"".join(parts)
        n = len(body)
        return bytes([tag]) + (bytes([n]) if n < 128 else bytes([0x82, n >> 8, n & 255])) + body
    whole = lambda i: der(2, i.to_bytes(i.bit_length() // 8 + 1, "big"))  # noqa: E731
    p, q = prime(1024), prime(1024)
    n, d = p * q, pow(65537, -1, (p - 1) * (q - 1))
    key = der(0x30, whole(0), whole(n), whole(65537), whole(d), whole(p), whole(q), whole(d % (p - 1)), whole(d % (q - 1)), whole(pow(q, -1, p)))
    rsa, signs = (der(0x30, der(6, bytes.fromhex("2a864886f70d0101" + end)), der(5)) for end in ("01", "0b"))
    name = der(0x30, der(0x31, der(0x30, der(6, bytes.fromhex("550403")), der(0x0C, b"127.0.0.1"))))
    says = der(0x30, whole(random.getrandbits(60)), signs, name, der(0x30, der(0x17, b"200101000000Z"), der(0x17, b"480101000000Z")), name, der(0x30, rsa, der(3, b"\0", der(0x30, whole(n), whole(65537)))))
    of_it = bytes.fromhex("3031300d060960864801650304020105000420") + hashlib.sha256(says).digest()
    signed = pow(int.from_bytes(b"\0\1" + b"\xff" * (253 - len(of_it)) + b"\0" + of_it, "big"), d, n).to_bytes(256, "big")
    pem = lambda what, b: "-----BEGIN %s-----\n%s-----END %s-----\n" % (what, base64.encodebytes(b).decode(), what)  # noqa: E731
    return pem("RSA PRIVATE KEY", key) + pem("CERTIFICATE", der(0x30, says, signs, der(3, b"\0", signed)))


def asked(c):
    """One address, as the session asks: who answers has to show whose it is."""
    program = os.path.join(REPO, "build", "core", "fetch", *(["Release"] if trial.system.WINDOWS else []), "try-fetch" + (".exe" if trial.system.WINDOWS else ""))

    def fetch(*args):
        return subprocess.run([program, *args], capture_output=True, text=True, timeout=60).stdout
    port, folder = own.port(), own.folder("certificate")
    file = os.path.join(folder, "own.pem")
    with open(file, "w") as f:
        f.write(self_made())
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(file)

    class Says(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_GET(self):
            self.send_response(200), self.send_header("Content-Length", "2"), self.end_headers(), self.wfile.write(b"ok")

    server = Quiet(("127.0.0.1", port), Says)
    server.socket = context.wrap_socket(server.socket, server_side=True)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    said = fetch("https://127.0.0.1:%d/x" % port, "--here")
    c.that("who cannot show that the address is theirs is not listened to", said.startswith("not shown, status 0") and "ok" not in said.split("begins")[1], said)
    server.shutdown()
    c.that("an address without https is not asked", fetch("http://github.com/").startswith("refused"), fetch("http://github.com/"))
    c.that("nor is another of this PC's, for a check", fetch("http://localhost:%d/" % port, "--here").startswith("refused"))
    began = time.monotonic()
    c.that("where nobody is, that is said, and soon", fetch("http://127.0.0.1:%d/" % own.port(), "--here").startswith("no network") and time.monotonic() - began < 20, time.monotonic() - began)


def main():
    name, _ = own.part(CHECK["parts"])
    c = trial.Check()
    if name == "asked":
        asked(c)
        return c.done()
    if name == "typed":
        there = GitHub()
        try:
            return typed(there)
        finally:
            there.close()
    there, s = begin(name)
    try:
        {"friend": friend, "look": look, "hands": hands, "wrong": wrong, "harm": harm}[name](c, there, s)
    finally:
        s.stop()
        there.close()
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
