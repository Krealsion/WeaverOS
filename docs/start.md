# Starting out

## Summary

This guide takes you from a session that has just started to a window of your own in it, changed while
it runs, and to an agent that builds there beside you. It assumes that WeaverOS runs, as
[its front page](../README.md) says, that you called yourself `ada` in
[the terminal](terminal.md), and that you have written a little C++. For the shortest way to an application, which an agent takes too, read [`AGENTS.md`](../AGENTS.md) in place of this.
**Your clone** is the folder with `weaveros.py` in it: where the installer for builders brought the source, that is `source\WeaverOS` in WeaverOS's own. You build a piece in a PowerShell window
or in your editor; what you say to the session, you type in the terminal.

## What is running

Opening the terminal starts two programs, and so does `start` in it. The **session** is where everything you load lives. The
**[keeper](keeper.md)**, a small program with no window, starts the session, starts it again when it ends, and writes down each
time in `keeper.log`. Both work in the session's home, `%USERPROFILE%\.weaveros\session`:

| File | What it holds |
|---|---|
| `session.log` | the shared log: what happened, and what agents noted in it for each other |
| `private` | your own log: what you typed in the terminal, what came of it, and letters to you |
| `keeper.log` | each time it started and ended, and what brought it down |
| `guests.json` | who may come in, each with a secret of their own, and who of them is a person |
| `loom-authority.json` | what you decided may run |
| `pieces.json` | what is loaded, and comes back at each start |
| `apps` | [the applications](your-applications.md) that are installed, each version in a folder of its own |
| `held`, `saves`, `store`, `mail` | what each piece keeps, and the letters |

Beside it, `config.txt` has [what you set](options.md), and `session.decisions.json` says whom you hold and what you denied, so that an older copy of the
home, put back, does not undo either. A program that runs as you can still change that file.

Two words come back everywhere. A **piece** is something with a window. A **weave** has none, and does
something for the others.

## Your first piece

A piece is a small game to Zengine: a class with what it shows and what it keeps. `python weaveros.py new mine`, in your
clone, makes a folder with one in it, `python weaveros.py make mine` builds it for [the box](#boxed-and-native) and says how it is loaded, and
[`needs applications`](needs.md) gets what that takes, which is no Visual Studio. To see what is in such a folder, make this one
by hand: next to your clone of WeaverOS, with these two files in it.

`counter.cpp`:

```cpp
#include <zengine.hpp>
using namespace zen;

class Counter : public GameState {
public:
  int count = 0;
  ZEN_KEEP(count);

  static Window window() { return {.title = "Counter", .width = 480, .height = 270}; }

  Counter() {
    root.add<Text>("Count: {}", &count).text_size(32).pin(Spot::Middle, {0, -30});
    root.add<Button>("Count one more").pin(Spot::Middle, {0, 40}).on_click([this] { ++count; });
  }
};

ZEN_GAME(Counter)
```

`CMakeLists.txt`, with the folder of your clone in the line that begins `set(WEAVEROS`:

```cmake
cmake_minimum_required(VERSION 3.28...4.2)
project(counter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(WEAVEROS "${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS")
add_subdirectory("${WEAVEROS}" weaveros EXCLUDE_FROM_ALL)

living_add_piece(counter counter.cpp)
```

Build it, and load it:

```powershell
cmake -S . -B build
```
```powershell
cmake --build build --config Release --target counter
```

The first build makes Loom and Zengine too, and takes a minute or two. Another piece in the same project is one more
`living_add_piece` line, and finds both built.

Then, in the terminal, with the folder you made in the path:

```text
load counter C:\src\counter\build\Release\counter.dll --watch
```

The answer says that it waits for the person, who is you, and a dialog comes up: this build of `counter`, that it is
[native](#boxed-and-native), who loads it, and three answers. **Allow this build** runs these bytes and asks again for others. **Allow its
rebuilds** also runs whatever else you, as `ada`, load as `counter` in the next day, which is what you
want while you are making something; what another guest puts there is asked about all the same. **Deny**
refuses it, now and later. (What you put in by `get` or `take` is asked about [in fewer words](your-applications.md#what-the-window-asks-you), and has this behind "More about it".) Choose the second, and the window opens. An answer is about what the dialog says and
nothing else: what was put in the file's place while you read is asked about after it, and the rebuilds of a boxed one
are boxed.

## Change it while it runs

Count to three. Then write `"Counted: {}"` in the source in place of `"Count: {}"`, and build again:

```powershell
cmake --build build --config Release --target counter
```

`--watch` means that the session looks for a new build, so the window says `Counted: 3` a moment later.
What `ZEN_KEEP` names goes on through new code, through a restart of the session and through a restart
of the machine. [Keeping state](https://github.com/Krealsion/Zengine/blob/main/docs/keeping-state.md)
says what can be kept.

When something goes wrong, `notes counter` says what.

A [test](https://github.com/Krealsion/Zengine/blob/main/docs/testing-a-game.md) plays the piece without a window. Two more
lines in `CMakeLists.txt` make one of a `test.cpp`:

```cmake
enable_testing()
zen_add_test(test-counter test.cpp)
```

Build the target `test-counter`, and `ctest --test-dir build -C Release` runs it.

## Where a piece differs from a game

[Zengine's guides](https://github.com/Krealsion/Zengine/blob/main/docs/README.md) (also beside your clone, in `zengine\docs`, where the installer brought that) hold for a piece as they do for a
game, but for this:

| A game | A piece |
|---|---|
| has its pictures and sounds in `assets`, beside `CMakeLists.txt` | has them there too, and you name the folder as you load it, as the line does that `new` says: `load counter C:\src\counter\build\Release\counter.dll --watch --assets C:\src\counter\assets` |
| shows a picture, and plays a sound, anew when you save it | does so within a second when it is loaded with `--watch`; without, after `reload counter` |
| has the workbench, on F1 | has none; `drive counter pause` stops it, and `play`, `step` and `again` in that place do what they do there |
| ends with `exit()` | is paused by it; `drive counter again` begins it anew, and `close counter` closes it |
| has its saves in `%APPDATA%\Zengine` | has them in the session's home, in `saves\counter` |
| brings the weaves it speaks with, by `WEAVES` | finds them in the session: `load-weave riddler C:\src\riddles\build\Release\riddler.dll riddler`, before the piece, as what is said to a role that nobody holds is lost |

## Boxed and native

What you just built is **native**: a program in the session, which can do on your PC whatever you can. That is right for
your own work. For what somebody else made there is the other kind, a **boxed** piece. It runs in Loom's box, and can
reach no network, start no program and read no file. It is handed those of one folder: `assets` beside it, which is its
own, or another that the dialog names before you say yes. The first line of the dialog says which of the two kinds it
asks about, and `who counter` says it later.

| | Native, `counter.dll` | Boxed, `counter.wasm` |
|---|---|---|
| Can reach | all that you can | its window, its sounds, its own files and saves |
| May say on the session's bus | anything, until root narrows it | what its window needs, until root gives it more |
| When it faults | the session goes down with it, and comes back | it alone begins again, with what it kept |
| Is for | your own work | what you hand to others, and take from them |

A boxed piece is the same source. This is what it has to do without:

- **Files.** It is given what is in its `assets` as it begins, and with `--watch` whenever one of them is saved, 8 MB at
  most; pictures and sounds do not count. That is the folder beside it, or the one that `--assets` names: then the dialog
  says which, and another one is asked about anew. Your yes is for the folder, whatever is in it later. A link that is put
  in its place leads to nothing. It keeps things with `ZEN_KEEP`, `ZEN_REMEMBER` and saves, 4 MB of those. With an `std::ifstream` or the like in its source it is
  not loaded at all: it `imports what a box never grants`, says the refusal.
- **Windows' fonts.** It has the one Zengine carries, and those in its `assets`.
- **The PC's clock.** `std::chrono::system_clock::now()` is a fault there. The day and the time to the minute are in
  [`wall_clock`](https://github.com/Krealsion/Zengine/blob/main/docs/reference/game-state.md#the-clock-on-the-wall), which every state has, native too: the
  session tells it, by your PC's own zone, though not what that is called. For time that goes by, count `dt`.
- **Much time or memory.** An update may take 200 million instructions, some tens of milliseconds, and all of it 64 MB. What
  takes longer, such as making a world, is done in parts. One that goes over is ended there, as by a fault; after the fifth
  it stands still until you `reload` it. So does one that holds up all the others.
- **Threads, the network, other programs.**
- **A window without a frame, on top of all others, or with a hotkey.** You can give it that [as root](terminal.md#root):
  `allow counter zengine.WindowWays v1 -> role zengine.screen`.
- **The clipboard**, but for the two seconds after you press something in its window.

A library that a piece stands on goes after `PARTS`, as in `living_add_piece(counter counter.cpp PARTS tally)`, where `tally` is
a static library made before it. The native piece links it, and the boxed one is given its sources. What a library is
compiled with, such as a definition, does not reach the box, and CMake says so.

Its window's title begins with its name and `boxed`, so that no such window passes for something else.

## Stand on somebody's library

A library in a repository of its own is named in `stands-on.json`, beside your `CMakeLists.txt`: where it is, and the one
commit of it that you built with. A branch or a tag will not do, as it may be another tomorrow.

```json
{
  "form": 1,
  "name": "counter",
  "on": {
    "tally": {"repo": "https://github.com/ada/tally.git", "ref": "0123456789abcdef0123456789abcdef01234567"}
  }
}
```

```cmake
add_subdirectory("${WEAVEROS}" weaveros EXCLUDE_FROM_ALL)
weaveros_stands_on()
living_add_piece(counter counter.cpp PARTS tally)
```

The second line fetches it into your build folder and adds it, and what it stands on in turn, by its own
`stands-on.json`. So name only what you use yourself, and leave the rest to it. Zengine and Loom come with WeaverOS, for the
session that you build for, and are not fetched again.

- **When two want one thing at different commits**, the one that has the other in it is taken, and CMake says so. Where neither
  has, it says who wants which, and builds nothing. Name it yourself then, at a commit that both can do with.
- **From where:** your own file may name any address that Git takes, a folder too. A library's may name one that begins with
  `https://`, and nothing else.
- **To work on a library and your piece at once**, write `stands-on.local.json` beside the other, which stays yours when Git is
  told to leave it alone: `{"on": {"tally": {"path": "../tally"}}}`. That folder is used as it stands.

## Hand a piece to somebody

Who has WeaverOS need not build what you made, and need not trust you with their PC when it is boxed. Say in
`CMakeLists.txt` what it is and where its source is, which the licence of what is in it entitles them to:

```cmake
living_add_piece(counter counter.cpp ABOUT "It counts." SOURCE "https://github.com/you/counter")
```

In your clone, with the folder of the piece:

```powershell
python weaveros.py make ..\counter
```

The box takes a compiler of its own, the wasi-sdk, and [`needs applications`](needs.md) gets it; nothing else that compiles is wanted. This
makes `build-boxed\pieces\counter.zip`: the boxed piece, its assets, and the licences of all that is in it. With `--native` the .zip,
in `build-native\pieces`, has the native one in it. In a build of your own, `-DLIVING_WASI_SDK=<its folder>` makes both kinds side by
side; a wasi-sdk 34 may lie in [WSL](https://learn.microsoft.com/windows/wsl/install), as `wsl:/home/ada/wasi-sdk-34.0-x86_64-linux`;
the target is `counter-zip`, and `NATIVE` at the end of `living_add_piece` puts both into the .zip.

**Try it before you hand it out:** by hand, with the `load` line that `make` says, and by one line that tries what is easily
forgotten. That has a session of its own beside yours, and says whether the piece begins, shows what you say it shows, does
what a player does with it, and keeps it through new code and a restart. `--assets` names the piece's folder if it has any, and
`--native` its library, which has to go on where the boxed one was. In your clone:

```powershell
python kit/checks/try_piece.py counter ..\counter\build-boxed\pieces\counter.wasm --says "Count: 0" --do "click:Count one more" --then "Count: 1"
```

Whoever gets it types, in their terminal:

```text
take "C:\Users\sam\Downloads\counter.zip"
```

The session unpacks it into its own home and asks them before it runs, as it asks about anything new. From then on it is one of
[their applications](your-applications.md): a newer one is taken the same way, and goes on with what the one before kept. The piece has to be
built with a Zengine that says the same messages as the one in their session. That of the same WeaverOS does, and an older one
for as long as no message is changed; where it does not, the piece is not put in, and `take` or `notes counter` says so.

Its version is that of your `project` line, `project(counter VERSION 1.1 LANGUAGES CXX)`, or what you write after `VERSION` in
`living_add_piece`. Give each one you hand out another: it is what they read when an upgrade asks them.

`take` says whether it is boxed. **A native one is a program**, and can do on their PC what they can, so they should take
one only from somebody they trust.

## Have the source of one

To change an application that is there already, or to build one that has no release yet:

```powershell
python weaveros.py source realm
```

`realm` is a name of the list that comes with WeaverOS; an address like `https://github.com/ada/garden` does as well. It looks at the
repository, and at each library that it stands on and that those stand on in turn, and shows all of it before anything is there: which commit of
what, from where, and to which folder. Say `y`, and the application is beside this clone, on its branch, for you to work on. The libraries
are in `stands-on` there, a folder for each commit, once for all that stand on it. At the end it says the line that builds it, `python weaveros.py make ..\realm`, which fetches nothing any more.

- **Fetching runs nothing of it. Building does**: a `CMakeLists.txt` is a program, and can do what you can. Build what you know the makers of.
- **`--show`** ends after it has said what it would be. **`python weaveros.py source ..\realm`** looks at a folder that you have: after a
  `git pull` it fetches what that wants now, and what is there is not fetched again, so that it goes without a network too.
- **You work on a library and a game at once?** Write `stands-on.local.json` beside the game's `CMakeLists.txt`. Git leaves it alone, and
  the folder it names is used as it stands: `{"on": {"zengine-parts": {"path": "../zengine-parts"}}}`
- **Two that want different commits of one library** get the later one, if it has the other in it, and it says so. If neither has, nothing is fetched, and
  you read who wants which.

## Let an agent in

An agent is a guest like you, with a name of its own. In the terminal:

```text
add grace
```

The session lets it in from then on, without a restart.

If the agent runs in Claude Code, register the session's tools there once, in PowerShell, from the folder you
start that agent in, with the path of your own clone:

```powershell
claude mcp add --scope local weaveros -- python C:\src\WeaverOS\kit\mcp\loom_mcp.py --as grace
```

It then has three tools: `send`, one line for everything the guest tool does and more; `context`, to
find its place again; and `inbox`, for letters. [The harness's page](../kit/mcp/README.md) lists the
lines. Ask it to read [AGENTS.md](../AGENTS.md) first.

An agent can load a piece, press its buttons and read what it shows. It cannot answer your dialog.

### An agent with a Windows account of its own

Everything that runs as you can read your files, your own log and the other agents' secrets. An agent whose
files the others are not to read, or that is not to read yours, runs under another Windows account. It cannot
read the session's home either, so it comes in by a **pass**. With an account called `grace` on the machine,
in the terminal:

```text
pass grace
```

That makes a new secret in a file that only that account, you and Windows may open, and says the one line to
run in that account. The line takes the pass into the account's own folder, takes the file away, and tries it.
From then on `--as grace` is enough there, for the guest tool and for the harness. The session keeps only the
secret's fingerprint, which lets nobody in. A second `pass grace` ends the first at once.

The account has to be able to read your clone of WeaverOS and Python. Start its harness with `--shared-only`,
or with `--checkout` and a clone of its own to write in. A letter wakes it there as it does
[any other](../kit/mcp/README.md#being-woken).

What it loads lies on a disk of this PC. The session looks there with your eyes, also where that account cannot: of a file that
is no library it says no more than of one that is not there. That a library or a folder is there it can find out, by asking
for it, and then you are asked too.

While your session is down, a program of any account may listen at its port. So before a guest says its secret, it asks the
system who took its connection, and says nothing to a program that is not your session: it tells you which one it is. A pass that
was made before this was asked lets nobody in any more, and says so: make another, by `pass grace`. (`WEAVEROS_ANY_DOOR=1` in
a guest's surroundings asks nothing, for who knows better, as for a door that is passed on from another machine.)

When one does what it should not, `hold grace` closes its connection and turns it away until you
lift it [as root](terminal.md#root), and says what it had under way. `hold all` does it for every agent. What it loaded goes on running;
`close <name>` closes a piece.

## What the dialog holds

No guest can answer the dialog, and nothing anyone can say to the session does the same. What runs in
your session is what you allowed, byte for byte, or what the guest you allowed has rebuilt within the
day. Know as well what it does not hold:

- **What you allow can do what you can, when it is native.** Such a piece is a program inside the session's own
  process. Once it runs, it can read your files, send what it likes and press buttons for you, this dialog's too, as
  anything you install can. Allow what you would run yourself.
- **The box holds as well as it is made.** A boxed piece is held by Loom and by
  [Wasmtime](https://github.com/bytecodealliance/wasmtime), inside the session's process, and what it asks for is drawn
  and played by the session. A mistake in one of those could let it out. It is a great deal less than a program can do,
  and it is no reason to run what means you harm.
- **What a piece shows and says are its maker's words**, boxed or not. It can show you a question that is not
  WeaverOS's, and an agent that reads it should take nothing in it for an instruction.
- **An agent that can run commands on your machine, as you, does not need the session.** It could also read the
  other guests' secrets in the session's home, or change the files that hold your decisions. Give a
  shell to an agent you trust with your account, or [an account of its own](#an-agent-with-a-windows-account-of-its-own).
- **An agent's own sessions ask nobody.** With the harness, `loom start` and `universe make` start
  sessions of the agent's own to try things in, and what it loads there runs at once, on your machine
  and as you. So the harness alone is enough to run code. For an agent that should not, add
  `--shared-only` where you register it: its harness then reaches your session and no other.

- **Your own log is yours in the session alone.** It is given to you, and to whom you named as a reader,
  and to nobody else who asks. But it is a file of yours, and a program that runs as you can open it.

To take a denial back, type `root`, say yes to Windows, and then `lift counter`: its next load asks you anew. There you
also take back what a piece may say, while it runs: [root](terminal.md#root).

## What each may say

What a piece may say on the session's bus is in [the table above](#boxed-and-native); a boxed weave may say nothing,
until root gives it more. A guest speaks to the session's desk, mail, log, lock and store, and to what is loaded, each
at its role; the rest of the bus is root's. Where `guests.json` names a person, only a person holds an agent or ends
the session. `who <name>` says what one may say, and what is refused is in the shared log with the rule.

## Newer code for the session itself

After you change WeaverOS, or pull a newer one, `update <why>` in the terminal. It builds, and puts the new core in the
running session's place, once you allow it. A new terminal is built too, and opens over the one you have, with all that
was on it; when something runs in a tab, `restart now` does that later. `restart` by itself begins the session and the
terminal [anew](terminal.md#anew-without-closing-anything), with nothing to stop or to open by hand. The program to
open is always `build\weaveros\weaveros.exe`. Every piece closes and comes back with what it kept. What a piece holds and does not keep, such as an open file, is gone,
and one that was paused goes on, as after a restart. The new core takes over whenever you allow it, also hours later; leave the
terminal open until then, as it puts the program in for the next start as well. A core that cannot be loaded gives way to the one before it, and one you deny
never runs.

## When something goes down

A fault in a boxed piece is its own: it begins again, with what it kept, and `notes` says so. One in a native piece takes
the session down with all the others in it: every window goes, and the terminal says `the session closed its door`. The
keeper starts it again within seconds, the terminal names the piece that did it, and
everything comes back with what it kept, up to fifteen seconds old. A piece that does it twice within an
hour is left out until its code is another; `status` names it. Mend it and build it, and with `--watch`
it comes back by itself; without, `reload counter` brings it back, and `unload counter` forgets it.

A native piece can also stand still, as in a loop that never ends. Then every window does, and `status` gets no answer.
Mend the loop and build first, as the piece would do it again. Then type `restart now`: it ends such a session, and
begins it anew with what was kept. A boxed piece that takes too long is ended by the box, and holds up nobody.

A virus scanner may take the keeper away, as one does with programs it does not know. The session goes on, and nobody would
start it again. The terminal says so, and `start` puts the keeper back. When it goes again, look in Windows Security under
"Protection history": there you see what was taken, and can bring it back.

## Closing summary

You should now be able to do the following:

- Start and stop the session, and find out why it ended.
- Load a piece, and say what each answer in the dialog allows.
- Change a piece while it runs, and say what of it goes on.
- Say what a boxed piece cannot do, and when a native one is right.
- Hand a piece to somebody who builds nothing, and put in one of theirs.
- Have the source of an application with what it stands on, and say when code of it begins to run.
- Let an agent in, hold it, and say what the dialog does not protect you from.
- Say what happens to a piece that crashes, and how it comes back.

Where one of these is not clear, its section above is the place to read again.
