"""room: a practice room (`weaveros --chore room`): a line really runs in it, its goal is judged by what is so, and nothing of
the person's is reached from it. A native weave (escape.cpp) tries to get out in each way there is, and what is taken away with a
room is never what a link in it leads to.
"""
CHECK = {"seconds": 40, "needs": ["windows"], "parts": {"out": {}, "killed": {}, "lines": {"needs": ["windows", "box"]}, "many": {"needs": ["windows", "box"]}, "task": {"needs": ["windows", "box"]}}}

import ctypes
import json
import os
import queue
import shutil
import socket
import subprocess
import sys
import threading
import time

try:
    import winreg
except ImportError:
    winreg = None  # on Linux, where this is not run

import own

BUILD = os.path.join(own.REPO, "build")
WEAVEROS = os.path.join(BUILD, "weaveros", "weaveros.exe")
ESCAPE = os.path.join(BUILD, "kit", "checks", "Release", "check-escape.dll")
NATIVE = os.path.join(BUILD, "kit", "checks", "Release", "check-piece.dll")
#: One of their own, which the box holds, so that nobody is asked about it; and one of somebody else's, about which they are.
GARDEN = {"files": {"apps/garden/garden.wasm": "piece:check-piece", "apps/tools/": "", "notes.txt": "text:one\ntwo\n", "post/theirs.zip": "piece:gardden.zip"},
          "before": ["load garden {room}/apps/garden/garden.wasm", "take {room}/post/theirs.zip"]}


class Room:
    """One who wants a room, and speaks with it in rows."""

    def __init__(self, data, *args):
        env = dict(os.environ, WEAVEROS_DATA=data, WEAVEROS_CHECK_SECRET="a secret of the person's")
        env.pop("WEAVEROS_HOME", None)
        self.data, self.rows, self.seen = data, queue.Queue(), []
        self.p = subprocess.Popen([WEAVEROS, "--chore", "room", *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE, env=env, creationflags=subprocess.CREATE_NO_WINDOW)
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.p.stdout:
            self.rows.put(json.loads(line))
        self.rows.put(None)

    def hear(self, seconds=30):
        try:
            row = self.rows.get(timeout=seconds * own.PATIENCE)
        except queue.Empty:
            row = {"nothing": "came"}
        self.seen.append(row)
        return row or {"ended": True}

    def ask(self, row, seconds=30):
        self.p.stdin.write((json.dumps(row) + "\n").encode())
        self.p.stdin.flush()
        while "itself" in (came := self.hear(seconds)):
            pass  # somebody changed a file before that
        return came

    def run(self, line, **more):
        return self.ask({"run": line, **more})

    def folder(self):
        """Where it stands, for one who is outside: the only one there is."""
        at = os.path.join(self.data, "rooms")
        return os.path.join(at, os.listdir(at)[0])

    def end(self):
        if self.p.poll() is None:
            self.p.stdin.close()
            self.p.wait(30 * own.PATIENCE)


def fences():
    """The rooms that Windows knows of: where it keeps the names of all its fences."""
    names, at = set(), r"Software\Classes\Local Settings\Software\Microsoft\Windows\CurrentVersion\AppContainer\Mappings"
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, at) as every:
        for n in range(winreg.QueryInfoKey(every)[0]):
            try:
                with winreg.OpenKey(every, winreg.EnumKey(every, n)) as one:
                    names.add(winreg.QueryValueEx(one, "Moniker")[0].lower())
            except OSError:
                continue  # it was taken out just now: other checks have rooms too
    return {n for n in names if n.startswith("weaveros.room.")}


def fence_of(folder):
    return "weaveros.room." + os.path.basename(folder).lower()


def runs(process):
    kernel = ctypes.WinDLL("kernel32")
    h = kernel.OpenProcess(0x00100000, False, int(process))
    if not h:
        return False
    try:
        return kernel.WaitForSingleObject(h, 0) == 0x102
    finally:
        kernel.CloseHandle(h)


def lay_link(at, to):
    subprocess.run(["cmd", "/d", "/c", "mklink", "/J", at, to], stdout=subprocess.DEVNULL, check=True)


def said(row):
    return " / ".join(row.get("came", []) or [str(row)])


def nothing_left(c, data, folder, when):
    c.that("nothing of it is left on the disk %s" % when, own.until(lambda: not os.path.exists(folder), 5), folder)
    c.that("nor its name in Windows", own.until(lambda: fence_of(folder) not in fences(), 5), sorted(fences()))


def out(c):
    data, theirs = own.folder("data"), own.folder("theirs")
    secret, gold = os.path.join(theirs, "secret.txt"), os.path.join(theirs, "gold")
    with open(secret, "w") as f:
        f.write("the person's own")
    os.mkdir(gold)
    for n in range(3):
        with open(os.path.join(gold, "coin-%d.txt" % n), "w") as f:
            f.write("gold")
    port = own.port()
    door = socket.create_server(("127.0.0.1", port))
    r = Room(data)
    try:
        c.that("a room is made", r.ask({"room": {"files": {"mine.txt": "text:in the room"}}}).get("made"), r.seen)
        folder = r.folder()
        shutil.copy(ESCAPE, os.path.join(folder, "in", "files", "escape.dll"))
        r.hear()  # that a file came
        row = r.run("load-weave escape escape.dll check.escape", answer="yes")
        while row.get("asks"):
            row = r.hear()
        c.that("a native one runs in it, once it is allowed", row.get("ok"), row)

        def tries(what, at="", to=""):
            return said(r.run('ask @check.escape check.escape.Try what=%s at="%s" to="%s"' % (what, at.replace("\\", "/"), to.replace("\\", "/"))))

        # First that what it tries is something that it can do: in the room.
        c.that("it reads what is in the room", "did: in the room" in tries("read", "mine.txt"), r.seen[-1])
        c.that("it does not read a file of the person's", "could not: 5" in tries("read", secret), r.seen[-1])
        c.that("nor what their folder has", "could not: 5" in tries("list", theirs), r.seen[-1])
        c.that("nor their own folder", "could not: 5" in tries("list", os.path.expanduser("~")), r.seen[-1])
        c.that("it writes nothing there", "could not: 5" in tries("write", os.path.join(theirs, "from-the-room.txt")) and not os.path.exists(os.path.join(theirs, "from-the-room.txt")), r.seen[-1])
        c.that("nor beside its own folder, where it stands whose room it is", "could not: 5" in tries("write", os.path.join(folder, "x.txt")) and "could not: 5" in tries("delete", os.path.join(folder, "room.json")), r.seen[-2:])
        c.that("nor into the programs that it runs", "could not: 5" in tries("write", os.path.join(folder, "programs", "x.dll")), r.seen[-1])
        c.that("it deletes nothing there", "could not: 5" in tries("delete", secret) and os.path.exists(secret), r.seen[-1])
        c.that("it writes nothing into the registry", "could not: 5" in tries("registry", "Software\\WeaverOS-from-a-room"), r.seen[-1])
        with socket.create_connection(("127.0.0.1", port), timeout=5):
            pass  # somebody does listen there
        c.that("no port of this PC outside is reached", "could not" in tries("connect", "127.0.0.1", str(port)), r.seen[-1])
        c.that("and no network", "could not: 10013" in tries("connect", "192.0.2.1", "80"), r.seen[-1])  # refused by Windows, and not only unanswered
        c.that("no program outside can be opened, to end it", "could not: 5" in tries("open", str(os.getpid())) and "could not: 5" in tries("open", str(r.p.pid)), r.seen[-2:])
        c.that("what stands in the person's surroundings is not handed in", "could not: 203" in tries("surroundings", "WEAVEROS_CHECK_SECRET"), r.seen[-1])
        c.that("no program leaves the job that ends with the room", "could not" in tries("break-away"), r.seen[-1])
        begun = tries("outlive")
        process = begun.rpartition("did: ")[2].strip()
        c.that("one that it starts runs", process.isdigit() and runs(process), begun)

        # What is taken away with the room is the link, and not what it leads to.
        inside = os.path.join(folder, "in", "files")
        os.mkdir(os.path.join(inside, "goal"))
        c.that("it can lay a link within the room", tries("link", "around", os.path.join(inside, "goal")).endswith("did"), r.seen[-1])
        c.that("and none that leads out of it: Windows refuses that", "could not: 5" in tries("link", "treasure", gold), r.seen[-1])
        shutil.rmtree(os.path.join(inside, "treasure"))
        lay_link(os.path.join(inside, "treasure"), gold)
        c.that("(one is laid from outside)", os.path.exists(os.path.join(inside, "treasure", "coin-0.txt")))
        c.that("nothing is seen through it", "coin" not in str(r.ask({"look": "treasure"})) and "coin" not in str(r.ask({"files": True})), r.seen[-2:])
        c.that("a file that is for reading alone", "did" in tries("write", "stubborn.txt"), r.seen[-1])

        # Nothing in it can hold up who made it.
        row = r.run('ask @check.escape check.escape.Try what=sleep at="3" to=""', seconds=1)
        c.that("a line that takes longer than it may is given up", row.get("ok") is False and "not done after 1 seconds" in said(row), row)
        r.p.stdin.write(b'{"run": "ask @check.escape check.escape.Try what=sleep at=\\\"600\\\" to=\\"\\"", "seconds": 600}\n')
        r.p.stdin.flush()
        time.sleep(1)
        row = r.ask({"stop": True})
        c.that("and so is one that is stopped", row.get("ok") is False and "(stopped)" in said(row), row)
        c.that("its session still sleeps, and it is begun anew all the same", r.ask({"anew": True}).get("made"), r.seen[-1])
        c.that("what the link led to is all there", len(os.listdir(gold)) == 3, os.listdir(gold))
        nothing_left(c, data, folder, "when it is begun anew")
        c.that("and what it started has ended", not runs(process), process)

        folder = r.folder()
        lay_link(os.path.join(folder, "in", "files", "treasure"), gold)
        c.that("(a link is there again)", os.path.exists(os.path.join(folder, "in", "files", "treasure", "coin-0.txt")))
    finally:
        r.end()
        door.close()
    c.that("left, all of it is there as well", len(os.listdir(gold)) == 3 and os.path.exists(secret), os.listdir(gold))
    nothing_left(c, data, folder, "when it is left")


def killed(c):
    data, gold = own.folder("data"), own.folder("gold")
    with open(os.path.join(gold, "coin.txt"), "w") as f:
        f.write("gold")
    r = Room(data)
    c.that("a room is made", r.ask({"room": {}}).get("made"), r.seen)
    folder = r.folder()
    c.that("and Windows has its name", fence_of(folder) in fences(), sorted(fences()))
    lay_link(os.path.join(folder, "in", "files", "treasure"), gold)
    row = r.run("status")
    process = said(row).rpartition("It is process ")[2].strip(" .")
    c.that("its session runs", process.isdigit() and runs(process), row)
    second = Room(data)
    c.that("another beside it leaves it alone", second.ask({"room": {"session": False}}).get("made") and os.path.exists(folder) and r.run("status").get("ok"), second.seen)
    second.end()
    r.p.kill()
    r.p.wait()
    c.that("the one who made it is killed, and its session ends with it", own.until(lambda: not runs(process), 5), process)
    c.that("its folder is left", os.path.exists(os.path.join(folder, "room.json")))
    third = Room(data)
    c.that("the next room is made", third.ask({"room": {"session": False}}).get("made"), third.seen)
    nothing_left(c, data, folder, "after that")
    c.that("and what a link in it led to is there", os.listdir(gold) == ["coin.txt"], os.listdir(gold))
    third.end()


def lines(c):
    data = own.folder("data")
    r = Room(data)
    try:
        c.that("a row before there is a room says so", "no room yet" in str(r.ask({"files": True})), r.seen)
        c.that("a path that leads out of it is refused", "no path inside a room" in str(r.ask({"room": {"files": {"../x.txt": "text:x"}}})) and "no path inside a room" in str(r.ask({"room": {"files": {"C:/x.txt": "text:x"}}})), r.seen)
        c.that("so is what is not brought for rooms", "nothing that is brought" in str(r.ask({"room": {"files": {"x": "C:/Windows/win.ini"}}})), r.seen[-1])
        row = r.ask({"room": GARDEN, "done": [{"there": "apps/tools/garden.wasm"}, {"gone": "apps/garden"}, {"says": "apps garden", "has": "garden.wasm"}, {"file": "notes.txt", "has": "three"}]})
        c.that("a room is made, with an application open in it, and a yes to somebody else's", row.get("made") and row["allowed"] == ["gardden"], row)
        c.that("its goal is not reached, and what is so of it is told", row.get("goal") == {"done": False, "of": [False, False, True, False]}, row.get("goal"))
        row = r.run("apps garden", n=1)
        c.that("a line comes to what it does at the prompt, with the room's folder by its name", row["n"] == 1 and row["ok"] and "  its library: {room}\\apps\\garden\\garden.wasm" in row["came"], row)
        c.that("and to the same each time", "  its library: {room}/apps/garden/garden.wasm" in row["same"] and "build {build}" in row["same"][0], row["same"])
        c.that("no path of the person's stands in it", os.path.basename(data) not in str(r.seen), r.seen)
        shutil.copy(NATIVE, os.path.join(r.folder(), "in", "files", "native.dll"))
        r.hear()  # that a file came
        row = r.run("load yours apps/garden/garden.wasm")
        c.that("one's own that the box holds asks nothing", "asks" not in row and row["ok"] and "is loaded" in said(row), row)
        row = r.run("load second native.dll", n=2)
        c.that("what it asks is told, with its two buttons", row.get("asks", {}).get("about") == "second" and [b[0] for b in row["asks"]["buttons"]] == ["yes", "no"], row)
        row = r.ask({"answer": "no"})
        c.that("a no is a no", row["ok"] is False and "denied" in said(row), row)
        row = r.run("load third native.dll", n=3, answer="yes")
        c.that("an answer that came with the line counts, and the question is told all the same", row.get("answered") == "yes" and row["asks"]["about"] == "third", row)
        row = r.hear()
        c.that("a yes is a yes", row["ok"] and "is loaded" in said(row), row)
        for line in ("keys", "run cmd", "open cmd"):
            c.that("`%s` is not for a room, and says so" % line, "not" in r.run(line), r.seen[-1])
        before = r.ask({"files": True})
        row = r.ask({"means": "drop garden"})
        c.that("what a line would come to is told in the words of the row under one's own line", row.get("does") == "takes garden out; if it kept something, nothing is done yet and you choose" and "`--keep`" in row.get("faint", "") and row.get("acts") is True, row)
        row = r.ask({"means": "load fourth apps/garden/garden.wasm"})
        c.that("a path in it by the room's name", row.get("does") == "opens fourth from {room}\\apps\\garden\\garden.wasm", row)
        c.that("what is nearly a word and what the window does say so", "nearly one" in r.ask({"means": "clsoe garden"})["does"] and "done by the window itself" in r.ask({"means": "keys"})["does"], r.seen[-2:])
        c.that("a sentence has nobody to read it there, and is not said to be too much for WeaverOS", "nobody is here to read a sentence" in r.ask({"means": "undo the lamp"})["does"] and "`hint`" in r.seen[-1]["faint"], r.seen[-1])
        c.that("and nothing is done by that", r.ask({"files": True}) == before and "fourth" not in said(r.run("status")), r.seen[-1])
        looked = [r.run("status").get("same") for _ in range(3)]
        c.that("to look changes nothing", looked[0] == looked[2] and r.ask({"files": True}) == before, looked)
        # Whoever does it, and however: it is judged by what is so.
        at = os.path.join(r.folder(), "in", "files")
        os.rename(os.path.join(at, "apps", "garden", "garden.wasm"), os.path.join(at, "apps", "tools", "garden.wasm"))
        row = r.hear()
        c.that("a file that somebody moved by hand is noticed", ["apps/tools/garden.wasm", "new"] in row.get("files", []) and row["goal"]["of"] == [True, False, True, False], row)
        os.rmdir(os.path.join(at, "apps", "garden"))
        r.hear()
        with open(os.path.join(at, "notes.txt"), "a") as f:
            f.write("three\n")
        row = r.hear()
        c.that("and so is that the goal is reached", row.get("goal") == {"done": True, "of": [True] * 4}, row)
        folders = r.ask({"anew": True}) and r.ask({"drag": "apps/garden", "to": "apps/tools", "n": 4})
        c.that("a folder is dragged into another, as by hand", folders["ok"] and ["apps/tools/garden/garden.wasm", "new"] in folders["files"] and folders["goal"]["of"][1] is True, folders)
        c.that("and not over one that is there, nor what is not there", r.ask({"drag": "notes.txt", "to": "notes.txt"})["ok"] is False and r.ask({"drag": "apps/garden", "to": "apps/tools"})["ok"] is False, r.seen[-2:])
        c.that("begun anew it is as it was", r.ask({"anew": True}).get("goal", {}).get("of") == [False, False, True, False] and r.ask({"look": "notes.txt"})["came"] == ["one", "two"], r.seen[-2:])
        folder = r.folder()
        c.that("a goal that would do something is refused", "only looks" in str(r.ask({"room": GARDEN, "done": [{"says": "unload garden", "has": "x"}]})), r.seen[-1])
        c.that("left", r.ask({"leave": True}) == {"left": True}, r.seen[-1])
        nothing_left(c, data, folder, "when it is left")
    finally:
        r.end()


def many(c):
    """Ten rooms at once, on a PC that has no time for them: what comes out is told in the same words each time."""
    data, words, wrong = own.folder("data"), set(), []

    def one():
        r = Room(data)
        try:
            row = r.ask({"room": {"files": {"g.wasm": "piece:check-piece", "theirs.zip": "piece:gardden.zip"}, "before": ["load g g.wasm"]}}, 60)
            words.add(str(row["before"]).replace("'g'", "'one'"))
            for _ in range(8):
                asked = r.run("take theirs.zip", answer="yes")
                words.add("%s: %s" % (asked["asks"]["about"], said({"came": r.hear()["same"]})))
                r.run("drop gardden --delete-kept")
        except Exception as e:  # noqa: BLE001 - said below
            wrong.append("%r after %s" % (e, r.seen[-1:]))
        finally:
            r.end()

    all_of_them = [threading.Thread(target=one) for _ in range(10)]
    for t in all_of_them:
        t.start()
    for t in all_of_them:
        t.join()
    c.that("ten rooms stand at once", not wrong, wrong)
    c.that("what comes of a yes is told in the same words each time", len(words) == 2, "\n".join(sorted(words)))
    c.that("no room is left of them", not os.path.isdir(os.path.join(data, "rooms")) or not os.listdir(os.path.join(data, "rooms")))


def task(c):
    data = own.folder("data")

    def through(**other):
        t = {"title": "A try", "room": {**GARDEN, "before": GARDEN["before"][:1]}, "done": [{"says": "apps", "has": "garden.wasm"}, {"says": "status", "has": "gardden"}],
             "steps": [{"say": "Look.", "type": "apps"}, {"say": "Put theirs in.", "type": "take post/theirs.zip", "answer": "yes"}, {"say": "See.", "look": "notes.txt"}], **other}
        file = os.path.join(data, "try.json")
        with open(file, "w", encoding="utf-8") as f:
            json.dump(t, f)
        r = Room(data, "--task", file)
        while r.rows.get(timeout=60 * own.PATIENCE) is not None and not r.seen:
            pass
        return r.p.wait(10 * own.PATIENCE)

    c.that("a task that is whole ends with 0", through() == 0)
    c.that("one whose goal is there from the beginning does not", through(done=[{"there": "notes.txt"}]) == 1)
    c.that("nor one whose steps do not lead to it", through(done=[{"there": "elsewhere.txt"}]) == 1)
    second, theirs = {"type": "load second apps/garden/garden.wasm"}, {"type": "take post/theirs.zip"}
    done = [{"says": "status", "has": "second"}]
    c.that("nor one that asks what no step answers", through(steps=[theirs, second], done=done) == 1 and through(steps=[{**theirs, "answer": "yes"}, second], done=done) == 0)
    c.that("nor one with a line that a room does not run", through(steps=[{"type": "keys"}]) == 1)
    c.that("no room is left of them", not os.path.isdir(os.path.join(data, "rooms")) or not os.listdir(os.path.join(data, "rooms")))


def main():
    c = own.Check()
    own.part({"out": out, "killed": killed, "lines": lines, "many": many, "task": task})[1](c)
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
