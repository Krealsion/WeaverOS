"""release: makes all that is handed out, in dist/, from commits and from nothing else. It publishes nothing.

    python weaveros.py release --tutorial <its clone> --wasi <a wasi-sdk>   all of it
    python weaveros.py release --look                                      only what it would be made of, and what stands in the way

It refuses while something is not committed, and when what is here is not what weaveros.json names. Then it takes each
repository as its commit has it, builds that in a folder of its own, tries it, and puts into dist/:

    weaveros-<version>-windows-x64-setup.exe            for who uses it (release/windows/weaveros.iss)
    weaveros-<version>-windows-x64-builder-setup.exe    the same, with the source and the tools that applications are built with
    weaveros-<version>-windows-x64.zip                  the same folder, for who wants no installer
    weaveros-<version>-source.zip                       all the source, as the licence asks
    what `--linux <folder>` has                         made on Linux (release/linux/)
    SHA256SUMS, CHANGELOG.md, which an installed WeaverOS reads to say what is new, and RELEASE-NOTES.md, the page of the release

The version is the project's, in CMakeLists.txt. Exit codes: 0 done, 1 refused or failed (the reason is printed), 2 the
command line.
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
TUTORIAL = "first-steps"
NAMES = {"WeaverOS": "WeaverOS", "zengine": "Zengine", "loom": "Loom", TUTORIAL: "the tutorial"}
QUIET = {"creationflags": 0x08000000} if os.name == "nt" else {}


class No(Exception):
    """Why it is not made."""


def git(where, *args):
    r = subprocess.run(["git", "-C", where, *args], capture_output=True, text=True, encoding="utf-8", errors="replace", **QUIET)
    if r.returncode != 0:
        raise No("git %s, in %s: %s" % (args[0], where, r.stderr.strip()[-800:]))
    return r.stdout.rstrip()


def said(*args, log, env=None):
    """Something that takes a while: all it says goes into the log, and only what went wrong is shown."""
    with open(log, "ab") as f:
        f.write(("\n> " + " ".join(args) + "\n").encode("utf-8"))
        f.flush()
        from_here = f.tell()
        code = subprocess.run(list(args), stdout=f, stderr=subprocess.STDOUT, env=env, stdin=subprocess.DEVNULL, **QUIET).returncode
    if code != 0:
        with open(log, "rb") as f:
            f.seek(from_here)
            lines = [line.rstrip() for line in f.read().decode("utf-8", "replace").splitlines() if line.strip()]
        wrong = [line for line in lines if re.search(r"\berror\b|^FAILED|CMake Error|\*\*\*Failed", line, re.I)] or lines
        raise No("`%s` ended with %d. %s has all of it:\n    %s" % (" ".join(args[:3]), code, log, "\n    ".join(line[:300] for line in wrong[-8:])))


# ---- what it is made of ----

def version():
    with open(os.path.join(REPO, "CMakeLists.txt"), encoding="utf-8") as f:
        return re.search(r"^project\(weaveros VERSION (\d+\.\d+\.\d+)", f.read(), re.M).group(1)


def sources():
    """Where each comes from, as weaveros.json has it with weaveros.local.json over it."""
    rows = {}
    for name in ("weaveros.json", "weaveros.local.json"):
        if os.path.exists(os.path.join(REPO, name)):
            with open(os.path.join(REPO, name), encoding="utf-8-sig") as f:
                rows.update(json.load(f))
    return rows


def look(tutorial):
    """{id: (where it is, its commit, that commit's day and second)}, and what stands in the way of making anything of them."""
    with open(os.path.join(REPO, "weaveros.json"), encoding="utf-8") as f:
        named = json.load(f)
    rows, found, wrong = sources(), {}, []
    for id, called in NAMES.items():
        if id == TUTORIAL and not tutorial:
            continue
        where = (REPO if id == "WeaverOS" else os.path.abspath(tutorial) if id == TUTORIAL
                 else os.path.normpath(os.path.join(REPO, rows[id]["path"])) if rows[id].get("from") == "path"
                 else os.path.join(REPO, "build", "_deps", "weaveros-%s-src" % id))
        if not os.path.exists(os.path.join(where, ".git")):
            wrong.append("%s is not at %s, or is no Git repository%s" % (called, where, "" if id in ("WeaverOS", TUTORIAL) else ": `python weaveros.py build` fetches it"))
            continue
        commit, day, second = git(where, "log", "-1", "--format=%H %cs %ct").split()
        found[id] = (where, commit, day, int(second))
        changed = git(where, "status", "--porcelain").splitlines()
        if changed:
            wrong.append("%s at %s has what is not committed:\n    %s%s" % (called, where, "\n    ".join(changed[:8]), "\n    and %d more" % (len(changed) - 8) if len(changed) > 8 else ""))
        if id in named and commit != named[id].get("ref"):
            wrong.append("%s is at %s here, and weaveros.json names %s: who builds from the source would get another one" % (called, commit[:12], str(named[id].get("ref"))[:12]))
    said = changelog(REPO)
    if isinstance(said, str):
        wrong.append(said)
    return found, wrong


def changelog(of):
    """(What is new in the version that is made, and whether there was one before it), as CHANGELOG.md has it; or what is wrong there."""
    sys.path.insert(0, os.path.join(REPO, "kit", "newer"))
    import changes
    with open(os.path.join(of, changes.FILE), encoding="utf-8") as f:
        text = f.read()
    try:
        parts = changes.read(text)
    except changes.Wrong as e:
        return "%s, %s" % (changes.FILE, e)
    v = version()
    if parts and not parts[0][0] and any(parts[0][2].values()):
        return "%s has rows that are not released yet: `python weaveros.py changes close %s` says that they are, and then commit it" % (changes.FILE, v)
    rows = changes.part_of(text, v)
    return (rows, v != [p[0] for p in parts][-1]) if rows else "%s says nothing of %s" % (changes.FILE, v)


def of_another(linux, found):
    """What in the files for Linux is of another commit than what is made here: one set is of one commit. In words, or nothing."""
    name = next((f for f in sorted(os.listdir(linux)) if f.endswith("-linux-x64.tar.gz")), "")
    if not name:
        return "there is no .tar.gz for Linux in %s, so nobody can say of which commit its files are" % linux
    with tarfile.open(os.path.join(linux, name)) as t:
        inside = next((m for m in t if m.name.count("/") == 1 and m.name.endswith("/SOURCE.txt")), None)
        says = t.extractfile(inside).read().decode("utf-8") if inside else ""
    others = [NAMES[id] for id, (_, commit, _, _) in found.items() if id != TUTORIAL and commit not in says]
    return "%s in %s is of another commit of %s than this: `python release/linux/fresh_linux.py build --new --to %s` makes it anew" % (name, linux, " and ".join(others), linux) if others else ""


def compiler_of_installers(named):
    """Inno Setup's ISCC.exe, 7 or newer, where it was said to be or where it puts itself."""
    usual = [os.path.join(os.environ.get(p, ""), more) for p, more in (("LOCALAPPDATA", r"Programs\Inno Setup 7"), ("ProgramFiles", "Inno Setup 7"), ("ProgramFiles(x86)", "Inno Setup 7"))]
    return next((f for each in (named, *usual) if each for f in (each, os.path.join(each, "ISCC.exe")) if os.path.isfile(f)), "") or shutil.which("ISCC") or ""


# ---- folders and files ----

def take(where, commit, to):
    """The repository as that commit has it, without its history."""
    os.makedirs(to)
    with tempfile.TemporaryFile() as f:
        if subprocess.run(["git", "-C", where, "-c", "core.autocrlf=false", "archive", "--format=tar", commit], stdout=f, **QUIET).returncode != 0:
            raise No("%s could not be taken at %s" % (where, commit))
        f.seek(0)
        with tarfile.open(fileobj=f) as t:
            t.extractall(to, filter="data")


def emptied(folder):
    shutil.rmtree(folder, ignore_errors=True)
    if os.path.isdir(folder):
        raise No("%s could not be emptied: something of it is open" % folder)
    os.makedirs(folder)
    return folder


def files_of(folder):
    """Every file in it, by its name from there with `/`, in one order for all PCs."""
    return sorted(os.path.relpath(os.path.join(d, n), folder).replace(os.sep, "/") for d, _, names in os.walk(folder) for n in names)


def size_of(folder):
    return sum(os.path.getsize(os.path.join(folder, f)) for f in files_of(folder))


def zipped(files, to, at):
    """A .zip of these, {name in it: its bytes}. The same files give the same .zip: one order, and one time for all of them."""
    with zipfile.ZipFile(to, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in sorted(files):
            row = zipfile.ZipInfo(name, at.timetuple()[:6])
            row.compress_type, row.external_attr, row.create_system = zipfile.ZIP_DEFLATED, 0o644 << 16, 3
            z.writestr(row, files[name]())


def packed(folder, called, to, at):
    """The folder as a .zip with one folder in it, by this name."""
    def read(f):
        with open(os.path.join(folder, f), "rb") as g:
            return g.read()
    zipped({"%s/%s" % (called, f): (lambda f=f: read(f)) for f in files_of(folder)}, to, at)


def of_one_time(folder, at):
    """Each file says that it is from then: an installer keeps that, and a terminal that is open knows by it that another is there."""
    for f in files_of(folder):
        os.utime(os.path.join(folder, f), (at.timestamp(), at.timestamp()))


def sha(file):
    with open(file, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def needs_rows(needs, to):
    """kit/needs/needs.json as rows for the installer, which reads no JSON: id, name, purposes, for, without."""
    with open(os.path.join(needs, "needs.json"), encoding="utf-8") as f:
        all_ = json.load(f)["all"]
    one_line = lambda s: re.sub(r"\s+", " ", str(s)).strip()  # noqa: E731
    with open(to, "w", encoding="utf-8-sig", newline="\r\n") as f:
        for n in all_:
            if n.get("on", "windows") == "windows":
                f.write("\t".join([n["id"], one_line(n["name"]), ",".join(n.get("purposes", [])), one_line(n["for"]), "; ".join(map(one_line, n["without"]))]) + "\n")


def for_who_builds(source, wasmtime, to):
    """The source as an application is built with it: `python weaveros.py new` in it wants nothing but compilers."""
    for id in ("WeaverOS", "zengine", "loom"):
        shutil.copytree(os.path.join(source, id), os.path.join(to, id))
    shutil.copytree(wasmtime, os.path.join(to, "wasmtime"), ignore=shutil.ignore_patterns("min", "wasmtime.lib"))
    with open(os.path.join(to, "WeaverOS", "weaveros.local.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump({n: {"from": "path", "path": "../" + n} for n in ("loom", "zengine", "wasmtime")}, f, indent=2)
        f.write("\n")


def as_it_ran(found, where=REPO):
    """What the last `python weaveros.py test` in that clone said, for the notes: of these commits, and of all checks, or it counts for nothing.
    In another clone it may be of the commit before this one, when this one changes the list of games and the notes alone."""
    logs = os.path.join(where, "build", "test", "last.json")
    if not os.path.isfile(logs):
        raise No("no checks were run in %s: `python weaveros.py test --build` runs them" % where)
    with open(logs, encoding="utf-8") as f:
        last = json.load(f)
    before = False
    for id, (_, commit, _, _) in found.items():
        said = {name.lower(): of for name, of in last["of"].items()}.get(id.lower())
        if id == "WeaverOS" and said and not os.path.samefile(where, REPO) and not commit.startswith(said.split()[0]):
            changed = git(REPO, "diff", "--name-only", commit + "^", commit).split()
            if all(f == "release/notes.md" or f.startswith("applications/") for f in changed):
                before, commit = True, git(REPO, "rev-parse", commit + "^").strip()
        if said is not None and (not commit.startswith(said.split()[0]) or " " in said):
            raise No("the checks that ran here last were of %s %s, and this is %s: run them again" % (NAMES[id], said, commit[:12]))
    every = {m[1] for m in (re.match(r"([a-z0-9_]+) {2,}", line) for line in subprocess.run([sys.executable, "-B", os.path.join(REPO, "weaveros.py"), "test", "--list"], capture_output=True, text=True, encoding="utf-8", errors="replace").stdout.splitlines()) if m}
    ran = {row["name"].split(".")[0] for row in last["checks"] + last["not_run"]}
    if not every or every - ran:
        raise No("only some of the checks were run here last: %s were not" % ", ".join(sorted(every - ran)[:8]))
    held = {state: [row["name"] for row in last["checks"] if row["state"] == state] for state in ("held", "unsteady", "red")}
    alone, many = len(held["unsteady"]), len(last["checks"])
    words = "All %d of its own checks passed" % many if not held["red"] else "%d of its own %d checks passed, and these did NOT: %s," % (many - len(held["red"]), many, ", ".join(held["red"]))
    if before:
        words += " on the same WeaverOS without the games on its first page"
    words += " on the PC that made it" + (", %s of them only by itself" % ("one" if alone == 1 else alone) if alone else "") + ". %d more are about Linux, or for a person to do, and were not run there." % len(last["not_run"])
    return words + (" On this one only a part of them was run." if before else "")


def with_windows(clone, dist, name, log):
    """What is handed out, run with windows, and so with this PC's graphics driver, as no check is (windows/try_windows.py); a
    sentence for the notes. What fell there leaves no SHA256SUMS behind: it is not to be handed out."""
    sys.path.insert(0, os.path.join(clone, "release", "windows"))
    import try_windows
    what = os.path.join(dist, name + (".zip" if try_windows.installed() else "-setup.exe"))
    r = subprocess.run([sys.executable, "-B", os.path.join(clone, "release", "windows", "try_windows.py"), what], capture_output=True, text=True, encoding="utf-8", errors="replace")
    with open(log, "a", encoding="utf-8") as f:
        f.write(r.stdout + r.stderr)
    if r.returncode:
        raise No("what was made does not hold with a window open, and is not to be handed out:\n" + "\n".join(r.stdout.splitlines()[-14:] + r.stderr.splitlines()[-3:]))
    whose = [line.split(": ", 1)[1] for line in r.stdout.splitlines() if line.startswith("held") and "graphics driver in it: " in line]
    return "It was started ten times with an application's window open, on a PC with a graphics card of %s, and held; other makers' cards were not tried." % (whose[0] if whose else "a maker that is not known here")


def notes(v, found, linux, tried, to, of=REPO):
    """`of`: the source that they are about, as its commit has it. What lies in this clone may be another by now."""
    with open(os.path.join(of, "release", "notes.md"), encoding="utf-8") as f:
        text = f.read()
    with open(os.path.join(of, "kit", "options.json"), encoding="utf-8") as f:
        silent = next(o["value"] for o in json.load(f)["options"] if o["name"] == "sound") == "no"
    sound = "It makes no sound until you want it to: type `config open`, change `#sound = no` into `sound = yes`, save that, and type `restart`." if silent else (
        "You hear it as well. You would rather not? Press `Sound on` at the top of its window, and it says `Sound off`. For all that runs in WeaverOS, type `config open` into the strip, and Enter: a file opens. "
        "In it change `#sound = yes` into `sound = no`, save it, and type `restart` into the strip.")
    with open(os.path.join(of, "applications", "places.json"), encoding="utf-8") as f:
        listed = json.load(f)["all"]
    there, later = ([r for r in listed if bool(r.get("soon")) == soon] for soon in (False, True))
    each = lambda rows: "\n\n" + "".join("- **%s.** %s\n" % (r["title"], r["is"]) for r in rows)  # noqa: E731
    many = lambda rows, one, more: "One larger game " + one if len(rows) == 1 else "%s larger games %s" % ({2: "Two", 3: "Three"}.get(len(rows), "Several"), more)  # noqa: E731
    games = "## What there is to do in it\n\n**Grow a plant** is a small game that shows you how everything works."
    if there:
        games += " Beside it you see %s:%s" % (many(there, "that is fetched from its own page on GitHub when you choose it", "that are each fetched from their own page on GitHub when you choose them").replace("One", "one").replace("Two", "two").replace("Three", "three").replace("Several", "several"), each(there))
    if later:
        games += ("\n" if there else " ") + "%s, and a newer WeaverOS will show %s:%s" % (many(later, "comes soon", "come soon"), "it" if len(later) == 1 else "them", each(later))
    games += ("" if there or later else "\n") + "\nAnd whatever you or an agent of yours builds for it: a list, a timer, a score for your card evening."
    said = changelog(of)
    new = "\n## What is new\n\n" + said[0] + "\n" if not isinstance(said, str) and said[1] else ""
    for mark, value in (("version", v), ("new", new), ("sound", sound), ("games", games.rstrip()), ("linux", linux.strip() or "There is none for Linux in this one."), ("tried", tried),
                        ("commits", "\n".join("- %s: commit `%s`, of %s" % (NAMES[id], commit, day) for id, (_, commit, day, _) in found.items()))):
        text = text.replace("{%s}" % mark, value)
    with open(to, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


# ---- the whole of it ----

def make(a):
    v = version()
    found, wrong = look(a.tutorial)
    print("WeaverOS %s, of" % v)
    for id, (_, commit, day, _) in found.items():
        print("  %-13s %s  %s" % (NAMES[id], commit[:12], day))
    iscc = compiler_of_installers(a.inno) if os.name == "nt" else ""
    if os.name != "nt":
        wrong.append("the installers for Windows are made on Windows; what is made on Linux is in release/linux/")
    elif not iscc:
        wrong.append("Inno Setup 7 makes the installers, and is not here: https://jrsoftware.org/isdl.php has it, or `--inno <its folder>` says where it is")
    if a.tutorial and not os.path.isfile(os.path.join(a.wasi, "VERSION")):
        wrong.append("the tutorial is built for the box, which takes a wasi-sdk: `--wasi <its folder>` says where one is")
    if not a.tutorial:
        wrong.append("the tutorial comes along, and nobody said where it is: `--tutorial <a clone of first-steps>`")
    if a.linux and not (os.path.isdir(a.linux) and any(f.startswith("weaveros") for f in os.listdir(a.linux))):
        wrong.append("--linux names %s, and there is no file for Linux in it: the set would look whole and not be" % a.linux)
    elif a.linux and (other := of_another(a.linux, found)):
        wrong.append(other)
    if wrong and a.anyway:
        print("\nMade all the same, as --anyway says. THIS IS NOT TO BE HANDED OUT:\n  " + "\n  ".join(wrong) + "\n")
    elif wrong:
        raise No("this stands in the way, and nothing was made:\n  " + "\n  ".join(wrong))
    if a.look:
        print("Nothing was made, as --look says.")
        return 0
    tried = as_it_ran(found) if a.tests == "ran" else "Nothing was tried of this one."
    at = datetime.datetime.fromtimestamp(max(second for *_, second in found.values()), datetime.timezone.utc)
    began = time.monotonic()
    step = lambda what: print("[%4d s] %s" % (time.monotonic() - began, what), flush=True)  # noqa: E731

    # From nothing: each as its commit has it, and a build of that alone. The place is the same each time, as a compiler
    # writes into a program where its source was.
    work = emptied(os.path.join(REPO, "build", "release"))
    log, env = os.path.join(work, "release.log"), dict(os.environ)
    clone, build = os.path.join(work, "WeaverOS"), os.path.join(work, "WeaverOS", "build")
    for id, (where, commit, _, _) in found.items():
        take(where, commit, os.path.join(work, id))
    row = sources()["wasmtime"]
    local = {n: {"from": "path", "path": "../" + n} for n in ("loom", "zengine")}
    if row.get("from") == "path":
        local["wasmtime"] = {"from": "path", "path": os.path.normpath(os.path.join(REPO, row["path"])).replace("\\", "/")}
    with open(os.path.join(clone, "weaveros.local.json"), "w", encoding="utf-8") as f:
        json.dump(local, f)
    jobs = [] if os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL") else ["--parallel"]
    commits = ["-D%s_COMMIT=%s" % (id.upper(), found[id][1]) for id in ("WeaverOS", "zengine", "loom")]
    if a.tutorial:
        step("the tutorial, for the box")
        here = os.path.join(work, TUTORIAL)
        said("cmake", "-S", here, "-B", os.path.join(here, "build"), "-DWEAVEROS_DIR=" + clone.replace("\\", "/"), "-DLIVING_WASI_SDK=" + os.path.abspath(a.wasi).replace("\\", "/"), log=log, env=env)
        said("cmake", "--build", os.path.join(here, "build"), "--config", "Release", "--target", TUTORIAL + "-zip", *jobs, log=log, env=env)
        made = os.path.join(here, "build", "pieces", TUTORIAL + ".zip")
        with zipfile.ZipFile(made) as z:  # as the build made it, but for the time of each file
            inside = {n: z.read(n) for n in z.namelist() if not n.endswith("/")}
        zipped({n: (lambda n=n: inside[n]) for n in inside}, made, at)
        commits.append("-DWEAVEROS_FIRST_STEPS=" + os.path.join(here, "build", "pieces", TUTORIAL + ".zip").replace("\\", "/"))
    step("WeaverOS")
    said("cmake", "-S", clone, "-B", build, "-DWEAVEROS_REPEATABLE=ON", *commits, log=log, env=env)
    said("cmake", "--build", build, "--config", "Release", *jobs, log=log, env=env)
    said("cmake", "--build", build, "--config", "Release", "--target", "weaveros-ship", *jobs, log=log, env=env)
    ship = os.path.join(build, "ship", "weaveros")

    if a.tests == "few":
        step("trying it: the libraries' own checks")
        said("ctest", "--test-dir", build, "-C", "Release", "--output-on-failure", log=log, env=env)
        tried = "The libraries' own checks passed. The others were not run on this one."
        if a.ran:
            tried = as_it_ran(found, os.path.abspath(a.ran))
    elif a.tests == "all":
        step("trying it: all checks, which takes a while")
        said(sys.executable, "-B", os.path.join(clone, "weaveros.py"), "test", "--build", log=log, env=env)
        tried = "All checks passed on the PC that made it."

    step("the .zip and the source")
    dist = os.path.abspath(a.dist)
    ours = lambda f: f.startswith("weaveros") or f in ("SHA256SUMS", "CHANGELOG.md", "RELEASE-NOTES.md", "install.sh")  # noqa: E731
    os.makedirs(dist, exist_ok=True)
    for f in filter(ours, os.listdir(dist)):
        os.remove(os.path.join(dist, f))
    name = "weaveros-%s-windows-x64" % v
    packed(ship, "WeaverOS", os.path.join(dist, name + ".zip"), at)
    source = os.path.join(work, "source")
    for id, (where, commit, _, _) in found.items():  # once more, as the commits have them, with nothing built in there
        take(where, commit, os.path.join(source, id))
    packed(source, "weaveros-%s-source" % v, os.path.join(dist, "weaveros-%s-source.zip" % v), at)

    step("the installers")
    builder = os.path.join(work, "builder")
    for_who_builds(source, os.path.normpath(os.path.join(REPO, row["path"])) if row.get("from") == "path" else os.path.join(build, "_deps", "weaveros-wasmtime-src"), builder)
    tools = os.path.join(work, "tools")
    said(sys.executable, "-B", os.path.join(clone, "release", "brought.py"), "--to", tools, *(["--cache", os.path.abspath(a.fetched)] if a.fetched else []), log=log)
    of_one_time(ship, at), of_one_time(builder, at), of_one_time(tools, at)
    helper = os.path.join(work, "helper")
    shutil.copytree(os.path.join(clone, "kit", "needs"), helper, ignore=shutil.ignore_patterns("*.sh", "*.py", "__pycache__"))
    needs_rows(os.path.join(clone, "kit", "needs"), os.path.join(helper, "needs.rows"))
    of_one_time(helper, at)
    listed = os.path.join(work, "files.txt")
    for kind, more in (("", ""), ("builder-", builder)):
        with open(listed, "w", encoding="utf-8-sig", newline="\r\n") as f:
            f.write("".join(x.replace("/", "\\") + "\n" for x in files_of(ship) + (["source/" + y for y in files_of(more)] + ["tools/" + y for y in files_of(tools)] if more else [])))
        os.utime(listed, (at.timestamp(), at.timestamp()))
        large = size_of(ship) + (size_of(more) + size_of(tools) if more else 0)
        said(iscc, "-q", "-dVersion=" + v, "-dShip=" + ship, "-dFiles=" + listed, "-dHelper=" + helper, "-dStamp=" + at.date().isoformat(), "-dMegabytes=%d" % round(large / 1e6), "-O" + dist,
             *(["-dSource=" + more, "-dTools=" + tools] if more else []), os.path.join(clone, "release", "windows", "weaveros.iss"), log=log)
        if not os.path.isfile(os.path.join(dist, "%s-%ssetup.exe" % (name, kind))):
            raise No("Inno Setup said that all is well, and made no %s-%ssetup.exe" % (name, kind))

    if a.tests != "none":
        step("trying it: put in, and started ten times with an application's window, where no screen shows it")
        tried += " " + with_windows(clone, dist, name, log)

    linux = ""
    for f in sorted(os.listdir(a.linux)) if a.linux else ():
        if f == "NOTES.md":
            with open(os.path.join(a.linux, f), encoding="utf-8") as g:
                linux = g.read()
        elif ours(f):
            if f != "install.sh" and v not in f:
                raise No("%s in %s is not of version %s" % (f, a.linux, v))
            shutil.copyfile(os.path.join(a.linux, f), os.path.join(dist, f))
    notes(v, found, linux, tried, os.path.join(dist, "RELEASE-NOTES.md"), clone)
    shutil.copyfile(os.path.join(clone, "CHANGELOG.md"), os.path.join(dist, "CHANGELOG.md"))
    made = sorted(f for f in os.listdir(dist) if ours(f) and f != "SHA256SUMS")
    with open(os.path.join(dist, "SHA256SUMS"), "w", encoding="utf-8", newline="\n") as f:
        f.writelines("%s  %s\n" % (sha(os.path.join(dist, x)), x) for x in made)
    step("done. In %s:" % dist)
    for x in made + ["SHA256SUMS"]:
        print("  %8.1f MB  %s" % (os.path.getsize(os.path.join(dist, x)) / 1e6, x))
    print("Nothing was published.")
    return 0


def main(words):
    p = argparse.ArgumentParser(prog="weaveros.py release", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--look", action="store_true", help="say what it would be made of, and make nothing")
    p.add_argument("--tutorial", default="", help="a clone of first-steps, which comes along")
    p.add_argument("--wasi", default="", help="a wasi-sdk 34, with which that is built")
    p.add_argument("--linux", default="", help="the folder with what was made on Linux")
    p.add_argument("--fetched", default="", help="a folder that keeps the archives of the tools for the builder's installer, 680 MB, so that they are fetched once")
    p.add_argument("--inno", default="", help="the folder of Inno Setup 7, when it is not where it puts itself")
    p.add_argument("--dist", default=os.path.join(REPO, "dist"), help="where all of it goes (default: %(default)s)")
    p.add_argument("--tests", choices=("all", "ran", "few", "none"), default="all", help="`ran`: those that were run in this clone, when that was all of them and of these commits. `few`: the libraries' own alone. What was not tried is said in the notes")
    p.add_argument("--ran", default="", help="with `--tests few`: the clone in which all checks ran, on the commit before this one")
    p.add_argument("--anyway", action="store_true", help="also of what is not committed, to try this itself")
    a = p.parse_args(words)
    try:
        return make(a)
    except No as e:
        print("release: " + str(e), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
