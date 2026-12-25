"""toys: repositories to try the git windows on: made anew in a folder of their own, with bare ones beside them that play the other side.
Nothing here knows an address outside of that folder."""
import http.server
import json
import os
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import system  # noqa: E402

ME = "Krealsion <krealsion@example.org>"


class Toys:
    def __init__(self, top):
        self.top, self.at = top, int(time.time()) - 10 * 3600
        os.makedirs(top, exist_ok=True)
        self.write("gitconfig", "[user]\n\tname = Krealsion\n\temail = krealsion@example.org\n[init]\n\tdefaultBranch = main\n[core]\n\tautocrlf = false\n[protocol \"file\"]\n\tallow = always\n[safe]\n\tdirectory = *\n")
        self.env = {**{k: v for k, v in os.environ.items() if not k.startswith("GIT_")}, "GIT_CONFIG_GLOBAL": self.path("gitconfig"), "GIT_CONFIG_NOSYSTEM": "1"}

    def path(self, *parts):
        return os.path.join(self.top, *parts)

    def write(self, name, words):
        path = self.path(*name.split("/"))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(words if isinstance(words, bytes) else words.encode("utf-8"))
        return path

    def github(self, *signed_in):
        """Has https://github.com lead into a folder of these toys, and a stand-in play GitHub's own tool."""
        with open(self.path("gitconfig"), "a", encoding="utf-8") as f:
            f.write("[url \"%s/\"]\n\tinsteadOf = https://github.com/\n" % self.path("github").replace("\\", "/"))
        self.write("gh.json", json.dumps({"signed_in": not signed_in or bool(signed_in[0]), "folder": self.path("github")}))
        self.env.update({"WEAVEROS_CHECK_GH": os.path.join(os.path.dirname(os.path.abspath(__file__)), "stand_in_gh.py"), "WEAVEROS_CHECK_GH_STATE": self.path("gh.json")})
        os.environ.update({k: self.env[k] for k in ("WEAVEROS_CHECK_GH", "WEAVEROS_CHECK_GH_STATE")})

    def at_github(self, name, where):
        """That repository goes to `https://github.com/<where>` from now on, and what it has is there."""
        self.git("", "init", "-q", "--bare", "github/%s.git" % where)
        self.git(name, "remote", "add", "origin", "https://github.com/%s.git" % where)
        self.git(name, "push", "-q", "-u", "origin", "main")

    def gh_state(self, **new):
        with open(self.path("gh.json"), encoding="utf-8") as f:
            said = json.load(f)
        if new:
            said.update(new)
            self.write("gh.json", json.dumps(said))
        return said

    def git(self, name, *words, author=ME, well=True):
        self.at += 60
        who, mail = author.rstrip(">").split(" <")
        env = {**self.env, "GIT_AUTHOR_NAME": who, "GIT_AUTHOR_EMAIL": mail, "GIT_COMMITTER_NAME": who, "GIT_COMMITTER_EMAIL": mail, "GIT_AUTHOR_DATE": "%d +0100" % self.at, "GIT_COMMITTER_DATE": "%d +0100" % self.at}
        r = subprocess.run(["git", *words], cwd=self.path(name) if name else self.top, env=env, capture_output=True, text=True, encoding="utf-8", stdin=subprocess.DEVNULL, **system.NO_WINDOW)
        if well and r.returncode:
            raise RuntimeError("git %s: %s" % (" ".join(words), r.stderr))
        return r.stdout.strip()

    def commit(self, name, message, files=(), **more):
        """A commit with these files, {its path: its words}; its number."""
        for path, words in dict(files).items():
            self.write(name + "/" + path, words)
        self.git(name, "add", "-A")
        self.git(name, "commit", "-q", "--allow-empty", "-m", message, **more)
        return self.git(name, "rev-parse", "HEAD")

    def repository(self, name, files=None, remote=True):
        """One with a first commit, that its remote has."""
        self.git("", "init", "-q", name)
        sha = self.commit(name, "It begins", files or {"README.md": "# %s\n" % name})
        if remote:
            self.remote(name)
            self.git(name, "push", "-q", "-u", "origin", "main")
        return sha

    def remote(self, name, called="origin"):
        self.git("", "init", "-q", "--bare", "there/%s-%s.git" % (name, called))
        self.git(name, "remote", "add", called, self.path("there", "%s-%s.git" % (name, called)))

    def there(self, name, branch="main", called="origin"):
        """The commit that the other side has."""
        return self.git("there/%s-%s.git" % (name, called), "rev-parse", "-q", "--verify", "refs/heads/" + branch, well=False)

    def merge(self, name, branch, message):
        self.git(name, "merge", "-q", "--no-ff", "-m", message, branch)
        return self.git(name, "rev-parse", "HEAD")

    def by_somebody_else(self, name, files, message="Something newer"):
        """A commit there that is not here."""
        if not os.path.isdir(self.path("elsewhere-" + name)):
            self.git("", "clone", "-q", self.path("there", name + "-origin.git"), "elsewhere-" + name)
        self.git("elsewhere-" + name, "pull", "-q", "--ff-only")
        sha = self.commit("elsewhere-" + name, message, files)
        self.git("elsewhere-" + name, "push", "-q", "origin", "HEAD:main")
        return sha


class Refuses(http.server.BaseHTTPRequestHandler):
    """A place that wants a name and a password, whatever it is told."""

    def do_GET(self):
        self.send_response(401)
        self.send_header("WWW-Authenticate", "Basic realm=\"here\"")
        self.send_header("Content-Length", "0")
        self.end_headers()
    do_POST = do_GET

    def log_message(self, *_):
        pass


def refuser(port):
    """One of these, on this PC alone; `shutdown` ends it."""
    s = http.server.ThreadingHTTPServer(("127.0.0.1", port), Refuses)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s


def an_evening(top):
    """Six, as somebody may have them: three that name each other, one with things in it that should not go, one that is behind, one with no remote."""
    t = Toys(top)
    t.repository("loom")
    t.repository("zengine", {"README.md": "# Zengine\n", "zengine.json": "{}\n"})
    t.repository("weaveros", {"README.md": "# WeaverOS\n", "weaveros.json": "{}\n", "terminal/line.cpp": "int main() {}\n"})
    loom = t.commit("loom", "A lane keeps its order when a weave is replaced\n\nTwo messages to one role could pass each other.", {"loom/bus.cpp": "// the bus\n" * 40})
    loom = t.commit("loom", "The bridge says who was turned away", {"loom/bridge.cpp": "// the bridge\n" * 25})
    zengine = t.commit("zengine", "zengine.json: Loom at %s, which has to be pushed first" % loom[:7], {"zengine.json": json.dumps({"loom": {"ref": loom}}, indent=2) + "\n"})
    zengine = t.commit("zengine", "Keyboard: over new code it stays where it was", {"src/keyboard.cpp": "// keys\n" * 60, "docs/keyboard.md": "# The keyboard\n" * 3})
    t.git("weaveros", "switch", "-q", "-c", "night/terminal-door")
    t.commit("weaveros", "`desk` opens the desk in a tab", {"terminal/desk_door.cpp": "// the door\n" * 120, "terminal/line.cpp": "int main() { return 0; }\n"})
    t.commit("weaveros", "A line of the desk's for a shell is typed there, and not entered", {"terminal/desk_door.cpp": "// the door\n" * 180, "kit/checks/desk_door.py": "# a check\n" * 30})
    t.git("weaveros", "switch", "-q", "main")
    t.commit("weaveros", "weaveros.json: Zengine at %s, which has to be pushed first" % zengine[:7], {"weaveros.json": json.dumps({"loom": {"repo": "https://github.com/Krealsion/Loom.git", "ref": loom}, "zengine": {"ref": zengine}}, indent=2) + "\n"})
    t.merge("weaveros", "night/terminal-door", "Merge night/terminal-door: a line that is picked on the desk comes to the prompt")
    t.write("weaveros/drafts/idea.md", "not yet\n")
    t.write("weaveros/README.md", "# WeaverOS\n\nMore of it.\n")
    t.repository("garden")
    t.commit("garden", "The garden waters itself\n\nCo-Authored-By: Claude <noreply@anthropic.com>", {"water.py": "KEY = 'a'\n", "settings.py": "TOKEN = \"ghp_%s\"\n" % ("a1B2c3D4e5F6g7H8i9J0" * 2)})
    t.commit("garden", "The token is out again", {"settings.py": "TOKEN = None\n"})
    t.repository("recipes")
    t.commit("recipes", "Bread", {"bread.md": "Flour, water, salt.\n"})
    t.by_somebody_else("recipes", {"soup.md": "Onions.\n"}, "Soup")
    t.repository("notes", remote=False)
    return t


def a_morning(top):
    """What somebody has who goes to GitHub with several at once: Loom with a dozen commits, Zengine that names one of them, WeaverOS that names one of
    Zengine's, and a garden that needs nobody. GitHub is a folder here, and its tool a stand-in."""
    t = Toys(top)
    t.github()
    for name, where in (("loom", "Loom"), ("zengine", "Zengine"), ("weaveros", "WeaverOS"), ("garden", "Garden")):
        t.repository(name, {"README.md": "# %s\n" % where, ".github/workflows/test.yml": "on: pull_request\n", **({name + ".json": "{}\n"} if name in ("zengine", "weaveros") else {})}, remote=False)
        t.at_github(name, "Krealsion/" + where)
    dozen = ("A guest learns at once that its host is gone", "The client keeps an answer that has arrived", "The time that one allows counts for the whole call", "A null in the C interface is an answer and no crash",
             "A library that is still written is refused in words", "GCC 15 builds it", "Ubuntu 26.04 builds it", "Code that was replaced is let go", "Its threads end before it does", "The bridge says who was turned away")
    for i, title in enumerate(dozen):
        t.commit("loom", title + "\n\nWhat was met, and why it is done so.", {"src/part%d.cpp" % i: "// %s\n" % title * (8 + i)})
    t.git("loom", "switch", "-q", "-c", "day/bridge-ends")
    t.commit("loom", "The bridge ends with the last who speaks over it", {"src/bridge.cpp": "// ends\n" * 20})
    t.git("loom", "switch", "-q", "main")
    loom = t.merge("loom", "day/bridge-ends", "Merge day/bridge-ends: the bridge ends with the last who speaks over it")
    t.commit("zengine", "stands-on.json: Loom at %s" % loom[:7], {"zengine.json": json.dumps({"loom": {"ref": loom}}, indent=2) + "\n"})
    zengine = t.commit("zengine", "Tiles say how far they are from a goal", {"src/grid.cpp": "// tiles\n" * 60, "docs/tiles.md": "# Tiles\n"})
    t.commit("weaveros", "weaveros.json: Zengine at %s" % zengine[:7], {"weaveros.json": json.dumps({"zengine": {"ref": zengine}}, indent=2) + "\n"})
    t.commit("garden", "The garden waters itself", {"water.py": "GARDEN = 'wet'\n"})
    return t
