"""test_mcp: the Loom MCP server tried end to end, over stdio as a harness speaks to it: as ada, as grace, and as one that
is not told whom it serves, at a session of its own. Ada's own Loom is started for her, and stopped again at the end.
"""
CHECK = {"seconds": 40}

import json
import os
import queue
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "checks"))
import own as its  # noqa: E402 - `own` is an agent's own Loom here
import trial  # noqa: E402
from trial import REPO as CHECKOUT, system, where  # noqa: E402


def kept_apart(home):
    """Whether the Loom at home has a keeper, and neither ends with the app that started this test, where that lets go."""
    try:
        with open(os.path.join(home, "keeper.json")) as f:
            keeper = json.load(f)["pid"]
        with open(os.path.join(home, "door.json")) as f:
            loom = int(json.load(f)["pid"])
    except (OSError, ValueError, KeyError):
        return False
    return system.is_apart(keeper) and system.is_apart(loom) or not system.is_apart(os.getpid())


def linked(home, data, shared):
    """The names that a server links, started for the session at `home` by what looks like Claude Code, where `shared` is this account's own."""
    env = dict(os.environ, WEAVEROS_DATA=data, WEAVEROS_HOME=shared, CLAUDE_CODE_MESSAGING_SOCKET="nowhere", CLAUDE_CODE_MESSAGING_TOKEN="none")
    subprocess.run([sys.executable, os.path.join(HERE, "loom_mcp.py"), "--as", "grace", "--shared", home, "--shared-only"], input=b"", env=env, capture_output=True, timeout=60)
    names = os.path.join(data, "wake", "names")
    return os.listdir(names) if os.path.isdir(names) else []


class Mcp(object):
    def __init__(self, who, shared, own, port, *more):
        named = ["--as", who] if who else []
        self.p = subprocess.Popen(
            [sys.executable, os.path.join(HERE, "loom_mcp.py")] + named + ["--shared", shared,
             "--own", own, "--port", str(port), *more],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        self.n, self.lines = 0, queue.Queue()
        threading.Thread(target=lambda: [self.lines.put(line) for line in self.p.stdout], daemon=True).start()

    def raw(self, line):
        """These bytes, as any client might send them."""
        self.p.stdin.write(line)
        self.p.stdin.flush()

    def heard(self, seconds=60):
        """The next thing it says, or nothing within that time."""
        try:
            return json.loads(self.lines.get(timeout=seconds).decode("utf-8"))
        except queue.Empty:
            return None

    def begin(self, method, params=None, rid=None):
        """Asked, and not waited for: the number it goes by."""
        self.n += 1
        rid = self.n if rid is None else rid
        self.raw((json.dumps({"jsonrpc": "2.0", "id": rid, "method": method, "params": {} if params is None else params}) + "\n").encode("utf-8"))
        return rid

    def ask(self, method, params=None):
        rid = self.begin(method, params)
        a = self.heard()
        assert a and a["id"] == rid, a
        return a

    def tell(self, method, params=None):
        m = {"jsonrpc": "2.0", "method": method, "params": params or {}}
        self.raw((json.dumps(m) + "\n").encode("utf-8"))

    def tool(self, name, **args):
        r = self.ask("tools/call", {"name": name, "arguments": args})["result"]
        return r["content"][0]["text"], r["isError"]

    def close(self):
        self.p.stdin.close()
        self.p.wait(60)


def waits(check, ada, grace):
    """While one call waits for a letter, the server hears the others; and a letter is read once it was handed over, and not before."""
    ada.tool("inbox"), grace.tool("inbox")
    call = lambda who, **args: who.begin("tools/call", {"name": "inbox", "arguments": args})  # noqa: E731
    began, waiting = time.monotonic(), call(grace, wait_seconds=30)
    ping, status = grace.begin("ping"), grace.begin("tools/call", {"name": "send", "arguments": {"line": "status"}})
    got = [grace.heard(10), grace.heard(10)]
    check("while the inbox waits, a ping and another call are answered", [a and a["id"] for a in got] == [ping, status] and its.soon(began, 10), str(got))
    grace.tell("notifications/cancelled", {"requestId": waiting, "reason": "it took too long"})
    text, bad = ada.tool("send", line="tell grace after you gave up")
    late = grace.heard(2)
    check("a wait that was given up is answered no more", not bad and late is None, str(late))
    text, _ = grace.tool("inbox")
    check("and the letter that came after it is there for the next look", "after you gave up" in text, text)
    waiting = call(grace, wait_seconds=30)
    ada.tool("send", line="tell grace while you wait")
    a = grace.heard(10)
    check("a wait ends with the letter that it waits for", a and a["id"] == waiting and "while you wait" in a["result"]["content"][0]["text"], str(a))
    call(grace, wait_seconds=600), grace.p.stdin.close()
    a, began = grace.heard(10), time.monotonic()
    text = a["result"]["content"][0]["text"] if a else ""
    check("once nobody asks any more, nothing is waited for; and a wait that is longer than clients allow a call says how long it may be",
          "no letters" in text and "at most 50 seconds at a time" in text, text)
    grace.p.wait(60)
    check("and the server ends", its.soon(began, 5))


META = "io.modelcontextprotocol/"
NOW = {META + "protocolVersion": "2026-07-28", META + "clientCapabilities": {}}


def versions(check, grace):
    """Clients begin with `initialize`, or since July 2026 with nothing: each request says then by which version it is meant."""
    agreed = lambda v: grace.ask("initialize", {"protocolVersion": v, "capabilities": {}})["result"]["protocolVersion"]  # noqa: E731
    known = ("2024-11-05", "2025-03-26", "2025-06-18", "2025-11-25")
    check("each version that begins with `initialize` is agreed to", [agreed(v) for v in known] == list(known))
    got = [agreed(v) for v in ("1999-01-01", "2026-07-28", "2099-01-01", None, 7)]
    check("asked for one that it does not begin so, it says the newest that it does", got == ["2025-11-25"] * 5, str(got))
    a = grace.ask("server/discover", {"_meta": NOW})
    r = a.get("result", {})
    check("it says what it speaks to whoever asks before anything", r.get("supportedVersions", [None])[0] == "2026-07-28" and "2025-11-25" in r["supportedVersions"] and "tools" in r["capabilities"]
          and "WeaverOS" in r["instructions"] and r["resultType"] == "complete" and r["_meta"][META + "serverInfo"]["name"] == "weaveros" and r["ttlMs"] >= 0 and r["cacheScope"] == "private", str(a))
    r = grace.ask("tools/list", {"_meta": NOW}).get("result", {})
    check("what is asked by the version of July is answered as that wants it", r.get("resultType") == "complete" and "ttlMs" in r and "cacheScope" in r and META + "serverInfo" in r["_meta"], str(r)[:200])
    r = grace.ask("tools/call", {"_meta": NOW, "name": "send", "arguments": {"line": "status"}}).get("result", {})
    check("a tool too, with nothing before it", r.get("resultType") == "complete" and "session " in r["content"][0]["text"], str(r)[:200])
    check("and what is asked as before gets nothing that it does not know", set(grace.ask("tools/list")["result"]) == {"tools"})
    e = grace.ask("tools/list", {"_meta": {**NOW, META + "protocolVersion": "1900-01-01"}}).get("error", {})
    check("a version that it does not speak is refused, with those that it does", e.get("code") == -32022 and e["data"]["requested"] == "1900-01-01" and "2026-07-28" in e["data"]["supported"], str(e))
    e = [grace.ask(m, p).get("error", {}).get("code") for m, p in (("tools/list", {"_meta": {META + "protocolVersion": "2026-07-28"}}), ("server/discover", {}), ("ping", {"_meta": NOW}))]
    check("one that does not say all it has to is malformed, and `ping` is gone from that version", e == [-32602, -32602, -32601], str(e))
    rid = grace.begin("subscriptions/listen", {"_meta": NOW, "notifications": {"toolsListChanged": True}}, rid="news")
    a = grace.heard(10) or {}
    check("who wants to hear of changes is told that there are none here", a.get("method") == "notifications/subscriptions/acknowledged" and a["params"] == {"_meta": {META + "subscriptionId": rid}, "notifications": {}}, str(a))
    check("and is owed no answer yet", grace.ask("ping")["result"] == {})
    grace.tell("notifications/cancelled", {"requestId": rid})


def odd(check, grace):
    """What a client may send in error: it is told what is wrong, and the server goes on."""
    say = lambda **m: (json.dumps({"jsonrpc": "2.0", **m}) + "\n").encode("utf-8")  # noqa: E731
    tool = lambda **p: say(id="odd", method="tools/call", params=p)  # noqa: E731
    for what, sent, code in (("a number", b"42\n", -32600), ("no JSON", b"{oops\n", -32700), ("bytes that are no letters", b'{"id": 1, "method": "\xff"}\n', -32700), ("a batch of nothing", b"[]\n", -32600),
                             ("no method", say(id="odd"), -32600), ("a method that is a number", say(id="odd", method=5), -32600), ("a number that is a list", say(id=[1], method="ping"), -32600),
                             ("params that are a list", say(id="odd", method="tools/call", params=[1]), -32602), ("a tool that there is not", tool(name="nosuch"), -32602),
                             ("arguments that are words", tool(name="send", arguments="status"), -32602), ("what is not offered", say(id="odd", method="resources/list"), -32601)):
        grace.raw(sent)
        a = grace.heard(10) or {}
        check("%s is refused, by its code" % what, a.get("error", {}).get("code") == code and a.get("id") == ("odd" if b'"odd"' in sent else None), str(a))
    for what, args, said in (("a line that is a list", {"line": ["status"]}, "`line` is words"), ("no line", {}, "say something"), ("a letter's words that are a number", {"line": "tell ada five:", "text": 5}, "kept"),
                             ("half a letter", {"line": "tell ada \ud83d"}, "kept"), ("a name that is a list", {"line": "status", "as": []}, "`as` is words")):
        grace.raw(tool(name="send", arguments=args))
        a = grace.heard(20) or {"result": {"content": [{"text": "(nothing)"}]}}
        text = a["result"]["content"][0]["text"]
        check("%s is answered in words" % what, said in text and "Traceback" not in text, text)
    grace.raw(b"\xef\xbb\xbf" + say(id="odd", method="ping").strip() + b"\r\n")
    check("a mark before the first letter and Windows' line ends do no harm", (grace.heard(10) or {}).get("result") == {})
    grace.raw(b"[" + say(id=1, method="ping").strip() + b"," + say(id=2, method="ping").strip() + b"]\n")
    check("and several at once are each answered", [(grace.heard(10) or {}).get("id") for _ in range(2)] == [1, 2])


def main():
    c = its.Check()
    check = c.that
    s = trial.Trial("mcp")
    if not s.start():
        raise RuntimeError(s.read("said.txt"))
    shared, port, others = s.home, its.port(), its.port()  # only ada's own Loom is ever started
    homes = its.folder("own")
    own = os.path.join(homes, "check-mcp")
    ada = Mcp("ada", shared, own, port)
    grace = Mcp("grace", shared, os.path.join(homes, "grace"), others)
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

        data = its.folder("data")
        check("a server for a session that is tried out links nobody, so that no real letter wakes the one who tries it",
              linked(shared, data, os.path.join(data, "session")) == [], os.listdir(data))
        check("and one for this account's own session does", linked(shared, data, shared) == ["grace.json"], os.listdir(data))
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
        grace2 = Mcp("grace", shared, os.path.join(homes, "grace2"), others)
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
        check("a letter to nobody says so",
              "nobody here is called 'alan'" in text, text)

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
              and 1.5 < waited and its.soon(t0, 6), "%s after %.1f s" % (text, waited))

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
        only = Mcp("grace", shared, os.path.join(homes, "only"), others, "--shared-only")
        try:
            only.ask("initialize", {"protocolVersion": "2025-06-18"})
            refused = [only.tool("send", line=l) for l in ("loom start", "universe make x", "on own status", "status")]
            check("with --shared-only it starts and reaches no other session", [bad for _, bad in refused] ==
                  [True, True, True, False] and not os.path.exists(os.path.join(homes, "only", where.KEEPER)),
                  str(refused))
            text, bad = only.tool("send", line="keep note where: in the shared session")
            text2, _ = only.tool("context")
            check("and keeps its house in the shared one", not bad and "where: in the shared session" in text2, text + text2)
        finally:
            only.close()
        versions(check, grace)
        odd(check, grace)
        waits(check, ada, grace)
        grace = Mcp("grace", shared, os.path.join(homes, "grace"), others)
        os.makedirs(os.path.join(homes, "anon"))  # it was here before
        anon = Mcp(None, shared, os.path.join(homes, "anon"), others)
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
        s.stop()
    pending = os.path.join(where.DATA, "wake", "pending")
    tried = [f for f in (os.listdir(pending) if os.path.isdir(pending) else [])
             if os.path.getmtime(os.path.join(pending, f)) >= began]
    check("letters in a trial session wake nobody", not tried, str(tried))
    return c.done()


if __name__ == "__main__":
    sys.exit(main())
