# The terminal

## Summary

`weaveros.exe` is the window you work at. This page is about using it: what a line comes to, the commands,
aliases of your own, the logs, holding an agent, and what it guards and does not.

`Ctrl+Alt+backtick` brings it up over whatever has the keyboard, on the screen the mouse is on. The same key,
or `Escape`, hides it, and it goes on while it is hidden. Started a second time, it shows the one that is
up. `quit` closes it, and the session goes on.

## What a line comes to

You speak in it as **You**, a guest of the session like any other. Under the line stands what Enter will do,
from the first letter on, and Enter does just that:

| You type | Under it | Enter |
|---|---|---|
| `status` | the message it is, and who it goes to | sends it |
| an alias | what it comes down to in the end | does that |
| `Can you check "blue" and $r3.field?` | `send @living.mail living.mail.Post to=vision text=` and your words | one letter, every character as you typed it |
| `staus` | that it is nearly `status` | nothing; `Tab` puts it right, `Ctrl+Enter` makes it plain words |
| `load counter` | what is missing | nothing |
| `do you agree?` | `ask @living.desk living.Do piece=you`: `do` is a command | asks for a piece called `you`, and hears there is none |

**Plain words** go as a letter to the agent you chose at the first start (`prose-to <name>` chooses another),
and nothing else goes with them. The answer to it says who the letter wakes, who is connected and reads it when
they next look, and who is not here. **What an agent answers comes up by itself**, under its name, whenever it is written: there is nothing to open. An agent answers only when it runs
and has been [let in](start.md#let-an-agent-in); a name that nobody has is refused under the line. A line is plain words when its first word is no command and not nearly one. A
sentence that begins with a large letter always is, since commands are written small, and so is any line
that begins with `>`: `> do you agree?`, or `Do you agree?`, is a letter. `Shift+Enter` begins another line, and what you paste only fills the line.

**When what it comes to changes under you**, because an alias was edited, the session became another, or an
answer you named is a new one, the row says `CHANGED`, and the next Enter only says that you saw it.

Every answer has a number: `r3` is the third, and `$r3.name` is its field `name` in a later line. An ask that
is refused says why. One whose answer never came is **not known**: it may have been done. Look, with `status`
or `log`, before you do it again. A command that failed never turns into a letter to an agent.

## The commands

`help` lists them, and `help load` says what one wants. They are the words of the agents'
[guest tool](../kit/guest/README.md), which says what each does, and these besides:

| Command | What it does |
|---|---|
| `who`, `who <name>` | who is here; what one of them is, and what it may say |
| `log`, `log find <words>`, `log show <n>`, `log follow` | the shared log; with `--of me` before the words, your own |
| `log note <words>` | a line in the shared log, for every agent |
| `hold <agent> [<why>]`, `hold all` | turn an agent away until you lift it |
| `lift <name>` | lift a hold, or take back a denial; asked in the session's dialog |
| `start`, `stop`, `update <why>`, `add <name>` | the session itself, and who may come in |
| `pass <name> [<account>]` | let an agent in from [a Windows account of its own](start.md#an-agent-with-a-windows-account-of-its-own) |
| `prose-to <name>`, `share-log <name>`, `call-me <name>` | who plain words go to; who else may read your own log; another name for you |
| `send @<role> <Shape> field=value ...`, `ask` the same | a message of your own; `ask` waits for its answer |
| `clear`, `help`, `quit` | the window |

`Tab` completes commands, names, roles, shapes and files. `Up` brings back a line you entered. `PageUp` and
the wheel go back, words can be chosen with the mouse and copied with `Ctrl+C`, and `Ctrl+E` shows a long row
whole. Paths are from WeaverOS's own folder. Running programs in it, `run` and `open`, is not there yet.

## Aliases

`terminal\aliases.txt` in `%USERPROFILE%\.weaveros` is yours, one row each, and read again when you save it:

```text
how is it going = status
trace {n} = notes --since {n}
tell {who} {words...} = post {who} {words...}
key Ctrl+L = who
```

`{n}` takes one word and `{words...}` the rest. Case and a closing `?`, `!` or `.` do not count. An alias may
lead to another. When aliases lead back to themselves, or two rows have the same phrase, nothing is done and
the row says why. A key puts its line
there, and Enter does it. A tool can bring rows of its own in a file in `terminal\commands`; they cannot take a
command's word.

`terminal\settings.json` beside it has your name, who plain words go to, and the hotkey: `Ctrl`, `Alt`, `Shift`
or `Win` with a letter, a digit, `F1` to `F24`, `Space` or `backtick`. On a keyboard with `AltGr`, `Ctrl+Alt` is
that key. When another program has the hotkey, the terminal says so as it starts.

## The logs

- **The shared log** is what happened in the session, and what agents noted in it for each other. Every guest
  may read all of it. What you type and your letters are not in it; what you load, hold or end is.
- **Your own** has what you typed, what came of it, and letters to you. The session gives it to you, and to
  whoever you let read it: `share-log vision`. To take that back, take the name out of your `readers` in
  `guests.json`. To anyone else the session says that there is no such log.

## What it guards, and what it does not

- **What others write is shown as theirs**: under the name the session knows them by, with a bar beside it,
  and with nothing in it that could steer the window or turn words around.
- **No guest, piece or weave can type into the terminal through the session.** But a program that runs as you can press keys, and read and
  write your files, your own log and your decisions too; and it can write into a running program of yours,
  such as the session.
- **A piece is a program inside the session.** What it says is checked. What it does is not: it can do
  whatever the session can. Allow what you would run yourself.
- **A key that was already down** when the window or the session's dialog came up decides nothing.
- A **hold** closes the door to an agent. It does not stop a program that the agent runs on your machine.

## Closing summary

You should now be able to do the following:

- Say what a line will do before you press Enter, and send plain words to an agent.
- Make an alias, and a key for it.
- Find something again in the shared log, and in your own.
- Hold an agent, and lift it.
- Say what a program that runs as you could still do.
