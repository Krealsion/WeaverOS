"""sources: `python weaveros.py source`, which fetches an application's source with all that it stands on: what is shown, what is asked, what is
fetched and what is not, and what somebody gets who puts something else into a repository than source.

Small bare repositories in the check's own folder stand for GitHub's: a Git configuration of its own leads there. A server on 127.0.0.1 plays what
GitHub says of a repository that is under another name now. Nothing is compiled, and no other address is asked.
"""
CHECK = {"seconds": 100, "needs": ["nothing"]}

import json
import os
import shutil
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import own

sys.path.insert(0, os.path.join(own.REPO, "kit", "setup"))
import source  # noqa: E402

HUB = "https://github.com/ada/"


class Places:
    """GitHub, as folders; and a folder of somebody who builds."""

    def __init__(self):
        self.at = own.folder("sources").replace("\\", "/")
        self.hub, self.into, self.home = self.at + "/hub", self.at + "/my things", self.at + "/home"
        for each in (self.hub, self.into, self.home, self.at + "/work"):
            os.makedirs(each)
        self.configure()

    def configure(self, more=""):
        file = self.at + "/gitconfig"
        with open(file, "w", encoding="utf-8") as f:
            f.write("[user]\n\tname = Ada\n\temail = ada@example.org\n[init]\n\tdefaultBranch = main\n[core]\n\tautocrlf = false\n" + (more or '[url "%s/"]\n\tinsteadOf = https://github.com/\n' % self.hub))
        os.environ.update(GIT_CONFIG_GLOBAL=file, GIT_CONFIG_NOSYSTEM="1")

    def git(self, folder, *args, **more):
        r = subprocess.run(["git", "-C", folder, *args], capture_output=True, text=True, encoding="utf-8", **more)
        if r.returncode:
            raise RuntimeError("git %s: %s" % (" ".join(args), r.stderr))
        return r.stdout.strip()

    def commit(self, name, on=None, files=None, form=1, who="ada", at=None):
        """One more commit of a repository, sent to where it is fetched from; its number. `on`: {name: ref or (address, ref)}."""
        work, bare = "%s/work/%s" % (self.at, name), "%s/%s/%s" % (self.hub, who, name)
        if not os.path.isdir(work):
            os.makedirs(work), os.makedirs(bare)
            self.git(work, "init", "-q"), self.git(bare, "init", "-q", "--bare")
            self.git(work, "remote", "add", "origin", bare)
        if at:
            self.git(work, "checkout", "-q", "-B", "aside", at)
        rows = {n: dict(zip(("repo", "ref"), r if isinstance(r, tuple) else (HUB + n, r))) for n, r in (on or {}).items()}
        for file, words in {"CMakeLists.txt": 'file(WRITE "%s/ran" "")\n' % self.at, "stands-on.json": json.dumps({"form": form, "name": name, "on": rows}), **(files or {})}.items():
            os.makedirs(os.path.dirname("%s/%s" % (work, file)), exist_ok=True)
            with open("%s/%s" % (work, file), "w", encoding="utf-8", newline="\n") as f:
                f.write(words)
        self.git(work, "add", "-A")
        self.git(work, "commit", "-q", "--allow-empty", "-m", "One step")
        self.git(work, "push", "-q", "origin", "HEAD")
        ref = self.git(work, "rev-parse", "HEAD")
        if at:
            self.git(work, "checkout", "-q", "main")
        return ref

    def source(self, *words, stdin=subprocess.DEVNULL, env=None):
        r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), "--home", self.home, "source", *words, *(["--in", self.into] if "--in" not in words else [])],
                           capture_output=True, text=True, encoding="utf-8", errors="replace", stdin=stdin, env={**os.environ, **(env or {})})
        return r.returncode, r.stdout + r.stderr

    def there(self, *more):
        folder = os.path.join(self.into, *more)
        return sorted(os.listdir(folder)) if os.path.isdir(folder) else []

    def aside(self):
        """Without a network: nothing of GitHub answers."""
        os.rename(self.hub, self.hub + "-gone")

    def back(self):
        os.rename(self.hub + "-gone", self.hub)


def main():
    c, p = own.Check(), Places()
    zengine = source.brought()["zengine"][0]
    old = p.commit("waves")
    waves = p.commit("waves", files={"waves.hpp": "// newer\n"})
    parts = p.commit("parts", {"waves": old, "zengine": (HUB + "Zengine.git", zengine)})
    game = p.commit("game", {"parts": parts})

    # ---- it is shown, and asked ----
    code, said = p.source("https://github.com/ada/game", "--show")
    c.that("the chain is shown, each with its commit and where it is from", code == 0 and all(w in " ".join(said.split()) for w in (
        "game " + game[:7], "from github.com/ada/game", "parts " + parts[:7], "from github.com/ada/parts", "waves " + old[:7])), said)
    c.that("Zengine is WeaverOS's own", "zengine  %s" % zengine[:7] in said and "as WeaverOS has it" in said and "looking at github.com/ada/Zengine" not in said, said)
    c.that("and that a build is what runs it", "None of it runs while it is fetched. A build runs it, as a program of yours" in said, said)
    c.that("--show leaves nothing behind", p.there() == [], p.there())
    code, said = p.source("https://github.com/ada/game")
    c.that("where nobody can be asked it is not fetched, and says how it is", code == 3 and "Say it again with --yes" in said and p.there() == [], "%s %s %s" % (code, said, p.there()))

    for word, code_, there in (("n", 3, []), ("", 3, [])):
        r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), "--home", p.home, "source", HUB + "game", "--in", p.into], input=word + "\n", capture_output=True, text=True, encoding="utf-8")
        c.that("answered with %s it is not fetched" % (json.dumps(word)), r.returncode == code_ and p.there() == there and "Nothing was changed." in r.stdout, r.stdout + r.stderr)

    # ---- it is there ----
    code, said = p.source("https://github.com/ada/game", "--yes")
    on = "waves-" + old[:12], "parts-" + parts[:12]
    c.that("then it is there, each in a folder of its own", code == 0 and p.there() == ["game", "stands-on"] and set(p.there("stands-on")) == {".history", *on}, "%s %s" % (said, p.there("stands-on")))
    at = os.path.join(p.into, "game")
    c.that("the application on its branch, with its address, to work on", p.git(at, "status", "--short", "--branch").startswith("## main") and p.git(at, "config", "remote.origin.url") == "https://github.com/ada/game"
           and p.git(at, "rev-parse", "HEAD") == game, p.git(at, "status", "--branch"))
    c.that("each library at its commit, with its files", p.git(os.path.join(p.into, "stands-on", on[0]), "rev-parse", "HEAD") == old and not os.path.exists(os.path.join(p.into, "stands-on", on[0], "waves.hpp")), "")
    c.that("the line that builds it hands them on", '"-DWEAVEROS_CHAIN_PARTS=%s/stands-on/%s"' % (p.into, on[1]) in said and "-DWEAVEROS_CHAIN_WAVES=" in said, said)
    c.that("nothing of it has run", not os.path.exists(p.at + "/ran"), "")
    code, said = p.source("https://github.com/ada/game", "--yes")
    c.that("what is there already is left alone, and that is said", code == 1 and "is there already, and is left as it is" in said, said)

    # ---- without a network ----
    p.aside()
    code, said = p.source(at)
    c.that("without a network all of it is found again, and nothing is asked", code == 0 and "All of it is here. Nothing was changed." in said and "looking at" not in said, said)
    c.that("also by whoever builds", sorted(source.given(at)) == ["parts", "waves"] and source.options(source.given(at))[0].startswith("WEAVEROS_CHAIN_PARTS="), source.given(at))
    code, said = p.source("https://github.com/ada/other")
    c.that("one that was never here is said to be not to be had", code == 1 and "github.com/ada/other is not to be had yet, or not for you" in said, said)
    p.back()
    shutil.rmtree(os.path.join(p.into, "stands-on", on[0]), onexc=lambda f, q, e: (os.chmod(q, 0o700), f(q))) if sys.version_info >= (3, 12) else source.remove(os.path.join(p.into, "stands-on", on[0]))
    p.aside()
    code, said = p.source(at, "--yes")
    c.that("a folder that is gone comes back from what is here, without a network", code == 0 and on[0] in p.there("stands-on"), said)
    p.back()

    # ---- each once, and two that want one ----
    second = p.commit("second", {"parts": parts, "waves": waves})
    code, said = p.source("https://github.com/ada/second", "--yes")
    c.that("a second application takes what is there", code == 0 and "here already" in said, said)
    c.that("of two commits the one that has the other in it is taken, and it is said who wants which", "as second asks for it; second > parts asks for %s, which is in that" % old[:7] in said and "waves-" + waves[:12] in p.there("stands-on"), said)
    apart = p.commit("waves", files={"aside.hpp": "// apart\n"}, at=old)
    p.commit("torn", {"waves": apart, "newer": p.commit("newer", {"waves": waves})})
    code, said = p.source("https://github.com/ada/torn", "--yes")
    c.that("where neither has the other nothing is fetched, and it is said who wants which", code == 1 and "torn > newer wants waves at %s, and torn at %s. Neither is part of the other" % (waves[:7], apart[:7]) in said and "torn" not in p.there(), said)
    ring = p.commit("ring")
    knot = p.commit("knot", {"ring": ring})
    ring = p.commit("ring", {"knot": knot})
    p.commit("round", {"knot": p.commit("knot", {"ring": ring})})
    code, said = p.source("https://github.com/ada/round", "--yes")
    c.that("a ring is refused, with its way", code == 1 and "round > knot > ring > knot: each stands on the other" in said, said)
    c.that("and what was looked at for that is gone", not [f for f in p.there() if f.startswith(".stands-on")], p.there())

    # ---- a folder in the place of a repository ----
    mine = os.path.join(p.into, "waves of mine")
    os.makedirs(mine)
    open(os.path.join(mine, "CMakeLists.txt"), "w").close()
    with open(os.path.join(at, "stands-on.local.json"), "w") as f:
        json.dump({"on": {"waves": {"path": "../waves of mine"}}}, f)
    code, said = p.source(at)
    c.that("a folder that stands-on.local.json names is used as it stands", code == 0 and "waves of mine, as it stands" in said and "waves of mine" in source.given(at)["waves"], said)

    # ---- by a name of a list ----
    with open(os.path.join(p.home, "places.json"), "w") as f:
        json.dump({"form": 1, "all": [{"name": "garden", "repo": HUB + "garden"}]}, f)
    p.commit("garden")
    code, said = p.source("garden", "--show")
    c.that("a name of the person's own list will do", code == 0 and "from github.com/ada/garden" in said, said)
    code, said = p.source("realm", "--show")
    c.that("and one of WeaverOS's, which is not to be had here", code == 1 and "github.com/Krealsion/realm is not to be had yet, or not for you" in said, said)
    code, said = p.source("nothing-of-the-kind")
    c.that("one that no list has is said so", code == 1 and 'no list has anything called "nothing-of-the-kind"' in said, said)

    # ---- somebody who means harm ----
    for what, repo in (("a path of a Windows share, which would be told this account's name", "\\\\evil.example\\share\\x"), ("the same by slashes", "//evil.example/share/x"), ("the same as a file", "file://evil.example/share/x"),
                       ("a program in the place of an address", "ext::sh -c calc"), ("a word for Git", "--upload-pack=calc"), ("ssh", "git@evil.example:x/y"), ("http", "http://github.com/ada/waves"),
                       ("a name before the host", "https://github.com@evil.example/x/y"), ("a way out of it", "https://github.com/ada/../../x")):
        p.commit("harm", {"thing": (repo, "a" * 40)})
        code, said = p.source("https://github.com/ada/harm", "--yes")
        c.that("refused in a chain: " + what, code == 1 and "is no address that is asked" in said and "harm" not in p.there(), said)
    p.commit("harm", {"thing": ("https://evil.example/x/y", "a" * 40)})
    code, said = p.source("https://github.com/ada/harm", "--yes")
    c.that("another host is asked only once somebody said so", code == 1 and "is not on GitHub, but at evil.example" in said and "--also evil.example" in said, said)
    for what, on, why in (("a branch", {"waves": "main"}, "without a whole commit of 40 digits"), ("a name that is a way out", {"../../x": "a" * 40}, "which cannot be a name"), ("a commit that is not there", {"waves": "b" * 40}, "github.com/ada/waves has no commit")):
        p.commit("harm", on)
        code, said = p.source("https://github.com/ada/harm", "--yes")
        c.that("refused in a chain: " + what, code == 1 and why in said, said)
    p.commit("harm", form=2)
    code, said = p.source("https://github.com/ada/harm", "--yes")
    c.that("a form that this WeaverOS does not know is left to a newer one", code == 1 and "A newer WeaverOS reads it" in said, said)

    # A repository that has programs in it, by each way that Git has for that.
    link = subprocess.run(["git", "-C", p.at + "/work/game", "hash-object", "-w", "--stdin"], input=p.at + "/home", capture_output=True, text=True).stdout.strip()
    p.commit("bad", files={".gitattributes": "*.txt filter=calc\n", ".gitmodules": '[submodule "x"]\n\tpath = x\n\turl = https://github.com/ada/waves\n', "a.txt": "a\n", ".githooks/post-checkout": "#!/bin/sh\ntouch '%s/ran'\n" % p.at})
    work = p.at + "/work/bad"
    link = subprocess.run(["git", "-C", work, "hash-object", "-w", "--stdin"], input=p.at + "/home", capture_output=True, text=True).stdout.strip()
    p.git(work, "update-index", "--add", "--cacheinfo", "120000,%s,out" % link)
    p.git(work, "commit", "-q", "-m", "A link that leads out")
    p.git(work, "push", "-q", "origin", "HEAD")
    p.configure('[url "%s/"]\n\tinsteadOf = https://github.com/\n[core]\n\thooksPath = .githooks\n[submodule]\n\trecurse = true\n' % p.hub)
    code, said = p.source("https://github.com/ada/bad", "--yes")
    c.that("one with hooks, a filter, a submodule and a link is fetched, and none of it is followed", code == 0 and not os.path.exists(p.at + "/ran") and not os.listdir(os.path.join(p.into, "bad", "x")) if os.path.isdir(os.path.join(p.into, "bad", "x")) else code == 0 and not os.path.exists(p.at + "/ran"), said)
    c.that("the link is a file with words in it", os.path.isfile(os.path.join(p.into, "bad", "out")) and not os.path.islink(os.path.join(p.into, "bad", "out")), p.there("bad"))
    was, source.MOST = source.MOST, 10000
    try:
        shelf = source.Shelf(os.path.join(p.at, "small"))
        p.commit("large", files={"a.bin": "".join(chr(33 + (i * i * 7919 + i // 7) % 90) for i in range(4_000_000))})
        try:
            shelf.store(HUB + "large")
            large = "it was taken"
        except source.No as e:
            large = str(e)
        shelf.let_go()
    finally:
        source.MOST = was
    c.that("one that is larger than the limit is let go while it comes", "is larger than" in large, large)

    # ---- under another name now, and nobody there ----
    class Moved(BaseHTTPRequestHandler):
        heard = []

        def do_GET(self):
            self.heard.append(self.path)
            self.send_response(301)
            self.send_header("Location", "http://127.0.0.1:%d/somebody/else" % self.server.server_address[1])
            self.send_header("Content-Length", "0")
            self.end_headers()

        def log_message(self, *a):
            pass
    server = ThreadingHTTPServer(("127.0.0.1", own.port()), Moved)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    p.configure('[url "http://127.0.0.1:%d/"]\n\tinsteadOf = https://github.com/\n' % server.server_address[1])
    code, said = p.source("https://github.com/ada/moved")
    c.that("one that is under another name now is not followed, and it is said what that may be", code == 1 and "github.com/ada/moved is under another name now" in said and not [h for h in Moved.heard if "somebody" in h], "%s %s" % (said, Moved.heard))
    server.shutdown(), server.server_close()
    code, said = p.source("https://github.com/ada/moved")
    c.that("without a network it says so", code == 1 and "github.com could not be reached. Is this PC on the internet?" in said, said)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
