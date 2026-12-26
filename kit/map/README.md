# Ask the source

`map` takes a question to the source of a program and answers it in a few rows, each with the place where it stands. It builds nothing and runs nothing: it reads
the text, and what the last build has left in its folder.

```powershell
python weaveros.py map who Session::place
```

```text
1 function comes to `Session::place`: Session::comes_up.
  living::Session::place  session/standing.cpp:56  [living-core.dll]
      void Session::place(Piece& p) {
    < living::Session::comes_up  session/standing.cpp:52
        if (!p->window && p->screen->take(asks)) p->window = e->window.windowID, s.place(*p); // it takes no other window's
      < living::Session::look_for_windows  session/standing.cpp:38
          SDL_AddEventWatch(comes_up, this);
```

| Ask | It says |
|---|---|
| `who <function>` | who comes to it, and to those, three steps back (`--deep 5` for more). `\|\|` marks a border that is crossed on the way: a message, another program, another repository. A function of the system will do too: `who SDL_SetWindowPosition`. Words that no function is called by, as those on a button, lead to where they stand |
| `cost <file> ...` | what a change to these files has compiled, which programs are begun anew for it, and whom that asks. `cost v1..v2` says it of a step between two commits, and `cost` alone of what is changed here now |
| `silent <function>` | of a function that each kind may answer for itself: which do, which are silent, and what then holds for those |
| `message <name>` | who hears that message, who sends it, and where its name stands in words |
| `touches <function or file>` | what it reaches outside of itself: files, windows, the clock, chance, the network, other programs, other parts, and by which way. `--says nothing`, or `--says "files, the clock"`, holds that against what it is said to touch, and ends with 1 when there is more |

It asks the project in whose folder you type, also one that `make` built, and WeaverOS where that is none; `--in <folder>` names another, `--build <folder>` another
of its builds, and `--at <commit>` the text as it was. `--json` gives the answer as data. An agent sends the same line, `map who Session::place`, and
`python kit/guest/guest.py map ...` takes it too.

## How far to trust it

- **Each answer says of which commit it is and of which build.** Where a file was changed since the build, it says that the build is older, and for which of the sources in this very answer.
- **"I found nobody" is never "there is nobody".** What it cannot see stands in the same row: what is called by way of a stored function or a virtual one, by another language, or
  by the system itself. "In the text alone" is a call that the compiler has put into its caller, or that stands in a file which is built elsewhere, as for another system.
- **`touches` can catch a part that says too little, and proves nothing of one that holds.** How many of the functions it reached call something that they were given is said with it.
  A name outside that it does not know is shown as unknown, and is never taken for harmless (`outside.py` has the list).
- **What runs just now it does not know,** nor which way a function went the last time, nor what anything is meant for.

## How it knows

| File | What it reads |
|---|---|
| `text.py` | the C++ as text: which kinds there are, and which function stands where. It knows brackets, and not the language |
| `record.py` | what Ninja, Visual Studio or make wrote down of a build: which file read which, and what is linked from what |
| `objects.py` | the object files: each function names there all that it refers to. Those of Windows, of Linux and of the box |
| `outside.py` | what a name outside stands for |
| `map.py` | the five questions |

What it read of the objects it keeps beside them, as `map.json` in the build's folder, so that the next question takes a few seconds; `--fresh` neither reads nor writes that.
`test_map.py` tries it on a small project, and `kit/checks/mapped.py` on this one and on the garden, by questions whose answers are known.
