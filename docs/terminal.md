# The terminal

## Summary

`weaveros.exe` is the window you work at. This page is about using it: what a line comes to, the commands,
programs in it, aliases of your own, the logs, holding an agent, and what it guards and does not.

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
| `logs`, `logs <words>`, `open logs` | [the logs](#the-logs), to look through and follow, in a tab or in a window |
| `run <program> ...`, `open <program> ...` | [a program](#programs-in-it), in a tab or in a window of its own |
| `hold <agent> [<why>]`, `hold all` | turn an agent away until you lift it |
| `lift <name>` | lift a hold, or take back a denial; asked in the session's dialog |
| `start`, `stop`, `update <why>`, `add <name>` | the session itself, and who may come in |
| `pass <name> [<account>]` | let an agent in from [a Windows account of its own](start.md#an-agent-with-a-windows-account-of-its-own) |
| `prose-to <name>`, `share-log <name>`, `call-me <name>` | who plain words go to; who else may read your own log; another name for you |
| `send @<role> <Shape> field=value ...`, `ask` the same | a message of your own; `ask` waits for its answer |
| `clear`, `help`, `quit`, `quit now` | the window; `quit` ends nothing that still runs in a tab, and names it, and `quit now` ends that too |

`Tab` completes commands, names, roles, shapes and files. `Up` brings back a line you entered. `PageUp` and
the wheel go back, words can be chosen with the mouse and copied with `Ctrl+C`, and `Ctrl+E` shows a long row
whole. Paths in these commands are from WeaverOS's own folder.

## Programs in it

`run cmd`, `run python`, `run wsl -e htop`: a text program runs in a tab, and has the whole window below the
top row. Under the line stands which file is started, before you press Enter. It begins in your own folder,
`%USERPROFILE%`. One that only says something and ends, such as `run ipconfig`, gets no tab: what it said
stands among your answers.

The top row is the terminal's, and no program can draw there. It says **YOU** when the keys are yours, and
**PROGRAM** when they go to the one whose name is in brackets. Then every key is the program's, except these:

| Key | What it does |
|---|---|
| `Ctrl+Tab`, with `Shift` the other way | the next tab; you are one of them |
| `Ctrl+Shift+W` | ends the program, and all it started |
| `Ctrl+Shift+C`, `Ctrl+V` | copies what you chose with the mouse; pastes |
| `Shift+PageUp`, `Shift+PageDown`, the wheel | back through what it wrote |
| `Ctrl+Alt+backtick` | hides the terminal; the program goes on |

When a program asks for the mouse, the mouse is its own; hold `Shift` to choose words all the same. A program
that has ended leaves its last screen, and `Enter` closes the tab.

`open` does the same in a window of its own. That window is another process: it stays when the terminal is
closed, and what goes wrong in one takes no other down.

Tabs go on while the session is stopped, started or updated. When a newer terminal is built, the one that is
open goes on as it was and says so; `quit` and open it again to have the new one.

A program is no guest of the session. It speaks to it only as any other program does, by a guest's name and
secret.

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

`logs` opens them in a tab, `open logs` in a window, and `logs lock` shows the entries with that word in them.
The bar on top always says whose log it is: blue is the shared one, yellow is your own, and `Tab` goes from one to
the other. `Enter` opens an entry whole, `/` finds words or `#12`, `n` writes a line, and `f` follows what comes.
When more comes at once than anybody could read, one row says what was passed over, and `Enter` on it goes there.
The same in any terminal of Windows': `python kit/log/logs.py --as <name>`.

- **The shared log** is what happened in the session, and what agents noted in it for each other. Every guest
  may read all of it. What you type and your letters are not in it; what you load, hold or end is.
- **Your own** has what you typed, what came of it, and letters to you. The session gives it to you, and to
  whoever you let read it: `share-log vision`. To take that back, take the name out of your `readers` in
  `guests.json`. To anyone else the session says that there is no such log.

## What it guards, and what it does not

- **What others write is shown as theirs**: under the name the session knows them by, with a bar beside it,
  and with nothing in it that could steer the window or turn words around.
- **What a program writes in its tab stays in its frame**: it cannot draw over the top row, put words on your
  line, or reach the clipboard that way. The program itself runs as you, and can do what you can, as one started
  anywhere else.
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
- Run a program in a tab or in a window, and get back to your own line.
- Make an alias, and a key for it.
- Find something again in the shared log, and in your own.
- Hold an agent, and lift it.
- Say what a program that runs as you could still do.
