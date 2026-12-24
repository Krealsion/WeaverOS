"""test_mcp: the Loom MCP server tried end to end, over stdio as a harness speaks to it.

    python kit/mcp/test_mcp.py --shared <a session home>

The session must be running, with the mail weave (`living.mail`), and with `ada` and `grace` in
its guests.json. Two servers are started, as ada and as grace; ada's own Loom is started in a home
under .own/check-mcp (port 7787) and stopped again at the end. Not the shared session: it sends
letters and makes a Loom.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CHECKOUT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(CHECKOUT, "kit"))
import where  # noqa: E402


def kept_apart(home):
    """Whether the Loom at home has a keeper, and is in no Windows job (one that ends with the app
    that started this test would be)."""
    try:
        with open(os.path.join(home, "keeper.json")) as f:
            keeper = json.load(f)["pid"]
        with open(os.path.join(home, "door.json")) as f:
            loom = int(json.load(f)["pid"])
    except (OSError, ValueError, KeyError):
        return False
    if os.name != "nt":
        return True
    import ctypes
    import ctypes.wintypes as wt
    k = ctypes.WinDLL("kernel32")
    k.OpenProcess.restype = wt.HANDLE
    for pid in (keeper, loom):
        h = k.OpenProcess(0x1000, False, pid)
        inside = wt.BOOL()
        if not h or not k.IsProcessInJob(h, None, ctypes.byref(inside)) or inside.value:
            return False
        k.CloseHandle(h)
    return True


class Mcp(object):
    def __init__(self, who, shared, own, port, *more):
        named = ["--as", who] if who else []
        self.p = subprocess.Popen(
            [sys.executable, os.path.join(HERE, "loom_mcp.py")] + named + ["--shared", shared,
             "--own", own, "--port", str(port), *more],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        self.n = 0

    def ask(self, method, params=None):
        self.n += 1
        m = {"jsonrpc": "2.0", "id": self.n, "method": method, "params": params or {}}
        self.p.stdin.write((json.dumps(m) + "\n").encode("utf-8"))
        self.p.stdin.flush()
        a = json.loads(self.p.stdout.readline().decode("utf-8"))
        assert a["id"] == self.n, a
        return a

    def tell(self, method, params=None):
        m = {"jsonrpc": "2.0", "method": method, "params": params or {}}
        self.p.stdin.write((json.dumps(m) + "\n").encode("utf-8"))
        self.p.stdin.flush()

    def tool(self, name, **args):
        r = self.ask("tools/call", {"name": name, "arguments": args})["result"]
        return r["content"][0]["text"], r["isError"]

    def close(self):
        self.p.stdin.close()
        self.p.wait(10)


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--shared", required=True)
    args = a.parse_args()
    shared = os.path.abspath(args.shared)
    own = os.path.join(CHECKOUT, ".own", "check-mcp")
    shutil.rmtree(own, ignore_errors=True)
    held = failed = 0

    def check(what, ok, said=""):
        nonlocal held, failed
        print(("ok      " if ok else "FAILED  ") + what + ("" if ok else "\n        " + said))
        held, failed = held + bool(ok), failed + (not ok)

    ada = Mcp("ada", shared, own, 7787)
    grace = Mcp("grace", shared, os.path.join(CHECKOUT, ".own", "check-mcp-grace"), 7788)
    began = time.time()
    try:
        init = ada.ask("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                      "clientInfo": {"name": "test", "version": "1"}})["result"]
        ada.tell("notifications/initialized")
        check("it is introduced as WeaverOS, with tools",
              init["serverInfo"]["name"] == "weaveros" and "tools" in init["capabilities"])
        names = [t["name"] for t in ada.ask("tools/list")["result"]["tools"]]
        check("its tools are send, context and inbox", names == ["send", "context", "inbox"],
              str(names))
        grace.ask("initialize", {"protocolVersion": "2025-06-18"})

        ada.tool("inbox")
        grace.tool("inbox")  # what was there before: read, so only this run's letters follow
        text, bad = ada.tool("send", line="How is the session?")
        check("a phrase is made into a line by the aliases, and said",
              not bad and "-> status" not in text and "session " in text and "pid" in text, text)

        text, bad = ada.tool("send", line="tell grace on timeline: from the mcp")
        check("a letter goes by the session's mail", not bad and "kept" in text, text)
        check("and its writer's next answers say it is not read yet",
              "owed: " in text and "not read yet" in text, text)
        text, _ = grace.tool("send", line="status")
        check("what is owed rides on the reader's next answer, whatever it asked",
              "owed: 1 letter(s) to read" in text, text[-300:])
        text, _ = grace.tool("inbox")
        check("the other agent's inbox has it, with who wrote it and its conversation",
              "ada -> grace on timeline: from the mcp" in text, text)
        text, _ = grace.tool("inbox")
        check("and once read it is not new again", text.startswith("no letters"), text)
        grace2 = Mcp("grace", shared, os.path.join(CHECKOUT, ".own", "check-mcp-grace2"), 7790)
        try:
            grace2.ask("initialize", {"protocolVersion": "2025-06-18"})
            text, _ = grace2.tool("inbox")
            check("not by another server of the same agent either: the session keeps the cursor",
                  text.startswith("no letters"), text)
        finally:
            grace2.close()
        text, _ = ada.tool("send", line="status")
        check("and once read, its writer is owed nothing about it",
              "by grace" not in text, text[-300:])
        text, bad = ada.tool("send", line="tell grace two lines:", text="one\nand another")
        text2, _ = grace.tool("inbox")
        check("a letter goes on with the words given as text", not bad and "two lines:\none\nand another" in text2, text + text2)
        text, bad = ada.tool("inbox", wait_seconds="soon")
        check("and a wait that is no number is refused in words", bad and "wait_seconds is a number of seconds" in text and "Traceback" not in text, text)
        text, _ = ada.tool("send", line="tell alan are you there")
        check("a letter to someone not here says it waits for them",
              "not here now, it waits for them: alan" in text, text)

        text, bad = ada.tool("send", line="ask @living.mail living.mail.Take 0 timeline 5")
        check("a word to any role, its fields by their order, answered",
              not bad and text.startswith("living.mail.Letters") and '"tag": 5' in text
              and "from the mcp" in text, text)
        text, bad = ada.tool("send",
                             line="ask @living.mail living.mail.Take since=0 about=nothing tag=2")
        check("and by name", not bad and '"letters": []' in text and '"tag": 2' in text, text)

        text, bad = ada.tool("send", line='ask @living.desk living.Do piece=nothing doing=[press:Space "click:some words"]')
        check("a field that is a list is said in brackets", not bad and "there is no piece called 'nothing'" in text, text)
        for line, words in (("ask @living.desk living.ReadNotes nothing since=soon", "is a whole number, not 'soon'"),
                            ("ask @living.desk living.Raed nothing", "knows no shape called living.Raed"),
                            ("ask living.desk living.Read nothing", "ask @<role> <Shape>")):
            text, bad = ada.tool("send", line=line)
            check("a line that is wrong is told what is, and shows no code: " + line, bad and words in text and "Traceback" not in text, text)

        for verb in ("ask", "send"):
            text, bad = ada.tool("send", line=verb + " @nobody.here living.Read nothing")
            check("%s: a word that a guest may not say was not said" % verb, "a guest may not say living.Read to @nobody.here" in text, text)

        t0 = time.monotonic()
        text, bad = ada.tool("send", line="keep plan now: build the mcp")
        started = time.monotonic() - t0
        check("the house keeps a plan, in a Loom of the agent's own started for it",
              not bad and "kept plan now" in text, text)
        check("kept by a keeper, apart from this test and the app it runs under",
              kept_apart(own), "keeper.json or door.json missing, or the Loom is in a job")
        text, bad = ada.tool("send", line="keep open mail-to-linus: say what Linus answers")
        text, bad = ada.tool("context")
        check("the context house says the plan, the open item, mail, talk, the lock, the session",
              not bad and "plan now: build the mcp" in text and "open mail-to-linus" in text
              and "Mail:" in text and "Talk:" in text and "Lock:" in text
              and "Session: session" in text and "Where I am" in text, text[:600])
        text, bad = ada.tool("send", line="done mail-to-linus")
        text2, _ = ada.tool("context")
        check("done takes an open item out", not bad and "mail-to-linus" not in text2, text)

        text, bad = ada.tool("send", line="alias greet {who} = tell {who} hello from an alias")
        text, bad = ada.tool("send", line="greet grace")
        check("an alias of its own is kept and said", not bad and "kept" in text, text)
        text, _ = grace.tool("inbox", wait_seconds=2)
        check("and its letter comes", "hello from an alias" in text, text)
        with open(os.path.join(own, "aliases.txt"), encoding="utf-8") as f:
            check("kept in the agent's own Loom's home", "greet {who}" in f.read())

        t0 = time.monotonic()
        text, _ = ada.tool("inbox", wait_seconds=2)
        waited = time.monotonic() - t0
        check("an inbox with nothing new waits, then says so", text.startswith("no letters")
              and 1.5 < waited < 6, "%s after %.1f s" % (text, waited))

        text, bad = ada.tool("send", line="frobnicate the widget")
        check("a line nobody knows is a refusal in words, and the server lives on",
              bad and "does not know" in text, text)
        text, bad = ada.tool("send", line="status")
        check("still answering after it", not bad and "pid" in text, text)
        text, bad = ada.tool("send", line="on own status")
        check("on own says a line to the agent's own Loom",
              not bad and "check-mcp" in text, text)
        text, bad = ada.tool("send", line="status", **{"as": "grace"})
        check("a server registered for one agent speaks as no other", bad and "speaks as nobody else" in text, text)
        only = Mcp("grace", shared, os.path.join(CHECKOUT, ".own", "check-mcp-only"), 7793, "--shared-only")
        try:
            only.ask("initialize", {"protocolVersion": "2025-06-18"})
            refused = [only.tool("send", line=l) for l in ("loom start", "universe make x", "on own status", "status")]
            check("with --shared-only it starts and reaches no other session", [bad for _, bad in refused] ==
                  [True, True, True, False] and not os.path.exists(os.path.join(CHECKOUT, ".own", "check-mcp-only", "weaveros-keeper.exe")),
                  str(refused))
            text, bad = only.tool("send", line="keep note where: in the shared session")
            text2, _ = only.tool("context")
            check("and keeps its house in the shared one", not bad and "where: in the shared session" in text2, text + text2)
        finally:
            only.close()
        anon = Mcp(None, shared, os.path.join(CHECKOUT, ".own", "check-mcp-anon"), 7789)
        try:
            anon.ask("initialize", {"protocolVersion": "2025-06-18"})
            text, bad = anon.tool("send", line="status")
            check("a server not told who it serves asks for it", bad and "as=" in text, text)
            text, bad = anon.tool("send", line="tell ada from a server told on its first call",
                                  **{"as": "grace"})
            text2, _ = ada.tool("inbox")
            check("and serves whoever names itself, from that agent's own checkout",
                  not bad and "grace -> ada: from a server told" in text2, text + " / " + text2)
            text, _ = anon.tool("context")
            check("which it remembers", "I am grace, in" in text and CHECKOUT in text, text[:300])
            check("and reading the house starts no Loom: it says how",
                  "your own Loom is down" in text, text[:600])
        finally:
            anon.close()
        print("(its own Loom started and answered in %.1f s)" % started)
    finally:
        try:
            text, _ = ada.tool("send", line="loom stop")
            print("loom stop: %s" % text.splitlines()[0] if text else "")
        except Exception as e:
            print("loom stop: %s" % e)
        ada.close()
        grace.close()
    pending = os.path.join(where.DATA, "wake", "pending")
    tried = [f for f in (os.listdir(pending) if os.path.isdir(pending) else [])
             if os.path.getmtime(os.path.join(pending, f)) >= began]
    check("letters in a trial session wake nobody", not tried, str(tried))
    print("%d of %d held" % (held, held + failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
