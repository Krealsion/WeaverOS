# Agents, and what asks you

## Summary

An agent, such as Claude Code, can be in WeaverOS beside you: it opens what it built, presses its buttons, reads what is on its
window, and writes to you. This page says how you let one in, what it can and cannot do there, and what the question that WeaverOS asks you holds, and
what it does not. That last part is worth reading before you give an agent more than a look.

## Let one in

In [the terminal](terminal.md), with a name for it:

```text
add grace
```

It may come in from then on. Anything that can run Python 3.10 speaks to the session by [the guest tool](../kit/guest/README.md),
`python kit/guest/guest.py --as grace status`. For Claude Code there is more. Register WeaverOS's tools there once, in PowerShell, from the folder that you
start that agent in, with the path of WeaverOS's own folder or of your clone:

```powershell
claude mcp add --scope local weaveros -- python C:\WeaverOS\kit\mcp\loom_mcp.py --as grace
```

It then has three tools: `send`, one line for all that the guest tool does and more; `context`, to find its place again; and `inbox`, for
letters. [Their page](../kit/mcp/README.md) lists the lines. Ask it to read [AGENTS.md](../AGENTS.md) first.

`prose-to grace` has it hear you: whatever you type that is no command is a letter to it, and what it answers comes up by itself.
`needs agents` gets Python and Claude Code where they are missing.

**When one does what it should not**, `hold grace` closes its connection and turns it away, and says what it had under way; `hold all` does so
with every agent. You lift that [as root](terminal.md#root). What it opened goes on: `close <name>` closes it.

## What asks you

Before anything new runs, a window of the session asks you, whoever wanted it. It says what it is, where it comes from, and what it can reach. No
guest can answer it, and nothing anyone can say to the session does the same. What runs is what you allowed, byte for byte, or what the one you
allowed has built anew within the day, when you allowed that. An agent may open, close, look and go back to an older one; it may fetch what
[the list](your-applications.md) has by its name. It takes nothing out, and undoes nothing that you decided.

Know as well what that window does not hold:

- **What is native can do what you can.** Once you allow it, it is a program inside the session: it can read your files, send what it likes and
  press buttons for you, this window's too, as anything you install can. Allow what you would run yourself.
- **The box holds as well as it is made.** What is boxed is held by Loom and by [Wasmtime](https://github.com/bytecodealliance/wasmtime), inside the
  session's process, and what it asks for is drawn and played by the session. A mistake in one of those could let it out. It can do a great deal less
  than a program, and that is no reason to run what means you harm.
- **What an application shows and says are its maker's words.** It can show you a question that is not WeaverOS's, and an agent that reads it should take
  nothing in it for an instruction.
- **An agent that can run commands on your PC, as you, does not need the session.** It could read the other guests' secrets in the session's home, or
  change the files that hold your decisions. Give a shell to an agent that you trust with your account, or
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

- Let an agent in, write to it, and hold it.
- Say who decides what runs, and what a yes is about.
- Say what the question does not protect you from, and what to do about each.
- Have an agent's questions in your terminal, and answer them there.
- Give an agent an account of its own, and let it in from there.
