# The terminal

## Summary

WeaverOS's window is the one you type in. This page says what a line comes to, which words there are, and how to run programs in it, find
something again, have the whole screen with what you want in sight, and make words of your own. Its last sections are about root, and about what the window guards and what it does not.

`Ctrl+Alt+W` brings it up over whatever has the keyboard, on the screen the mouse is on. When you see it, the same key puts it away, wherever
the keyboard is, and `Escape` does so too. It goes on while it is away. However often you press the key while it is on its way, it comes or goes once.

`quit` closes it, and your applications stay open: WeaverOS runs on without a window, in two programs, until you type `stop`. Opened after your
PC was off, it starts all of it again; what you ended by `stop` stays so until `start`. The key, the letters and the place are
[yours to set](options.md), and so is [how it looks](themes.md). On a keyboard on which `AltGr+W` writes a letter, take another key.

On Linux it is the same, but for [what this page says](linux.md#the-terminal).

## What a line comes to

Under the line stands what Enter will do, from the first letter on, and Enter does just that:

| You type | Under it | Enter |
|---|---|---|
| `drop garden` | what comes of it, and whether it can be taken back: "takes garden out; if it kept something, nothing is done yet and you choose" | does that |
| `status` | "shows what is open, whether something is in trouble, and who is here", and that it changes nothing | shows it |
| an alias | what it comes down to in the end | does that |
| `Can you check "blue" and $r3.field?` | "goes to vision as a letter:" and your words | one letter, every character as you typed it |
| `staus` | that it is nearly `status` | nothing; `Tab` puts it right, `Ctrl+Enter` makes it plain words |
| `git status` | "that is for a shell, as `shell git status`" | types it in PowerShell, in a tab, and does not enter it; `Ctrl+Enter` makes it plain words |
| `launch` | what is missing | nothing |
| `do you agree?` | "does in you, as hands would: agree?": `do` is a command | asks for an application called `you`, and hears there is none |

**Plain words** are a letter to the agent you chose, and nothing else goes with them. `prose-to <name>` chooses one. A line is plain words when its
first word is no command and not nearly one. So is a sentence that begins with a large letter, and any line that begins with `>`: `> do you agree?`.
A line that begins as only a shell's does, or with the name of a program that is on your PC, is for a shell, unless it reads as a sentence: `find . -name x` is, and "find the letter from ada" is not. In doubt it is plain words. The answer says who the
letter wakes, who reads it when they next look, and who is not here. **What an agent writes back comes up by itself**, under its name. It has to have been
[let in](agents.md#let-one-in), and to run.

**When what it comes to changes under you**, because an alias was edited, the session became another, or an
answer you named is a new one, the row says `CHANGED`, and the next Enter only says that you saw it.

`Tab` completes a word, a name or a file. `Up` brings back a line, `Shift+Enter` begins another, `Ctrl+Z` has back what was there before, also a line that you entered or typed over, and `Ctrl+Y` takes that back; and what you paste only fills the line. `PageUp` and the wheel go back, `Ctrl` with the wheel
makes the letters larger or smaller for now, and what you choose with the mouse is copied by `Ctrl+C`. `Ctrl+E` shows a long row whole,
and behind it the message that goes out, as `ask` and `send` would write it: `ask @living.desk living.Drop name=garden`.

Every answer has a number: `r3` is the third, and `$r3.name` is its field `name` in a later line. A question that is refused says why. One whose answer never came is **not
known**: it may have been done. Look, with `status` or `log`, before you do it again.

## What is named can be clicked

A command in a letter, an answer, the log or a page is not only letters: it has a thin line under it, or a rim where there are buttons. So has a line for PowerShell, and a file or a folder that is there.

| | The mouse at it | A click | The right button, beside copying it |
|---|---|---|---|
| **A command** in `backticks` | what it would do, by the words that the row under the line has | puts it on your line | runs it; says what it does; begins a word or a key of yours with it |
| **A block**: all that stands between ` ``` ` and ` ``` ` | how many steps it has, and where they go | [shows them all, whole](#a-block-is-one-thing); `Enter` runs them | puts them on your line, one after the other |
| **A line for a shell** | that it is none of WeaverOS's words | shows it whole; `Enter` runs it in PowerShell, in a tab | says what it is; puts it on your line, with `shell` before it |
| **A file or a folder** | how large, and from when | shows it: a page is read here, a picture and a folder the system opens; of anything else its folder | opens its folder; for a .zip, `take` with it on your line |

- **A click runs nothing.** `Enter` does, or "Run it", where the whole line stands as it will be run. If it has come to mean something else by then, nothing is done, and it is said.
- **What you were writing is kept.** `Ctrl+Z` or `Escape` has it back, and after `Enter` it stands there again by itself. `Escape` also lets go of the rows that were to come.
- **The words are somebody else's.** A line in which something does not show, letters that look like others, one that goes on far to the right, half of one, and one that names another PC are no things, and stay letters. So does `root`, and all that a program in a tab shows.
- To choose words with the mouse, drag, also when you begin on one of these.
- On [help](#help)'s pages a click explains the part that it is at. The right button has the whole example, for your own line.

### By a letter, without the mouse

`Ctrl+Space` puts a letter beside all that can be clicked just now: what is named in the log, in your letters and on a page, and each row of the places. That letter clicks it. What was said last has `a`, and so on along the home row;
where there is more than one row of keys has, some have two letters. Any other key puts them away, and is not typed. What you were writing stays, as at a click. In a program's tab `Ctrl+Space` is the program's.

### A block is one thing

What stands together in a block belongs together. A click on it opens a card with all of its steps, each whole, and `Enter` runs them: **one after the other, until one goes wrong.** Of a long one you see the end before `Enter` counts.

- **For a shell** all of them go into one PowerShell, or [one bash](linux.md#the-terminal), in one tab, so a `cd` in the first counts for the second. Each is typed there as you saw it, and is entered only when it stands there just so. A step may have several rows, such as an `if` with its brackets.
- **What goes wrong stops it:** a program that ends with another code than 0, an error of PowerShell's, a line that it cannot read. The row under the tab says which step it was, the ones behind it are not run, and the shell stays, for you to go on in.
- **For WeaverOS** each is done as if you had typed it. In a block with both, each step goes where it is meant for, and the card says so before. A fence with a name, such as ` ```powershell `, is for the shell altogether.
- `1` to `9`, or a click on a step, takes that one alone, onto your line. `p` puts all of them there, one after the other.
- **If anything in it would have you read something else than it is, none of it can be clicked**, by the same rules as for a single line.

When all went well its tab closes by itself after some seconds, and the last thing it said stands over your line. Do something in the tab, and it stays.

**In a shell, `Escape` is enough when you are done:** where it stands at its prompt, nothing is typed and nothing runs, `Escape` ends it and you are back at your line. The row under the tab says so. While something runs, or a word stands there, `Escape` is the shell's own.
A shell whose prompt was replaced, as by some tools, does not tell WeaverOS where it stands: then nothing is guessed, and the row under it says which key ends the tab.

`shell <line>` is a word of its own: it types the line in PowerShell, or in your shell on Linux, in a tab, and leaves the last `Enter` to you. `shell` alone opens one.

## One thing whole

`show letter 174` has that letter on a page over the window, from its first row to its last: who wrote it, to whom, when and about what, with the one before and the one after it in the same talk. What is named in it
[can be clicked](#what-is-named-can-be-clicked), as anywhere.

It looks as it was meant: a heading, a list, a table, a block of commands, **bold** and `set apart`, by the signs that Markdown has for them. What WeaverOS does not know, or what is not whole, stays just as it was typed, so a
link shows where it leads. What can be clicked reads there exactly as it is run.

| Key | What it does |
|---|---|
| `Up`, `Down`, `Page Up`, `Page Down`, `Home`, `End` | through a long one |
| `Tab`, `Shift+Tab` | from one thing that is named in it to the next, and back |
| `Enter` | takes the one you stand on, as a click does: a command comes onto your line, a block shows its steps. Nothing runs by it |
| `b` and `n`, or `Left` and `Right` | the letter before it in this talk, and the next one |
| `r` | your answer: `post`, with whom and about what, stands on your line |
| `l` | all of this talk, as a list |
| `c` | copies it, as it was written |
| `Backspace`, `Escape` | back to what you had before; and away, to where you were |

A click on a letter in the [widget](#the-whole-screen) opens the same page. By the arrows you choose one there, and `Enter` opens it. So by the keys alone: `Enter` opens it, and where one thing is named in it, one more `Enter` takes that.

`Ctrl+F`, or `/` in the letters, has all of them with a line to type on, and only those stay that have the words: in what they say, who wrote them, about what, or their number. `Enter` opens one, `Backspace` is back at what you found.

`show last letter` is the last that came to you, and `show last letter from ada` hers. `show letters` lists them, the newest first, `show letters from ada` what went between you, and `show letters about realm` that talk.
`show` alone says what it can show. A sentence stays one: "show me what you did" goes to your agent.

## Alerts

An agent can mark a letter as an alert: something you have to know now, and not when you next look. Then a red button stands at the top of the terminal, in each of its windows, and pulses calmly: `1 alert · grace`. It covers nothing,
leaves the keyboard where it is and makes no sound. A click on it, or `Ctrl+Shift+A`, shows that letter whole, and with it the button is gone; the agent hears that you saw it, and when. A letter that you open in another way was seen as well; one that only stands in Letters was not. With more than
one the button shows the oldest first, and one that has waited for some minutes stands first in [Decisions](#decisions) too.

`alerts` lists those for you and those from you, each with when it was seen. While the terminal is put away nothing comes up. On Windows its sign stands in the taskbar then, lit and with the button's words, until you saw what waits; a click on it brings the terminal, as your hotkey does. On Linux there is none, and the button waits for you.

Whose alerts you see is yours to say: `alerts = ada, grace` in [your file](options.md). While you say nothing it is the agent that your sentences go to. Everybody else's alert is a letter like any other, and with `alerts = nobody` all are.

## The words

`help` has those you need first, `help get` says what one wants, `help all` has every one of them, and `F3` opens [help](#help). Most are the words of the agents' [guest tool](../kit/guest/README.md), whose page says what each does. These are the person's:

| You type | It does |
|---|---|
| `begin`, `apps`, `get`, `take`, `launch`, `close`, `back`, `drop` | [your applications](your-applications.md) |
| `tour`, `tour 4`, `tour restart` | [the house, shown](#the-tour): from where you were in it, or that room |
| `status`, `who`, `who <name>` | what runs, and how it is; who is here, and what one may say |
| `live <name>`, `live <name> <field> <value>`, `live <name> back` | [what an application keeps](#live), seen and changed while it runs |
| `show letter 174`, `show last letter`, `show letters from ada` | [one thing whole](#one-thing-whole), on a page over the window |
| `config`, `config <option>`, `config open` | [what you can set](options.md) |
| `theme`, `theme <name>`, `theme new <name>`, `theme open <name>` | [how it looks](themes.md) |
| `face`, `face <name>`, `keys`, `keys open` | [the whole screen](#the-whole-screen), and every key |
| `log`, `log find <words>`, `log follow`, `log note <words>`, `logs` | [the logs](#the-logs); with `--of me` before the words your own, with `--of root` what was done as root |
| `push`, `commit`, `commits`, `pulls` | [your repositories](git.md) |
| `needs`, `needs agents` | [what WeaverOS wants from outside](setup.md#what-it-wants-from-outside), and getting it |
| `run <program> ...`, `open <program> ...` | [a program](#programs-in-it), in a tab or in a window of its own |
| `open <name>`, `open <name> keep`, `open <name> back` | [the text that an application is made of](your-applications.md#open-it-and-change-it), to change it while it runs |
| `shell <line>`, `shell` | [a line for PowerShell](#what-is-named-can-be-clicked), typed there and not entered; or only a shell |
| `desk`, `desk-is <path>` | [your desk](#the-desk), and where it is |
| `add <name>`, `pass <name>`, `hold <agent>`, `hold all` | [agents](agents.md): let one in, also from another Windows account; turn one away |
| `prose-to <name>`, `share-log <name>`, `call-me <name>` | who plain words go to; who else may read your own log; another name for you |
| `start`, `stop`, `update`, `restart` | all of it: begin it, end it, put a [newer one](#a-newer-weaveros) in its place, begin it [anew](#anew-without-closing-anything) |
| `root` | [the host's own window](#root) |
| `send @<role> <Shape> field=value ...`, `ask` the same | a message of your own; `ask` waits for its answer |
| `clear`, `quit`, `quit now` | the window. `quit` ends nothing that still runs in a tab, and names it; `quit now` ends that too |

A file that you name without its whole path is looked for in WeaverOS's own folder.

## Help

`F3` opens help over the whole window, wherever you are, and goes back to where you were. When something stands on your line, it opens at that word, and at the
part of it that the caret is on.

Its first page asks what you want to be able to do. Type a few letters of it, or take one of the quests below. **A quest begins with a wish, and you make it true**
in a [practice room](room.md): a folder, a session and files of its own, which Windows keeps apart from yours. The page says what is wanted, and not what to type.
Any way that leads there is a right one, as only what is so in the room counts. `Ctrl+H` gives a hint, then the word, then the steps.
Under the room's line stands what `Enter` will do, as under your own.

- **Each part of a line has something to say.** Point at it with the mouse, or go from one to the next by `Left` and `Right`.
- `t` tries a step in the room, and `c` puts its line there for you to change first. The page says whether the same came out as it has.
- `Ctrl+N` begins the room anew. You can do nothing wrong in there.
- **While a caret stands somewhere, letters are typed.** `Escape` takes it away, and the letter beside a thing does it; `/` has the caret back.

What you know by a quest is kept, in one sentence, under "What you know". Some have a tool besides: a word of your own, which goes into your file only when you say
so, under the name you give it.

Under the quests stand every word and every key. The entry of a word says what each of its parts is, what comes of it, and what goes wrong most often. The quests and
entries are files in `help/`, and [its page](../help/README.md) says how one is written.

On Linux there is no practice room yet: a quest can be read there, and not done.

### The tour

`tour` shows you the house: seven rooms, ten minutes, and one game all the way through. In each room you do one thing with your own hands, and one sentence
says afterwards what that was. It stands beside the applications under `begin` as well, and on the first page of help.

- It goes on over the whole screen, in three rows at its foot. A line in them comes onto your prompt by a click. The game stands clear of your line and of those rows, on a small screen too, and
  goes back to its own size when you leave.
- **A room is done by what is so, and not by what you typed.** Then `Enter` goes on. `Right` passes a room by, `Escape` leaves the tour, and `tour` goes on where you were: also after `restart`,
  which is one of its rooms. Each means that only while nothing stands on your line.
- It is played in your own WeaverOS, with a game that comes from GitHub, after your yes. Without a network it says so, and waits.
- `Delete` in the last room takes away what the tour left, once you say yes: the game with its run, how the places stand, and the colours. A game that you had before stays.

There is no tour on Linux yet, as no program says there how the windows lie.

## The whole screen

`F11` puts the terminal over the whole screen it is on, and back to the strip; `Shift+F11` takes it to your next one. `full_screen = yes` and
`screen = 2` in [your file](options.md) have it so from the beginning. Your line is in the middle then, and in the places around it stands what you want to have in sight:

| Place | What stands in it |
|---|---|
| Decisions | [the talk](#decisions) with an agent of yours: what it asks you, what it has from you, and what came of it. A number opens one, a letter answers |
| Letters | what was written to you, the newest whole; `r` answers |
| Agents | who works for you and at what, and how the others ended |
| Status | the session, what is open and whether something is in trouble, who is here, and what your agent does now |
| Live | [what an open application keeps](#live), as it is now, each value of it under your hand |

Decisions, Agents and Status take most of that from a folder in which an agent keeps it, as `status.json` and `questions.json`: name it after `outbox =` in your file.
Without one they show what the session knows. What stands in those files is somebody's words, with a bar beside them, and does nothing by itself.
What WeaverOS asks you in its own window is counted there and decided only in that window.

### Windows over it

Over the whole screen the terminal lies below every other window, as the desktop of Windows does. A game that you open from it comes up over it and has the keys. A click in one of its places gives that the keys, and the game
stays in sight over it. An application's window comes up where it stood last, and the first time in the middle of the screen that you are on.

| What you do | What comes of it |
|---|---|
| the hotkey, while other programs lie over most of it | the terminal comes, with all windows of WeaverOS over it as they lay; what lay over them is behind it |
| the hotkey, while you see it | all of it goes out of sight together. A game stands still meanwhile, and goes on when you fetch it |
| the hotkey, in a game over the whole screen | the terminal comes over it; once more puts all away. `launch` with its name brings the game to the front again |
| `Alt+Tab` to the terminal, or a click on it in the taskbar | it comes in the same way |

What other programs have open is never moved, and what WeaverOS asks you lies over everything until you answer. On Linux your desktop says which window lies over which, and
the terminal is one like any other there.

### Decisions

First stands what waits for you, by what it is about; then what your agent has from you; then what was done since you looked last. The rest is one row, that a click or its number opens.

| Key, in one that is opened | What it does |
|---|---|
| `a`, `b` and on | answers. It stands there at once, and for six seconds `u` takes it back |
| `u`, later | another answer in the place of that one, for as long as nobody has heard it. Until you give it the first one stands, and `Escape` leaves it so |
| `n`, later | "not answered after all": the question is open again, and your agent hears of it, also when something was done already. For six seconds `u` lets the answer stand |
| `i`, `Enter`, or a click on the line under it | your own words, also to one that is over: then it is open again. `Enter` says them, `Escape` leaves them there |
| `m` | all of a long talk |

The row under your own words says what `Enter` will do with them. Words that end in `?` ask back, and the question stays open: it has `¿` before it, and you can answer it meanwhile. An answer says "heard" once your agent has it. What that raises is asked in the same place, under what
was said. While your keys are there no row changes its place: what is new comes in at the end.

A sentence that you type there by mistake answers nothing. It stands on the line for your own words, and wants `Enter` twice before it is said. One that begins with a small `i` is taken as your own words from its second letter on.

You need no session to answer. What you say is kept in `terminal\answers.jsonl`, and goes to your agent as a letter once there is one. [How an agent writes its side](agents.md#what-an-agent-asks-you-in-the-terminal) is a page for it.

### Live

`live garden` shows what the garden keeps, as it is now, in a place beside your line, and you go on typing at the line. A click there, or its number, has the keys go to it. A frame with the word *live* lies on the garden's own window as long as you look, in the colour that
[your theme](themes.md) has for what you had better look at. Both are drawn by WeaverOS, and nothing has to be built into an application for it: what it keeps over a restart has names, and those are what you see.

It has two parts where the application's maker gave names to what can be set of it. **How it is meant to be** comes first: how fast something grows, how large its letters are, each with a sentence what
it is for. **How far it has come** is all else that it keeps: how many cans, where the plants stand. An application whose maker named nothing has the second alone.

What stands in a box can be changed, and it counts at once in the application itself. Drag a number to the right for more and to the left for less, click in the box to write another, or go to it with the arrows:

| Key | What it does |
|---|---|
| `Right`, `Left` | one more, one less; with `Shift` by ten. The next of several, where a value has names. They open and close a group |
| `Enter` | a line to write another value on. `Escape` leaves it as it is |
| `Space` | yes and no |
| `b` | takes the change back. For something that you set and kept, it brings back what its maker meant |
| `k` | keeps it: it goes from the list, and is the application's own from then on, or yours where it is something that can be set |

**What can be set is yours as soon as you change it**, and says "not kept yet" until you press `k` or `b`. It is written into a small file of yours, one row for each thing that you want otherwise than its
maker meant it, once it was borne for some seconds. So it is still so after a restart and with a newer version, also when you forgot to keep it.

| You type | It does |
|---|---|
| `config garden` | lists all that can be set of the garden, with what counts now |
| `config garden letters` | says all about one |
| `config garden open` | opens your file, with a row for every one of them. What you save counts at once |
| `live garden give spring` | makes a small file of what is yours of it, to hand on. `live garden give spring letters grass` takes these two alone |
| `live garden lay` and a file | lays such a file on it. You can also drop the file on the garden's window |

**A file that is handed on** is text, and no program. It says of which application it is, and has a row for each thing. Laid on yours, each row is a change as if you had made it in `live`: held to what the application's
maker allows, marked "not kept yet", and taken back by `b`. A row that does not fit is left out, and said. The file has nothing in it of who made it.

The names of WeaverOS's own [options](options.md) come first: were an application called `sound`, `config sound` would be the option, and `live sound` the application.

**What you changed stands in the title**, "changed live: 2", until you take it back or keep it, also after a restart. `live` alone lists all of it, in any application, with when and by whom. A place that you close while
something stands that is no setting asks you which of the two it is to be, also while you [arrange](#the-whole-screen) them and in [a window of its own](#a-window-of-its-own). When the application has made something else of a value since, `b` says so first, and does it when you press it once more.

**A value that does not fit** is refused, and the row says why. The application itself may say what fits: one of these names, from 0 to 4, only to be read. Where it does not, "no limits are said for it" stands there, and
WeaverOS tries the value: when a [boxed](start.md#boxed-and-native) application falls by it, within the first seconds too, it has the value from before again and goes on. **A native one can take the whole session down that
way**, with every window, until that is back some seconds later. You are told so before the first change to each, but not where its maker said what fits a setting. A value may also be wrong without anything falling, and nobody can tell you that.

An agent hears which fields there are and of which kind. It hears no value, and changes none.

**The lines between places are dragged with the mouse.** Over one the pointer changes and the line lights up. `Escape` while you hold it leaves it as it was, and a double click gives what stands beside it
as much room on each side. Within eight pixels it comes to rest where it is in line with another line, or at a half or a third, and a line across the window shows that; `Alt` or `Ctrl` lets go of it, and
keys are never caught. In a window that is too small for all of them, places fold to their titles and open again when there is room; your line always keeps some. Nothing of that is written into your file.

**A line that you let go on another one is one with it.** From then on they move together, in a window of any size, and rings show where they meet while the mouse is on one of them. Dragged with `Alt` a line goes
by itself again. In the file both have `joint=1` behind their share, and two others would have `joint=2`.

**A place is moved by its title.** Drag it onto another one: near an edge it comes beside that, near the edge of the window beside all of them, and in the middle the two change places. What comes of it is shown
before you let go. A double click on a title has that place over the whole window, and back.

**Each title ends in four signs, as a window's does.** They are faint until the mouse is over the title, and plain buttons with `F2`. Where a place is too narrow for them, its name goes first, and they come with the mouse.

| Sign | Key | What it does |
|---|---|---|
| settings | `Alt+Shift+O` | what can be set of this place, in its own room; once more, and its rows are back. At your line it says what `config` says |
| minimise | `Alt+Shift+M` | into the bar at the foot. What is beside it has the room meanwhile |
| maximise | `Alt+Enter` | over all of the window, and back |
| close | `Alt+Shift+W` | out of the window. `Alt+Shift+Z` has it back |

**The bar at the foot** is always there over the whole screen. Its `+` has the places that you do not have yet, to be dragged in. In it stands what is minimised, and each [window of its own](#a-window-of-its-own) that is open. A click brings it back, or to the front; a click on the one in front minimises it. Its number stays
the same whether it is up or down, so `Alt+2` brings back what was `Alt+2`. A place comes back to just where it was, whatever you moved meanwhile, with what was chosen in it and what you had half written there. The strip has a bar only while something is in it.

The place where you type has settings and maximise, and neither of the others.

**`F4` takes hold of all of it.** The window draws in a little, its frame changes its colour, and the top says `MAKING EDITS`. Then

- a place is dragged from anywhere in it, and what can stand in one is dragged in from the row below, or put in by `r` and `b`;
- a click, an arrow, a number or `Tab` chooses a place or a line, and the row below says what can be done with that one: its options, something else there, taking it out;
- `Shift` with an arrow moves the place, and an arrow the line, with `Shift` by one pixel;
- `j` makes a line one with the nearest that it can be in line with, and takes them apart;
- the list beside a place that is chosen says what it is made of, and a click on a row or on the thing itself gives it [another colour](themes.md#change-a-colour-where-you-see-it), there alone or everywhere;
- `z` takes back and `y` does again, `0` has all as it was when you came in, and `F4` or `Escape` leaves.

The place where you type stays, whatever you do: it is not taken, closed or covered, and the others are put around it.

**The keys are at one place at a time**, and the title of that one has a bright line. `Alt+1` and on goes to a place by its number, `Alt` with an arrow to the one beside it, a click
too, and `Escape` back to your line. In a place `o` has its options, `w` puts something else there, and `x` closes it.

**A click on a row does the one thing that it is for**, and so does `Enter` on the row that you chose. `Up` and `Down` choose, and nothing happens by that. A click never answers, sends or
deletes anything, but for a button that says so.

| In | A click on a row |
|---|---|
| Letters | has that letter [whole](#one-thing-whole) on a page |
| Agents | shows what that one is at, or what you wrote to each other |
| Decisions | opens it, with its answers |
| Status | brings that application to the front, also from where it was put away |
| Live | shows what can be done with that value. In the box that has it a click writes another one there, or makes a yes a no |
| [Help](#help) | opens that quest or that word |

**The right button on a row, or `F10` on the one that you chose, has all that it can do**, each with the key beside it that does the same, and under that what the place itself can do. So no key has to be known before.
In a program's tab `F10` is the program's.

| Key | What it does |
|---|---|
| `Alt+Shift+Plus`, `Alt+Shift+Minus` | another place to the right of this one, or under it |
| `Alt+Shift` with an arrow | moves the line between two places by a few pixels, and goes on while it is held |
| `Alt+Shift+Z`, `Alt+Shift+Y` | takes back the last change of all this, and does it again. The top of the window says which that was; and after each change it says for a moment what was done, and this key. `Ctrl+Z` stays your line's |
| `F2` | buttons, or rows with the same marks on them: the same places, and nothing is lost |
| `F1` | asks what you would have otherwise. It is kept in `terminal\otherwise` with a picture of this window alone, and your agent gets it as a letter |

`face` lists six ways to split the screen, and `face quiet` takes one. Until you arrange it yourself, Letters, Decisions and Agents are there once an agent can write to you, and before that only your line and Status. What you change is written into `terminal\faces\full.txt`, and `strip.txt` for the strip, which can be split
as well. You can write there yourself: each row is a place, what stands deeper is in it, and what is wrong is said by its row as you save.

```text
split across 27
  decisions  first=old
  split down 42
    letters
    you
```

`minimised=yes` behind a place has it in the bar.

### A window of its own

With three screens, Decisions can stand large on the left one all day while you type in the middle. `Alt+Shift+Enter` takes the place that has the keys out into a window of its own; the same
key there brings it back to where it was, and so does closing that window. With buttons shown, each place has one for it.

| Key, in that window | What it does |
|---|---|
| `F11` | the whole screen for this window, and back |
| `Shift+F11` | takes it to your next screen |
| `Escape` | goes to your line, which stays in the first window, unless that is put away |
| `Alt+1` and on | goes to a place by its number, in whichever window it stands |

**It goes on while the terminal is put away.** What comes in stands in it at once, and keys and clicks do there what they always do. Nothing that comes in brings the terminal up. What you ask for there, and is to be seen in the first window alone, does: a click
on a command or on an alert, `Alt+1`, help, a tab, or `Alt+Shift+Enter`, which takes the place back there. `Escape` and closing the window bring nothing. A letter counts as read once somebody can see it here: when the terminal is up, or while Letters stands in a window that is in sight. Over the whole screen the terminal takes its windows along when
it goes, and brings them with it.

Its title has the same four signs. Minimised it goes into the first window's bar, and comes back in its window, where that stood. In a window of its own `x` takes the place away with its window. `Alt+Shift+Z` brings it back, in its window, where that stood; it takes back as well that a place went out or came home.

A window that you move by hand comes to rest at the edges and the middle of a screen and at your other windows; hold `Alt` and it goes where you like. It is kept with the places,
through `restart` too, in hundredths of its screen, so that it is right on a screen of another size:

```text
split across 27
  decisions  window=2
  split down 42
    letters
    you

window 2  screen=3  full=yes  letters=20
```

A screen is known by its monitor. While that one is not there, what stood on it stands in the first window, where it was; once it is there again, so is the window.
On Linux with Wayland no program may place its own window: there the desktop says where it opens.

`keys` says every key there is. `keys open` opens the file in which you give any of them another one. In a program's tab a key without `Ctrl` or `Alt` is the program's; with
`Ctrl+Shift` before it, as `Ctrl+Shift+F11`, it is the terminal's.

## Programs in it

`run cmd`, `run python`, `run wsl -e htop`: a text program runs in a tab, and has the whole window below the top row. It begins in your own folder. One that only says
something and ends, such as `run ipconfig`, gets no tab: what it said stands among your answers.

The top row is the terminal's, and no program can draw there. It says **YOU** when the keys are yours, and
**PROGRAM** when they go to the one whose name is in brackets. Then every key is the program's, except these:

| Key | What it does |
|---|---|
| `Ctrl+Tab`, with `Shift` the other way | the next tab; you are one of them |
| `Ctrl+Shift+D` | to [the desk](#the-desk), and back |
| `Ctrl+Shift+A` | shows what an agent [calls you for](#alerts) |
| `Ctrl+Shift+W` | ends the program, and all it started |
| `Ctrl+Shift+C`, `Ctrl+V` | copies what you chose with the mouse; pastes |
| `Shift+PageUp`, `Shift+PageDown`, the wheel | back through what it wrote |
| `Ctrl+Alt+W` | hides the terminal; the program goes on |

When a program asks for the mouse, the mouse is its own; hold `Shift` to choose words all the same. A program
that has ended leaves its last screen, and `Enter` closes the tab.

`open` does the same in a window of its own. That window is another process: it stays when the terminal is
closed, and what goes wrong in one takes no other down.

Tabs go on while the session is stopped, started or updated, and end with the terminal. A program in one is no guest of the session: it speaks to it only
as any other program does, by a guest's name and secret.

## The desk

The desk is a program that shows what waits for you, and in which you pick things by a letter. `desk` opens it, and
`Ctrl+Shift+D` goes there and back, from any tab. Where it is you say once, by `desk-is C:\src\desk\desk.py`, which writes it
into `settings.json`. When somebody else can write in its folder, the row says who before you press Enter: they can change what
it does, and it runs as you. That is said once, and again when anything about the folder's rights is another.

**A line that you pick there comes to your prompt.** Whose it is stands before it, and what Enter would do under it:

```text
you, from vision by the desk > take C:\Users\ada\field.zip
puts in the application that is in C:\Users\ada\field.zip   you are asked before one that is new here runs; `drop` takes it out again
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

`restart` ends the session and the terminal, and begins both again, in two or three seconds. What was open comes back with what it kept, agents that were connected come in again by themselves,
and the terminal has all that was on it, the line you were typing too. The newest build of each runs from then on.

- When something still runs in a tab, `restart` names it and does nothing. `restart now` ends it.
- When the session gives no answer, as one does in which a loop never ends, `restart` says so after ten seconds and does
  nothing. `restart now` ends that session too, and begins it with what was kept, up to 15 seconds old.
- When the newer terminal does not open, the one you have goes on, and says why.
- After `update`, a newer terminal opens in the same way by itself, unless something runs in a tab.
- A window that is open while a newer one is built says so once. A word that it does not know is not sent as a letter from then on, as the newer one may know it: `Tab` puts `restart` there.

## A newer WeaverOS

`update` and `Enter` ask what there is that is newer. A WeaverOS that was installed asks GitHub, and its installer puts the newer one into its place: the page `README.md` in its folder says more. The rest of this is about a clone.

In a clone, `update` and `Enter` show what there is that is newer. Another `Enter` has it. It comes into your clone and is built, WeaverOS asks you once, about its core, and the newer terminal
opens by itself. You can go on meanwhile: the row at the top says how far it is.

| It looks in | What lies there |
|---|---|
| the folder of an agent of yours, which `outbox` names in [your file](options.md) | `next/ready.bundle`, a Git bundle with a branch `ready` |
| the web | the main branch of the repository that your clone came from |
| your own folder | what was changed or pulled since it was last built |
| back | the WeaverOS that you had before the last step |

The newest stands first and is chosen. `Space` shows all that is new in it: the rows of its `CHANGELOG.md` that yours does not have, as New, Better and Mended, also over several versions. With nothing newer anywhere it says that, and `Enter` only looks again. A place that cannot be reached says so and holds up no other.

- **It says so by itself, in one word:** when an agent has laid something newer into that folder, "a newer WeaverOS: `update`" stands beside your name at the top, until you have looked. The web is asked only when you type
  `update`, unless you said yes to that at the first start. That is `newer_from_web = yes` in your file, and asks at most four times a day.
- **Nothing comes by itself.** Before your `Enter` nothing is changed in your files, built or put in. What comes is what stood there when you pressed it, whatever lies there by then.
- **It runs with your own rights once you have it**, whoever wrote it, an agent too.
- **Which page on the web that is, you choose** with your clone. Where it is WeaverOS's own, and another account on GitHub has it by now, `update` says so beside what is new there.
- **It only goes forward.** Not over what you changed and put into no commit, not when you have commits that it does not know, and not with another Loom or Zengine than it was made with. It says which of these it is.
- **When it does not build**, or you do not allow the core, what runs goes on. `update back` takes your clone back to where it was.
- `update from ada`, by the name of your agent, and `update from github` have what is newer there without the page. `update <words>` builds what lies in your folder, with these words as the reason.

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

An alias is a line of yours under a name of yours:

| You type | It does |
|---|---|
| `alias tidy = move garden back` | from now on `tidy` stands for that line. Is there one by that name, its line is said, so that you can have it back |
| `alias trace {n} = notes --since {n}` | the same with a place in it, for a word that you give it each time: `trace 40` |
| `alias key Ctrl+L = who` | puts the line on a key |
| `alias`, `alias tidy` | lists them, or shows one and what it comes down to |
| `alias drop tidy` | takes it out again |

The row below says what will be, before Enter. What would not do is said there too, and writes nothing: a name that is a word of WeaverOS's own, a line
that is no command, an alias that leads back to itself. An alias does nothing by itself: what its line would ask you, it asks you.

They stand in `terminal\aliases.txt` in `%USERPROFILE%\.weaveros`. That file is yours to write in, one row each, and read again when you save it. `alias` writes the one row, and leaves all others and your
remarks as they are:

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

## The logs

`log` shows the last of it among your answers. `logs` opens all of it in a tab, `open logs` in a window, and `logs lock` shows the entries with that word in them; these take Python.
The bar on top says whose log it is: blue is the shared one, yellow is your own, red is root's, and `Tab` goes from one to the next. `Enter` opens an entry whole, `/` finds words or `#12`, `n` writes a line, and `f` follows what comes.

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
  own](agents.md#an-agent-with-a-windows-account-of-its-own).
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
