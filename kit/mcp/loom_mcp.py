"""loom_mcp: an agent's Loom MCP server, over stdio, with nothing to install.

    python kit/mcp/loom_mcp.py --as ada [--checkout <your checkout>] [--shared <session home>] [--shared-only]

It speaks the Model Context Protocol (JSON-RPC 2.0, a message a line) to the agent's harness, and
the session's own words to the Looms behind it (agent.py says which, and how). Its tools:

  send     one line, any of agent.py's: the session's desk, a word to any role, mail, talk, the
           lock, the context house, the agent's own Loom; common phrases are made into lines by
           the aliases first
  context  the context house: read it first after a compaction
  inbox    the letters since last looked, waiting a while for one if none is there yet

Who it is comes from --as, or LOOM_AS, and then it speaks as nobody else; or else from each call's `as`: one server registered
for a folder several agents share serves whichever agent names itself. Its checkout is --checkout,
or else `<the folder above this checkout>/<who>`, the agent's own beside this one, or, when there is
none, this checkout.
"""

import argparse
import json
import os
import sys
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)

import agent  # noqa: E402

PROTOCOL = "2025-06-18"

TOOLS = [
    {
        "name": "send",
        "description": (
            "Say one line to a session, in the guest tool's words; common "
            "phrases are made into lines first (kit/mcp/aliases.txt, and your own). Lines: "
            "`status`; `notes [piece] [--since N]`; `read <piece>`; `do <piece> press:Space "
            "\"click:words\" click:x,y`; `picture <piece> [copy.png]`; `reload <piece>`; any other "
            "guest.py command; `send @<role> <Shape> [field=value | value]...` (a word to "
            "whoever holds the role) and `ask @<role> ...` (waits for the answer); "
            "`tell <who>[,<who>|all] [on <conversation>:] <words>` (a "
            "letter); `mail [all] [on <conversation>]`; `talk [all | read "
            "<note>]`; `lock [take <why> | release]`; `keep plan|open|decision|note <name>: "
            "<words>` and `done <name>` (the context house); `loom start|stop|status|update` "
            "(your own Loom); `universe make <name> [from own|shared] [branch <ref>] "
            "[pieces <a,b>]`, `universe list|status|stop|drop <name>` (a parallel universe of "
            "the shared session, said to with `on <name> <line>`); "
            "`alias <phrase> = <line>`; `on own|shared|<home> <line>` for another Loom than the "
            "shared session. The manuals: `docs [list [talk|reports|all]]`, `docs toc <doc>`, "
            "`docs read <doc>[#<section>] [from N]`, `docs search <words>`, `docs missed`, and, "
            "with the words as `text`, `docs new <doc> [<title>]`, `docs edit|append "
            "<doc>#<section>`, `docs add <doc>#<section> <heading>` (in your checkout, not "
            "committed). A doc is its path or enough of its end; a section its slug from toc. "
            "The Loom's own files: `talk write <title>` with the note as `text` (committed "
            "alone; `talk draft` only writes it), `report [toc | read|edit|append <section>"
            " | of <who>]`, `log [N] [trouble] [<words>]`, `log find <words>`, `log note <words>`, `who [<name>]`. And `missing <what you "
            "needed>` whenever you had to go around this tool for the Loom's own files or "
            "tools: it is counted for everyone, so the command is made."),
        "inputSchema": {
            "type": "object",
            "properties": {
                "line": {"type": "string", "description": "what to say, as one line"},
                "text": {"type": "string",
                         "description": "words of many lines, for the line that writes them "
                                        "(docs new, edit, append, add)"},
                "home": {"type": "string",
                         "description": "shared (the default), own, or a session home's path"},
            },
            "required": ["line"],
        },
    },
    {
        "name": "context",
        "description": (
            "The context house: who you are, what to read first, the plan, open items, decisions "
            "and notes you kept (in your own Loom), new mail, talk by others since your last "
            "look, the lock, the shared session, and the top of your report. Read it after a "
            "compaction and when you come back to work."),
        "inputSchema": {"type": "object", "properties": {}},
    },
    {
        "name": "inbox",
        "description": (
            "The letters others wrote to you (and to all) since you last looked, marked read. With "
            "wait_seconds, waits up to that long for one to come when none is there yet."),
        "inputSchema": {
            "type": "object",
            "properties": {
                "wait_seconds": {"type": "number", "description": "at most 120"},
                "home": {"type": "string", "description": "shared (the default), own, or a path"},
            },
        },
    },
]


AS = {"type": "string", "description": "who you are (your name in guests.json): give it on "
      "every call, since a server started again does not know it"}
for _t in TOOLS:
    _t["inputSchema"]["properties"]["as"] = AS


class Server(object):
    def __init__(self, make, who, out):
        self.make = make  # who -> agent.Agent
        self.only = who  # registered for one agent, it speaks as no other
        self.agent = make(who) if who else None
        self.out = out

    def write(self, message):
        self.out.write((json.dumps(message, ensure_ascii=False) + "\n").encode("utf-8"))
        self.out.flush()

    def answer(self, rid, result=None, error=None):
        m = {"jsonrpc": "2.0", "id": rid}
        if error is not None:
            m["error"] = error
        else:
            m["result"] = result
        self.write(m)

    @staticmethod
    def link(who):
        """<who> speaks from this server's Claude Code session, so the Loom can wake it there
        (kit/wake/wake.py); and whether this server sees the session's inbox itself."""
        try:
            sys.path.insert(0, os.path.join(os.path.dirname(HERE), "wake"))
            import wake
            wake.link(who)
            wake._write(os.path.join(wake.HOME, "mcp-sees.json"), {
                "name": who, "socket": bool(os.environ.get("CLAUDE_CODE_MESSAGING_SOCKET")),
                "token": bool(os.environ.get("CLAUDE_CODE_MESSAGING_TOKEN")), "at": wake.now()})
        except Exception:
            pass  # a wake missed is no reason to refuse the call

    def call(self, name, args):
        who = args.get("as")
        if self.only and who and who != self.only:
            raise agent.Said("this server is %s's (--as %s), and speaks as nobody else" % (self.only, self.only))
        if who and (self.agent is None or self.agent.who != who):
            self.agent = self.make(who)
            self.link(who)
        if self.agent is None:
            raise agent.Said("say who you are, with as: as=ada, ... (give it on every "
                             "call: this server was started again, or never told)")
        a = self.agent
        if name == "send":
            return a.send(str(args.get("line", "")), args.get("home") or "shared",
                          args.get("text"))
        if name == "context":
            return a.context()
        if name == "inbox":
            wait = min(120.0, float(args.get("wait_seconds") or 0))
            home = args.get("home") or "shared"
            return a.wait_for_mail(wait, home) if wait > 0 else a.mail("", home, others=True)
        raise agent.Said("no tool called %s" % name)

    def handle(self, m):
        method, rid = m.get("method"), m.get("id")
        if method is None:
            return  # an answer to something this server never asks
        if rid is None:
            return  # a notification: initialized, cancelled; nothing to say back
        if method == "initialize":
            asked = (m.get("params") or {}).get("protocolVersion") or PROTOCOL
            return self.answer(rid, {
                "protocolVersion": asked,
                "capabilities": {"tools": {"listChanged": False}},
                "serverInfo": {"name": "weaveros", "version": "1"},
                "instructions": (
                    "WeaverOS's session%s. Call context first after a compaction. Say anything "
                    "else with send, as one line." % (
                        ", as " + self.agent.who if self.agent else
                        ": give as=<your name> on every call")),
            })
        if method == "ping":
            return self.answer(rid, {})
        if method == "tools/list":
            return self.answer(rid, {"tools": TOOLS})
        if method == "tools/call":
            p = m.get("params") or {}
            try:
                text, bad = self.call(p.get("name"), p.get("arguments") or {}), False
                if p.get("name") != "context" and self.agent is not None:
                    owed = self.agent.owed()  # what is owed rides on the answer, not elsewhere
                    if owed:
                        text = (text or "") + "\n\n" + owed
            except agent.Said as e:
                text, bad = str(e), True
            except Exception as e:  # the tool's trouble is the agent's to read, not a dead server
                text, bad = "trouble: %s\n%s" % (e, traceback.format_exc(limit=4)), True
            return self.answer(rid, {"content": [{"type": "text", "text": text or "(nothing)"}],
                                     "isError": bad})
        self.answer(rid, error={"code": -32601, "message": "no method %s" % method})

    def serve(self, lines):
        for raw in lines:
            raw = raw.strip()
            if not raw:
                continue
            try:
                m = json.loads(raw.decode("utf-8") if isinstance(raw, bytes) else raw)
            except ValueError:
                self.write({"jsonrpc": "2.0", "id": None,
                            "error": {"code": -32700, "message": "not JSON"}})
                continue
            for one in (m if isinstance(m, list) else [m]):
                self.handle(one)


def main(argv=None):
    p = argparse.ArgumentParser(prog="loom_mcp", description=__doc__.splitlines()[0])
    p.add_argument("--as", dest="who", default=os.environ.get("LOOM_AS"))
    p.add_argument("--checkout", default=None)
    p.add_argument("--shared", default=os.environ.get("LOOM_SHARED", agent.SHARED_HOME))
    p.add_argument("--own", default=None, help="your own Loom's home (default .own/<you>)")
    p.add_argument("--port", type=int, default=None, help="your own Loom's port")
    p.add_argument("--shared-only", action="store_true",
                   help="reach the shared session and no other: no session of the agent's own, no universes")
    args = p.parse_args(argv)
    here = os.path.normpath(os.path.join(HERE, "..", ".."))

    def make(who):
        checkout = args.checkout or os.path.join(os.path.dirname(here), who)
        if not os.path.isdir(checkout) and args.checkout:
            raise agent.Said("no checkout for %s at %s" % (who, checkout))
        if not os.path.isdir(checkout):
            checkout = here
        return agent.Agent(who, checkout, args.shared, args.own, args.port, args.shared_only)

    out = sys.stdout.buffer
    sys.stdout = sys.stderr  # whatever else prints goes to the log, never into the protocol
    Server(make, args.who, out).serve(sys.stdin.buffer)
    return 0


if __name__ == "__main__":
    sys.exit(main())
