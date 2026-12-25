# A practice room

A place where a line really runs, and from which nothing of the person's can be reached: a folder with files, a session of its own, and the terminal's own way of reading a line. Help runs its examples in one, and the checks of help do the same.
It takes about a second to make, and nothing is left of it afterwards. It is there on Windows; on Linux nothing holds one in yet, so there is none, and it says so.

## What holds it in

All that runs in a room is in an **AppContainer**, which is what Windows holds the Store's programs in, and in one **job**. Neither takes an administrator. Before a program of a room's does anything, it is asked of Windows whether it is held; if not, it is ended, and there is no room.

| Not reached | Because |
|---|---|
| the person's files and registry | the fence has rights to the room's own folder alone. What Windows opens to every program of the Store, such as its own folder, can be read |
| the network, and any port of this PC, so also the person's session | the fence has no leave for it |
| other programs | the fence cannot open them |
| what stands in the person's environment | a room's programs are given a short list of their own |
| the screen, the clipboard | they run on a desktop that nobody sees, and the job forbids the clipboard |
| the keeper, or anything that stays | none is started; the job ends with the program that made the room, however that ends |

**The speakers are the one thing that the fence does not hold.** A session in a room plays nothing, and neither do boxed applications. A native application could open the sound by itself. So what WeaverOS brings for rooms is boxed.

The clipboard is forbidden, and it has not been tried: a trial could cost somebody what they have in it. All else in the table is tried by `python weaveros.py test --only room`, with a native program that does its best to get out.

The half of the program that runs the lines and reads the files is inside the fence as well. The half outside makes the room, passes rows on and takes the room away; a link that lies in a room is taken away as a link, and never followed.

## Speaking with one

`weaveros --chore room` reads rows of JSON and answers in rows of JSON. It ends, and the room with it, when its input is closed. `weaveros --chore room --task <file>` runs all steps of a task once and ends with 0, or with 1 when a step could not be run, something was asked that no step answers, or the goal was reached at the beginning or not at the end.

| Row | What comes back |
|---|---|
| `{"make": "<task file>"}` or `{"room": {...}, "done": [...]}` | `{"made": true, "files", "before", "allowed", "goal", "seconds"}` |
| `{"run": "apps garden", "n": 1, "seconds": 20, "answer": "yes"}` | `{"n", "ok", "came": [...], "same": [...], "files", "goal", "seconds"}`; before it `{"asks": ...}` when the session asks |
| `{"drag": "downloads/garden", "to": "apps/tools"}` | the same: a file or folder moved as in Explorer, with nobody told |
| `{"answer": "no"}` | what the line that asked comes to |
| `{"stop": true}` | the line that runs is given up |
| `{"files": true}`, `{"look": "notes.txt"}` | what is there; a file's rows, or what a folder has |
| `{"means": "drop garden"}` | `{"means", "does", "faint", "acts"}`: what stands under a line at one's own prompt before `Enter`, of this room. Nothing is done |
| `{"same_of": ["..."]}` | `{"same": [...]}` |
| `{"anew": true}`, `{"leave": true}` | the same room from its beginning; `{"left": true}` |

- What cannot be done answers `{"not": "why"}`: a word that the terminal's window does itself, a program, a shell's line.
- `came` is what the terminal would show. The room's folder stands in it as `{room}`, its session's home as `{home}`, and the person is called Robin, whoever they are. `same` is `came` without what is another each time (times, builds, numbers of processes).
- `files` in an answer is what changed: `["apps/tools/garden.wasm", "new"]`, or `changed`, or `gone`. When somebody changes a file from outside, that comes by itself, with `"itself": true` in its row.

## What it is made from

```json
{"room": {"like": "garden", "files": {"apps/garden/garden.wasm": "piece:garden-1", "notes.txt": "text:one\ntwo\n", "apps/tools/": ""},
          "before": ["load garden {room}/apps/garden/garden.wasm"]},
 "done": [{"there": "apps/tools/garden.wasm"}, {"gone": "apps/garden"}, {"file": "notes.txt", "has": "three"}, {"says": "apps garden", "has": "apps/tools"}]}
```

`like` names a file in `help/rooms`, whose room this one begins from. `piece:` is a file by that name under `help/rooms`; with no ending it is a `.wasm`. `before` are lines that are run first, and what they ask is answered with yes. `"session": false` is a room with files alone. `"repo": "garden"` lays out `help/rooms/repos/garden.bundle`, and the room's folder is that repository. That is done from outside, as git cannot do it within; every line of git, and every look for the goal, runs within,
because the settings in a repository can name programs to run. It takes Git in `Program Files`: another place cannot be reached from in there, and the room says so. `git clone`, `git push` to a folder, and the windows `commit` and `push` do not work in there yet.

`done` is the goal, and all of it has to be so. It is judged by what is so, after each line and each change of a file, and never by what was typed. `says` is a line that only looks; one that does more is refused.

## What is left when the PC goes off

The folder, in `rooms` in WeaverOS's data folder, and the fence's name in Windows. `room.json` says which program made it. The next room, and each start of the terminal, takes away those whose maker is gone.
