"""needs: the helper that gets what WeaverOS wants from outside, with stand-ins for winget, apt, dnf, pacman and zypper, for
each maker's page and for each maker's program: nothing real is fetched or installed. That all of it is shown before a
yes, that no answer but yes changes anything, that what is fetched is opened only when it is what its maker published, and
that what went wrong half way is said with what is there.

For kit/needs/. The real thing, from the makers themselves, is by hand (docs/needs.md, "Trying it").
"""
CHECK = {"seconds": 60, "needs": ["nothing"], "parts": {"list": {}, "yes": {}, "wrong": {}, "tab": {"needs": ["windows"]}}}

import hashlib
import http.server
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import threading
import time
import zipfile

import own
from own import WINDOWS

NEEDS = os.path.join(own.REPO, "kit", "needs")
PYTHON = os.path.dirname(os.path.realpath(sys.executable))
SYSTEM = "windows-x64" if WINDOWS else "linux-x64"
c = own.Check()


def program(folder, name, says="", notes="", code=0, does=()):
    """A program that says one thing, writes its words into `notes`, and does what a line of its system's shell says."""
    os.makedirs(folder, exist_ok=True)
    file = os.path.join(folder, name + (".cmd" if WINDOWS else ""))
    if WINDOWS:
        lines = ["@echo off"] + (['>>"%s" echo %s %%*' % (notes, name)] if notes else []) + (["echo %s" % says] if says else []) + list(does) + ["exit /b %d" % code]
    else:
        lines = ["#!/bin/sh"] + (["echo %s \"$@\" >> '%s'" % (name, notes)] if notes else []) + (["echo '%s'" % says] if says else []) + list(does) + ["exit %d" % code]
    with open(file, "w") as f:
        f.write("\n".join(lines) + "\n")
    os.chmod(file, 0o755)
    return file


def packed(top, says):
    """What a maker hands out: one program in a folder, as an archive."""
    name = "tool" + (".exe" if WINDOWS else "")
    out = io.BytesIO()
    if WINDOWS:
        with open(os.path.join(os.environ["SystemRoot"], "System32", "hostname.exe"), "rb") as f:  # any program that is one
            body = f.read()
        with zipfile.ZipFile(out, "w") as z:
            z.writestr("%s/bin/%s" % (top, name), body), z.writestr("%s/more/that-is-not-wanted" % top, "x" * 1000)
    else:
        body = ("#!/bin/sh\necho %s\n" % says).encode()
        with tarfile.open(fileobj=out, mode="w:gz") as t:
            for path, data, mode in (("bin/" + name, body, 0o755), ("more/that-is-not-wanted", b"x", 0o644)):
                m = tarfile.TarInfo("%s/%s" % (top, path))
                m.size, m.mode = len(data), mode
                t.addfile(m, io.BytesIO(data))
    return out.getvalue()


class Maker:
    """The makers' pages: files by their names, and what was asked for."""

    def __init__(self):
        self.files, self.asked, maker = {}, [], self

        class Page(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def do_GET(self):
                maker.asked.append((self.path, self.headers.get("Range", "")))
                body = maker.files.get(self.path.lstrip("/"))
                if body is None:
                    return self.send_error(404)
                at = int((re.match(r"bytes=(\d+)-", self.headers.get("Range", "")) or [0, 0])[1])
                self.send_response(206 if at else 200)
                self.send_header("Content-Length", str(len(body) - at))
                if at:
                    self.send_header("Content-Range", "bytes %d-%d/%d" % (at, len(body) - 1, len(body)))
                self.end_headers()
                if "slow" not in self.path:
                    return self.wfile.write(body[at:])
                try:
                    for i in range(at, len(body), 1000):
                        self.wfile.write(body[i:i + 1000]), self.wfile.flush(), time.sleep(0.1)
                except OSError:
                    pass  # who asked is gone

            def log_message(self, *_):
                pass
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", own.port()), Page)
        self.at = "http://127.0.0.1:%d/" % self.server.server_port
        threading.Thread(target=self.server.serve_forever, daemon=True).start()


class Pc:
    """A PC with these programs on its PATH and nothing else, a list of its own, and what a person types."""

    def __init__(self, name, maker, manager=""):
        self.top = own.folder(name)
        self.bin, self.notes, self.data, self.maker = os.path.join(self.top, "b\u00edn & (x)"), os.path.join(self.top, "notes.txt"), os.path.join(self.top, "d\u00e4ta"), maker
        os.makedirs(self.bin)
        self.manager = manager
        body = packed("tool-2.0-top", "tool 2.0")
        maker.files["tool-2.0.zip" if WINDOWS else "tool-2.0.tar.gz"] = body
        self.fetch = {"url": maker.at + ("tool-2.0.zip" if WINDOWS else "tool-2.0.tar.gz"), "version": "2.0", "bytes": len(body), "sha256": hashlib.sha256(body).hexdigest(), "unpack": "tool-2.0", "top": "tool-2.0-top", "programs": "bin", "take": ["bin/*"]}
        row = lambda id, **more: {"id": id, "short": id, "name": "The " + id, "kind": "build", "purposes": ["build"], "for": "It is for %s." % id, "without": ["no %s is done" % id], "from": {},  # noqa: E731
                                  "administrator": {}, "megabytes": 7, "on_disk": 20, "licence": "MIT", "page": "https://example.invalid/" + id, **more}
        self.list = {"form": 1, "purposes": [{"id": "run", "says": "to use it"}, {"id": "build", "says": "to build with it"}], "all": [
            row("here", at_least="1.0", found_by={"program": "here", "says": "--version"}),
            row("old", at_least="3.2", found_by={"program": "old", "says": "--version"}, **{"from": self.packages("new-old")}, administrator=dict.fromkeys(("winget", "apt", "dnf", "pacman", "zypper"), True)),
            row("tool", first="fetch", found_by={"program": "tool", **({} if WINDOWS else {"says": "--version"})}, fetch={SYSTEM: self.fetch}),
            row("other", purposes=["run"], found_by={"program": "other"}),
        ]}
        program(self.bin, "here", "here version 1.4.2")
        self.old()
        if not WINDOWS:
            self.tools()

    def packages(self, name):
        return {"winget": name, **{m: [name] for m in ("apt", "dnf", "pacman", "zypper")}}

    def old(self):
        program(self.bin, "old", "old 3.1.9")

    def has(self, manager, code=0, brings="old 3.2.1", offers="3.2.1"):
        """This package manager: it notes what it was asked, and brings a newer `old`."""
        self.manager = manager
        new = os.path.join(self.top, "new")
        file = program(new, "old", brings)
        put = ['copy /y "%s" "%s" >nul' % (file, self.bin)] if WINDOWS else ["case \"$*\" in *install*|*-S*) cp '%s' '%s' ;; esac" % (file, self.bin)]
        program(self.bin, {"apt": "apt-get"}.get(manager, manager), notes=self.notes, code=code, does=put if brings else [])
        if not WINDOWS:
            says = {"apt": "  Candidate: 1:%s-2ubuntu1", "dnf": "%s", "pacman": "Version         : %s-1", "zypper": "Version        : %s-1.1"}[manager] % offers
            asks = "*repoquery*|-Si*|*info*) echo '%s'" % says  # it is the same program that says what there is and that installs
            if manager == "apt":
                program(self.bin, "apt-cache", says)
                asks = "*--print-uris*) echo \"'http://example.invalid/new-old.deb' new-old.deb 9000000 SHA256:0\""
            with open(os.path.join(self.bin, {"apt": "apt-get"}.get(manager, manager)), "r+") as f:
                text = f.read()
                f.seek(0), f.write(text.replace("#!/bin/sh\n", "#!/bin/sh\ncase \"$*\" in %s; exit 0 ;; esac\n" % asks, 1))
            program(self.bin, "sudo", notes=self.notes + ".sudo", does=['"$@"', "exit $?"])

    def noted(self, more=""):
        try:
            with open(self.notes + more, encoding="utf-8", errors="replace") as f:
                return f.read()
        except OSError:
            return ""

    def says(self, *words, typed=None, needs=NEEDS):
        """The helper, as a person starts it, with these keys typed: (exit code, what it said)."""
        with open(os.path.join(self.top, "list.json"), "w", encoding="utf-8") as f:
            json.dump(self.list, f)
        env = {k: v for k, v in os.environ.items() if not k.startswith(("WEAVEROS", "PYTHON", "LIVING")) and k not in ("CXX", "CC", "CMAKE_GENERATOR")}
        env.update(WEAVEROS_NEEDS_LIST=os.path.join(self.top, "list.json"), WEAVEROS_DATA=self.data, PYTHONUTF8="1")
        if WINDOWS:
            env["PATH"] = self.bin
            line = [os.path.join(os.environ["SystemRoot"], "System32", "cmd.exe"), "/d", "/c", os.path.join(needs, "needs.cmd")]
        else:
            env["PATH"] = self.bin + ":" + self.tools()
            line = ["/bin/sh", os.path.join(needs, "needs.sh")]
        r = subprocess.run([*line, *words], input=typed or "", capture_output=True, text=True, encoding="utf-8", errors="replace", env=env, timeout=120)
        return r.returncode, r.stdout + r.stderr

    def tools(self):
        """On Linux: what a shell is made of, and none of the real package managers."""
        folder = os.path.join(self.top, "system")
        if not os.path.isdir(folder):
            os.makedirs(folder)
            for name in ("sh", "id", "dirname", "cp", "echo", "cat", "sed"):
                os.symlink(next(p for p in ("/usr/bin/" + name, "/bin/" + name) if os.path.exists(p)), os.path.join(folder, name))
            os.symlink(sys.executable, os.path.join(folder, "python3"))
        return folder

    def files(self):
        return sorted(os.path.relpath(os.path.join(d, n), self.top) for d, _, names in os.walk(self.top) for n in names if n != "list.json")

    def tool(self):
        return os.path.join(self.data, "tools", "tool-2.0", "bin", "tool" + (".exe" if WINDOWS else ""))


def flat(said):
    """Without the ends of lines that only the window's width made."""
    return re.sub(r"\s+", " ", said)


MANAGERS = ["winget"] if WINDOWS else ["apt", "dnf", "pacman", "zypper"]
INSTALLS = {"winget": "install --id new-old --exact", "apt": "install -y new-old", "dnf": "install -y new-old", "pacman": "-Sy --needed --noconfirm new-old", "zypper": "--non-interactive install new-old"}


def the_list(maker):
    """What is shown, and that nothing but a yes changes anything."""
    for manager in MANAGERS:
        pc = Pc("needs-list-" + manager, maker)
        pc.has(manager)
        before = pc.files()
        code, said = pc.says("build", "--dry-run")
        words = flat(said)
        c.that("%s: what is there is ticked, with its version" % manager, "The here 1.4.2" in said, said)
        c.that("%s: what is too old is said so, with both numbers" % manager, "The old: 3.1.9 is here, and 3.2 is wanted" in words, said)
        c.that("%s: of each, what it is for, what does not work without it, how much, and its licence" % manager, all(w in words for w in ("It is for old.", "Without it no old is done.", "7 MB to fetch, 20 MB on the disk", "Its licence: MIT", "It is for tool.")), said)
        c.that("%s: and the exact line, or the address and the folder" % manager, INSTALLS[manager] in words and pc.fetch["url"] in said and os.path.join("tools", "tool-2.0") in said, said)
        if manager == "apt":
            c.that("apt: how much it is together is what apt says that it will fetch", "Together: about 16 MB to fetch" in words and "with what these stand on" in words, said)
        c.that("%s: whether an administrator is asked for, once, and for what" % manager, ("asks you once" in words if WINDOWS else "asked for your password once" in words) and "The old" in words.split("once", 1)[1], said)
        c.that("%s: what another purpose wants is not in it" % manager, "The other" not in said, said)
        c.that("%s: --dry-run says so, ends with 4 and changes nothing" % manager, code == 4 and "Nothing was done" in said and pc.files() == before, (code, said[-200:]))
    for typed, what in (("n\n", "`n`"), ("", "nobody at the keyboard"), ("\x1b\nn\n", "Escape"), ("maybe\nn\n", "a word it does not know")):
        code, said = pc.says("build", typed=typed)
        c.that("%s changes nothing, and is said to" % what, code == 3 and "Nothing was changed." in said and pc.files() == before, (code, said[-300:]))
    code, said = pc.says("build", typed="1\n2\n")
    c.that("with every row left out nothing is got", code == 3 and "left out: no old is done" in flat(said) and pc.files() == before, (code, said[-400:]))
    code, said = pc.says("nonsense")
    c.that("a purpose that is none is refused, with those there are", code == 2 and "run, build" in said, (code, said))
    code, said = pc.says("--only", "nonsense")
    c.that("and so is a thing that is none", code == 2 and "here, old, tool, other" in said, (code, said))
    code, said = pc.says("build", "--json")
    all_ = {r["id"]: r for r in json.loads(said)["all"]}
    c.that("--json has the same for a program, asks nothing and changes nothing", code == 1 and [all_[n]["state"] for n in ("here", "old", "tool")] == ["here", "old", "missing"] and INSTALLS[pc.manager] in all_["old"]["line"] and all_["old"]["administrator"] and not all_["tool"]["administrator"] and pc.files() == before, said)
    c.that("on one line, with no row in a row: the installer finds a row by its id and reads to its end", said.strip().count("\n") == 0 and said.count("}") == len(all_) + 1 and said.isascii(), said)
    code, said = pc.says(typed="\n")
    c.that("without a purpose it shows everything and what it is good for, and Enter changes nothing", code == 3 and "The other" in said and "2 missing, 14 MB" in said and pc.files() == before, (code, said))
    if "apt" in MANAGERS:
        the_parts(maker), the_shell(maker)


def the_parts(maker):
    """Where apt has it too old or not at all, as Ubuntu 24.04 has no SDL 3, what it is built from is as good."""
    pc = Pc("needs-parts", maker)
    pc.has("apt", offers="1.8.7")  # of its parts too, which have versions of their own
    parts = [os.path.join(pc.top, "include", each) for each in ("one.h", "two.h")]
    pc.list["all"].append({**pc.list["all"][0], "id": "made", "name": "The made", "at_least": "3.2", "found_by": {"file": [os.path.join(pc.top, "made.h")], "or_all": parts}, "from": {"apt": ["made-dev"]}, "or": {"apt": ["one-dev", "two-dev"]}})
    code, said = pc.says("--only", "made", "--dry-run")
    c.that("what it is built from is got, whatever versions that has", code == 4 and "install -y one-dev two-dev" in flat(said) and "too old" not in said, said)
    os.makedirs(os.path.dirname(parts[0]))
    for n, each in enumerate(parts):
        open(each, "w").close()
        code, said = pc.says("--only", "made", "--dry-run")
        c.that("and with all of that there nothing is missing" if n else "one part alone is not all of it", (code == 0) == bool(n), (code, said))


def the_shell(maker):
    """What CMake does not find by itself is told to it: a GCC that came as g++-14 alone, its C, and Ninja."""
    pc = Pc("needs-shell", maker)
    pc.list["all"].append({**pc.list["all"][0], "id": "gcc", "at_least": "14", "found_by": {"program": "g++", "says": "-dumpfullversion", "also": ["g++-15", "g++-14"]}})
    pc.list["all"].append({**pc.list["all"][0], "id": "wasi-sdk", "found_by": {"folder": "wasi-sdk-34"}})
    for each, says in (("g++-14", "14.2.0"), ("gcc-14", "14.2.0"), ("ninja", "1.11.1")):
        program(pc.bin, each, says)
    code, said = pc.says("--shell")
    c.that("a compiler that is called g++-14 alone is told to CMake, and Ninja", code == 0 and all(w in said.splitlines() for w in ("export CXX=g++-14", "export CC=gcc-14", "export CMAKE_GENERATOR=Ninja")), said)
    program(pc.bin, "g++", "15.2.0")
    code, said = pc.says("--shell")
    c.that("and one that CMake finds itself is left to it", code == 0 and "CXX" not in said and "CC=" not in said, said)


def the_yes(maker):
    """What one yes does."""
    for manager in MANAGERS:
        pc = Pc("needs-yes-" + manager, maker)
        pc.has(manager)
        code, said = pc.says("build", typed="\n")
        c.that("%s: one Enter gets all of it" % manager, code == 0 and INSTALLS[manager] in pc.noted() and os.path.isfile(pc.tool()), (code, said, pc.noted()))
        c.that("%s: and asks for it once" % manager, pc.noted().count("new-old") == 1 and (WINDOWS or pc.noted(".sudo").count("new-old") == 1 or os.geteuid() == 0), pc.noted())
        c.that("%s: what is there now is said, and how each goes again" % manager, "There now" in said and ("winget uninstall --id new-old" in said if WINDOWS else "remove new-old" in said or "-R new-old" in said) and "delete the folder" in said, said)
        c.that("%s: of what was fetched only what is wanted is kept, and not the archive" % manager, not [f for f in pc.files() if "not-wanted" in f and WINDOWS] and os.listdir(os.path.join(pc.data, "tools")) == ["tool-2.0"], pc.files())
        noted = pc.noted()
        code, said = pc.says("build", typed="\n")
        c.that("%s: a second time there is nothing to get" % manager, code == 0 and "All of it is there." in said and pc.noted() == noted, (code, said))
    pc = Pc("needs-one", maker)
    pc.has(MANAGERS[0])
    code, said = pc.says("build", typed="1\n\n")
    c.that("a row that is left out is not got, and the other is", code == 0 and not pc.noted() and os.path.isfile(pc.tool()), (code, said, pc.noted()))
    # As the builder's installer leaves it: the tools beside weaveros.exe, and this helper there twice.
    pc = Pc("needs-brought", maker)
    pc.has(MANAGERS[0])
    installed = os.path.join(pc.top, "Programs", "WeaverOS")
    for at in (installed, os.path.join(installed, "source", "WeaverOS")):
        shutil.copytree(NEEDS, os.path.join(at, "kit", "needs"), ignore=shutil.ignore_patterns("__pycache__"))
        for each in ("where.py", "system.py"):
            shutil.copy(os.path.join(NEEDS, "..", each), os.path.join(at, "kit", each))
    pc.says("--only", "tool", "--yes")
    shutil.move(os.path.join(pc.data, "tools"), os.path.join(installed, "tools"))
    for at in (installed, os.path.join(installed, "source", "WeaverOS")):
        code, said = pc.says("--only", "tool", "--dry-run", needs=os.path.join(at, "kit", "needs"))
        c.that("tools that lie about beside no WeaverOS are not taken for its own (%s)" % os.path.basename(at), code == 4, (code, said))
    with open(os.path.join(installed, "weaveros.exe" if WINDOWS else "weaveros"), "w"):
        pass
    for at in (installed, os.path.join(installed, "source", "WeaverOS")):
        code, said = pc.says("--only", "tool", "--dry-run", needs=os.path.join(at, "kit", "needs"))
        c.that("what the installer brought along is found, from %s" % os.path.relpath(at, pc.top), code == 0 and "All of it is there." in said, (code, said))
    pc = Pc("needs-script", maker)
    pc.has(MANAGERS[0])
    code, said = pc.says("--only", "tool", "--yes")
    c.that("--only with --yes does that one without a question, and says aloud what it does", code == 0 and "without a question, as --yes was said" in said and pc.fetch["url"] in said and not pc.noted() and os.path.isfile(pc.tool()), (code, said))


def the_wrong(maker):
    """What goes wrong half way."""
    pc = Pc("needs-other-sum", maker)
    pc.has(MANAGERS[0])
    pc.fetch["sha256"] = "0" * 64
    code, said = pc.says("build", typed="\n")
    c.that("what is not what its maker published is deleted unopened", code == 1 and "its sum is not the one that its maker published" in flat(said) and not [f for f in pc.files() if f.startswith("d\u00e4ta") and not f.endswith("tools")], (code, said, pc.files()))
    c.that("the rest is there all the same, and both are said", "There now" in said and "Still missing: The tool." in said and "https://example.invalid/tool" in said, said)
    pc = Pc("needs-cut-off", maker)
    body = maker.files[pc.fetch["url"].rsplit("/", 1)[1]]
    fetched = os.path.join(pc.data, "tools", "fetched")
    os.makedirs(fetched)
    with open(os.path.join(fetched, pc.fetch["url"].rsplit("/", 1)[1] + ".part"), "wb") as f:
        f.write(body[:100])
    maker.asked.clear()
    code, said = pc.says("--only", "tool", "--yes")
    c.that("what was cut off is taken up where it ended", code == 0 and [r for _, r in maker.asked] == ["bytes=100-"] and os.path.isfile(pc.tool()), (code, said, maker.asked))
    pc = Pc("needs-no-page", maker)
    pc.fetch["url"] = maker.at + "gone.zip"
    code, said = pc.says("--only", "tool", "--yes")
    c.that("a page that is gone is said to be, with where a person gets it", code == 1 and "did not go" in said and "https://example.invalid/tool" in said, (code, said))
    for manager in MANAGERS:
        pc = Pc("needs-fails-" + manager, maker)
        pc.has(manager, code=7, brings="")
        code, said = pc.says("build", typed="\n")
        c.that("%s: when it fails, that is said with its number, and the other is got" % manager, code == 1 and ("0x00000007" in said if WINDOWS else "ended with 7" in said) and "Still missing: The old." in said and os.path.isfile(pc.tool()), (code, said))
        pc = Pc("needs-lies-" + manager, maker)
        pc.has(manager, brings="")
        code, said = pc.says("--only", "old", "--yes")
        c.that("%s: when it says that all went well and nothing came, that is seen" % manager, code == 1 and "Still missing: The old." in said, (code, said))
        pc = Pc("needs-number-" + manager, maker)
        pc.has(manager, code=10)
        code, said = pc.says("--only", "old", "--yes")
        c.that("%s: when it ends with a number and the thing is there, that counts" % manager, code == 0 and "There now" in said and pc.noted().count("new-old") == 1, (code, said, pc.noted()))
    if WINDOWS:
        pc = Pc("needs-falls-back", maker)
        pc.has("winget", code=1, brings="")
        pc.list["all"][2]["from"], pc.list["all"][2]["first"] = {"winget": "the-tool"}, None
        code, said = pc.says("--only", "tool", typed="\n")
        c.that("where winget fails, the maker's own is the way that was named beside it", code == 0 and "if that fails, from 127.0.0.1" in flat(said) and "winget ended with" in said and os.path.isfile(pc.tool()), (code, said))
        body = maker.files["tool.exe"] = maker.files["tool-2.0.zip"]
        pc = Pc("needs-unsigned", maker)
        pc.list["all"][2]["fetch"] = {SYSTEM: {"url": maker.at + "tool.exe", "bytes": len(body), "sha256": hashlib.sha256(body).hexdigest(), "signed_by": "Somebody", "installer": "/quiet"}}
        code, said = pc.says("--only", "tool", "--yes")
        c.that("an installer without its maker's signature is not started, though its sum is right", code == 1 and "no valid signature" in flat(said) and not [f for f in pc.files() if "tool.exe" in f], (code, said))
        with open(os.path.join(os.environ["SystemRoot"], "System32", "WindowsPowerShell", "v1.0", "powershell.exe"), "rb") as f:
            body = maker.files["tool.exe"] = f.read()
        pc.list["all"][2]["fetch"][SYSTEM].update(bytes=len(body), sha256="")
        code, said = pc.says("--only", "tool", "--yes")
        c.that("nor one that somebody else has signed", code == 1 and ("and not by Somebody" in flat(said) or "no valid signature" in flat(said)) and not [f for f in pc.files() if "tool.exe" in f], (code, said))
    else:
        pc = Pc("needs-too-old", maker)
        pc.has("apt", offers="3.0")
        code, said = pc.says("build", "--dry-run")
        c.that("where the system's own is too old, that is known before anything is asked", "Your system has 3.0, which is too old" in flat(said) and "new-old" not in said, said)
        os.remove(os.path.join(pc.bin, "sudo"))
        pc.has("apt")
        os.remove(os.path.join(pc.bin, "sudo"))
        code, said = pc.says("build", typed="\n")
        c.that("without sudo it says the lines for an administrator, and does nothing", os.geteuid() == 0 or code == 1 and "There is no sudo here" in said and not pc.noted(), (code, said))


def the_tab(maker):
    """In the terminal, by its word: one key answers, and Ctrl+C half way still says what is there."""
    import apart
    import terminal
    pc = Pc("needs-tab-pc", maker)
    pc.fetch["take"] = []
    slow = maker.files["slow.zip"] = os.urandom(400_000)
    pc.list["all"].append({**pc.list["all"][2], "id": "slow", "name": "The slow", "found_by": {"program": "slow"}, "fetch": {SYSTEM: {**pc.fetch, "url": maker.at + "slow.zip", "bytes": len(slow), "sha256": hashlib.sha256(slow).hexdigest(), "unpack": "slow-1.0"}}})
    with open(os.path.join(pc.top, "list.json"), "w", encoding="utf-8") as f:
        json.dump(pc.list, f)
    os.environ["WEAVEROS_NEEDS_LIST"] = os.path.join(pc.top, "list.json")
    p = terminal.Part("needs-tab")
    try:
        t = p.begin()
        screen = lambda: t.shows().get("screen", "")  # noqa: E731
        t.type("needs more work")
        p.that("a sentence that begins with the word starts nothing", t.until(lambda: "'more' is nothing that WeaverOS wants something for" in t.row()), t.row())
        t.clear()

        def opened():
            t.type("needs build"), t.until(lambda: "runs in a tab" in t.row()), t.key(apart.ENTER)
            return t.until(lambda: "change nothing >" in screen(), 30)
        p.that("`needs build` opens in a tab, and asks", opened(), screen())
        t.key(apart.ESCAPE)
        p.that("Escape changes nothing, and is said to", t.until(lambda: "Nothing was changed." in screen()) and not os.path.exists(os.path.join(p.data, "tools")), screen()[-300:])
        t.key(26, apart.CTRL, apart.SHIFT), t.until(lambda: not t.shows()["front"])
        p.that("(once more)", opened(), screen())
        t.key(apart.ENTER)
        p.that("Enter gets what is first", t.until(lambda: "The slow" in screen().rsplit(" of ", 1)[-1] and os.path.exists(os.path.join(p.data, "tools", "fetched", "slow.zip.part")), 30), screen()[-600:])
        t.key(6, apart.CTRL)
        p.that("Ctrl+C half way ends it, and it says what is there and what is not", t.until(lambda: "It was ended before it was done" in screen() and "The tool: delete the folder" in screen() and "The slow" in screen().split("Still missing:")[-1]), screen()[-600:])
        p.that("and what came of the other is kept for the next time", os.path.getsize(os.path.join(p.data, "tools", "fetched", "slow.zip.part")) < len(slow))
    finally:
        p.end()
    return p.done()


def main():
    maker = Maker()
    if sys.argv[1:] == ["tab"]:
        return the_tab(maker)
    {"list": the_list, "yes": the_yes, "wrong": the_wrong}[sys.argv[1] if len(sys.argv) > 1 else "list"](maker)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
