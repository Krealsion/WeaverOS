"""chain: an application that stands on a library in a repository of its own, which stands on another: what stands-on.json
names is fetched and added, and two that want one thing at different commits are settled, or told so.

For cmake/chain.cmake. The repositories are small ones in the check's own folder, WeaverOS and its Zengine among them, and
nothing is compiled.
"""
CHECK = {"seconds": 25, "needs": ["nothing"]}

import json
import os
import re
import shutil
import subprocess
import sys

import own

CHAIN = os.path.join(own.REPO, "cmake", "chain.cmake").replace("\\", "/")


class Place:
    """A folder with repositories in it, and applications that are configured there."""

    def __init__(self):
        self.at = own.folder("chain").replace("\\", "/")
        quiet = os.path.join(self.at, "gitconfig")
        with open(quiet, "w") as f:
            f.write("[user]\n\tname = Ada\n\temail = ada@example.org\n[init]\n\tdefaultBranch = main\n[core]\n\tautocrlf = false\n"
                    "[url \"%s/\"]\n\tinsteadOf = https://example.org/\n" % self.at)  # what stands in for a place on the network
        self.away = {}  # a library whose address is to be another
        self.env = {**os.environ, "GIT_CONFIG_GLOBAL": quiet, "GIT_CONFIG_NOSYSTEM": "1"}

    def git(self, name, *args):
        r = subprocess.run(["git", "-C", self.at + "/" + name, *args], capture_output=True, text=True, env=self.env)
        if r.returncode:
            raise RuntimeError("git %s: %s" % (" ".join(args), r.stderr))
        return r.stdout.strip()

    def commit(self, name, on=None, more=""):
        """The library, and what it stands on, as a new commit; its number."""
        folder = self.at + "/" + name
        if not os.path.isdir(folder):
            os.makedirs(folder)
            self.git(name, "init", "-q")
        with open(folder + "/CMakeLists.txt", "w") as f:
            f.write('message(STATUS "added: %s%s")\n' % (name, more))
        self.says(name, on or {})
        self.git(name, "add", "-A")
        self.git(name, "commit", "-q", "--allow-empty", "-m", "One step")
        return self.git(name, "rev-parse", "HEAD")

    def says(self, name, on, **other):
        with open("%s/%s/stands-on.json" % (self.at, name), "w") as f:
            json.dump({"form": 1, "name": name, "on": {n: {"repo": self.away.get(n, "https://example.org/" + n), "ref": ref} for n, ref in on.items()}, **other}, f)

    def configure(self, name, on, *how, zengine=None, brings="", local=None, fresh=True, **other):
        """An application of that name; whether it went, and what was said."""
        folder = self.at + "/" + name
        if fresh:
            shutil.rmtree(folder, ignore_errors=True, onexc=None) if sys.version_info < (3, 12) else shutil.rmtree(folder, onexc=lambda f, p, e: (os.path.exists(p) and (os.chmod(p, 0o700), f(p))))
        os.makedirs(folder, exist_ok=True)
        with open(folder + "/CMakeLists.txt", "w") as f:
            f.write('cmake_minimum_required(VERSION 3.28...4.2)\nproject(%s LANGUAGES NONE)\ninclude("%s")\n%s%s\nweaveros_stands_on()\n' % (
                name, CHAIN, 'weaveros_brings(zengine "%s/%s" "")\n' % (self.at, zengine) if zengine else "", brings))
        self.says(name, on, **other)
        if local:
            with open(folder + "/stands-on.local.json", "w") as f:
                json.dump({"on": local}, f)
        r = subprocess.run(["cmake", "-S", folder, "-B", folder + "/build", *how], capture_output=True, text=True, encoding="utf-8", errors="replace", env=self.env)
        said = " ".join((r.stdout + r.stderr).split())
        return r.returncode == 0, said, re.findall(r"added: (\S+)", said)


def main():
    c, p = own.Check(), Place()
    old = p.commit("zengine")
    new = p.commit("zengine", more="-newer")
    p.git("zengine", "checkout", "-q", "-b", "other", old)
    aside = p.commit("zengine", more="-aside")
    p.git("zengine", "checkout", "-q", "main")
    waves = p.commit("waves", {"zengine": old})
    parts = p.commit("parts", {"waves": waves, "zengine": new})

    # ---- the chain, one after the other ----
    ok, said, added = p.configure("game", {"parts": parts}, zengine="zengine")
    c.that("what an application names is fetched, and what that names, and the last of the chain is added first", ok and added == ["waves", "parts"], said)
    c.that("from where, and at which commit, is said", "parts: %s, from https://example.org/parts" % parts[:7] in said and "waves: " + waves[:7] in said, said)
    c.that("Zengine is WeaverOS's own, and is neither fetched nor added", "zengine: %s, as WeaverOS has it; game > parts > waves asks for %s, which is in that" % (new[:7], old[:7]) in said and "zengine: fetched" not in said, said)
    ok, said, added = p.configure("game", {"parts": parts}, zengine="zengine", fresh=False)
    c.that("the second time nothing is fetched", ok and "fetched from" not in said and added == ["waves", "parts"], said)

    # ---- two that want one thing ----
    later = p.commit("waves", {"zengine": old}, more="-later")
    ok, said, added = p.configure("both", {"waves": later, "parts": parts}, zengine="zengine")
    c.that("of two commits the one that has the other in it is taken", ok and added == ["waves-later", "parts"] and "waves: %s, as both asks for it; both > parts asks for %s, which is in that" % (later[:7], waves[:7]) in said, said)
    newer = p.commit("parts", {"waves": later})
    ok, said, added = p.configure("turned", {"waves": waves, "parts": newer}, zengine="zengine")
    c.that("also where it is named further down", ok and added == ["waves-later", "parts"] and "as turned > parts asks for it" in said, said)
    p.git("waves", "checkout", "-q", "-b", "other", waves)
    apart = p.commit("waves", {"zengine": old}, more="-apart")
    ok, said, _ = p.configure("torn", {"waves": apart, "parts": newer}, zengine="zengine")
    c.that("where neither has the other nothing is built, and it is said who wants which, and what to do",
           not ok and "torn > parts wants waves at %s, and torn at %s. Neither is part of the other" % (later[:7], apart[:7]) in said and "Name it in" in said, said)
    ok, said, _ = p.configure("elsewhere", {"parts": p.commit("parts", {"zengine": aside})}, zengine="zengine")
    c.that("nor where WeaverOS's own is another", not ok and "wants zengine at %s, and this WeaverOS has it at %s. Neither is part of the other" % (aside[:7], new[:7]) in said, said)
    p.git("zengine", "checkout", "-q", old)
    ok, said, _ = p.configure("ahead", {"zengine": new}, zengine="zengine")
    c.that("one that wants a newer Zengine than WeaverOS has is told to get a newer WeaverOS", not ok and "which is older. A newer WeaverOS has it" in said, said)
    p.git("zengine", "checkout", "-q", "main")
    shutil.copytree(p.at + "/zengine", p.at + "/unpacked", ignore=shutil.ignore_patterns(".git"))
    ok, said, added = p.configure("fromzip", {"parts": parts}, zengine="unpacked", brings='set_property(GLOBAL PROPERTY WEAVEROS_BRINGS_zengine_AT "%s")' % ("a" * 40))
    c.that("where the source came without its history it goes on, and says that it cannot tell", ok and "nothing here says whether that is older or newer" in said, said)

    # ---- what is not as it should be ----
    ok, said, _ = p.configure("gone", {"nowhere": "b" * 40})
    c.that("one that cannot be had is said so, with its address", not ok and "nowhere cannot be had from https://example.org/nowhere. It is not there yet, or not open to you" in said, said)
    ok, said, _ = p.configure("moved", {"parts": "main"})
    c.that("a branch is no commit", not ok and "has to be a whole commit of 40 digits" in said, said)
    ok, said, _ = p.configure("unknown", {"parts": "c" * 40})
    c.that("nor is a number that the repository does not have", not ok and "parts has no commit " + "c" * 40 in said, said)
    ok, said, _ = p.configure("tomorrow", {}, form=2)
    c.that("a form that this WeaverOS does not know is left to a newer one", not ok and "A newer WeaverOS reads it" in said, said)
    ring = p.commit("ring", {})
    knot = p.commit("knot", {"ring": ring})
    ring = p.commit("ring", {"knot": knot})
    ok, said, _ = p.configure("round", {"knot": p.commit("knot", {"ring": ring})})
    c.that("two that stand on each other are refused, with the way", not ok and "round > knot > ring > knot: each stands on the other" in said, said)

    # ---- an address is somebody else's word, in a file that was fetched ----
    for address in ("//host/share/waves", "\\\\host\\share\\waves", "file://host/share/waves", "http://example.org/waves", "ssh://example.org/waves", "https://ada:secret@example.org/waves",
                    p.at + "/waves"):
        p.away = {"waves": address}
        bad = p.commit("strange", {"waves": waves})
        p.away = {}
        ok, said, _ = p.configure("trusting", {"strange": bad}, zengine="zengine")
        c.that("a library that names %s is refused, and nothing is asked for there" % (address if p.at not in address else "a folder of this PC"),
               not ok and "is not fetched from there" in said and "waves: fetched" not in said, said)
    p.away = {"waves": p.at + "/waves"}
    ok, said, added = p.configure("own-words", {"waves": waves}, zengine="zengine")
    p.away = {}
    c.that("the application's own file may name a folder of this PC", ok and added == ["waves"], said)

    # ---- what is on this PC already ----
    ok, said, added = p.configure("own", {"parts": parts}, zengine="zengine", local={"waves": {"path": "../waves"}})
    c.that("a folder that stands-on.local.json names is used as it stands, for all of the chain", ok and added == ["waves-apart", "parts"] and "waves: %s/waves, as it stands" % p.at in said, said)
    p.git("parts", "checkout", "-q", newer)
    ok, said, added = p.configure("given", {"parts": parts}, "-DWEAVEROS_CHAIN_PARTS=%s/parts" % p.at, "-DWEAVEROS_CHAIN_WAVES=%s/waves" % p.at, zengine="zengine", local={"waves": {"path": "../nowhere"}})
    c.that("and one that a program fetched already goes before it, and nothing is fetched", ok and "fetched from" not in said and "parts" in added, said)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
