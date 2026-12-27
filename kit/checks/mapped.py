"""mapped: `map` against real builds, with questions that somebody asked and whose answers are known. Five are of one day in this repository, where each
took an hour or a wrong turn: what takes Tab, who moves a window, why so much is compiled, where a person is asked, and why a key had to be pressed twice.
The garden of the practice rooms is somebody else's project here: `make` builds it, and what a change costs there Ninja itself is asked.

For kit/map, and for the lines by which one gets there: weaveros.py, the guest's tool and the agents' own.
"""
CHECK = {"seconds": 40, "parts": {"tab": {"needs": ["git", "history"]}, "moves": {}, "compiled": {"needs": ["git", "history"]}, "asks": {}, "twice": {"needs": ["git", "history"]}, "touches": {}, "doors": {},
                                  "garden": {"seconds": 200, "heavy": True}}}

import json
import os
import re
import shutil
import subprocess
import sys
import time

import own
from trial import where

sys.path.insert(0, os.path.join(own.REPO, "kit"))
import system  # noqa: E402

SEALED = """
namespace sealed {
/// Counts, and says that it touches nothing.
int honest(int a) { return a * 7 % 5; }
/// Says so too, and goes by the clock.
int liar(int a) { return a + int(std::chrono::steady_clock::now().time_since_epoch().count() % 5); }
/// And this one hides it in a function without a name, which the library calls.
int sly(int a) {
  int all[]{3, a, 2};
  std::ranges::sort(all, {}, [](int x) { return x + int(std::chrono::steady_clock::now().time_since_epoch().count() % 5); });
  return all[0];
}
int nobody_calls(int a) { return honest(a) + liar(a) + sly(a); }
} // namespace sealed
"""


def ask(*words, at=own.REPO, tool=("weaveros.py", "map")):
    r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, *tool[0].split("/")), *tool[1:], *words], cwd=at, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=170, **system.NO_WINDOW)
    return r.returncode, r.stdout + r.stderr


def data(*words, **more):
    code, said = ask(*words, "--json", **more)
    try:
        return json.loads(said)
    except ValueError:
        return {"answer": said, "rows": [], "places": [], "hears": [], "sends": [], "of": {"build": {"older": []}}, "from before": []}


def silent_places(commit):
    a = data("silent", "takes_focus", "--at", commit)
    return {"%s:%d" % (p["file"], p["row"]) for p in a["places"] if not p["itself"] and p["file"].startswith("terminal/")}, a


def tab(c):
    """A program in a tab got no Tab. One mend took one place, the next, nine minutes later, five more."""
    all_, a = silent_places("41e9bab^")
    six = {"terminal/terminal.cpp:193", *("terminal/place_view.cpp:%d" % row for row in (225, 650, 782, 788, 792))}
    c.that("what takes Tab: before the mends, the six places that they mended, and no other", all_ == six, sorted(all_))
    c.that("it says the rule that holds for those who are silent, and where that stands", "`bool(_on_click)`" in a["answer"] and "ui/component.hpp:" in a["answer"], a["answer"])
    left, _ = silent_places("41e9bab")
    c.that("after the first mend five of them are left", left == six - {"terminal/terminal.cpp:193"}, sorted(left))
    left, a = silent_places("42be03a")
    c.that("after the second there is one, whose kind does not stand in the text", len(left) == 1 and [p["name"] for p in a["places"] if not p["itself"] and p["file"].startswith("terminal/")] == ["Component"], sorted(left))


def moves(c):
    a = data("who", "SDL_SetWindowPosition", "--deep", "4", "--all")
    direct = {r["name"] for r in a["rows"] if r["depth"] == 1 and "by" not in r}
    c.that("who moves a window of the session's: as it opens, when a game asks for it, and as the workbench opens", {"living::Session::place", "zen::Screen::do_ways", "zen::Screen::share"} <= direct, direct)
    of_session = {n for n in direct if n.startswith(("living::", "zen::"))}
    c.that("and nothing else of the session's or of Zengine's", len(of_session) == 3, of_session)
    over = [r for r in a["rows"] if "the message" in r.get("border", "")]
    c.that("the way goes over a message to whoever sends that, and says so", any(r["name"] == "zen::StageCore::begin" and "WindowWish" in r["border"] for r in over), over)
    m = data("message", "WindowWays")
    c.that("who hears that message is found, and who sends it", {"zen::Screen", "living::Windows"} <= {h["name"] for h in m["hears"]} and "zen::StageCore::draw" in {s["name"] for s in m["sends"]}, m["answer"])
    m = data("message", "living.LoadWeave")
    c.that("a message that others send by its name in words is found in the terminal, and in Python", {"terminal/commands.cpp", "kit/guest/guest.py"} <= {n["file"] for n in m.get("by name", ())} and "I do not see" in m["answer"], m["answer"])


def compiled(c):
    """`224 files compiled`, somebody had counted. Each stood in the log twice."""
    a = data("cost", "effbecd..23905f3")
    n = int((re.match(r"(\d+) of", a["answer"]) or [0, 0])[1])
    c.that("why so much is compiled for one step: about 112 sources, half of them for a header alone", 100 <= n <= 125 and "because of a header" in a["answer"], a["answer"])
    heads = [h["file"] for h in a.get("headers", ())]
    c.that("those that most hang on are named, and they are not the ones that were blamed", heads[:2] == ["terminal/program.hpp", "terminal/link.hpp"] and "terminal/terminal.hpp" not in heads[:4], heads)
    who = {r["name"].rsplit(".", 1)[0].removeprefix("lib"): r for r in a["rows"]}
    code, said = ask("cost", "terminal/window_windows.cpp", "terminal/window_linux.cpp")
    c.that("a source that is in no build here is said to come on top", code == 0 and "1 of " in said and "In no build here" in said and ("window_linux.cpp" if system.WINDOWS else "window_windows.cpp") in said.partition("In no build here")[2].splitlines()[0], said)
    c.that("it says what is begun anew, and whom that asks", "restart" in who.get("weaveros", {}).get("words", "") and "its person" in who.get("living-core", {}).get("yes", ""), a["rows"])


def asks(c):
    a = data("who", "living::Asker::ask", "--all")
    c.that("where a person is asked: three roads lead to the question", {r["name"] for r in a["rows"] if r["depth"] == 1} == {"living::Session::" + n for n in ("ask_person", "ask_seed", "ask_lift")}, a["answer"])
    names = {r["name"].split("(")[0] for r in a["rows"]}
    c.that("and the one for what is to run is taken by whoever loads, loads anew, or hands over", {"living::Session::" + n for n in ("load", "reload", "load_weave", "reload_weave", "may_hand_over")} <= names or
           not system.WINDOWS and {"living::Session::hold", "living::Session::may_hand_over"} <= names, names)
    c.that("whose act it is, it does not claim to know", "Not seen: " in ask("who", "living::Asker::ask")[1])


def twice(c):
    code, said = ask("who", "toggle", "--at", "effbecd^")
    c.that("why the key was pressed twice: the row that decided is shown", "void toggle() { in_front() || root_in_front() ?" in said and "if (self && m == WM_HOTKEY) return self->toggle(), 0;" in said, said)
    c.that("of a commit it says that no build was asked", code == 0 and "weaveros effbecd^" in said and "There is no build here" in said, said)


def touches(c):
    code, said = ask("touches", "terminal::bytes_of", "--says", "nothing")
    c.that("a function that makes signs of keys touches nothing that is found", code == 0 and said.startswith("I found nothing outside"), said)
    c.that("and that is no proof, in the same row", "which is not to say that it touches nothing: " in said.splitlines()[0] and "no proof" in said, said)
    code, said = ask("touches", "Session::place", "--says", "nothing")
    c.that("one that places a window is caught when it says `nothing`", code == 1 and "windows and the screen" in said and "the mouse and the keyboard" in said and "touches as well" in said, said)
    code, said = ask("touches", "Session::place", "--says", "windows, mouse")
    c.that("and holds when it says what it does", code == 0 and "nothing against it" in said, said)
    code, said = ask("touches", "terminal/keys.cpp")
    c.that("a whole file can be asked about", code == 0 and "`terminal/keys.cpp`" in said, said)


def doors(c):
    code, said = ask("who", "Session::place", tool=("kit/guest/guest.py", "map"))
    c.that("the guest's tool asks it, with no session there", code == 0 and "living::Session::comes_up" in said, said)
    lines = [{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}] + [{"jsonrpc": "2.0", "id": i, "method": "tools/call", "params": {"name": "send", "arguments": {"line": line}}}
                                                                                 for i, line in ((2, "map who Session::place"), (3, "map who no_such_thing_at_all"))]
    home = own.folder("nobody")
    r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "kit", "mcp", "loom_mcp.py"), "--as", "ada", "--shared", home, "--shared-only", "--checkout", own.REPO], input="".join(json.dumps(m) + "\n" for m in lines),
                       capture_output=True, text=True, encoding="utf-8", timeout=120, **system.NO_WINDOW)
    said = {a.get("id"): a for a in map(json.loads, r.stdout.splitlines())}
    words = lambda i: said.get(i, {}).get("result", {}).get("content", [{}])[0].get("text", "")  # noqa: E731
    c.that("so do the agents' tools", "living::Session::comes_up" in words(2), words(2) or r.stderr)
    c.that("and what is not found is said there in words, and as something that went wrong", "no_such_thing_at_all" in words(3) and "Traceback" not in words(3) and said.get(3, {}).get("result", {}).get("isError"), said.get(3))


def garden(c):
    top = own.folder("garden")
    at = os.path.join(top, "garden")
    shutil.copytree(os.path.join(own.REPO, "help", "rooms", "garden"), at, ignore=shutil.ignore_patterns("build*", "*.zip", "*.wasm", "*.py"))
    first = os.path.join(at, "garden-1.cpp")
    with open(first, "a", encoding="utf-8") as f:
        f.write("#include <algorithm>\n#include <chrono>\n" + SEALED)
    env = {**os.environ, "WEAVEROS_HOME": os.path.join(top, "home"), "PYTHONUTF8": "1"}
    with open(os.path.join(own.REPO, "build", "CMakeCache.txt"), encoding="utf-8", errors="replace") as f:
        box = re.search(r"^LIVING_WASI_SDK:\w+=(.+)$", f.read(), re.M)
    if box:  # then it is built for the box, and by Ninja
        env["LIVING_WASI_SDK"] = box[1]
    r = subprocess.run([sys.executable, "-B", os.path.join(own.REPO, "weaveros.py"), "make", at], env=env, capture_output=True, text=True, encoding="utf-8", errors="replace", **system.NO_WINDOW)
    c.that("`make` builds somebody else's project", r.returncode == 0, (r.stdout + r.stderr)[-900:])
    if r.returncode:
        return
    code, said = ask("who", "water", at=at)
    c.that("in its folder it is asked, and not WeaverOS: who waters is the button in the window", code == 0 and said.startswith("1 function comes to `water`") and "< Garden::Garden  garden.hpp:" in said and "From the text of garden " in said, said)
    c.that("what the library was handed does not make it a caller", "zen::Layout::add" not in said and "zen::Button" not in said, said)
    c.that("the build is of the text, and it says of when that is", "THE BUILD IS OLDER" not in said and time.strftime("last at %Y-") in said, said)
    code, said = ask("who", "Garden::news", at=at)
    c.that("nor does it make one of the library, that the compiler has put a nameless function into it", said.startswith("1 function comes to `Garden::news`: Garden::Garden."), said)
    code, said = ask("who", "nobody_calls", at=at)
    c.that("nobody found is no nobody", "I found nobody" in said.splitlines()[0] and "I do not see" in said.splitlines()[0], said)
    code, said = ask("touches", "sealed::honest", "--says", "nothing", at=at)
    c.that("a sealed part that says `nothing` and does so holds", code == 0 and "nothing against it" in said, said)
    code, said = ask("touches", "sealed::liar", "--says", "nothing", at=at)
    c.that("one that says so and looks at the clock is caught", code == 1 and "touches: the clock" in said, said)
    code, said = ask("touches", "sealed::sly", "--says", "nothing", at=at)
    c.that("so is one that has a nameless function look at the clock", code == 1 and "touches: the clock" in said, said)

    # What a change costs is known to whoever builds. It is asked what it would do, and does nothing.
    head = os.path.join(at, "garden.hpp")
    before = data("cost", "garden.hpp", at=at)
    build = before["of"]["build"]["folder"]
    now = time.time() + 2
    os.utime(head, (now, now))
    ninja = where.needs().program("ninja") if os.path.exists(os.path.join(build, "build.ninja")) else ""
    if ninja:
        r = subprocess.run([ninja, "-C", build, "-n", "living-pieces"], capture_output=True, text=True, encoding="utf-8", errors="replace", **system.NO_WINDOW)
        would = set(re.findall(r"garden-[12](?=\.cpp|-\w+\.o|$)", r.stdout, re.M)) or r.stdout
        c.that("what a change to a header costs is what Ninja would do", re.match(r"2 of \d+ sources", before["answer"]) is not None and would == {"garden-1", "garden-2"}, (before["answer"], would))
    else:
        c.that("a change to a header costs both that read it", re.match(r"2 of \d+ sources", before["answer"]) is not None, before["answer"])
    c.that("a file that nothing reads costs nothing that it knows of, and it says what it cannot see", "nothing is compiled anew" in (said := ask("cost", "CMakeLists.txt", at=at)[1]) and "I do not see" in said, said)
    code, said = ask("who", "water", at=at)
    c.that("once the text is newer than the build, each answer says so, and of what in it", "THE BUILD IS OLDER THAN THE TEXT for 2 of its" in said and "garden-1.cpp" in said.rpartition("THE BUILD IS OLDER")[2], said)


def main():
    c = own.Check()
    for name, part in (("tab", tab), ("moves", moves), ("compiled", compiled), ("asks", asks), ("twice", twice), ("touches", touches), ("doors", doors), ("garden", garden)):
        if sys.argv[1:] in ([], [name]):
            part(c)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
