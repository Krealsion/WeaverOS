"""project: a piece's own project, made as docs/start.md says, word for word, and as `weaveros.py new` makes one: it
configures and builds, what `ctest` runs in it is the piece's own, and a library that the piece stands on goes into it and
into its box.

It needs no session. For the CMakeLists.txt files, cmake/, kit/setup/new and the page. Three parts build Zengine, so these take
the longest of all; `zip` makes a .zip of what is no piece, and looks what comes along in it.
"""
CHECK = {"seconds": 240, "heavy": True, "parts": {"page": {}, "library": {}, "new": {}, "zip": {"seconds": 5, "heavy": False}}}

import json
import os
import re
import subprocess
import sys
import zipfile

import trial
from trial import own

TEST = """#include "counter.cpp"
#include <zengine/rehearsal.hpp>

ZEN_TEST("a click counts") {
  zen::Rehearsal<Counter> game;
  game.click("Count one more");
  ZEN_CHECK(game.sees("Count: 1"));
}
"""


def run(*args, at):
    r = subprocess.run(args, cwd=at, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


def build(*targets, at):
    return run("cmake", "--build", "build", "--config", "Release", "--parallel", os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL") or "4", "--target", *targets, at=at)


def the_page(c):
    """What docs/start.md has: its files by their names, how a test is added, and how a library is."""
    with open(os.path.join(trial.REPO, "docs", "start.md"), encoding="utf-8") as f:
        page = f.read()
    files = {n: re.search(r"`%s`.*?:\n\n```\w+\n(.*?)```" % re.escape(n), page, re.S) for n in ("counter.cpp", "CMakeLists.txt")}
    more = re.search(r"```cmake\n(enable_testing\(\)\n.*?)```", page, re.S)
    parts = re.search(r"`(living_add_piece\(counter counter\.cpp PARTS tally\))`", page)
    c.that("the page has both files, and says how a test is added, and a library that it stands on", all(files.values()) and more and parts, (files, more, parts))
    here = files["CMakeLists.txt"].group(1).replace("${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS", trial.REPO.replace("\\", "/"))
    return files["counter.cpp"].group(1), here, more.group(1), parts.group(1)


def as_the_page_has_it(c, folder):
    source, cmake, more, _ = the_page(c)
    made = (cmake + "\n" + more).replace("\n\n", "\n\nenable_testing()\n", 1)  # as many have it, before anything else
    for name, words in (("counter.cpp", source), ("CMakeLists.txt", made), ("test.cpp", TEST)):
        with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
            f.write(words)
    code, said = run("cmake", "-S", ".", "-B", "build", at=folder)
    c.that("it configures", code == 0, said[-1500:])
    code, said = run("ctest", "--test-dir", "build", "-C", "Release", "-N", at=folder)
    tests = re.findall(r"Test +#\d+: (\S+)", said)
    c.that("its tests are its own, and none of WeaverOS's or Zengine's", tests == ["test-counter"], said)
    code, said = build("counter", "test-counter", at=folder)
    c.that("it builds", code == 0, said[-1500:])
    code, said = run("ctest", "--test-dir", "build", "-C", "Release", "--output-on-failure", at=folder)
    c.that("and its tests pass", code == 0 and "100% tests passed" in said, said)


def on_a_library(c, folder):
    """Native, and boxed where this checkout has a wasi-sdk."""
    source, plain, _, parts = the_page(c)
    with open(os.path.join(trial.REPO, "build", "CMakeCache.txt"), encoding="utf-8") as f:
        sdk = re.search(r"^LIVING_WASI_SDK:\w+=(.+)$", f.read(), re.M)
    os.makedirs(os.path.join(folder, "tally"))
    source = source.replace("using namespace zen;", "#include <tally.hpp>\nusing namespace zen;", 1).replace("++count;", "count = tally(count);", 1)
    library = 'add_library(tally STATIC tally/tally.cpp)\ntarget_include_directories(tally PUBLIC tally)\n%s' + parts

    def write(more=""):
        for name, words in (("counter.cpp", source), ("CMakeLists.txt", plain.replace("living_add_piece(counter counter.cpp)", library % more)),
                            ("tally/tally.hpp", "#pragma once\nint tally(int before);\n"), ("tally/tally.cpp", '#include "tally.hpp"\nint tally(int before) { return before + 1; }\n')):
            with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                f.write(words)
    box = ["-DLIVING_WASI_SDK=" + sdk.group(1)] if sdk else []
    if box:
        write("target_compile_definitions(tally PRIVATE MANY=1)\n")
        code, said = run("cmake", "-S", ".", "-B", "build", *box, at=folder)
        c.that("what a library is compiled with does not reach the box, and that is said", code != 0 and "does not reach the box" in " ".join(said.split()), said[-800:])
    write()
    code, said = run("cmake", "-S", ".", "-B", "build", *box, at=folder)
    c.that("it configures", code == 0, said[-1500:])
    code, said = build("counter", *(["counter-box"] if box else []), at=folder)
    c.that("and builds" + (", boxed too" if box else ""), code == 0 and (not box or os.path.exists(os.path.join(folder, "build", "pieces", "counter.wasm"))), said[-1500:])
    if not box:
        print("(this checkout was configured with no wasi-sdk, so the box was not built)")


def made_by_new(c, folder):
    code, said = run(sys.executable, "-B", os.path.join(trial.REPO, "weaveros.py"), "new", "mine", "--in", folder, at=folder)
    mine = os.path.join(folder, "mine")
    c.that("`new` makes one", code == 0 and os.path.exists(os.path.join(mine, "mine.cpp")), said)
    code, said = run("cmake", "-S", ".", "-B", "build", at=mine)
    tested, listed = run("ctest", "--test-dir", "build", "-C", "Release", at=mine)
    c.that("which configures, and has no tests that are not its own", code == 0 and "No tests were found" in listed, said[-800:] + listed)
    code, said = build("mine", at=mine)
    c.that("and builds", code == 0, said[-1500:])
    code, said = build("mine-zip", at=mine)
    try:
        with zipfile.ZipFile(os.path.join(mine, "build", "pieces", "mine.zip")) as z:
            says = json.loads(z.read("mine/piece.json"))
            licences = [n for n in z.namelist() if n.startswith("mine/licences/") and not n.endswith("/")]
    except (OSError, KeyError, ValueError) as e:
        says, licences = {"none": str(e)}, []
    c.that("and its .zip says which version it is, and what", says.get("name") == "mine" and says.get("version") == "0.1.0" and says.get("about") == "A list of names, each with a number that counts.", (says, said[-800:]))
    c.that("and has the licence of all that is in it: Zengine's and Loom's, and that of the font", {"mine/licences/LICENSE", "mine/licences/third_party/Basic/OFL.txt"} <= set(licences), licences)


def what_comes_along(c, folder):
    """Everybody who hands out an application hands out what others made in it, and has their licences to give, without a word of theirs."""
    zengine = json.load(open(os.path.join(trial.REPO, "build", "where-Release.json"), encoding="utf-8"))["zengine"]
    for name in ("mine.dll", "mine.wasm"):
        with open(os.path.join(folder, name), "wb") as f:
            f.write(b"no piece")

    def made(**what):
        given = {"NAME": "mine", "ABOUT": "It counts.", "ITS_VERSION": "1.0", "SOURCE": "https://github.com/ada/mine", "VERSION": "0.1.0", "LICENCES": zengine, "TO": folder + "/pieces", **what}
        code, said = run("cmake", *("-D%s=%s" % w for w in given.items()), "-P", os.path.join(trial.REPO, "cmake", "piece_zip.cmake"), at=folder)
        if code:
            return {"said": said}
        with zipfile.ZipFile(os.path.join(folder, "pieces", "mine.zip")) as z:
            return {n[len("mine/"):]: z.read(n).decode("utf-8", "replace") for n in z.namelist() if not n.endswith("/")}
    os.makedirs(os.path.join(folder, "pieces"))
    boxed, native = made(MODULE=os.path.join(folder, "mine.wasm")), made(LIBRARY=os.path.join(folder, "mine.dll"))
    theirs = boxed.get("licences/box_licences.txt", "")
    c.that("a boxed one has the licences of the C and C++ libraries that the box's compiler links into it",
           all(w in theirs for w in ("Rich Felker", "wasi-libc: LICENSE-MIT", "Nuxi", "The Regents of the University of California", "compiler-rt/LICENSE.TXT", "libcxx/LICENSE.TXT", "LLVM Exceptions")), (sorted(boxed), boxed.get("said", "")[-600:]))
    c.that("a native one has not, as it has none of them in it", "licences/LICENSE" in native and "licences/box_licences.txt" not in native, sorted(native))
    for what, piece in (("boxed", boxed), ("native", native)):
        c.that("a %s one has Zengine's and Loom's licence, and that of the font, and its page says where they are" % what,
               {"licences/LICENSE", "licences/THIRD_PARTY_NOTICES.md", "licences/third_party/Basic/OFL.txt"} <= set(piece) and "the folder licences has who" in piece.get("README.txt", ""), (sorted(piece), piece.get("README.txt")))


def main():
    c = trial.Check()
    own.part({"page": as_the_page_has_it, "library": on_a_library, "new": made_by_new, "zip": what_comes_along})[1](c, own.folder("project"))
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
