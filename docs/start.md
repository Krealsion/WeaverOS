# Starting out

## Summary

This guide takes you from a session that has just started to a window of your own in it, changed while
it runs, and to an agent that builds there beside you. It assumes you have set WeaverOS up as
[the front page](../README.md#set-it-up) says, that you came in as `ada`, and that you have written a
little C++.

## What is running

`python weaveros.py start` starts two programs. The **session** is where everything you load lives. The
**keeper** starts the session, starts it again when it ends, and writes down each time in
`keeper.log`. Both work in the session's home, `%USERPROFILE%\.weaveros\session`:

| File | What it holds |
|---|---|
| `session.log` | what the session said, and what went wrong |
| `keeper.log` | each time it started and ended, and what brought it down |
| `guests.json` | who may come in, each with a secret of their own |
| `loom-authority.json` | what you decided may run |
| `pieces.json` | what is loaded, and comes back at each start |
| `held`, `saves`, `store`, `mail` | what each piece keeps, and the letters |

Two words come back everywhere. A **piece** is something with a window. A **weave** has none, and does
something for the others.

## Your first piece

A piece is a small game to Zengine: a class with what it shows and what it keeps. Make a folder next to
your clone of WeaverOS, with these two files in it.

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
cmake_minimum_required(VERSION 4.2)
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
```powershell
python ..\WeaverOS\kit\guest\guest.py --as ada load counter build\Release\counter.dll --watch
```

The answer says that it waits for you, and a dialog comes up: this build of `counter`, who loads it,
and three answers. **Allow this build** runs these bytes and asks again for others. **Allow its
rebuilds** also runs whatever else you, as `ada`, load as `counter` in the next day, which is what you
want while you are making something; what another guest puts there is asked about all the same. **Deny**
refuses it, now and later. Choose the second, and the window opens.

## Change it while it runs

Count to three. Then write `"Counted: {}"` in the source in place of `"Count: {}"`, and build again:

```powershell
cmake --build build --config Release --target counter
```

`--watch` means that the session looks for a new build, so the window says `Counted: 3` a moment later.
What `ZEN_KEEP` names goes on through new code, through a restart of the session and through a restart
of the machine. [Keeping state](https://github.com/Krealsion/Zengine/blob/main/docs/keeping-state.md)
says what can be kept; the rest of Zengine's guides hold for a piece as they do for a game.

When something goes wrong, `notes` says what:

```powershell
python ..\WeaverOS\kit\guest\guest.py --as ada notes counter
```

## Let an agent in

An agent is a guest like you, with a name of its own. The session reads who may come in when it
starts, so stop it and start it again:

```powershell
python weaveros.py add grace
```
```powershell
python weaveros.py stop
```
```powershell
python weaveros.py start
```

In Claude Code, register the session's tools once, from the folder the agent works in:

```powershell
claude mcp add --scope local weaveros -- python C:\src\WeaverOS\kit\mcp\loom_mcp.py --as grace
```

It then has three tools: `send`, one line for everything the guest tool does and more; `context`, to
find its place again; and `inbox`, for letters. [The harness's page](../kit/mcp/README.md) lists the
lines. Ask it to read [AGENTS.md](../AGENTS.md) first.

An agent can load a piece, press its buttons and read what it shows. It cannot answer your dialog.

## What the dialog holds

No guest can answer the dialog, and nothing anyone can say to the session does the same. What runs in
your session is what you allowed, byte for byte, or what the guest you allowed has rebuilt within the
day. Know as well what it does not hold:

- **What you allow can do what you can.** A piece is a program inside the session's own process. Once
  it runs, it can read your files, send what it likes and press buttons for you, this dialog's too, as
  anything you install can. Allow what you would run yourself.
- **An agent that can run commands on your machine does not need the session.** It could also read the
  other guests' secrets in the session's home, or change the files that hold your decisions. Give a
  shell to an agent you trust with your account.
- **An agent's own sessions ask nobody.** With the harness, `loom start` and `universe make` start
  sessions of the agent's own to try things in, and what it loads there runs at once, on your machine
  and as you. So the harness alone is enough to run code. For an agent that should not, add
  `--shared-only` where you register it: its harness then reaches your session and no other.

To take a denial back, stop the session, take its row out of `loom-authority.json` in the session's
home, and start it again.

## Newer code for the session itself

After you change WeaverOS, or pull a newer one:

```powershell
python weaveros.py update --as ada
```

It builds, and puts the new core in the running session's place, once you allow it. Every piece closes
and comes back with what it kept. What a piece holds and does not keep, such as an open file, is gone,
as after a restart. A core that cannot be loaded gives way to the one before it, and one you deny
never runs.

## When something goes down

A fault in one piece takes the session down with all the others in it. The keeper starts it again, and
everything comes back with what it kept, up to fifteen seconds old. A piece that does it twice within an
hour is left out until its code is another; `status` names it. Mend it and build it, and with `--watch`
it comes back by itself; without, `reload counter` brings it back, and `unload counter` forgets it.

## Closing summary

You should now be able to do the following:

- Start and stop the session, and find out why it ended.
- Load a piece, and say what each answer in the dialog allows.
- Change a piece while it runs, and say what of it goes on.
- Let an agent in, and say what the dialog does not protect you from.
- Say what happens to a piece that crashes, and how it comes back.

Where one of these is not clear, its section above is the place to read again.
