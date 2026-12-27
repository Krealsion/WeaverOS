# Building applications

## Summary

[`AGENTS.md`](../AGENTS.md) is the shortest way to an application of your own, for you as for an agent: `new`, `make`, `try`, `take`, and the parts that a window
is made of. This page is for what one asks after that: how you change one while it is open, what such an application may do, how it stands on a library, how you have the
source of one that is there, and how others get yours. It assumes that you have written a little C++.

You type its lines in **the folder with `weaveros.py` in it**: `source\WeaverOS` where the installer for builders put WeaverOS, or a clone. What building takes,
[`needs applications`](setup.md#what-it-wants-from-outside) in the terminal gets; the installer for builders brings all of it but Python. No Visual Studio is wanted.

## Change it while it runs

`python weaveros.py make mine --watch` builds it, says a line that begins with `load`, and goes on. Say that line in WeaverOS's terminal:

```text
load mine C:\src\mine\build-boxed\pieces\mine.wasm --watch --assets C:\src\mine\assets
```

It opens at once: what you make yourself, and the box holds, is asked about nobody. Do something in its window, change a word in `mine.cpp`, and save it: a second or
two later the open window has it, and goes on where it was. What `ZEN_KEEP` names goes on through new code and through a
restart of the PC, for as long as [you leave it its name](#when-you-rename-what-is-kept); [keeping state](https://github.com/Krealsion/Zengine/blob/main/docs/keeping-state.md) says what can be kept. When something goes wrong, `notes mine` says what.

A [native](#boxed-and-native) one can do all that you can, so WeaverOS asks you before the first one runs, and again at each new build. While you are at it, allow its rebuilds for a day.

- **A slip** stands at the foot of the window, with its file and its row. What ran goes on until it is mended.
- **While it is watched, your own files are not optimised**, and all the rest is. If your application computes much and becomes slow by that, put what computes into
  [a library of its own](#stand-on-a-library), as `PARTS` in its CMakeLists.txt: a library is always optimised.
- **`make mine` without `--watch`** builds it whole. An open window takes that too, and it is what the .zip has in it.
- **A native one** is not watched so: say its `make --native` again.

`make` ends with a second line, `take`, for what is finished.

### When you rename what is kept

What `ZEN_KEEP` names is found again by its name, and by nothing else. Call `cans` `watered` from now on, and it begins at 0: WeaverOS says so at the foot of the window, and has set aside what was kept, but your newer
version does not have it. Take it along with a `zen_keep` of your own, in the place of the line `ZEN_KEEP(watered, plants);`:

```cpp
  void zen_keep(Keeper& k) {
    if (!k.is_saving()) k("cans", watered); // as it was called before, where that is still what is kept
    k("watered", watered), k("plants", plants);
  }
```

A `struct` in a kept list does it in the same way. For one that is of another kind now, read the old one into a variable of its old kind, and make the new one out of that. **The name of the class cannot be taken along**: leave
it as it is. Were you too quick, write the names as they were: `back mine --as-it-was` then has what was kept, as the newest that was missed and that what runs can read whole.

## Put its folder elsewhere

Do not drag it. Type `move`, with its name and a folder, and its window stays open all the while:

```text
> move mine D:\things
mine goes from C:\src\mine to D:\things\mine: 214 files, 38 MB. Its window stays open.
  told       the session: where its library and its files are, and what comes back after a restart
  by itself  make, which builds it anew the next time
  not known  scripts and shortcuts of your own elsewhere that name the old folder
Nothing is done yet: the same line with `now` at its end does it.
```

That changes nothing. It says who has to know, and what is yours to tell: a file in the folder that names it is there with its row. `move mine D:\things now` does it, once you have seen
that, and `move mine back` is the way back. A folder that is there is gone into; any other is the new name.

- **It goes whole or not at all.** While a file in it is open in another program the system lets the folder go nowhere, and `move` says so. When the PC goes off in the middle, the next start puts it right.
- **You did drag it.** `status` says that its folder is gone. `move mine <where it is now>` finds it there, and tells whoever has to know.
- **What it cannot do yet:** go to another disk, or take WeaverOS's own source along. An application that you put in with `take` or `get` needs none of this, as nobody knows it by its folder.
- **An agent** may ask what a move would do. Doing it is yours.

## A project by hand

What `new` makes is what stands here, with more in its window. `counter.cpp`:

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

`CMakeLists.txt`, with the folder that has `weaveros.py` in the line that begins `set(WEAVEROS`:

```cmake
cmake_minimum_required(VERSION 3.28...4.2)
project(counter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(WEAVEROS "${CMAKE_CURRENT_SOURCE_DIR}/../WeaverOS")
add_subdirectory("${WEAVEROS}" weaveros EXCLUDE_FROM_ALL)

living_add_piece(counter counter.cpp)
```

`python weaveros.py make ..\counter` builds it. With Visual Studio's C++ tools, `cmake -S . -B build` and `cmake --build build --config Release` in its folder do
as well, and make a [native](#boxed-and-native) one. Another application in the same project is one more `living_add_piece` line.

A [test](https://github.com/Krealsion/Zengine/blob/main/docs/testing-a-game.md) plays it without a window. Two more
lines make one of a `test.cpp`, for a build with Visual Studio's tools:

```cmake
enable_testing()
zen_add_test(test-counter test.cpp)
```

Build the target `test-counter`, and `ctest --test-dir build -C Release` runs it.

## Where it differs from a game of Zengine's

An application is a small game to [Zengine](https://github.com/Krealsion/Zengine/blob/main/docs/README.md), the library it is made with.
Its guides hold, but for this. They are also in `zengine\docs`, beside `WeaverOS`, where the installer brought the source.

| A game | An application |
|---|---|
| has its pictures and sounds in `assets`, beside `CMakeLists.txt` | has them there too, and `--assets` names the folder as you load it |
| shows a picture, and plays a sound, anew when you save it | does so within a second when it is loaded with `--watch`; without, after `reload counter` |
| has the workbench, on F1 | has none; `drive counter pause` stops it, and `play`, `step` and `again` in that place do what they do there |
| ends with `exit()` | is paused by it; `drive counter again` begins it anew, and `close counter` closes it |
| has its saves in `%APPDATA%\Zengine` | has them in the session's home, in `saves\counter` |
| brings the weaves it speaks with, by `WEAVES` | finds them in the session: `load-weave riddler C:\src\riddles\build\Release\riddler.dll riddler`, before it, as what is said to a role that nobody holds is lost |

A **weave** is something with no window, which does something for the others.

## Boxed and native

`make` builds a **boxed** application. It runs in Loom's box, and can reach no network, start no program and see none of your files.
With `--native` it builds a **native** one: a program in the session, which can do on a PC whatever its person can.

| | Boxed, `counter.wasm` | Native, `counter.dll` |
|---|---|---|
| Can reach | its window, its sounds, its own files and saves | all that you can |
| May say on the session's bus | what its window needs, until [root](terminal.md#root) gives it more | anything, until root narrows it |
| When it faults | it alone begins again, with what it kept | the session goes down with it, and comes back |
| Is for | what you hand to others, and take from them | your own work, where the box is too small |

The source is the same. This is what a boxed one has to do without:

- **Files.** It is handed what is in its `assets`, 8 MB at most; pictures and sounds do not count. That is the folder beside it, or
  the one that `--assets` names: then the question names it too, and your yes is for that folder, whatever is in it later. It keeps things with
  `ZEN_KEEP`, `ZEN_REMEMBER` and saves, 4 MB of those. With an `std::ifstream` or the like in its source it is not loaded at all: it `imports what
  a box never grants`, says the refusal.
- **Windows' fonts.** It has the one Zengine carries, and those in its `assets`.
- **The PC's clock.** `std::chrono::system_clock::now()` is a fault there. The day and the time to the minute are in
  [`wall_clock`](https://github.com/Krealsion/Zengine/blob/main/docs/reference/game-state.md#the-clock-on-the-wall), which every state has, native
  too. For time that goes by, count `dt`.
- **Much to keep.** What `ZEN_KEEP` names is read again in one go of 200 million instructions, and reading takes some four times what writing does: about 30,000 small things of six values each, or 8 MB of text. For more, keep it as one text, and
  read a part of that in each update. [What its person sees](your-applications.md#how-much-one-may-keep) when it is too much.
- **Much time or memory.** An update may take 200 million instructions, some tens of milliseconds, and all of it 64 MB. What
  takes longer, such as making a world, is done in parts. One that goes over is ended there, as by a fault; after the fifth
  it stands still until you `reload` it. So does one that holds up all the others.
- **Threads, the network, other programs.**
- **A window without a frame, on top of all others, or with a hotkey.** You can give it that [as root](terminal.md#root):
  `allow counter zengine.WindowWays v1 -> role zengine.screen`.
- **The clipboard**, but for the two seconds after you press something in its window.

Its window's title begins with its name and `boxed`, so that no such window passes for something else.

## Stand on a library

Your own library goes after `PARTS`, as in `living_add_piece(counter counter.cpp PARTS tally)`, where `tally` is a static
library made before it. The native application links it, and the boxed one is given its sources. What a library is compiled with, such as a
definition, does not reach the box, and CMake says so.

One in a repository of its own is named in `stands-on.json`, beside your `CMakeLists.txt`: where it is, and the one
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

The second line fetches it into your build folder and adds it, and what it stands on in turn, by its own `stands-on.json`. So
name only what you use yourself. Zengine and Loom come with WeaverOS, and are not fetched again.

- **When two want one thing at different commits**, the one that has the other in it is taken, and it is said. Where neither
  has, you read who wants which, and nothing is built. Name it yourself then, at a commit that both can do with.
- **From where:** your own file may name any address that Git takes, a folder too. A library's may name one that begins with
  `https://`, and nothing else.
- **To work on a library and your application at once**, write `stands-on.local.json` beside the other, and have Git leave it alone:
  `{"on": {"tally": {"path": "../tally"}}}`. That folder is used as it stands.

## Let people set it

A number that decides how your application is, and not how far somebody has come in it, need not stand in its C++. Give it a name in `assets/options.json`, in the form that WeaverOS has for
[its own](../kit/options.json):

```json
{
  "groups": [{"id": "growing", "title": "How it grows"}],
  "options": [
    {"name": "grows_in", "group": "growing", "kind": "number", "value": 20, "least": 0.5, "most": 600, "says": "How many seconds a plant takes to grow."},
    {"name": "grass", "group": "growing", "kind": "colour", "value": "#6fae5a", "says": "The colour of the grass."}
  ]
}
```

`living_add_piece` makes a header of it as you build:

```cpp
#include <settings.hpp>

class Garden : public zen::GameState {
  Settings settings;
  ZEN_KEEP(plants, settings);
```

`settings.grows_in` is a `double` now, and a slip in the name does not compile. Whoever has the garden sees it in [`live`](terminal.md#live), first of all, with your sentence and your limits, and can have it
otherwise: that is kept in a file of theirs, and goes on with your next version. As the garden begins it is given what you mean now, and then what they set.

| `kind` | In C++ | It wants |
|---|---|---|
| `yes-no` | `bool` | |
| `whole` | `std::int64_t` | `least`, `most` |
| `number` | `double` | `least`, `most` |
| `choice` | `std::string` | `one_of`, a list of words |
| `words` | `std::string` | |
| `colour` | `zen::Color` | |

**What has settled can be built firm:** with `FIRM` behind the names in `living_add_piece` the same header has each as a constant. It costs nothing then, and nobody can set it. The code that uses it is the same. One that changes
a setting itself, as by a slider, does not compile so: it has not settled.

Three things to know:

- **It is given them after its first moment**, and not in its constructor: read them where you use them.
- **What a person sets in your own window is kept as well.** Let a slider change `settings.volume`, and nothing more: once it rests for three seconds, or as the application closes, it is theirs, as if
  they had set it in `live`. So put nothing there that your application changes by itself all the time; that belongs to how far it has come.
- **A setting that you take out, or make another kind of,** is set aside in their file, and said. It counts again should they go back to the version before.

## Have the source of one that is there

```powershell
python weaveros.py source realm
```

`realm` is a name of the list that comes with WeaverOS; an address like `https://github.com/ada/garden` does as well. It looks at the
repository and at all that it stands on, and shows it before anything is there: which commit of what, from where, and to which folder. Say `y`, and
the application is beside this clone, on its branch, for you to work on; `--show` ends before that. At its end it says the line that builds it, which
fetches nothing any more. After a `git pull` in it, `python weaveros.py source ..\realm` fetches what that wants now.

**Fetching runs nothing of it. Building does:** a `CMakeLists.txt` is a program, and can do what you can. Build what you know the makers of.

## Hand it to somebody

Say in `CMakeLists.txt` what it is, where its source is, which the licence of what is in it entitles them to, and its version. Give each one you
hand out another version: it is what they read when a newer one asks them.

```cmake
living_add_piece(counter counter.cpp VERSION 1.1 ABOUT "It counts." SOURCE "https://github.com/you/counter")
```

`make` then makes `build-boxed\pieces\counter.zip`: the application, its assets, and the licences of all that is in it.

**Try it before you hand it out.** One line tries what is easily forgotten, in a session of its own beside yours: that it begins, shows what you say it
shows, does what somebody does with it, and keeps it through new code and a restart.

```powershell
python kit/checks/try_piece.py counter ..\counter\build-boxed\pieces\counter.wasm --says "Count: 0" --do "click:Count one more" --then "Count: 1"
```

Whoever gets the .zip types `take`, and the path of it. A newer one is taken the same way, and goes on with what the one before
kept. It has to be built with a Zengine that says the same messages as the one in their session. That of the same WeaverOS does, and an older one for as
long as no message is changed; where it does not, it is not put in, and `take` says so.

### From GitHub, by `get`

Put `counter.zip` and a file `release.json` into a release of your repository. Then anybody has your application by
`get https://github.com/you/counter`, and each newer one by `get counter`.

```json
{"form": 1, "name": "counter", "title": "The Counter", "is": "It counts.", "version": "1.1", "kind": "boxed", "weaveros": "0.1.0",
 "file": "counter.zip", "bytes": 567111, "sha256": "<the sum of that file>", "source": "https://github.com/you/counter"}
```

`bytes` and `sha256` are the .zip's, `weaveros` is the oldest one that it runs in, and `is` has at most 90 letters. What of it is not so of the
.zip has the whole refused. The files keep their names from one release to the next, and the release's tag is `v1.1`.

## Closing summary

You should now be able to do the following:

- Change an application while it is open, and set up the project of one by hand.
- Say what a boxed one cannot do, and when a native one is right.
- Stand on a library of your own or of somebody else's, and have the source of an application that is there.
- Put its folder elsewhere while it runs, and say who has to be told.
- Hand yours to somebody, as a .zip or by a release on GitHub.

Where one of these is not clear, its section above is the place to read again.
