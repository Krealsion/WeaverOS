"""repository: what one repository is, has, and would send, as git itself says it. It is only asked here; what changes
something stands in sending.py.

Git runs with nothing of the repository's own that starts programs (its fsmonitor, its ways to show a file), takes no lock,
and asks nobody for a password: where a sign-in is wanted, that is an answer (`SignIn`), and the person signs in with git itself.
"""
import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import system  # noqa: E402

os.environ["NoDefaultCurrentDirectoryInExePath"] = "1"   # or Windows takes a git.exe that lies in the folder one is in, before the real one
QUIET = ["-c", "core.quotepath=false", "-c", "core.fsmonitor=false", "-c", "color.ui=false", "-c", "core.pager=cat"]
SHOWN = ["--no-ext-diff", "--no-textconv", "--no-color"]
MOST_COMMITS = 3000
HOLDS = {"MERGE_HEAD": "a merge", "rebase-merge": "a rebase", "rebase-apply": "a rebase", "CHERRY_PICK_HEAD": "a cherry-pick", "REVERT_HEAD": "a revert", "BISECT_LOG": "a bisect"}
SIGN_IN = re.compile(r"terminal prompts disabled|could not read (Username|Password)|Authentication failed|Permission denied \(|Invalid username or (password|token)|Cannot prompt because|"
                     r"User interaction has been disabled|HTTP 401|Host key verification failed", re.I)

NOT_THERE = re.compile(r"repository .*not found|does not appear to be a git repository|does not exist|HTTP 404|The requested URL returned error: 404", re.I)


class Wrong(Exception):
    """Why git did not do it, in its own words."""


class SignIn(Wrong):
    """Git was asked for a name and a password, or a key; nobody was there to give them."""


def quiet_ssh(environ, own=""):
    """ssh that asks nothing, for whatever ssh the person has."""
    if environ.get("GIT_SSH") and not environ.get("GIT_SSH_COMMAND"):
        return {}
    line = environ.get("GIT_SSH_COMMAND") or own or "ssh"
    return {"GIT_SSH_COMMAND": line + (" -batch" if "plink" in line.lower() else " -oBatchMode=yes")}


def environment(asks=False, own_ssh=""):
    env = {k: v for k, v in os.environ.items() if k not in ("GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_EXTERNAL_DIFF", "GIT_PAGER", "GIT_TERMINAL_PROMPT", "GCM_INTERACTIVE")}      # who asks to sign in is asked, whatever stood there
    if not asks:
        env.update({"GIT_TERMINAL_PROMPT": "0", "GCM_INTERACTIVE": "never", "GIT_ASKPASS": "", "SSH_ASKPASS": "", **quiet_ssh(env, own_ssh)})
    return {**env, "LC_ALL": "C", "LANGUAGE": "en"}      # its words are looked at here


def git(folder, *words, seconds=60, data=None, well=(0,), ssh="", raw=False, own=False):
    """What git says, or Wrong. `raw`: as the bytes that it said. `own`: it changes something, and is run as the person would run it, so
    that their hooks and their settings count; else it only looks, takes no lock, and starts nothing of the repository's own."""
    program = shutil.which("git")
    if not program:
        raise Wrong("git is not here, and all of this is made of it. `needs git` in the terminal gets it, or https://git-scm.com")
    try:
        r = subprocess.run([program, *([] if own else ["--no-optional-locks", *QUIET]), *words], cwd=folder, input=data.encode("utf-8", "surrogateescape") if isinstance(data, str) else data, capture_output=True, timeout=seconds,
                           env=environment(own_ssh=ssh), **({} if data is not None else {"stdin": subprocess.DEVNULL}), **system.NO_WINDOW)
    except subprocess.TimeoutExpired:
        raise Wrong("git gave no answer within %d s" % seconds)
    except OSError as e:
        raise Wrong("git did not start: %s" % e)
    if raw and r.returncode in well:
        return r.stdout
    out, wrong = r.stdout.decode("utf-8", "replace"), r.stderr.decode("utf-8", "replace")      # as bytes, or Python takes a lone \r for the end of a row
    if r.returncode not in well:
        said = "\n".join(l for l in (wrong or out).strip().splitlines() if not l.startswith("hint:")) or "git ended with %d" % r.returncode
        raise (SignIn if SIGN_IN.search(said) else Wrong)(said)
    return out


def meant_by(folder, when):
    """The time that git takes these words for, as seconds; Wrong when they are none, which git itself takes for now."""
    at = int(git(folder, "rev-parse", "--since=" + when).strip().rpartition("=")[2] or 0)
    if abs(at - time.time()) < 3 and when.strip() not in ("now", "0 seconds"):
        raise Wrong("`%s` is no time that git knows, and no commit here. `9 hours ago`, `yesterday` or `2026-12-24 08:00` are" % when)
    return at


class Commit:
    __slots__ = ("sha", "parents", "author", "mail", "by", "by_mail", "at", "title", "words", "under")

    def __init__(self, row):
        self.sha, parents, self.author, self.mail, self.by, self.by_mail, at, self.title, words = row.split("\x1f", 8)
        self.parents, self.at, self.words, self.under = parents.split(), int(at or 0), words.strip(), []      # `under`: those that a merge brought

    def number(self):
        return self.sha[:9]


FORM = "--format=%H%x1f%P%x1f%an%x1f%ae%x1f%cn%x1f%ce%x1f%at%x1f%s%x1f%b"


class File:
    """A file that differs: what was done to it, and by how many rows; -1 of what is not text."""
    __slots__ = ("path", "was", "more", "less", "how")

    def __init__(self, path, more, less, was="", how="M"):
        self.path, self.more, self.less, self.was, self.how = path, more, less, was, how


def folded(commits):
    """A line of commits, the newest first, as the branch itself went; each that is a merge holds what it brought."""
    known, place, seen, line = {c.sha: c for c in commits}, {c.sha: i for i, c in enumerate(commits)}, set(), []
    at = commits[0].sha if commits else ""
    while at in known:
        line.append(known[at])
        at = known[at].parents[0] if known[at].parents else ""
    on_line = {c.sha for c in line}
    for c in reversed(line):      # the oldest first: what an older merge brought is not another's
        stack, brought = list(c.parents), []
        while stack:
            sha = stack.pop()
            if sha in known and sha not in seen and sha not in on_line:
                seen.add(sha)
                brought.append(known[sha])
                stack += known[sha].parents
        c.under = sorted(brought, key=lambda k: place[k.sha])
    return line


def shown_address(address):
    """Where a remote is, as one says it, and with no secret that stands in it."""
    address = re.sub(r"://[^/@\s]+@", "://", address)
    m = re.match(r"(?:https?://|ssh://|git://)?(?:[\w.-]+@)?([\w.-]+\.\w+)(?::\d+)?[/:](.+?)(?:\.git)?/?$", address)
    return "%s/%s" % (m[1], m[2]) if m and not re.match(r"[A-Za-z]:[\\/]", address) else re.sub(r"^file:/+(?=[A-Za-z]:)", "", address)


class Repository:
    """One of them, as it stood when `look` was called last. `ask` asks the place that it would go to."""

    def __init__(self, folder):
        self.folder = os.path.abspath(folder)
        self.name = os.path.basename(self.folder) or self.folder
        self.wrong, self.asked, self.not_asked, self.sign_in, self.fresh = "", 0.0, "", False, False
        self.heads = None      # {branch: commit} of the other side, as it said itself; None while it was not asked
        self.commits, self.files, self.loose, self.behind, self.sent_last = [], [], [], 0, 0
        self.branch = self.sha = self.remote = self.to = self.address = self.now = self.holds = self.place = self.inside = ""
        self.mirror = self.missing = False      # `missing`: there is no such repository there, or none that this person may see
        self.told = {}                           # what was asked of a commit is the same for ever
        self.addresses, self.remotes, self.settings = [], [], {}

    def git(self, *words, **more):
        return git(self.folder, *words, ssh=self.setting("core.sshcommand"), **more)

    def setting(self, name):
        return self.settings.get(name, [""])[-1]

    # ---- here ----

    def look(self, each=False):
        """What it is here, with nothing asked of anybody else. `each`: every file of a new folder by itself."""
        try:
            self._look(each)
            self.wrong = ""
        except Wrong as e:
            said = str(e)
            m = re.search(r"safe\.directory (.+)", said)
            self.wrong = "it belongs to another account of this PC, so git does not open it. If you trust it: git config --global --add safe.directory %s" % m[1].strip() if "dubious ownership" in said and m else said
        return self

    def _look(self, each):
        self.settings = {}
        for row in git(self.folder, "config", "-z", "--list", well=(0, 1)).split("\0"):
            key, _, value = row.partition("\n")
            if key:
                self.settings.setdefault(key.lower() if key.count(".") < 2 else key.split(".")[0].lower() + key[key.index("."):key.rindex(".")] + key[key.rindex("."):].lower(), []).append(value)
        top, inside = self.git("rev-parse", "--show-toplevel", "--absolute-git-dir").splitlines()[:2]
        self.folder = os.path.normpath(top)
        self.inside = inside
        self.name = os.path.basename(self.folder) or self.folder
        self.holds = next((what for file, what in HOLDS.items() if os.path.exists(os.path.join(inside, file))), "")
        self.branch, self.sha, self.loose = "", "", []
        rows = iter(self.git("status", "--porcelain=v2", "--branch", "-z", "--untracked-files=" + ("all" if each else "normal")).split("\0"))
        for row in rows:
            if row.startswith("# branch.oid "):
                self.sha = row[13:] if row[13:] != "(initial)" else ""
            elif row.startswith("# branch.head "):
                self.branch = row[14:] if row[14:] != "(detached)" else ""
            elif row[:2] == "1 ":
                self.loose.append((row[2:4], row.split(" ", 8)[8]))
            elif row[:2] == "2 ":
                self.loose.append((row[2:4], row.split(" ", 9)[9]))
                next(rows, "")      # what it was called before
            elif row[:2] == "u ":
                self.loose.append(("UU", row.split(" ", 10)[10]))
            elif row[:2] == "? ":
                self.loose.append(("??", row[2:]))
        self.remotes = sorted({k[7:-4] for k in self.settings if k.startswith("remote.") and k.endswith(".url")})
        self.aim()
        self.sent_last = self.when_sent()
        self.count()

    def aim(self, remote=""):
        """Where this branch goes, as git itself would send it; or to the remote that is named."""
        of = "branch.%s." % self.branch
        there = remote or self.setting(of + "pushremote") or self.setting("remote.pushdefault") or self.setting(of + "remote") or ("origin" if "origin" in self.remotes else self.remotes[0] if len(self.remotes) == 1 else "")
        merge = self.setting(of + "merge")
        if there != self.remote:
            self.heads, self.asked, self.not_asked, self.sign_in = None, 0.0, "", False
        self.remote = there if there in self.remotes else ""
        self.to = merge[11:] if merge.startswith("refs/heads/") and self.setting(of + "remote") == there else self.branch
        self.addresses = self.git("remote", "get-url", "--push", "--all", self.remote).splitlines() if self.remote else []
        self.address = self.addresses[0] if self.addresses else ""
        # Where it is asked: by the remote's name when that is one place, and else where it would be sent.
        self.place = self.remote if self.remote and self.git("remote", "get-url", "--all", self.remote).splitlines() == self.addresses else self.address
        self.mirror = self.setting("remote.%s.mirror" % self.remote).lower() in ("true", "yes", "on", "1")

    def when_sent(self):
        """When this branch was last sent from here, or 0."""
        said = self.git("log", "-g", "-n", "50", "--date=unix", "--format=%gd%x1f%gs", "refs/remotes/%s/%s" % (self.remote, self.to), "--", well=(0, 128)) if self.remote and self.branch else ""
        for row in said.splitlines():
            m = re.search(r"@\{(\d+)\}\x1f.*update by push", row)
            if m:
                return int(m[1])
        return 0

    def name_there(self, name):
        """Another name for the branch there; Wrong when git takes it for none."""
        try:
            self.git("check-ref-format", "--branch", name)
        except Wrong:
            raise Wrong("`%s` is no name for a branch: letters, digits, - and /, and no space" % name)
        self.to = name
        self.count()

    def known(self, *shas):
        """Those of these commits that are here."""
        if not shas:
            return set()
        said = self.git("cat-file", "--batch-check=%(objectname) %(objecttype)", data="\n".join(shas) + "\n").splitlines()
        return {s for s, row in zip(shas, said) if row.endswith(" commit")}

    def there(self):
        """The commits that the other side is known to have: its branches, as it said them, or as they were seen last."""
        if self.heads is not None:
            return sorted(self.known(*set(self.heads.values())))
        return self.git("for-each-ref", "--format=%(objectname)", "refs/remotes/%s/" % self.remote).split() if self.remote else []

    def count(self):
        """What would go: the commits, the files that differ, and what is only there."""
        self.commits, self.files, self.behind, self.now, self.fresh, self.held_to, self.since_when = [], [], 0, "", False, "", 0
        if not self.sha or not self.remote or not self.branch:
            return
        if self.heads is not None:
            self.now = self.heads.get(self.to, "")
        else:
            self.now = self.git("rev-parse", "-q", "--verify", "refs/remotes/%s/%s" % (self.remote, self.to), well=(0, 1)).strip()
        self.fresh = not self.now      # a branch that is new there
        if self.now and not self.known(self.now):
            self.behind = -1           # there is something that was never fetched
            return
        have = self.have()
        if self.now:
            self.behind = int(self.git("rev-list", "--count", self.now, "^" + self.sha))
        self.commits = self.between(have, self.sha)
        self.held_to = self.base(have) if self.commits else ""
        self.files = self.differing(self.held_to, self.sha) if self.commits else []

    def count_since(self, when):
        """What came since a time or a commit, in the place of what was not sent: to look at, and not to send."""
        if not self.sha:
            return
        self.commits, self.held_to, self.since_when = self.since(when)
        self.files = self.differing(self.held_to, self.sha) if self.commits else []

    def have(self):
        """What is held against, when it is asked what goes: that branch there, or all of them where it is new."""
        return [self.now] if self.now else self.there()

    def between(self, have, sha):
        said = self.git("log", "-z", FORM, "--topo-order", "--max-count=%d" % MOST_COMMITS, "--stdin", data="\n".join([sha] + ["^" + h for h in have]) + "\n")
        return [Commit(row) for row in said.split("\0") if row.strip()]

    def base(self, have):
        """The commit that what differs is held against: where this branch left what is there; "" when there is nothing."""
        return self.git("merge-base", self.sha, *have[:200], well=(0, 1)).strip() if have else ""

    def nothing(self):
        """The tree with nothing in it."""
        return self.git("hash-object", "-t", "tree", "--stdin", data="").strip()

    def differing(self, was, to):
        """[File] between two commits; from nothing when `was` is empty."""
        return files_of(self.git("diff", *SHOWN, "-M", "--numstat", "-z", was or self.nothing(), to, "--"))

    def change(self, was, to, path=None):
        """The change itself, as git writes it."""
        return self.git("diff", *SHOWN, "-M", was or self.nothing(), to, "--", *([":(literal)" + path] if path else []))

    def commit_files(self, c):
        return files_of(self.git("show", *SHOWN, "-M", "--diff-merges=first-parent", "--format=", "--numstat", "-z", c.sha))

    def commit_change(self, c, path=None):
        return self.git("show", *SHOWN, "-M", "--diff-merges=first-parent", "--format=", c.sha, "--", *([":(literal)" + path] if path else []))

    def loose_change(self, path):
        """What is not committed in one file; the whole file when git does not know it yet."""
        if any(how == "??" and p == path for how, p in self.loose):
            return self.git("diff", *SHOWN, "--no-index", "--", os.devnull, path, well=(0, 1))
        return self.git("diff", *SHOWN, "HEAD", "--", ":(literal)" + path) if self.sha else self.git("diff", *SHOWN, "--cached", "--", ":(literal)" + path)

    def patch(self, have, most):
        """Every row of every commit that would go, as git writes them, up to so many letters; the last row is None when there was more."""
        program = [shutil.which("git"), "--no-optional-locks", *QUIET, "log", "-p", "--cc", "-U0", "-M", *SHOWN, "--format=\x01%H", "--stdin"]
        with subprocess.Popen(program, cwd=self.folder, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=environment(), **system.NO_WINDOW) as p:
            p.stdin.write(("\n".join([self.sha] + ["^" + h for h in have]) + "\n").encode())
            p.stdin.close()
            for row in p.stdout:
                most -= len(row)
                if most < 0:
                    p.kill()
                    yield None
                    return
                yield row.decode("utf-8", "replace").rstrip("\r\n")

    def larger(self, have, than):
        """[(how large, its path)] of the files that would go and are larger than so many bytes, the largest first."""
        rows = self.git("rev-list", "--objects", "--stdin", data="\n".join([self.sha] + ["^" + h for h in have]) + "\n", seconds=300).splitlines()
        paths = {row[:row.index(" ")]: row[row.index(" ") + 1:] for row in rows if " " in row.strip()}
        out = []
        for row in self.git("cat-file", "--batch-check=%(objectname) %(objecttype) %(objectsize)", data="\n".join(paths) + "\n", seconds=300).splitlines() if paths else ():
            sha, kind, size = (row.split() + ["", "", ""])[:3]
            if kind == "blob" and int(size) > than:
                out.append((int(size), paths[sha]))
        return sorted(out, reverse=True)

    def since(self, when):
        """The commits of this branch since a time (`9 hours ago`) or a commit; what they are held against; and the time that was meant."""
        have = self.git("rev-parse", "-q", "--verify", when + "^{commit}", well=(0, 1, 128)).strip() if re.fullmatch(r"[\w./@{}^~-]+", when) else ""
        if have:
            return self.between([have], self.sha), have, int(self.git("log", "-1", "--format=%at", have).strip() or 0)
        meant = meant_by(self.folder, when)
        said = self.git("log", "-z", FORM, "--topo-order", "--max-count=%d" % MOST_COMMITS, "--since=" + when, self.sha, "--")
        commits = [Commit(row) for row in said.split("\0") if row.strip()]
        at = {c.sha for c in commits}
        edge = [p for c in reversed(commits) for p in c.parents if p not in at]
        return commits, edge[0] if edge else "", meant

    # ---- there ----

    def ask(self, now):
        """Asks the other side what it has now, and fetches what is not here of this one branch. Nothing of the person's changes by it."""
        self.not_asked, self.sign_in, self.missing = "", False, False
        if not self.remote or not self.branch:
            return self
        try:
            heads = {}
            for row in self.git("ls-remote", "--heads", "--", self.place, seconds=45).splitlines():
                sha, _, name = row.partition("\t")
                if name.startswith("refs/heads/"):
                    heads[name[11:]] = sha
            self.heads, self.asked = heads, now
            if heads.get(self.to) and not self.known(heads[self.to]):
                self.git("fetch", "--no-tags", "--no-recurse-submodules", "--", self.place, "refs/heads/" + self.to, seconds=300)
            self.count()
        except SignIn as e:
            self.not_asked, self.sign_in = str(e), True
        except Wrong as e:
            self.not_asked, self.missing = str(e), bool(NOT_THERE.search(str(e)))
        return self

    # ---- what it says of others ----

    def names(self, at=None):
        """{a commit's whole number: where it stands, "weaveros.json:9"} of what its own description names: what it is built with, as it
        is now or as it was at another commit."""
        at = at or self.sha
        if not at:
            return {}
        if at in self.told:
            return self.told[at]
        said = self.git("grep", "-I", "-n", "-E", "-e", "[0-9a-f]{40}", at, "--", "*.json", "*.cmake", "CMakeLists.txt", "*/CMakeLists.txt", "*.toml", ".gitmodules", well=(0, 1), seconds=60)
        out = {}
        for row in said.splitlines()[:4000]:
            m = re.match(r"[0-9a-f]+:(.+?):(\d+):(.*)", row)
            for sha in re.findall(r"(?<![0-9a-f])[0-9a-f]{40}(?![0-9a-f])", m[3]) if m else ():
                out.setdefault(sha, "%s:%s" % (m[1], m[2]))
        self.told[at] = out
        return out

    def has_there(self, sha):
        """Whether the other side has that commit, as far as it is known."""
        there = self.there()
        return bool(there) and self.git("rev-list", "--max-count=1", "--stdin", data="\n".join([sha] + ["^" + h for h in there]) + "\n").strip() == ""

    def in_it(self, sha):
        """Whether what would go has that commit in it."""
        try:
            self.git("merge-base", "--is-ancestor", sha, self.sha)
            return True
        except Wrong:
            return False


def files_of(said):
    """[File] from what `--numstat -z` says."""
    out, parts = [], said.split("\0")
    i = 0
    while i < len(parts):
        m = re.match(r"\n*(-|\d+)\t(-|\d+)\t(.*)", parts[i], re.S)
        i += 1
        if not m:
            continue
        more, less, path, was = *(int(n) if n != "-" else -1 for n in m.groups()[:2]), m[3], ""
        if not path and i + 1 < len(parts):      # it has another name now: both come after
            was, path, i = parts[i], parts[i + 1], i + 2
        out.append(File(path, more, less, was))
    return out


# ---- where they are --------------------------------------------------------------------------------

PASSED = re.compile(r"(build.*|out|dist|node_modules|_deps|\.git|\.venv|venv|__pycache__|\$recycle\.bin|system volume information|appdata|windows|program files.*)", re.I)


def cannot_look(folder):
    """Why nobody can look into a folder, or ""."""
    try:
        with os.scandir(folder):
            return ""
    except PermissionError:
        return "this account may not look into %s" % folder
    except OSError as e:
        return "%s is not there: %s" % (folder, e.strerror or e)


def found_in(folder, deep=4, most=4000):
    """The repositories in a folder and in those under it, not in what is built or fetched there."""
    out, level, seen = [], [os.path.abspath(folder)], 0
    for depth in range(deep + 1):
        after = []
        for at in level:
            if os.path.exists(os.path.join(at, ".git")):
                out.append(at)
                continue      # what stands in one is its own
            try:
                with os.scandir(at) as rows:
                    subs = sorted(e.path for e in rows if not PASSED.fullmatch(e.name) and e.is_dir(follow_symlinks=False))
            except OSError:
                continue
            seen += len(subs)
            after += subs if seen < most else []
        level = after
    return out
