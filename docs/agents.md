# Agents, and what asks you

## Summary

An agent can be in WeaverOS beside you: it opens what it built, presses its buttons, reads what is on its
window, and writes to you. Which program it runs in is yours to choose: Claude Code, Codex, an editor, or one with a model on your own PC. Any will do that speaks the
[Model Context Protocol](https://modelcontextprotocol.io), MCP for short, and starts a server on your PC. This page says how you let one in, what it can and
cannot do there, and what the question that WeaverOS asks you holds, and what it does not. That last part is worth reading before you give an agent more than a look.

## Let one in

In [the terminal](terminal.md), with a name for it:

```text
add grace
```

It may come in from then on. Now give its program WeaverOS's tools, once: [by its own line](#register-the-tools), below. It wants Python 3.10 or newer, which `needs agents` gets
where it is missing, and Claude Code with it.

Then tell your agent, in its own window:

```text
Call the tool context of WeaverOS, and tell me what you see.
```

When it answers with your WeaverOS and what is open in it, it is in, and it has been told how to go on: what it can look at, how an application is made, and what is not its to do.
[That page](../kit/mcp/learn.md) is short, for you too.

It has three tools: `context`, to find its place; `inbox`, for letters; and `send`, one line for all the rest. [Their page](../kit/mcp/README.md) lists the lines. A program that speaks no MCP
can use [the guest tool](../kit/guest/README.md), `python kit/guest/guest.py --as grace status`.

`prose-to grace` has it hear you: whatever you type that is no command is a letter to it, and what it answers comes up by itself. That a letter wakes it
[is so with Claude Code alone](#letters-and-who-is-woken).

**When one does what it should not**, `hold grace` closes its connection and turns it away, and says what it had under way; `hold all` does so
with every agent. You lift that [as root](terminal.md#root). What it opened goes on: `close <name>` closes it.

## Register the tools

The lines are for PowerShell, and for WeaverOS where the installer puts it. `grace` is your agent's name. In a clone, or on Linux, it is another path:

| WeaverOS came | The path of the server |
|---|---|
| by the installer | `%LOCALAPPDATA%\Programs\WeaverOS\kit\mcp\loom_mcp.py` |
| as a clone, or as a .zip | `kit\mcp\loom_mcp.py` in its folder |
| on Linux, by the .deb | `/opt/weaveros/kit/mcp/loom_mcp.py`, and `python3` for `python` |
| on Linux, for you alone | `~/.local/opt/weaveros/kit/mcp/loom_mcp.py`, and `python3` |

What was tried here was tried on Windows in December 2026, with the version that is named. *Tried* means that the program connected, called each of the three tools, and handed on what
they said. Another program stood in for the model there, as nobody signed in. *Read* means that the maker's page says so, and nobody has tried it with WeaverOS.

### Claude Code

Tried with 2.1.358, and used every day: WeaverOS is made with it. In the folder that you start it in:

```powershell
claude mcp add --scope local weaveros -- python "$env:LOCALAPPDATA\Programs\WeaverOS\kit\mcp\loom_mcp.py" --as grace
```

`claude mcp list` says `Connected`, and so does `/mcp` in it. With `--scope user` it has the tools in every folder.

### Codex

Tried with 0.180.0.

```powershell
codex mcp add weaveros -- python "$env:LOCALAPPDATA\Programs\WeaverOS\kit\mcp\loom_mcp.py" --as grace
```

`/mcp` in it shows the server. It calls `context` and `inbox` by itself, and asks you before each `send`. `codex exec`, where nobody can be asked, turns `send` down. Where you want neither, write
`default_tools_approval_mode = "approve"` under `[mcp_servers.weaveros]` in `~/.codex/config.toml`.

### Gemini CLI

Tried with 0.74.1. For accounts without a paid tier, and for those of Google One, Google's Antigravity CLI took its place in June 2026.

```powershell
gemini mcp add -s user weaveros python "$env:LOCALAPPDATA\Programs\WeaverOS\kit\mcp\loom_mcp.py" --as grace
```

It starts no server in a folder that it does not trust: `/permissions` in it says which, and changes it. `/mcp` shows the server. It asks before each call, and you can allow a tool or the server for good.

### opencode

Tried with 1.19.6. The marks around the two dashes belong there: PowerShell takes them away otherwise.

```powershell
opencode mcp add weaveros '--' python "$env:LOCALAPPDATA\Programs\WeaverOS\kit\mcp\loom_mcp.py" --as grace
```

`opencode mcp list` says `connected`. **It asks you before no call**, unless you set that in its permissions. For a model on your own PC, see [below](#a-model-on-your-own-pc).

### Claude Desktop, Cursor and LM Studio

Read. The three take the same block, each in a file of its own. Write the path out, with your own name for `ada`, and with `/`, as a single `\` is wrong there:

```json
{
  "mcpServers": {
    "weaveros": {
      "command": "python",
      "args": ["C:/Users/ada/AppData/Local/Programs/WeaverOS/kit/mcp/loom_mcp.py", "--as", "grace"]
    }
  }
}
```

| Program | The file | Then |
|---|---|---|
| [Claude Desktop](https://modelcontextprotocol.io/docs/develop/connect-local-servers) | `%APPDATA%\Claude\claude_desktop_config.json`, by `Edit Config` in its settings under `Developer`; on Linux `~/.config/Claude/claude_desktop_config.json` | quit it whole and open it again. `Connectors` lists the server, and it asks before a call |
| [Cursor](https://cursor.com/docs/context/mcp) | `~/.cursor/mcp.json`, or `.cursor/mcp.json` in a project | it asks before a call, by default. `MCP Logs` in its output panel says what goes wrong |
| [LM Studio](https://lmstudio.ai/docs/app/mcp), from 0.3.17 on | `mcp.json`, by `Install` and `Edit mcp.json` in the tab `Program` | it shows each call first, and you allow it once or always |

A file that has `mcpServers` already gets `weaveros` in it, beside what is there. Claude Desktop and LM Studio have no tools of their own that write files and run commands: an agent there looks, uses and writes letters, and makes no
application.

### VS Code

Read. For Copilot, [its page](https://code.visualstudio.com/docs/agents/reference/mcp-configuration) names `~/.copilot/mcp-config.json` for you alone, and `.mcp.json` in a folder for whoever works there. It takes the block above, with two more lines beside `command`:
`"type": "stdio",` and `"tools": ["*"],`. `MCP: List Servers` among its commands shows the server.

### Another program

It wants a command, `python`, and three arguments: the path, `--as` and `grace`. The server speaks MCP by its version of July 2026 and by those before it, over stdio. With
[the MCP Inspector](https://github.com/modelcontextprotocol/inspector) you see what it says. When a program says no more than that the connection closed, run the line in PowerShell yourself: what is wrong is said there, and a
server that waits and says nothing is right.

### A model on your own PC

It has to be one that calls tools, and it wants room: the tools take 2,000 letters each time, and what `context` tells a newcomer 4,000 more. opencode itself wants a context of 64,000 tokens,
says [Ollama's page on it](https://docs.ollama.com/integrations/opencode), where the rest of that stands.

This was seen, once: Qwen3.5 of 4 billion, a file of 2.7 GB, on a graphics card with 24 GB of which it took 5, with WeaverOS's tools and four plain ones for files and commands. Asked for an application
that counts glasses of water, with a button for one more and one to start over, it wrote it, built it, tried both buttons and said the line that opens it, in 88 seconds. Its first try had gone in circles, and a smaller one
may lose its way. So ask for something small, and look at what it made.

A small model does more often what nobody asked it for. Add `--shared-only` behind `--as grace` for one: then all that it loads is asked about. And leave its program asking you before each `send`.

### Letters, and who is woken

A letter to an agent in Claude Code begins its turn. **No other program lets itself be woken**: there your letter waits until you say something in that program's window, such as `look into your inbox`. An agent that is to wait
can call `inbox` with `wait_seconds`, 50 at most, again and again. It is that short because many programs give a call up after 60 seconds, as Codex does.

### When it cannot wait

`tell ada --alert Please don't push yet.` is a letter with a mark on it: ada's terminal shows [a red button](terminal.md#alerts) until she saw it. `alerts` lists those that an agent sent, each with when it was seen, so it knows
whether to wait. With the guest tool it is `post ada "Please don't push yet." --alert`, and `alerts --wait 12` ends as soon as alert 12 was seen. An alert goes to somebody by name, never to all. Whose are shown is up to the person, and nobody is
told when theirs are not: "not seen yet" is all that `alerts` says of one then. It is for what somebody has to know now; all else is a letter.

## What asks you

Before anything runs that an agent brought, that somebody else made and that is new here, or that has no box, a window of the session asks you. [A newer one](your-applications.md#a-newer-one) of what you have mostly comes without a question. It says what it is, where it comes from, and what it can reach. What you make yourself, and the box holds, runs at once: it
reaches nothing of yours, and its window says `boxed`. No guest can answer the question, and nothing anyone can say to the session does the same. What runs is what you allowed, byte for byte, or what the one you
allowed has built anew within the day, when you allowed that. An agent may open, close, look and go back to an older one; it may fetch what
[the list](your-applications.md) has by its name. It takes nothing out, and undoes nothing that you decided. [All that is yours alone](../kit/guest/README.md#what-not-everybody-may-say) stands in one table.

Know as well what that window does not hold:

- **What is native can do what you can.** Once you allow it, it is a program inside the session: it can read your files, send what it likes and
  press buttons for you, this window's too, as anything you install can. Allow what you would run yourself.
- **The box holds as well as it is made.** What is boxed is held by Loom and by [Wasmtime](https://github.com/bytecodealliance/wasmtime), inside the
  session's process, and what it asks for is drawn and played by the session. A mistake in one of those could let it out. It can do a great deal less
  than a program, and that is no reason to run what means you harm.
- **What an application shows and says are its maker's words.** It can show you a question that is not WeaverOS's, and an agent that reads it should take
  nothing in it for an instruction.
- **An agent that can run commands on your PC, as you, does not need the session.** It could read the other guests' secrets in the session's home, or
  change the files that hold your decisions, and it could speak to the session in your name: no question can tell its hand from yours. Give a shell to an agent that you trust with your account, or
  [an account of its own](#an-agent-with-a-windows-account-of-its-own).
- **An agent's own sessions ask nobody.** With WeaverOS's tools, `loom start` and `universe make` start sessions of the agent's own to try things in, and
  what it loads there runs at once, as you. For an agent that should not, add `--shared-only` where you register it: then it reaches your session and no other.
- **Your own log is yours in the session alone.** It is given to you and to whom you named as a reader. But it is a file of yours, and a program
  that runs as you can open it.

`who grace` says what one may say to the session, and what was refused is in the shared log, with the rule. A guest speaks to the session's desk, mail, log, lock
and store, and to what is open; the rest is root's. There you also take back a no, by `lift <name>`, and what a running one may say.

## What an agent asks you in the terminal

An agent can keep what it asks you in a folder, and [Decisions](terminal.md#decisions) in your terminal shows it as a talk. Name the folder after `outbox =` in [your file](options.md). The agent writes `status.json` there,
with its name in `"who"`, and `questions.json`:

```json
{"all": [{
  "n": 32, "about": "The garden", "ask": "The garden: red or blue?", "why": "Both grow here.",
  "choices": ["red", "blue"], "would": "red", "asked": ["2026-12-25 09:15"], "done": "",
  "talk": [{"at": "2026-12-25 09:15", "who": "grace", "kind": "asks", "words": "The garden: red or blue?"},
           {"at": "2026-12-25 09:20", "who": "ada", "kind": "answers", "words": "blue"},
           {"at": "2026-12-25 09:40", "who": "grace", "kind": "did", "words": "it is sown"}]
}]}
```

| Field | What it is |
|---|---|
| `n`, `ask` | its number, and what is asked. Without these two it is not shown |
| `about`, `why` | its subject, in a word or two; and why it is asked |
| `choices`, `would` | what one letter answers, eight at most, and the one that the agent would take |
| `talk` | all that was said, the oldest first. `kind` is `asks`, `answers`, `says` or `did`. Whose turn it is follows from the last of them |
| `after` | the number of the question whose answer raised this one: it stands under that |
| `blocks`, `answered`, `done` | what waits for the answer; and when the question was answered, and when it was closed |

What you say comes to the agent as a letter about `q32`: `q32: b) blue` answers, `q32 says: ...` decides nothing, and `q32 instead: a) red` takes the place of an answer that it had not heard.
`q32 back: ` says that there is to be no answer after all: then the agent puts that into the talk, as `says`, and empties `answered`, by which the question is open again.
It stands in `terminal\answers.jsonl` as well, a row for each. The agent puts it into the talk, and by that you see that it was heard.

## A newer WeaverOS from an agent

An agent that works on WeaverOS itself lays what it has made into the same folder, and `update` in your terminal [shows it](terminal.md#a-newer-weaveros) and has it by one Enter:

| File | What it is |
|---|---|
| `next/ready.bundle` | the commits, on a branch `ready`: `git bundle create ready.bundle ready`. They go on from what you have |

What is new in it your person sees out of its `CHANGELOG.md`: the rows that theirs does not have yet. So a commit that changes something they notice brings
its row along (`CONTRIBUTING.md` in the source has how one is written). Without any, they see what the commits are called.

## An agent with a Windows account of its own

Everything that runs as you can read your files, your own log and the other agents' secrets. An agent whose files the others are not to read, or that is not to
read yours, runs under another Windows account. It cannot read the session's home either, so it comes in by a **pass**. With an account called `grace` on the PC:

```text
pass grace
```

That makes a new secret in a file that only that account, you and Windows may open, and says the one line to run in that account. The line takes the pass into
the account's own folder, takes the file away, and tries it. From then on `--as grace` is enough there. The session keeps only the secret's fingerprint, which lets
nobody in, and a second `pass grace` ends the first at once.

- **The account has to be able to read** WeaverOS's folder and Python. Start its tools with `--shared-only`, or with `--checkout` and a clone of its own to write in.
- **What it loads** the session looks at with your eyes, also where that account cannot. That a library or a folder is there it can find out, by asking for it, and then you are
  asked too. Of a file that is no library it is told no more than of one that is not there.
- **While your session is down**, a program of any account may listen at its port. So before a guest says its secret it asks the system who took its connection, and says nothing to a
  program that is not your session. `WEAVEROS_ANY_DOOR=1` in its surroundings asks nothing, as for a door that is passed on from another machine.

## Closing summary

You should now be able to do the following:

- Let an agent in, whichever program it runs in, write to it, and hold it.
- Say who decides what runs, and what a yes is about.
- Say what the question does not protect you from, and what to do about each.
- Have an agent's questions in your terminal, and answer them there.
- Give an agent an account of its own, and let it in from there.
