"""project: a piece's own project, made as docs/start.md says, word for word, and as `weaveros.py new` makes one: it
configures, what `ctest` runs in it is the piece's own, and a library that the piece stands on goes into it and into its
box.

    python kit/checks/project.py [--build]

With `--build` they are built too, which takes some minutes, and the test is run; the box as well, when this checkout was
configured with a wasi-sdk. It needs no session. For the CMakeLists.txt files, cmake/, kit/setup/new and the page.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trial  # noqa: E402

TEST = """#include "counter.cpp"
#include <zengine/rehearsal.hpp>

ZEN_TEST("a click counts") {
  zen::Rehearsal<Counter> game;
  game.click("Count one more");
  ZEN_CHECK(game.sees("Count: 1"));
}
"""


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--build", action="store_true")
    a = p.parse_args()
    c = trial.Check()
    with open(os.path.join(trial.REPO, "docs", "start.md"), encoding="utf-8") as f:
        page = f.read()
    files = {n: re.search(r"`%s`.*?:\n\n```\w+\n(.*?)```" % re.escape(n), page, re.S) for n in ("counter.cpp", "CMakeLists.txt")}
    c.that("the page has both files", all(files.values()), files)
    more = re.search(r"```cmake\n(enable_testing\(\)\n.*?)```", page, re.S)
    c.that("and says how a test is added", more, page[:0])
    parts = re.search(r"`(living_add_piece\(counter counter\.cpp PARTS tally\))`", page)
    c.that("and a library that it stands on", parts, page[:0])
    if not (all(files.values()) and more and parts):
        return c.done()
    folder = tempfile.mkdtemp(prefix="weaveros-project-check-")
    print("project: " + folder)
    made = files["CMakeLists.txt"].group(1).replace("${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS", trial.REPO.replace("\\", "/")) + "\n" + more.group(1)
    made = made.replace("\n\n", "\n\nenable_testing()\n", 1)  # as many have it, before anything else
    for name, words in (("counter.cpp", files["counter.cpp"].group(1)), ("CMakeLists.txt", made), ("test.cpp", TEST)):
        with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
            f.write(words)

    def run(*args, at=folder):
        r = subprocess.run(args, cwd=at, capture_output=True, text=True, encoding="utf-8", errors="replace")
        return r.returncode, r.stdout + r.stderr
    code, said = run("cmake", "-S", ".", "-B", "build")
    c.that("it configures", code == 0, said[-1500:])
    code, said = run("ctest", "--test-dir", "build", "-C", "Release", "-N")
    tests = re.findall(r"Test +#\d+: (\S+)", said)
    c.that("its tests are its own, and none of WeaverOS's or Zengine's", tests == ["test-counter"], said)
    if a.build:
        code, said = run("cmake", "--build", "build", "--config", "Release", "--parallel", "4", "--target", "counter", "test-counter")
        c.that("it builds", code == 0, said[-1500:])
        code, said = run("ctest", "--test-dir", "build", "-C", "Release", "--output-on-failure")
        c.that("and its tests pass", code == 0 and "100% tests passed" in said, said)

    # ---- on a library, native and boxed ----
    with open(os.path.join(trial.REPO, "build", "CMakeCache.txt"), encoding="utf-8") as f:
        sdk = re.search(r"^LIVING_WASI_SDK:\w+=(.+)$", f.read(), re.M)
    on = os.path.join(folder, "on a library")
    os.makedirs(os.path.join(on, "tally"))
    source = files["counter.cpp"].group(1).replace("using namespace zen;", "#include <tally.hpp>\nusing namespace zen;", 1).replace("++count;", "count = tally(count);", 1)
    library = 'add_library(tally STATIC tally/tally.cpp)\ntarget_include_directories(tally PUBLIC tally)\n%s' + parts.group(1)
    plain = files["CMakeLists.txt"].group(1).replace("${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS", trial.REPO.replace("\\", "/"))

    def write(more=""):
        for name, words in (("counter.cpp", source), ("CMakeLists.txt", plain.replace("living_add_piece(counter counter.cpp)", library % more)),
                            ("tally/tally.hpp", "#pragma once\nint tally(int before);\n"), ("tally/tally.cpp", '#include "tally.hpp"\nint tally(int before) { return before + 1; }\n')):
            with open(os.path.join(on, name), "w", encoding="utf-8") as f:
                f.write(words)
    box = ["-DLIVING_WASI_SDK=" + sdk.group(1)] if sdk else []
    write("target_compile_definitions(tally PRIVATE MANY=1)\n")
    if box:
        code, said = run("cmake", "-S", ".", "-B", "build", *box, at=on)
        c.that("what a library is compiled with does not reach the box, and that is said", code != 0 and "does not reach the box" in " ".join(said.split()), said[-800:])
    write()
    code, said = run("cmake", "-S", ".", "-B", "build", *box, at=on)
    c.that("a piece on a library configures", code == 0, said[-1500:])
    if a.build:
        code, said = run("cmake", "--build", "build", "--config", "Release", "--parallel", "4", "--target", "counter", *(["counter-box"] if box else []), at=on)
        c.that("and builds" + (", boxed too" if box else ""), code == 0 and (not box or os.path.exists(os.path.join(on, "build", "pieces", "counter.wasm"))), said[-1500:])
        if not box:
            print("this checkout was configured with no wasi-sdk, so the box was not built")

    # ---- the one that `new` makes ----
    code, said = run(sys.executable, "-B", os.path.join(trial.REPO, "weaveros.py"), "new", "mine", "--in", folder)
    mine = os.path.join(folder, "mine")
    c.that("`new` makes one", code == 0 and os.path.exists(os.path.join(mine, "mine.cpp")), said)
    code, said = run("cmake", "-S", ".", "-B", "build", at=mine)
    tested, listed = run("ctest", "--test-dir", "build", "-C", "Release", at=mine)
    c.that("which configures, and has no tests that are not its own", code == 0 and "No tests were found" in listed, said[-800:] + listed)
    if a.build:
        code, said = run("cmake", "--build", "build", "--config", "Release", "--parallel", "4", "--target", "mine", at=mine)
        c.that("and builds", code == 0, said[-1500:])
        code, said = run("cmake", "--build", "build", "--config", "Release", "--parallel", "4", "--target", "mine-zip", at=mine)
        try:
            with zipfile.ZipFile(os.path.join(mine, "build", "pieces", "mine.zip")) as z:
                says = json.loads(z.read("mine/piece.json"))
        except (OSError, KeyError, ValueError) as e:
            says = {"none": str(e)}
        c.that("and its .zip says which version it is, and what", says.get("name") == "mine" and says.get("version") == "0.1.0" and says.get("about") == "A button that counts.", (says, said[-800:]))
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
