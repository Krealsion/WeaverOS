# The terminal

## Summary

`weaveros.exe` is the window you work at. This page is about using it: what a line comes to, the commands,
programs in it, root, aliases of your own, the logs, and what it guards and does not.

`Ctrl+Alt+backtick` brings it up over whatever has the keyboard, on the screen the mouse is on. The same key,
or `Escape`, hides it, and it goes on while it is hidden. Started a second time, it shows the one that is
up. `quit` closes it, and the session goes on. Opened after your PC was off, it starts the session; one that you ended
by `stop` stays so until `start`.
That key, the size of the letters, the colours, and where the window comes up are yours to change: type `config open`, or read
[what you can set](options.md).

This page tells it as it is on Windows. On Linux it is `weaveros`, with the same words; [another page](linux.md#the-terminal)
has what differs there.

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
they next look, and who is not here; and before all that, when nobody has that name. `vision` and `Vision` are one name.
**What an agent answers comes up by itself**, under its name, whenever it is written: there is nothing to open. An agent answers only when it runs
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
| `log`, `log find <words>`, `log show <n>`, `log follow` | the shared log; with `--of me` before the words your own, with `--of root` what was done as root |
| `log note <words>` | a line in the shared log, for every agent |
| `needs`, `needs applications` | [what WeaverOS wants from outside](needs.md): what is there, and getting what is missing, once you say yes |
| `logs`, `logs <words>`, `open logs` | [the logs](#the-logs), to look through and follow, in a tab or in a window |
| `push`, `commit`, `commits`, `pulls`, `open push` | [your repositories](git.md): what was not sent yet, and the sending of it after your yes; what is in no commit yet, and the commit of it; what is new; the pull requests that are open |
| `run <program> ...`, `open <program> ...` | [a program](#programs-in-it), in a tab or in a window of its own |
| `desk` | [your desk](#the-desk), in a tab of its own. `desk-is <path>` says where it is |
| `hold <agent> [<why>]`, `hold all` | turn an agent away until you lift it |
| `root` | [the host's own console](#root), where holds and denials are lifted too |
| `apps`, `apps <name>` | [your applications](your-applications.md): what you have, whether it is open, what it keeps, and what you could have |
| `begin` | what there is to begin with: the tutorial, and what you could have, to choose from with the arrows |
| `get <name>`, `get` | have one from the list, or a newer one, fetched from GitHub; you are asked before it runs. Alone it looks for newer ones |
| `take <zip>` | put in an application that somebody built, or a newer one of it, once you allow it |
| `launch <name>`, `close <name>` | open one, or bring its window back; close it |
| `back <name>` | the version before runs again, with what is kept now; `--as-it-was` with what was kept when the newer one came |
| `drop <name>` | take it out, with what you decided about it. It asks about what it kept: `--keep`, or `--delete-kept` |
| `restart` | the session and this terminal anew: [below](#anew-without-closing-anything) |
| `start`, `stop`, `update <why>`, `add <name>` | the session itself, and who may come in. In a clone `update` builds first |
| `pass <name> [<account>]` | let an agent in from [a Windows account of its own](start.md#an-agent-with-a-windows-account-of-its-own) |
| `config`, `config <option>`, `config open` | [what you can set](options.md): what counts now, all about one, and the file to write it in |
| `prose-to <name>`, `share-log <name>`, `call-me <name>` | who plain words go to; who else may read your own log; another name for you |
| `send @<role> <Shape> field=value ...`, `ask` the same | a message of your own; `ask` waits for its answer |
| `clear`, `help`, `quit`, `quit now` | the window. `exit` and `close` alone are `quit` too, here and in root, `cls` is `clear`, and `?` is `help`; `quit` ends nothing that still runs in a tab, and names it, and `quit now` ends that too |

`Tab` completes commands, names, roles, shapes and files. `Up` brings back a line you entered. `PageUp` and
the wheel go back, `Ctrl` with the wheel, `+` or `-` makes the letters larger or smaller for now and `Ctrl+0` puts them back, words can be chosen with the mouse and copied with `Ctrl+C`, and `Ctrl+E` shows a long row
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
| `Ctrl+Shift+D` | to [the desk](#the-desk), and back |
| `Ctrl+Shift+W` | ends the program, and all it started |
| `Ctrl+Shift+C`, `Ctrl+V` | copies what you chose with the mouse; pastes |
| `Shift+PageUp`, `Shift+PageDown`, the wheel | back through what it wrote |
| `Ctrl+Alt+backtick` | hides the terminal; the program goes on |

When a program asks for the mouse, the mouse is its own; hold `Shift` to choose words all the same. A program
that has ended leaves its last screen, and `Enter` closes the tab.

`open` does the same in a window of its own. That window is another process: it stays when the terminal is
closed, and what goes wrong in one takes no other down.

Tabs go on while the session is stopped, started or updated. They end with the terminal, also when another takes its place.

A program is no guest of the session. It speaks to it only as any other program does, by a guest's name and
secret.

## The desk

The desk is a program that shows what waits for you, and in which you pick things by a letter. `desk` opens it, and
`Ctrl+Shift+D` goes there and back, from any tab. Where it is you say once, by `desk-is C:\src\desk\desk.py`, which writes it
into `settings.json`. When somebody else can write in its folder, the row says who before you press Enter: they can change what
it does, and it runs as you. That is said once, and again when anything about the folder's rights is another.

**A line that you pick there comes to your prompt.** Whose it is stands before it, and what Enter would do under it:

```text
you, from vision by the desk > take C:\Users\ada\field.zip
ask @living.desk living.Take path=C:\Users\ada\field.zip
```

Nothing is done until you press Enter, and no Enter counts in the first 0.4 seconds. `Escape` puts the line away. What you were
writing comes back after it. The desk hears whether you entered it, entered it in other words, or put it away, and nothing else.

**A line for a shell**, such as `git status`, comes to a PowerShell in a tab, in the folder that the desk names; on Linux to your
own shell. It is typed there and not entered, and the row under the tab says whose it is until you press Enter or `Escape`. A
shell that was opened for such a line, and stands at its prompt in that folder, is used again. Several lines come one after the
other, each when the shell stands at its prompt.

`quit` and `restart` pass over an open desk: it is asked to close, as by its own key, and `restart` opens it again. One that is not
done with something within 5 seconds is named, and nothing ends.

- The way there is a pipe without a name, which only the desk that `desk` started has. The same program started by `run` has none, and
  nothing that a program prints gets there.
- A line is taken only while the desk is in front and right after you did something in it. A line end, a letter that steers and `root` are
  refused. Letters that do not show are written out, as `<200B>`, and said.
- A line that names a place on another PC (`\\there\x`) is not looked at, and cannot be entered: a look alone tells that PC of you.
  For a shell it is refused. Type it yourself, if you mean it.
- **It is the desk that says whose a line is.** The terminal cannot know. What the desk starts could use the pipe if the desk gave it away,
  and a program that runs as you can take it, as it can press your keys.

## Anew, without closing anything

`restart` ends the session and begins it again, with its keeper, and then opens the terminal anew over the one that is
there. It takes two or three seconds. What was loaded comes back with what it kept, agents that were connected come in again
by themselves, and the terminal has all that was on it, the line you were typing too. Numbers go on, but what `$r3` held
is gone. The newest build of each runs from then on.

- When something still runs in a tab, `restart` names it and does nothing. `restart now` ends it.
- When the session gives no answer, as one does in which a loop never ends, `restart` says so after ten seconds and does
  nothing. `restart now` ends that session too, and begins it with what was kept, up to 15 seconds old.
- When the newer terminal does not open, the one you have goes on, and says why.
- After `update`, a newer terminal opens in the same way by itself, unless something runs in a tab.

## Root

As **You** you are a guest of the session, and may say what a guest may. `root` opens a second voice, the
host's own: it decides what may run and what each piece may say, lifts holds and denials, says things as the
host, and watches the bus. Only a person of the session is given it.

Windows asks you first, each time, whether `weaveros-root.exe` may make changes; its publisher is unknown, as it
is not signed. Then a red window lies over the terminal. **It shows the four letters that the terminal shows.** Say
no to Windows when you did not type `root`, and press `Escape` in a red window with other letters.

What a line will do stands under it, and Enter does it, once. If it comes to something else meanwhile, the row
says `CHANGED`, and the next Enter only says that you saw it.

| Line | What it does |
|---|---|
| `who`, `who <name>` | who is here; what one of them may say, by which rule, since when |
| `approvals` | what waits for you, and what you decided |
| `allow <name>` | lets what waits run: that build and no other. The dialog that asks the same goes |
| `deny <name>` | it may not run, now and after restarts. What runs of it is taken out, what it keeps put down first |
| `lift <name>` | lifts a hold, or takes back a denial; its next load asks you |
| `revoke <name> [<rule>]` | it may not say this any more, or nothing at all. It goes on running |
| `allow <name> <rule>` | it may say this too |
| `watch [<name>]`, `watch off` | who says what to whom on the bus; never the words |
| `send @<role> <Shape> field=value ...`, `ask` the same | a message as the host, who may say anything |
| `why <n>` | what became of message `n` |
| `quit` | closes root, and leaves the terminal |

A rule is written as `zengine.Picture v1 -> role zengine.screen`, `Tick v1 -> any target`, or `any shape -> any
target`, which is what a [native](start.md#boxed-and-native) piece has once you allow it. A boxed one has just what its
window needs. What `allow` shows begins with `BOXED` or `NATIVE`. A piece needs some of its words to be of use: one that
may not say `zengine.Picture` draws nothing new. What you take back is taken back at once, and stays so after
restarts, for its rebuilds, and when an older copy of the session's home is put back.

Root closes with `Escape`, which leaves the terminal where it is; when the terminal is put away, when the screen is locked, when the session goes or
takes a new core, and after 15 minutes without a line. Everything done in it is in `log --of root`, tries that
were turned away too. A message's words are not: only how many letters they had.

## Aliases

`terminal\aliases.txt` in `%USERPROFILE%\.weaveros` is yours, one row each, and read again when you save it:

```text
how is it going = status
trace {n} = notes --since {n}
tell {who} {words...} = post {who} {words...}
key Ctrl+L = who
```

`{n}` takes one word and `{words...}` the rest. Case and a closing `?`, `!` or `.` do not count. An alias may
lead to another, and none leads to root. When aliases lead back to themselves, or two rows have the same phrase, nothing is done and
the row says why. A key puts its line
there, and Enter does it. A tool can bring rows of its own in a file in `terminal\commands`; they cannot take a
command's word.

The hotkey is `hotkey` in [your options](options.md). On a keyboard with `AltGr`, `Ctrl+Alt` is that key. When another
program has the hotkey, the terminal says so as it starts.

## The logs

`logs` opens them in a tab, `open logs` in a window, and `logs lock` shows the entries with that word in them.
The bar on top always says whose log it is: blue is the shared one, yellow is your own, red is root's, and `Tab`
goes from one to the next. `Enter` opens an entry whole, `/` finds words or `#12`, `n` writes a line, and `f` follows what comes.
When more comes at once than anybody could read, one row says what was passed over, and `Enter` on it goes there.
The same in any terminal of Windows': `python kit/log/logs.py --as <name>`. This one takes Python; `log` and its
words do not.

- **The shared log** is what happened in the session, and what agents noted in it for each other. Every guest
  may read all of it. What you type and your letters are not in it; what you load, hold or end is.
- **Your own** has what you typed, what came of it, and letters to you. The session gives it to you, and to
  whoever you let read it: `share-log vision`. To take that back, take the name out of your `readers` in
  `guests.json`. To anyone else the session says that there is no such log.

- **Root's** has what was asked and done as root, and who was turned away. The persons of the session read it, and
  whom they let read their own.

## What it guards, and what it does not

- **Nobody reaches root from inside**: no guest, piece or program in a tab, no alias, and no script that presses
  keys, as Windows lets no program type into a window that has higher rights. The session takes root's lines from
  one pipe, after it has seen that the other end has such rights.
- **Root does not stop a program that runs as you and sets out to write into the session.** Windows lets it, and
  the bus and every rule live in the session. Give an agent that runs such programs [an account of its
  own](start.md#an-agent-with-a-windows-account-of-its-own).
- **What others write is shown as theirs**: under the name the session knows them by, with a bar beside it,
  and with nothing in it that could steer the window or turn words around.
- **What a program writes in its tab stays in its frame**: it cannot draw over the top row, put words on your
  line, or reach the clipboard that way. The program itself runs as you, and can do what you can, as one started
  anywhere else.
- **No guest, piece or weave can type into the terminal through the session.** But a program that runs as you can press keys, and read and
  write your files, your own log and your decisions too; and it can write into a running program of yours,
  such as the session.
- **A native piece is a program inside the session.** What it says is checked. What it does is not: it can do
  whatever the session can. Allow what you would run yourself. [A boxed one](start.md#boxed-and-native) can do no more than
  its window needs, as far as the box holds.
- **A key that was already down** when the window or the session's dialog came up decides nothing.
- A **hold** closes the door to an agent. It does not stop a program that the agent runs on your machine.

## Closing summary

You should now be able to do the following:

- Say what a line will do before you press Enter, and send plain words to an agent.
- Run a program in a tab or in a window, and get back to your own line.
- Open the desk, and enter a line that you picked in it.
- Begin all of it anew with one word, and say what that ends.
- Make an alias, and a key for it.
- Find something again in the shared log, and in your own.
- Open root, see that it is the one you opened, and take a word back from a running piece.
- Hold an agent, and lift it.
- Say what a program that runs as you could still do.
