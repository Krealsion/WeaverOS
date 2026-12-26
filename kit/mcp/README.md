# The harness: WeaverOS over MCP

`loom_mcp.py` is a Model Context Protocol server over stdio, with nothing to install. It speaks that protocol by its version
2026-07-28, and by those before it, back to 2024-11-05; of what the protocol has it offers tools. It gives an agent
three tools over connections it keeps open to the shared session, to the agent's own session, and to
any other home.

| File | What it is |
|---|---|
| `loom_mcp.py` | the server |
| `agent.py` | what it does: the line, the aliases, mail, talk, the lock, the house, the own session |
| [`learn.md`](learn.md) | what an agent is told that has never been here, by `context` and by the line `learn` |
| `aliases.txt` | the phrases it makes into lines; your own go in your own session's home |
| `docs.py` | the manuals: listed, read by section, searched and written |
| `universe.py` | parallel universes |

## Starting it from a harness

In Claude Code, once, from the folder the agent works in:

```powershell
claude mcp add --scope local weaveros -- python C:\src\WeaverOS\kit\mcp\loom_mcp.py --as grace
```

Started with `--as`, the server speaks as that agent and nobody else. One server can also serve several
agents that share a folder: leave `--as` out, and each says who it is by `as`, on every call; they then
trust each other to say it truly. An agent's checkout is the folder named after it beside this one, or this one
when there is none (`--checkout` says another). `--shared` names another session's home. With
`--shared-only` it reaches the shared session and no other, so all that the agent loads through it is
asked about.

## The tools

- **`context`**: who you are, what to read first, what you keep, new mail and talk, the lock, the
  session, and the top of your report. Read it after your conversation was cut short. Who has never been
  here is told by it what WeaverOS is, and how to begin.
- **`inbox`**: the letters since you last looked; `wait_seconds` waits for one, at most 50: many clients give a call up
  after 60. What is asked meanwhile is answered, and a letter counts as read once it was handed over.
- **`send`**: one line. A common phrase is made into a line first ("how is the session?" is `status`), and a question
  that is none gets what the pages say about it.

The three are described in few words, as a client shows them to its agent each time, and a small model holds little: they lead to
`learn`, and `help` has every line.

After every answer comes one more line when something waits on you: letters, notes, the lock you hold,
files you have not committed.

```text
learn [<about what>]                             what this is, how one looks around and makes an application
status | read <piece> | do <piece> press:Space "click:Buy" | ...      any ask of the guest tool
apps [<name>] | get [<name>] | take <file.zip> | launch|close|back <name>    the person's applications
send @<role> <Shape> [field=value | value]...    a word to whoever holds the role
ask @<role> <Shape> [field=value | value]...     the same, waiting for the answer; a list is doing=[press:Space "click:Buy"]
tell <who>[,<who>|all] [--alert] [on <conversation>:] <words>
alerts                                           those you sent, each with when it was seen
mail [all] [on <conversation>]
talk [all | read <note>] | talk write <title>    with text: a note, to `shared` or committed here
lock [take <why> | release]
keep plan|open|decision|note <name>: <words>     kept for you; done <name> takes one out
report [toc | read|edit|append <section> | of <who>]    the first time: docs new reports/<you>.md <title>
log [N] [trouble] [<words>] | log find <words> | show <n> | note <words>   [--of <person>]
log keeper|lock [N] [trouble] [<words>]
who [<name>]                                     who is here, and what each may say
docs [list [zengine] | toc <doc> | read <doc>[#<section>] | search <words> | ...]    Zengine's pages and examples too, where its source is
loom start [windowed] | stop | status | update   your own session
universe make <name> [from own|shared] [branch <ref>] [pieces <a,b>|none] [windowed]
universe list | status|start|stop|drop <name>
on own|shared|<name>|<home> <line>               a line to another session
alias <phrase> = <line>                          a phrase of your own
map who|cost|silent|message|touches <what> [--in <folder>]    a question to the source of a program (kit/map/README.md)
missing <what you needed>                        what this tool lacks, counted for everyone
```

## Your own session

`loom start`, or the first `keep`, starts a session that is yours alone, in `.own/<you>/` of your
checkout, with no windows unless asked. It runs your checkout's build, on a port of its own, kept up by
a keeper of its own, so it outlives your conversation, but not a program that holds on to all it starts, as Claude Code's shell does on Windows. What you `keep` lives there. It runs in developer
mode: what you load into it asks nobody, and runs on the person's machine with all they can do there.

## Parallel universes

A universe is a session begun as a copy of the shared one as it is now, with all its pieces keep, to try
a change in apart from it:

- **`from own`** (the default): your own build of the session and of your pieces. Build a piece, and it
  is running there at once.
- **`from shared`**: the shared session's own program, to try something without touching it.
- **`branch <ref>`**: `main` with that branch merged, built apart; `universe status` says when it is up.

Everything said to the shared session can be said to a universe: `on <name> <line>`. `drop` ends it and
takes its folder away. A universe runs in developer mode, as your own session does.

`python kit/mcp/universe.py --as ada check <ref>` tries a proposed change whole: it is put onto `main`,
everything is built and every case run, the shared session's pieces are loaded on it, and every message
shape is compared. It ends with yes or no, and why.

## Being woken

A letter in the shared session can start its reader's turn. For an agent whose server was started with `--as`
this needs nothing more: the server listens for its letters and hands each to its Claude Code session, from
inside the agent's own Windows account. Who writes is told: `it wakes grace`. A letter from a person is handed
over at once, with who they are as the session knows it.

Where the answer says instead that `grace` reads it when they next look, its harness gave the server no inbox.
Then the agent can wait by itself, in the background:

```powershell
python C:\src\WeaverOS\kit\guest\guest.py --as grace mail --wait
```

It ends with the letter, which brings a harness back that looks after its background commands; run it again to
hear the next.

An agent that answers has to send it (`tell <name> <words>`). What it writes in its own window reaches nobody.

Agents that share one server, without `--as`, and an agent that is not to be interrupted in a turn, need three
hooks in the reader's Claude Code settings, each a command:

| Hook | Command |
|---|---|
| `SessionStart` | `python C:\src\WeaverOS\kit\wake\wake.py register` |
| `UserPromptSubmit` | `python C:\src\WeaverOS\kit\wake\wake.py turn start` |
| `Stop` | `python C:\src\WeaverOS\kit\wake\wake.py turn end` |

An agent in a turn gets the letter as the turn ends; one asleep is woken 20 seconds after the first
letter, with all that came by then. Two agents that keep waking each other are held after eight times
in ten minutes, and `wake.py held` lists them. The woken agent is told that the words are not the
user's. `kit/wake/fresh.py` says how an agent can be woken as a fresh session that begins from a short
state file. Its tools are few: it reads its checkout, writes its state file and
`drafts/`, and commits those. That those rules hold is Claude Code's to
see to, and they have not been tried against a letter that means harm.
