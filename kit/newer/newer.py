"""newer: what there is that is newer than the WeaverOS of this clone, and how it comes into it. `update` in the terminal is its page.

    python newer.py look [--agent <name>]      a row of JSON for each place, as soon as that one has answered
    python newer.py peek [agent] [web]         only whether something lies there that is not here yet: nothing at all is changed by it
    python newer.py take <place> [<commit>]    that commit into this clone, and nothing is built by it

The places are the folder in which an agent of yours lays things for you (`outbox` in config.txt), the repository on the web that this
clone came from, this folder itself, where it was changed and not built, and the way back. Looking changes nothing here but what Git keeps
beside your branches (`refs/weaveros/`).

It goes forward and nowhere else: never over what you changed and did not commit, never when you have commits that the newer one does not
know, and never onto another Loom or Zengine than the ones it was made with. What is taken is the commit that was shown, however the place
looks by then. The one before stays at hand (`refs/weaveros/before`), and `take back` goes there.

What an agent lays ready, in the folder that `outbox` names:

    next/ready.bundle        a Git bundle with the branch `ready`: `git bundle create ready.bundle ready`

What is new in it are the rows of its CHANGELOG.md that this clone's does not have (changes.py), wherever it comes from. Where there are none,
the titles of the commits stand there.
"""
import argparse
import concurrent.futures
import json
import os
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import changes  # noqa: E402
import system  # noqa: E402
import where  # noqa: E402

BEFORE = "refs/weaveros/before"
OLDER_BEFORE = "refs/vision/before"      # as it was called until this was here
FROM = "refs/weaveros/from-"
LONG = 25                                # seconds that a place may take: one that does not answer holds up no other
HOME = "https://github.com/Krealsion/WeaverOS.git"      # where a clone could look that knows no place on the web
MOST = 40                                # rows of what is new
LARGE = 1 << 30                          # bytes of a bundle


class Not(Exception):
    """Why something is not to be had, or is not done, in words for the person."""


def one_row(words, most=140):
    """Somebody else's words: one row, and nothing in it that a terminal or a page would take for a sign."""
    words = " ".join("".join(c if c.isprintable() else " " for c in str(words)).split()).replace("`", "'")
    return words if len(words) <= most else words[:most - 1].rstrip() + "\u2026"


class Clone:
    def __init__(self, folder=where.REPO):
        self.folder = folder
        self.sha = self.git("rev-parse", "HEAD")
        self.branch = self.git("symbolic-ref", "-q", "--short", "HEAD", ok=(0, 1))

    def git(self, *args, ok=(0,), seconds=LONG, whole=False):
        """What git says. It asks nobody: where it would want a password it has to say so."""
        env = {**os.environ, "GIT_TERMINAL_PROMPT": "0", "GCM_INTERACTIVE": "Never", "GIT_ASKPASS": "", "SSH_ASKPASS": "", "GIT_SSH_COMMAND": "ssh -oBatchMode=yes", "LC_ALL": "C"}
        try:
            r = subprocess.run(["git", "-C", self.folder, *args], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=seconds, env=env, stdin=subprocess.DEVNULL, **system.NO_WINDOW)
        except FileNotFoundError:
            raise Not("there is no Git here: `needs` gets it") from None
        except subprocess.TimeoutExpired:
            raise Not("no answer came within %d seconds" % seconds) from None
        if r.returncode not in ok:
            raise Not(one_row(next((l for l in reversed(r.stderr.splitlines()) if l.startswith(("fatal:", "error:"))), r.stderr.strip() or "git ended with %d" % r.returncode), 200))
        return r.stdout if whole else r.stdout.strip()

    def there(self, name):
        return self.git("rev-parse", "-q", "--verify", name + "^{commit}", ok=(0, 1, 128))

    def in_it(self, old, new):
        """Whether `new` has all that `old` has."""
        r = subprocess.run(["git", "-C", self.folder, "merge-base", "--is-ancestor", old, new], capture_output=True, **system.NO_WINDOW)
        return r.returncode == 0

    def changed(self):
        """The files that are changed here and in no commit. What Git was never told of is in nobody's way."""
        return [l[3:] for l in self.git("status", "--porcelain", "--untracked-files=no", whole=True).splitlines() if l.strip()]


def so_many(rows, most=MOST):
    """As many of these as are shown; and where that is not all, how many more there are, instead of a list that only ends."""
    if len(rows) <= most:
        return rows
    rows, more = rows[:most - 1], rows[most - 1:]
    while rows and rows[-1][0] == "head":  # a heading with nothing under it says that there is nothing
        more.insert(0, rows.pop())
    return rows + [("", "and %d more" % sum(r[0] != "head" for r in more))]


def said_of(clone, new):
    """What is new in it: the rows of its changelog that the one here does not have, or what its commits are called."""
    def page(commit):
        try:
            return clone.git("show", "%s:%s" % (commit, changes.FILE), whole=True)
        except Not:
            return ""      # one from before there was such a page
    out = [(r[0], *(one_row(w, most) for w, most in zip(r[1:], (140, 240)))) for r in changes.since(page(clone.sha), page(new))]
    return out or [("", one_row(t)) for t in clone.git("log", "--no-merges", "--format=%s", "-n", "1000", "%s..%s" % (clone.sha, new)).splitlines()]


def pins(clone, new):
    """Why it cannot be built with the Loom or the Zengine that is here, or "". Where this clone fetches them, it fetches the right ones."""
    try:
        with open(os.path.join(clone.folder, "weaveros.local.json"), encoding="utf-8-sig") as f:
            own = json.load(f)
        wants = json.loads(clone.git("show", new + ":weaveros.json"))
    except FileNotFoundError:
        return ""
    except (OSError, ValueError, Not) as e:
        return "what it is built with cannot be told: %s" % one_row(e)
    for part in ("loom", "zengine"):
        path, ref = (own.get(part) or {}).get("path"), (wants.get(part) or {}).get("ref")
        if not path or not ref:
            continue
        path = os.path.normpath(os.path.join(clone.folder, path))
        try:
            has = Clone(path).sha
        except (Not, OSError):
            return "whether the %s in %s is the one that it is made with cannot be told" % (part.capitalize(), path)
        if has != ref:
            return "it is made with %s %s, and yours in %s is at %s: that one comes first" % (part.capitalize(), ref[:7], path, has[:7])
    return ""


def not_onto(clone, new):
    """Why this commit cannot go on top of what is here, or ""."""
    changed = clone.changed()
    if changed:
        return "%s changed here and in no commit: %s. `commit` puts it into one, and then this goes on" % ("1 file is" if len(changed) == 1 else "%d files are" % len(changed), one_row(", ".join(changed[:3]), 120) + (" and more" if len(changed) > 3 else ""))
    if not clone.in_it(clone.sha, new):
        ahead = clone.git("rev-list", "--count", "%s..%s" % (new, clone.sha))
        return "you have %s that it does not know: they have to be joined first" % ("a commit" if ahead == "1" else ahead + " commits")
    return pins(clone, new)


def version(clone, new):
    try:
        said = re.search(r"project\(weaveros VERSION ([0-9][0-9.]*)", clone.git("show", new + ":CMakeLists.txt", whole=True))
        return said[1] if said else ""
    except Not:
        return ""


def offered(clone, place, name, new):
    """A row about a commit that is here by now, whoever brought it."""
    at = int(clone.git("log", "-1", "--format=%ct", new))
    row = {"place": place, "name": name, "commit": new, "at": at}
    if clone.in_it(new, clone.sha):
        return {**row, "state": "same", "words": "you have it" if new == clone.sha else "you have it, and more"}
    new_in_it = said_of(clone, new)
    commits = int(clone.git("rev-list", "--count", "--no-merges", "%s..%s" % (clone.sha, new)))
    was, is_ = version(clone, clone.sha), version(clone, new)
    return {**row, "state": "newer", "version": is_ if is_ != was else "", "new": so_many(new_in_it), "commits": commits, "why_not": not_onto(clone, new)}


# ---- the places ----

def typed(folder):
    return '"%s"' % folder if " " in folder else folder


def option(name):
    data = os.environ.get("WEAVEROS_DATA") or os.path.join(os.path.expanduser("~"), ".weaveros")
    try:
        with open(os.path.join(data, "config.txt"), encoding="utf-8-sig", errors="replace") as f:
            named = re.findall(r"(?m)^[ \t]*%s[ \t]*=[ \t]*(.*?)[ \t]*$" % name, f.read())
    except OSError:
        return ""
    return named[-1].strip('"') if named else ""


def from_agent(clone, name):
    folder = option("outbox")
    if not folder:
        return None
    bundle, name = os.path.join(folder, "next", "ready.bundle"), name or "your agent"
    row = {"place": "agent", "name": name}
    try:
        size = os.path.getsize(bundle)
    except FileNotFoundError:
        return {**row, "state": "none", "words": "nothing lies there"} if os.path.isdir(folder) else {**row, "state": "trouble", "words": "there is no folder %s" % folder}
    except OSError as e:
        return {**row, "state": "trouble", "words": "it cannot be read: %s" % one_row(e.strerror or e)}
    if size > LARGE:
        return {**row, "state": "trouble", "words": "what lies there is larger than 1 GB, and is not looked at"}
    clone.git("-c", "fetch.fsckObjects=true", "fetch", "-q", "--no-tags", "--no-recurse-submodules", "--no-write-fetch-head", bundle, "+refs/heads/ready:%sagent" % FROM, seconds=120)
    return offered(clone, "agent", name, clone.there(FROM + "agent"))


def peek(places, agent="", say=lambda row: print(json.dumps(row, ensure_ascii=False), flush=True)):
    """For the row that says that there is something: by its number alone, as nothing is brought here for that."""
    clone, folder, web = Clone(), option("outbox"), the_web(Clone()) if "web" in places else None
    bundle = os.path.join(folder, "next", "ready.bundle") if folder and "agent" in places else ""
    for place, name, lies in (("agent", agent or "your agent", lambda: re.search(r"(?m)^([0-9a-f]{40}|[0-9a-f]{64}) refs/heads/ready$", clone.git("bundle", "list-heads", bundle)) if os.path.isfile(bundle) else None),
                              ("web", "GitHub", lambda: re.search(r"(?m)^([0-9a-f]{40}|[0-9a-f]{64})\s+HEAD$", clone.git("ls-remote", web[0], "HEAD")) if web else None)):
        try:
            new = lies()
        except Not:
            continue      # `update` says why
        if new and not (clone.there(new[1]) and clone.in_it(new[1], clone.sha)):
            say({"place": place, "name": name, "state": "newer", "commit": new[1]})
    return 0


def the_web(clone):
    """(the remote, its address) that this clone has on the web, `origin` first; or None."""
    named = clone.git("remote").split()
    for name in sorted(named, key=lambda n: n != "origin"):
        address = clone.git("remote", "get-url", name)
        if re.match(r"(?i)(https://|ssh://|[\w.-]+@[\w.-]+:)", address) or os.environ.get("WEAVEROS_CHECK") and name == "web":
            return name, address
    return None


def whose(clone, remote):
    """What there is to say of who has WeaverOS's own page by now, where that is what the remote names; else nothing, as any other is one that somebody chose
    themselves. One question to GitHub, and nothing is held by it: https://docs.github.com/en/rest/repos/repos#get-a-repository"""
    page = r"(?i)(?:https://|ssh://git@|git@)github\.com[/:]([\w.-]+/[\w.-]+?)(?:\.git)?/?$"
    named = re.match(page, clone.git("config", "--get", "remote.%s.url" % remote, ok=(0, 1)))
    if not named or named[1].lower() != re.match(page, HOME)[1].lower():
        return ""
    there = (os.environ.get("WEAVEROS_CHECK") and os.environ.get("WEAVEROS_CHECK_GITHUB") or "https:/") + "/api.github.com/repos/" + re.match(page, HOME)[1]
    try:
        with open(os.path.join(where.REPO, "core", "places", "places.hpp"), encoding="utf-8") as f:
            ours = int(re.search(r"weaveros_account = (\d+);", f.read())[1])
        with urllib.request.urlopen(urllib.request.Request(there, headers={"User-Agent": "WeaverOS"}), timeout=10) as r:
            now = json.loads(r.read(1 << 20))["owner"]["id"]
        if type(now) is not int or now <= 0:
            raise ValueError("no number of an account in what GitHub answered")
    except (OSError, ValueError, KeyError, TypeError) as e:
        return "It could not be found out whose page that is now: %s." % (one_row(e, 100) or type(e).__name__).rstrip(".")
    return "" if now == ours else "That page is another account's now, and not the one's that WeaverOS is from. What lies there is theirs."


def from_web(clone, _=""):
    there = the_web(clone)
    if not there:
        return None
    remote, address = there
    host = re.match(r"(?:\w+://)?(?:[\w.-]+@)?([\w-]+(?:\.[\w-]+)+)[/:]", address)
    row = {"place": "web", "name": "GitHub" if re.match(r"(?i)(https://|ssh://git@|git@)github\.com[/:]", address) else one_row(host[1], 40) if host else remote}
    # Its own main branch, by whatever name.
    head = re.search(r"(?m)^ref: refs/heads/(\S+)\s+HEAD$", clone.git("ls-remote", "--symref", remote, "HEAD"))
    if not head:
        return {**row, "state": "none", "words": "there is nothing yet"}
    clone.git("-c", "fetch.fsckObjects=true", "fetch", "-q", "--no-tags", "--no-recurse-submodules", "--no-write-fetch-head", remote, "+refs/heads/%s:%sweb" % (head[1], FROM), seconds=120)
    row = offered(clone, "web", row["name"], clone.there(FROM + "web"))
    return {**row, "whose": whose(clone, remote)} if row["state"] == "newer" else row


def _program():
    return os.path.join(where.REPO, "build", "weaveros", system.program("weaveros"))


def _updated():
    """What the last build by `update` was: when it began, how long it took, and the terminal that was there then."""
    try:
        with open(os.path.join(where.REPO, "build", "updated.json"), encoding="utf-8") as f:
            said = json.load(f)
        return {k: float(said[k]) for k in ("began", "took", "program")}
    except (OSError, ValueError, KeyError, TypeError):
        return {}


def last_took():
    """How many seconds a build of this clone took, one that had something to do; 0 where nobody knows."""
    return _updated().get("took", 0)


def is_built(began):
    """All that is here was built, by a build that began then."""
    took = time.time() - began
    kept = {"began": began, "took": took if took > 30 else last_took(), "program": os.path.getmtime(_program()) if os.path.exists(_program()) else 0}
    file = os.path.join(where.REPO, "build", "updated.json")
    with open(file + ".next", "w", encoding="utf-8") as f:
        json.dump(kept, f)
    os.replace(file + ".next", file)


def built_at():
    """From when on something that is changed here is in nothing that was built. 0 before the first time."""
    if not os.path.exists(_program()):
        return 0
    made, last = os.path.getmtime(_program()), _updated()
    return last["began"] if last and last["program"] == made else made      # else something other built it since


def from_here(clone, _=""):
    sys.path.insert(0, os.path.join(where.REPO, "kit", "checks"))
    import built
    at, files, latest = built_at(), [], 0
    for name, folder in built.sources().items():
        for file in built._files(folder, "main"):
            try:
                t = os.path.getmtime(os.path.join(folder, file))
            except OSError:
                continue
            if t > at:
                files.append(file if name == "WeaverOS" else "%s: %s" % (name, file))
                latest = max(latest, t)
    if not files:
        return None
    mine = {os.path.normcase(os.path.normpath(f)) for f in clone.changed()}
    own = [f for f in files if os.path.normcase(os.path.normpath(f)) in mine]
    say = "%s changed since it was built" % ("1 file" if len(files) == 1 else "%d files" % len(files)) + (", %d of them by you and in no commit" % len(own) if own and len(own) < len(files) else ", by you and in no commit" if own else "")
    return {"place": "folder", "name": "this folder", "state": "newer", "commit": "", "at": int(latest), "words": "not built yet", "new": [["", say]] + [["", one_row(f)] for f in files[:MOST]], "commits": 0, "why_not": ""}


def before(clone):
    """The commit that the last step began from: of those that are written down the nearest, or ""."""
    known = [s for s in (clone.there(BEFORE), clone.there(OLDER_BEFORE)) if s and s != clone.sha and clone.in_it(s, clone.sha)]
    return min(known, key=lambda s: int(clone.git("rev-list", "--count", "%s..%s" % (s, clone.sha))), default="")


def back(clone, _=""):
    was = before(clone)
    if not was:
        return None
    gone = [one_row(t) for t in clone.git("log", "--no-merges", "--format=%s", "-n", str(MOST), "%s..%s" % (was, clone.sha)).splitlines()]
    changed = clone.changed()
    return {"place": "back", "name": "back", "state": "back", "commit": was, "at": int(clone.git("log", "-1", "--format=%ct", was)), "words": "as it was before the last one", "new": [["head", "What you would not have any more"]] + [["", t] for t in gone],
            "commits": len(gone), "why_not": not_onto(clone, clone.sha) if changed else pins(clone, was)}


PLACES = {"agent": from_agent, "web": from_web, "folder": from_here, "back": back}


def look(agent="", only="", say=lambda row: print(json.dumps(row, ensure_ascii=False), flush=True)):
    clone = Clone()
    say({"place": "here", "commit": clone.sha, "branch": clone.branch, "words": "" if the_web(clone) else "git -C %s remote add %s %s" % (typed(clone.folder), "github" if "origin" in clone.git("remote").split() else "origin", HOME), "at": int(os.path.getmtime(_program())) if os.path.exists(_program()) else 0})

    def asked(place):
        try:
            return PLACES[place](clone, agent)
        except (Not, OSError, ValueError) as e:
            names = {"agent": agent or "your agent", "web": "the web", "folder": "this folder", "back": "back"}
            return {"place": place, "name": names[place], "state": "trouble", "words": "it could not be looked at: %s" % one_row(e, 200)}
    with concurrent.futures.ThreadPoolExecutor(len(PLACES)) as all_:
        for done in concurrent.futures.as_completed([all_.submit(asked, p) for p in PLACES if not only or p == only]):
            if done.result():
                say(done.result())
    return 0


def take(place, commit, agent=""):
    """That one into the clone. Whether it is the right one was looked at before; that it may go in is looked at now."""
    clone = Clone()
    if place == "back":
        was = before(clone)
        if not was or commit and commit != was:
            raise Not("There is no step to undo" if not was else "The step before is another than you saw: look again")
        why = not_onto(clone, clone.sha) if clone.changed() else pins(clone, was)
        if why:
            raise Not("Nothing was changed: " + why)
        clone.git("reset", "-q", "--keep", was, seconds=300)
        print("Back from %s to %s: %s" % (clone.sha[:7], was[:7], one_row(clone.git("log", "-1", "--format=%s", was))), flush=True)
        return was
    if not clone.branch:
        raise Not("Nothing was changed: this clone is on no branch, and nothing goes forward there. `git switch <a branch>` is the way out")
    if not commit:      # `update from ...`, typed by somebody who does not want to see it first
        row = PLACES[place](clone, agent)
        if not row or row["state"] != "newer":
            raise Not("There is nothing newer: " + (row["words"] if row else "no such place is known here"))
        commit = row["commit"]
        if row.get("whose"):
            print(row["whose"], flush=True)
        for kind, words, *_ in row["new"]:
            print(("  " if kind == "head" else "  - ") + words, flush=True)
    if not re.fullmatch(r"[0-9a-f]{40}|[0-9a-f]{64}", commit) or not clone.there(commit) or not clone.there(FROM + place) or not clone.in_it(commit, clone.there(FROM + place)):
        raise Not("Nothing was changed: what lies there is another than you saw. `update` looks again")
    if clone.in_it(commit, clone.sha):
        print("It is here already.", flush=True)
        return clone.sha
    why = not_onto(clone, commit)
    if why:
        raise Not("Nothing was changed: " + why)
    clone.git("update-ref", BEFORE, clone.sha)
    clone.git("merge", "-q", "--ff-only", commit, seconds=300)
    if Clone().sha != commit:
        raise Not("It did not go as it should: this clone is at %s, and not at %s" % (Clone().sha[:7], commit[:7]))
    print("From %s to %s, on your branch %s. `update back` goes back." % (clone.sha[:7], commit[:7], clone.branch), flush=True)
    return commit


def main(words):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace", line_buffering=True)
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = p.add_subparsers(dest="what", required=True)
    s = sub.add_parser("look")
    s.add_argument("--agent", default="")
    s.add_argument("--only", default="", choices=["", *PLACES])
    s = sub.add_parser("peek")
    s.add_argument("places", nargs="*", default=["agent"], choices=["agent", "web"])
    s.add_argument("--agent", default="")
    s = sub.add_parser("take")
    s.add_argument("place", choices=["agent", "web", "back"])
    s.add_argument("commit", nargs="?", default="")
    a = p.parse_args(words)
    try:
        if a.what == "look":
            return look(a.agent, a.only)
        if a.what == "peek":
            return peek(a.places, a.agent)
        take(a.place, a.commit)
        return 0
    except Not as e:
        print(str(e), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
