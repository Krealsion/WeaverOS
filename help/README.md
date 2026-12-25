# Help: quests, and what each word is

This folder is what `help` shows. A **quest** (`tasks/`) is something that one wants to be able to do, and learns by doing it in a practice room. An **entry** (`words/`) is what one
looks up about a word of the terminal's. `book.json` has the shelves in their order. `rooms/` has rooms that several share, and the garden that stands in them.

Whoever changes what a word says, or adds one, looks here too: `python kit/book.py run` tells which page says something else now, and `python kit/book.py write` has them say what came. Read `git diff help` then, as a
person will read it. `kit/checks/book_held.py` runs all of it.

## A quest

```json
{"title": "...", "minutes": 4, "find": ["words that somebody else would look for"],
 "wish": "What one would like, told as it is just now.", "goal": "What is so when it is done, in one sentence.",
 "room": {"files": {"apps/garden/garden.wasm": "piece:garden-1", "apps/tools/": "", "notes/a.txt": "text:Hello."}, "session": true, "before": ["load garden apps/garden/garden.wasm"]},
 "done": [{"is": "It stands in apps/tools.", "there": "apps/tools/garden/garden.wasm"}, {"is": "WeaverOS finds it there.", "says": "apps garden", "has": "apps/tools"}],
 "hints": ["how to think of it", "which word"], "steps": [], "back": [], "ways": [], "know": "One sentence that is worth keeping.", "tool": {"name": "...", "line": "...", "is": "..."}}
```

- **`done` looks at what is so, and never at what was typed.** `there`, `gone`, `file` with `has`, or `says` with `has`: a line that only looks. Each has an `is`, which the page shows and ticks. All of them together have to be false in a room that is new.
- **Two hints are written.** The first says how to think of it and names no word, the second names the word. The third is the `steps`.
- **`ways`** are other lines that somebody would try, and what `done` has to say after them. One that leads there shows that `done` is not too strict; one that does not is mostly what the quest is about.
- **`back`** takes it back, where that can be.
- **`know`** holds outside of WeaverOS too, if it can. A `tool` is an alias, and there only when one would really use it.

## A step

| Field | What it is |
|---|---|
| `say` | what one is about to do, as one would tell it across a table |
| `type` | a line, its paths from the room's folder. With `"at": "shell"` it is for the system's own shell |
| `answer` | `yes` or `no`, where WeaverOS asks whether something may run |
| `real` | the same line for one's own prompt, with `<name>` for what is theirs |
| `parts` | `of`: words in the line, or `in` its `shows` or `asks`; `is`: what they are. What has none is explained from the word's entry, so nothing is written twice |
| `so` | the one thing to take from what came |
| `or` | "what if": other lines from there, each a step |
| `shows`, `asks`, `refused` | what came out, what was asked, and whether it was refused. **`kit/book.py write` writes these, and nobody else** |

## An entry

`for`: what one has the word for. `changes`: `looks`, `changes`, or `asks`, when it asks first. `parts`: each part of the word, what it `is`, and what holds `without` it; which parts there are, the program says itself.
`comes`: steps that show a usual answer. `wrong`: what goes wrong most often, really run, and what to do then. `see`: what one confuses it with, or needs next.

## How it is written

A sentence is read once, by somebody who does not know the word yet: short, whole, and true now. The check has a longest one for each field. Say what a thing is, and not that it is easy. Praise nobody, and tell nobody that they were slow.
Have each quest done once by somebody who did not write it, before it stands on its shelf.
