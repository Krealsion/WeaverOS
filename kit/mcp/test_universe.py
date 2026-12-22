"""test_universe: a parallel universe made, diverged, stopped and dropped, end to end.

    python kit/mcp/test_universe.py --shared <a session home of your own, running, with check-piece loaded as counter>

It copies from the home it is given (not the shared session: it asks that home to `keep`), runs
this checkout's own build, and leaves nothing behind: the universe `t-<pid>` is dropped at the end.
"""

import argparse
import ctypes
import ctypes.wintypes as wt
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CHECKOUT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)

import universe  # noqa: E402


def in_job(pid):
    k = ctypes.WinDLL("kernel32")
    k.OpenProcess.restype = wt.HANDLE
    h = k.OpenProcess(0x1000, False, pid)
    inside = wt.BOOL()
    ok = h and k.IsProcessInJob(h, None, ctypes.byref(inside))
    if h:
        k.CloseHandle(h)
    return bool(inside.value) if ok else None


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--shared", required=True)
    args = a.parse_args()
    shared = os.path.abspath(args.shared)
    held = failed = 0

    def check(what, ok, said=""):
        nonlocal held, failed
        print(("ok      " if ok else "FAILED  ") + what + ("" if ok else "\n        " + str(said)))
        held, failed = held + bool(ok), failed + (not ok)

    def read(home_args, piece):
        p = subprocess.run([sys.executable, os.path.join(CHECKOUT, "kit", "guest", "guest.py")] +
                           home_args + ["read", piece], capture_output=True, text=True)
        return [l for l in p.stdout.splitlines() if l.strip()]

    # The merge rule's shape comparison: what goes on the wire, nothing else.
    import tempfile

    def tree(body):
        d = tempfile.mkdtemp(prefix="shapes-")
        os.makedirs(os.path.join(d, "session"))
        with open(os.path.join(d, "session", "x.hpp"), "w") as f:
            f.write(body)
        return d
    base = ('struct A {\n  std::string a; ///< a remark\n  int b = 0;\n'
            '  ZENGINE_SHAPE(A, "t.A", 1, ZEN_FIELDS(a, b));\n};\n')
    before = tree(base)
    for what, after, want in [
            ("a remark and a default changed", base.replace("a remark", "x").replace("= 0", "= 7"),
             []),
            ("a field added", base.replace("int b = 0;", "int b = 0;\n  int c;")
             .replace("(a, b)", "(a, b, c)"), ["t.A v1"]),
            ("a field retyped", base.replace("int b", "double b"), ["t.A v1"]),
            ("a field retyped with its version raised", base.replace("int b", "double b")
             .replace('"t.A", 1', '"t.A", 2'), []),
            ("a new shape", base + base.replace("A", "B"), [])]:
        got = universe.shape_changes(before, tree(after))
        check("shapes: %s is %s" % (what, "a change" if want else "no change"), got == want, got)

    u = universe.Universes("ada", CHECKOUT, shared)
    name = "t-%d" % os.getpid()
    home = u.home(name)
    try:
        said = u.make(name, "own", None, "counter")
        check("a universe is made and up, with the pieces asked for",
              "is up at" in said and "counter" in said, said)
        about = u.about(name)
        check("on a port of its own, apart from the session it was copied from",
              about["port"] >= universe.FIRST_PORT, about)
        with open(os.path.join(home, "guests.json"), encoding="utf-8") as f:
            guests = json.load(f)
        check("its door names its maker alone, with a fresh credential",
              [g["name"] for g in guests["guests"]] == ["ada"], guests)
        for n in ("lock.json", "lock.log"):
            if os.path.exists(os.path.join(home, n)):
                check("%s is not copied" % n, False)
        theirs = read(["--home", shared, "--as", "ada"], "counter")
        mine, _ = u.ask(name, ["read", "counter"])
        check("what the piece keeps came with it", mine.splitlines()[:2] == theirs[:2],
              (mine.splitlines()[:2], theirs[:2]))
        u.ask(name, ["do", "counter", "click:Count one more"])
        mine2, _ = u.ask(name, ["read", "counter"])
        theirs2 = read(["--home", shared, "--as", "ada"], "counter")
        check("a change in the universe stays there",
              mine2.splitlines()[:1] != mine.splitlines()[:1] and theirs2[:1] == theirs[:1],
              (mine2.splitlines()[:1], theirs2[:1]))
        with open(os.path.join(home, "door.json"), encoding="utf-8") as f:
            pid = int(json.load(f)["pid"])
        with open(os.path.join(home, "keeper.json"), encoding="utf-8") as f:
            keeper = int(json.load(f)["pid"])
        check("kept by a keeper, both in no job (it outlives the app)",
              in_job(pid) is False and in_job(keeper) is False, (in_job(pid), in_job(keeper)))
        check("listed", name in u.status())
        said = u.stop(name)
        check("stopped: its keeper starts it no more", not u.ask(name, ["status"], 3)[1], said)
        said = u.start(name)
        for _ in range(40):  # its window has words from its first picture on
            mine3, _ = u.ask(name, ["read", "counter"])
            if mine3.strip():
                break
            time.sleep(0.25)
        check("started again, as it was left", mine3.splitlines()[:1] == mine2.splitlines()[:1],
              (mine3.splitlines()[:1], mine2.splitlines()[:1]))
    finally:
        if os.path.exists(home):
            print(u.drop(name))
    check("dropped: its folder is gone", not os.path.exists(home))
    print("%d of %d held" % (held, held + failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
