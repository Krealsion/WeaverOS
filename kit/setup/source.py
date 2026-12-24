"""source: the source of an application, with all that it stands on, each at the commit that is wanted.

    python weaveros.py source <name>                      one that a list has (applications/places.json)
    python weaveros.py source https://github.com/ada/garden
    python weaveros.py source <folder>                    what a folder of yours stands on
        [--in <folder>]    where to put it (default: the folder that this clone is in)
        [--show]           only say what it would be
        [--yes]            fetch it without asking
        [--also <host>]    a library may come from there too, and not from github.com alone

It reads each `stands-on.json` (docs/start.md, "Stand on somebody's library"), looks which commit of each is wanted, says
all of it, and asks. The application is put beside this clone, as `new` does it, and the libraries in `stands-on` there,
a folder for each commit. What is there is not fetched again, so without a network it goes on with what it has.

**Nothing that is fetched runs here.** Git brings files, without the hooks, the submodules or the programs that a
repository could name; what they say is read as text. It is the build that runs them: `CMakeLists.txt` is a program.

An address in a file that was fetched is somebody else's word. It is `https` and names a plain host, or it is refused: a
path like `\\\\host\\share` would have Windows say this account's name and the hash of its password to whoever is there.
"""
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
import where  # noqa: E402

NAME = re.compile(r"[a-z][a-z0-9_-]{0,39}")
WHOLE = re.compile(r"[0-9a-f]{40}")
ADDRESS = re.compile(r"https://([a-z0-9][a-z0-9.-]*)/((?:[A-Za-z0-9_][A-Za-z0-9._-]*/)*[A-Za-z0-9_][A-Za-z0-9._-]*)/?")
MOST = 2 << 30     # of one repository, in bytes
AT_MOST = 60       # things in one chain
LETTERS = 1 << 16  # of a stands-on.json
PYTHON = "python" if os.name == "nt" else "python3"
_git = None


class No(Exception):
    """Why it does not go, in words for whoever asked."""


class TooLarge(No):
    """That one is not taken at all, also not as far as it came."""


# ---- addresses ----

def address(text, also=()):
    """The address as it is asked, or a No. `also`: hosts beside github.com."""
    m = ADDRESS.fullmatch(text or "")
    if not m or ".." in text:
        raise No("%s is no address that is asked: it has to be https://, with a plain name of a host" % json.dumps(str(text)[:200]))
    if m[1] != "github.com" and m[1] not in also:
        raise No("%s is not on GitHub, but at %s. If you know whose that is, say it again with --also %s" % (text, m[1], m[1]))
    return text.rstrip("/")


def shown(repo):
    return re.sub(r"^https://|\.git$", "", repo)


def same(a, b):
    """GitHub's names are one in any capitals, with or without .git."""
    return shown(a).lower() == shown(b).lower()


# ---- git ----

def environment():
    # No window that asks for a sign-in: who may not see a repository is told so. What is signed in already goes on.
    # The words of an address are looked at above, so another way than https can only be one that this person's own Git was told to go.
    return {**os.environ, "GIT_TERMINAL_PROMPT": "0", "GCM_INTERACTIVE": "never", "GIT_ASKPASS": "", "SSH_ASKPASS": "", "GIT_LFS_SKIP_SMUDGE": "1",
            "GIT_ALLOW_PROTOCOL": "https:http:ssh:file", "LC_ALL": "C", "LANGUAGE": "C"}


#: A repository says no word in how it is fetched: no hook, no other place that it sends one on to, nothing within it, no link in place of a file.
SAFE = ["-c", "core.hooksPath=" + os.devnull, "-c", "http.followRedirects=false", "-c", "submodule.recurse=false", "-c", "fetch.recurseSubmodules=false", "-c", "core.fsmonitor=false",
        "-c", "core.symlinks=false", "-c", "core.longpaths=true", "-c", "transfer.fsckObjects=true", "-c", "advice.detachedHead=false", "-c", "gc.auto=0", "-c", "maintenance.auto=false"]


def program():
    global _git
    _git = _git or where.needs().program("git")
    if not _git:
        raise No("Git is not here, which fetches the source: `%s weaveros.py needs git` gets it" % PYTHON)
    return _git


def git(folder, *args, ok=True):
    r = subprocess.run([program(), *SAFE, "-C", folder, *args], capture_output=True, text=True, encoding="utf-8", errors="replace", env=environment(), stdin=subprocess.DEVNULL)
    if ok and r.returncode:
        raise No("Git could not do it: " + last(r.stderr))
    return r.stdout.strip() if r.returncode == 0 else None


def last(said):
    lines = [w.strip() for w in said.splitlines() if w.strip()]
    return next((w for w in lines if w.startswith(("fatal:", "error:"))), lines[-1] if lines else "it said nothing")[:300]


def why_not(repo, said):
    """What Git says when it cannot fetch, in words for a person."""
    low = said.lower()
    if re.search(r"returned error: 30[1278]", low):
        return "%s is under another name now. That may be the same people, or somebody else who has it: look at the page, and take the address from there if you know them" % shown(repo)
    if any(w in low for w in ("could not resolve", "failed to connect", "couldn't connect", "connection refused", "connection timed out", "network is unreachable", "could not connect")):
        return "%s could not be reached. Is this PC on the internet?" % shown(repo).split("/")[0]
    if any(w in low for w in ("not found", "authentication failed", "could not read username", "terminal prompts disabled", "returned error: 403", "returned error: 401", "does not appear to be a git repository", "does not exist")):
        return "%s is not to be had yet, or not for you: GitHub says the same of what is not there and of what is private" % shown(repo)
    if "certificate" in low or "ssl" in low:
        return "What answered in the place of %s could not show that it is that, so nothing was taken from it" % shown(repo).split("/")[0]
    return "%s could not be fetched. Git says: %s" % (shown(repo), last(said))


def size_of(folder):
    out = 0
    for at, _, files in os.walk(folder):
        for f in files:
            try:
                out += os.path.getsize(os.path.join(at, f))
            except OSError:
                pass  # gone between the two
    return out


def in_words(size):
    return "%d KB" % max(1, size // 1024) if size < 1 << 20 else "%.1f MB" % (size / (1 << 20))


def remove(folder):
    def again(f, path, _):  # what Git writes may not be written to, which Windows takes for a reason not to remove it
        os.chmod(path, stat.S_IWRITE)
        f(path)
    if os.path.lexists(folder):
        shutil.rmtree(folder, **{"onexc" if sys.version_info >= (3, 12) else "onerror": again})


class Store:
    """All of one repository's history, without its files: what is read before anybody is asked, and what the folders come from."""

    def __init__(self, at, repo):
        self.at, self.repo = at, repo

    def there(self):
        return os.path.isfile(os.path.join(self.at, "HEAD"))

    def fetch(self, *more, most=None):
        """All its branches and tags, or a No."""
        if not self.there():
            os.makedirs(self.at)
            git(self.at, "init", "--quiet", "--bare", "--template=")
        words = more or ("+refs/heads/*:refs/heads/*", "+refs/tags/*:refs/tags/*", "+HEAD:refs/newest")
        with tempfile.TemporaryFile() as said:
            p = subprocess.Popen([program(), *SAFE, "-C", self.at, "fetch", "--quiet", "--no-tags", "--no-write-fetch-head", "--", self.repo, *words],
                                 stdout=subprocess.DEVNULL, stderr=said, stdin=subprocess.DEVNULL, env=environment())
            much = False
            try:
                while p.poll() is None:
                    time.sleep(0.1)
                    much = much or size_of(self.at) > (most or MOST)
                    if much:
                        p.kill()
            finally:
                if p.poll() is None:
                    p.kill()
                p.wait()
            said.seek(0)
            if much or size_of(self.at) > (most or MOST):  # it may have been done before anybody looked
                raise TooLarge("%s is larger than %s, which is not taken" % (shown(self.repo), in_words(most or MOST)))
            if p.returncode:
                raise No(why_not(self.repo, said.read().decode("utf-8", "replace")))

    def has(self, ref):
        return self.there() and git(self.at, "cat-file", "-e", ref + "^{commit}", ok=False) is not None

    def text(self, ref, file):
        """A file's words at a commit, or None where it has no such file."""
        size = git(self.at, "cat-file", "-s", "%s:%s" % (ref, file), ok=False)
        if size is None:
            return None
        if int(size) > LETTERS:
            raise No("%s has a %s that is larger than one can be" % (shown(self.repo), file))
        return git(self.at, "cat-file", "blob", "%s:%s" % (ref, file))


def later(folder, a, b):
    """Which of two commits has the other in it: that one, "neither", or "" where this history does not say."""
    if a == b:
        return a
    if not folder or not os.path.isdir(folder) or any(git(folder, "cat-file", "-e", r + "^{commit}", ok=False) is None for r in (a, b)):
        return ""
    if git(folder, "merge-base", "--is-ancestor", a, b, ok=False) is not None:
        return b
    return a if git(folder, "merge-base", "--is-ancestor", b, a, ok=False) is not None else "neither"


# ---- the chain ----

def read_on(text, whose):
    """What a stands-on.json names: {name: (repo, ref)}. Its form is in cmake/chain.cmake, which reads it in the build."""
    try:
        said = json.loads(text)
        form, on = said["form"], said.get("on", {})
        rows = [(n, r["repo"], r["ref"]) for n, r in on.items()]
    except (ValueError, KeyError, TypeError, AttributeError, RecursionError):
        raise No("the stands-on.json of %s cannot be read" % whose)
    if form != 1:
        raise No("the stands-on.json of %s is of form %s, and this WeaverOS knows form 1. A newer WeaverOS reads it" % (whose, json.dumps(form)[:20]))
    for name, repo, ref in rows:
        if not NAME.fullmatch(name):
            raise No("%s stands on %s, which cannot be a name" % (whose, json.dumps(name[:60])))
        if not isinstance(repo, str) or not isinstance(ref, str) or not WHOLE.fullmatch(ref):
            raise No("%s names %s without a whole commit of 40 digits. A branch or a tag may be another tomorrow" % (whose, name))
    return {n: (repo, ref) for n, repo, ref in rows}


def brought():
    """What WeaverOS brings itself, {name: (commit, its folder or "")}: never fetched here, as a piece is made with what its session has.
    The folder is where this clone has it: what weaveros.local.json says, or what the last build went by."""
    said = {}
    for file in (("weaveros.json",), ("build", "where-Release.json"), ("weaveros.local.json",)):
        try:
            with open(os.path.join(where.REPO, *file), encoding="utf-8") as f:
                said[file[-1]] = json.load(f)
        except (OSError, ValueError):
            said[file[-1]] = {}  # not built yet, or nothing of one's own
    out = {}
    for name in ("zengine", "loom"):
        own = said["weaveros.local.json"].get(name, {})
        folder = os.path.join(where.REPO, own["path"]) if own.get("from") == "path" and own.get("path") else said["where-Release.json"].get(name, "")
        at = git(folder, "rev-parse", "HEAD", ok=False) if folder and os.path.exists(os.path.join(folder, ".git")) else None
        out[name] = (at or own.get("ref") or said["weaveros.json"].get(name, {}).get("ref", ""), folder if at else "")
    return out


def of_ones_own(folder):
    """{name: folder} of what stands-on.local.json says is used as it stands. Only the application's own counts."""
    file = os.path.join(folder, "stands-on.local.json")
    if not folder or not os.path.isfile(file):
        return {}
    try:
        with open(file, encoding="utf-8") as f:
            out = {n: os.path.normpath(os.path.join(folder, r["path"])) for n, r in json.load(f)["on"].items()}
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        raise No("%s cannot be read" % file)
    for name, at in out.items():
        if not os.path.isfile(os.path.join(at, "CMakeLists.txt")):
            raise No("there is no %s at %s, where %s says it is" % (name, at, file))
    return out


class Chain:
    """What an application stands on, each at one commit. `store(repo, ref)` gives a Store that has it, or a No."""

    def __init__(self, name, on, store, own=None, also=()):
        self.top, self.on, self.store, self.own, self.also = name, on, store, own or {}, also
        self.brings = brought()
        self.all = {}    # name: (repo, ref, by which way it came), of what is fetched
        self.notes = {}  # name: what to say of it
        while not self.once():
            pass

    def once(self):
        """From the top; False when one is taken at a later commit than it was read at, so that it is gone through again."""
        self.order = []
        rows = [(n, *r, [self.top]) for n, r in self.on.items()]
        steps = 0
        while rows:
            name, repo, ref, way = rows.pop(0)
            steps += 1
            by = " > ".join(way)
            if name in way:
                raise No("%s > %s: each stands on the other, and none could be built first" % (by, name))
            if steps > AT_MOST * 10 or len(self.order) > AT_MOST:
                raise No("%s stands on more than %d things, which is not gone through" % (self.top, AT_MOST))
            if name in self.brings:
                self.held(name, ref, by)
                continue
            if name in self.own:
                self.notes[name] = "%s, as it stands" % self.own[name]
                try:
                    with open(os.path.join(self.own[name], "stands-on.json"), encoding="utf-8") as f:
                        text = f.read(LETTERS + 1)
                except OSError:
                    text = None
            else:
                try:
                    repo = address(repo, self.also)
                except No as e:
                    raise No("%s stands on %s. %s" % (by, name, e))
                if name in self.all and not same(repo, self.all[name][0]):
                    raise No("%s calls %s %s, and %s calls %s so. One name is one repository" % (by, shown(repo), name, self.all[name][2], shown(self.all[name][0])))
                if name not in self.all:
                    self.all[name] = (repo, ref, by)
                    self.store(repo, ref)
                    self.notes[name] = ""
                elif ref != self.all[name][1]:
                    has, whose = self.all[name][1:]
                    which = later(self.store(repo, ref).at, has, ref)
                    if which not in (has, ref):
                        raise No("%s wants %s at %s, and %s at %s. Neither is part of the other, so nothing is fetched. Name it in the stands-on.json of %s, at the one that both can do with" % (by, name, ref[:7], whose, has[:7], self.top))
                    if which == ref:
                        self.all[name] = (repo, ref, by)
                        self.notes[name] = "as %s asks for it; %s asks for %s, which is in that" % (by, whose, has[:7])
                        return False
                    self.notes[name] = "as %s asks for it; %s asks for %s, which is in that" % (whose, by, ref[:7])
                text = self.store(*self.all[name][:2]).text(self.all[name][1], "stands-on.json")
            if name in self.order:
                self.order.remove(name)
            self.order.append(name)
            if text:
                rows += [(n, *r, way + [name]) for n, r in read_on(text, name).items()]
        self.all = {n: r for n, r in self.all.items() if n in self.order}  # one that only an older commit wanted is not
        return True

    def held(self, name, ref, by):
        """What WeaverOS brings, against what is asked for: it is WeaverOS's that is taken, or nothing."""
        at, folder = self.brings[name]
        if at == ref:
            return self.notes.setdefault(name, "as WeaverOS has it")
        which = later(folder, at, ref) if at else ""
        if which == at and at:
            self.notes[name] = "as WeaverOS has it; %s asks for %s, which is in that" % (by, ref[:7])
        elif which == "":
            self.notes[name] = "as WeaverOS has it; %s asks for %s, and the build looks whether that is older or newer" % (by, ref[:7])
        elif which == "neither":
            raise No("%s wants %s at %s, and this WeaverOS has it at %s. Neither is part of the other, so nothing is fetched" % (by, name, ref[:7], at[:7]))
        else:
            raise No("%s wants %s at %s, and this WeaverOS has it at %s, which is older. A newer WeaverOS has it" % (by, name, ref[:7], at[:7]))


# ---- where it is put ----

class Shelf:
    """The folder `stands-on` beside the applications: each repository's history once, and a folder for each commit that is used."""

    def __init__(self, into):
        self.at = os.path.join(into, "stands-on")
        self.stores, self.new = {}, None

    def folder(self, name, ref):
        return os.path.join(self.at, "%s-%s" % (name, ref[:12]))

    def store(self, repo, ref=None):
        """Its history, with that commit in it; the newest that there is where none is named."""
        key = re.sub(r"[^a-z0-9.-]", "~", shown(repo).lower())
        kept = os.path.join(self.at, ".history", key)
        s = self.stores.get(key)
        if not s:
            if not os.path.isdir(kept):  # apart until somebody says yes to it
                if not self.new:
                    os.makedirs(os.path.dirname(self.at), exist_ok=True)
                    self.new = tempfile.mkdtemp(prefix=".stands-on-", dir=os.path.dirname(self.at))
                kept = os.path.join(self.new, key)
            s = self.stores[key] = Store(kept, repo)
            s.name, s.asked = key, False
        if (s.has(ref) if ref else s.asked):
            return s
        if not s.asked:
            print("  looking at %s" % shown(repo), flush=True)
            try:
                s.fetch()
            except TooLarge:
                raise
            except No:
                if ref or not s.there() or git(s.at, "rev-parse", "-q", "--verify", "refs/newest", ok=False) is None:
                    raise
                print("  it could not be asked for what is new, so it is taken as it was here last", flush=True)
            s.asked = True
        if ref and not s.has(ref):
            try:
                s.fetch(ref)  # one that no branch has any more
            except TooLarge:
                raise
            except No:
                pass
            if not s.has(ref):
                raise No("%s has no commit %s" % (shown(repo), ref))
        return s

    def keep(self):
        """What was only looked at until now is put on the shelf."""
        for s in self.stores.values():
            if self.new and s.at.startswith(self.new):
                kept = os.path.join(self.at, ".history", s.name)
                os.makedirs(os.path.dirname(kept), exist_ok=True)
                os.replace(s.at, kept)
                s.at = kept

    def put(self, store, folder, ref, branch=""):
        """The files of a commit in a folder of their own, whole or not at all."""
        half = folder + ".part"
        remove(half)
        git(os.path.dirname(folder), "clone", "--quiet", "--no-checkout", "--template=", "--", store.at, half)
        git(half, "remote", "set-url", "origin", store.repo)
        if branch:
            git(half, "checkout", "--quiet", "-B", branch, ref)
        else:
            git(half, "checkout", "--quiet", "--detach", ref)
        os.replace(half, folder)

    def let_go(self):
        if self.new:
            remove(self.new)


def newest(store):
    """(commit, its branch): what the repository shows first."""
    ref = git(store.at, "rev-parse", "refs/newest^{commit}")
    heads = (git(store.at, "for-each-ref", "--format=%(refname:short)", "--points-at", ref, "refs/heads") or "").splitlines()
    return ref, next((b for b in ("main", "master") if b in heads), heads[0] if heads else "")


def place_named(name, home):
    """The address that a list has for a name: WeaverOS's own, then the person's."""
    for file in (os.path.join(where.REPO, "applications", "places.json"), os.path.join(home or where.HOME, "places.json")):
        try:
            with open(file, encoding="utf-8") as f:
                for row in json.load(f)["all"]:
                    if str(row["name"]).lower() == name.lower():
                        return row["repo"]
        except (OSError, ValueError, KeyError, TypeError):
            continue
    raise No("no list has anything called %s, and there is no such folder. `%s weaveros.py source https://github.com/<who>/<what>` takes one from a place that you know" % (json.dumps(name), PYTHON))


def given(folder, shelf=None):
    """{name: folder} of all that an application stands on, when all of it is here; for a build that is to fetch nothing. Asks no network."""
    folder = os.path.abspath(folder)
    file = os.path.join(folder, "stands-on.json")
    if not os.path.isfile(file):
        return {}
    shelf = shelf or Shelf(os.path.dirname(folder))
    own = of_ones_own(folder)

    def here(repo, ref):
        s = Store(os.path.join(shelf.at, ".history", re.sub(r"[^a-z0-9.-]", "~", shown(repo).lower())), repo)
        if not s.has(ref):
            raise No("%s is not here yet at %s" % (shown(repo), ref[:7]))
        return s
    with open(file, encoding="utf-8") as f:
        chain = Chain(os.path.basename(folder), read_on(f.read(), folder), here, own, also=Anything())
    out = {n: own[n] for n in chain.order if n in own}
    for name, (_, ref, _) in chain.all.items():
        out[name] = shelf.folder(name, ref)
        if not os.path.isfile(os.path.join(out[name], "CMakeLists.txt")):
            raise No("%s is not here yet at %s" % (name, ref[:7]))
    return out


class Anything:
    """Every host: whoever fetched it was asked then."""
    def __contains__(self, _):
        return True


def options(all):
    """The words by which a build is given them (cmake/chain.cmake)."""
    return ["WEAVEROS_CHAIN_%s=%s" % (n.upper().replace("-", "_"), at.replace("\\", "/")) for n, at in sorted(all.items())]


# ---- said and asked ----

def source(what, into="", yes=False, show=False, also=(), home=""):
    """The exit code: 0 it is there, 1 it does not go, 3 nobody said yes."""
    shelf = None
    try:
        folder = os.path.abspath(what)
        mine = not ADDRESS.fullmatch(what) and os.path.isfile(os.path.join(folder, "CMakeLists.txt"))
        into = os.path.abspath(into or (os.path.dirname(folder) if mine else os.path.join(where.REPO, "..")))
        shelf = Shelf(into)
        store = None
        if mine:
            name, repo = os.path.basename(folder), ""
            print("%s is a folder of yours: only what it stands on is looked at." % folder, flush=True)
            file = os.path.join(folder, "stands-on.json")
            text = open(file, encoding="utf-8").read(LETTERS + 1) if os.path.isfile(file) else None
            ref = branch = ""
        else:
            if re.match(r"[A-Za-z][A-Za-z0-9+.-]*:|//|\\\\|git@", what):
                repo = address(what, also)
            elif re.search(r"[/\\]", what):
                raise No("there is no application in %s" % folder)
            else:
                repo = address(place_named(what, home), also)
            name = re.sub(r"\.git$", "", repo.rsplit("/", 1)[1])
            if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9._-]{0,99}", name) or name.lower() == "stands-on":
                raise No("%s cannot be the name of a folder here" % json.dumps(name))
            folder = os.path.join(into, name)
            if os.path.lexists(folder):
                raise No("%s is there already, and is left as it is. `%s weaveros.py source %s` looks at what it stands on" % (folder, PYTHON, quoted(folder)))
            print("Looking, which changes nothing here yet:", flush=True)
            store = shelf.store(repo)
            ref, branch = newest(store)
            if store.text(ref, "CMakeLists.txt") is None:
                raise No("%s is there, and has nothing that could be built: no CMakeLists.txt" % shown(repo))
            text = store.text(ref, "stands-on.json")
        own = of_ones_own(folder) if mine else {}
        chain = Chain(name, read_on(text, name) if text else {}, shelf.store, own, also)

        rows, wanted, size = [], [], 0
        if store:
            rows.append((name, ref[:7], "of " + git(store.at, "log", "-1", "--format=%cs", ref), "from %s, to %s" % (shown(repo), folder)))
            size += size_of(store.at)
        for each in chain.order:
            if each in own:
                rows.append((each, "", "", chain.notes[each]))
                continue
            its, at, _ = chain.all[each]
            to = shelf.folder(each, at)
            here = os.path.isfile(os.path.join(to, "CMakeLists.txt"))
            if here and git(to, "rev-parse", "HEAD", ok=False) != at:
                raise No("%s is not at the commit that its name says. Put it back, or remove it, and it is fetched again" % to)
            changed = here and git(to, "status", "--porcelain", ok=False)
            if not here:
                wanted.append((each, its, at, to))
                size += size_of(shelf.store(its, at).at)
            rows.append((each, at[:7], "", "; ".join(w for w in (chain.notes[each], "here already" + (", with changes of yours in it" if changed else "") if here else "from %s, to %s" % (shown(its), to)) if w)))
        for each in chain.brings:
            if each in chain.notes:
                rows.append((each, chain.brings[each][0][:7], "", chain.notes[each]))
        print("\n%s%s\n" % (name, ", and what it stands on:" if len(rows) > 1 else ":" if store else " stands on nothing of its own."))
        for row in rows:
            print("  %-*s  %-7s  %-13s  %s" % (max(len(r[0]) for r in rows), *row))
        if not store and not wanted:
            print("\nAll of it is here. Nothing was changed.")
            return done(folder)
        print("\n%s, history and all, as Git has it. None of it runs while it is fetched. A build runs it, as a program of yours: build what you know the makers of." % in_words(size))
        if show:
            print("Nothing was changed.")
            return 0
        if not yes:
            try:  # who is not there to answer has none: Windows calls its NUL a terminal too, so that is not asked
                answer = input("Put it there? [y/N] ").strip().lower()
            except EOFError:
                answer = None
                print()
            if answer not in ("y", "yes"):
                print("Nothing was changed." + (" Say it again with --yes to have it." if answer is None else ""))
                return 3
        shelf.keep()
        for each, its, at, to in wanted:
            shelf.put(shelf.store(its, at), to, at)
        if store:
            shelf.put(store, folder, ref, branch)
        print("\nIt is there.")
        return done(folder)
    except No as e:
        print("weaveros: %s." % str(e).rstrip("."), file=sys.stderr, flush=True)
        return 1
    except KeyboardInterrupt:
        print("\nNothing was changed.", file=sys.stderr)
        return 3
    finally:
        if shelf:
            shelf.let_go()


def quoted(path):
    return '"%s"' % path if re.search(r"\s", path) else path


def done(folder):
    """The line that builds it; `make` is handed what it stands on (given), and fetches nothing."""
    print("Build it, for the box or for this system alone, whichever compiler is here:\n  %s weaveros.py make %s" % (PYTHON, quoted(folder)))
    return 0
