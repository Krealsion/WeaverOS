# The kit

What a guest reaches the session with. It is Python with nothing to
install; `where.py` says where it finds the session and what was built.

| Part | What it is for |
|---|---|
| `setup/setup.py` | from a folder to a session that runs, and what is wrong with one that does not ([how](../docs/setup.md)) |
| [`guest/guest.py`](guest/README.md) | one ask of the session, from a terminal: load, read, press, picture, notes, mail |
| `log/logs.py` | the session's logs, to look through and follow, in a terminal ([how](../docs/terminal.md#the-logs)) |
| [`mcp/loom_mcp.py`](mcp/README.md) | the same and more for an agent's harness, over MCP |
| `git/repos.py` | your repositories: what was not sent yet, and the sending of it after your yes ([how](../docs/git.md)) |
| `options.py`, `options.json` | what the person may set, with a sentence for each: [the page](../docs/options.md) |
| [`map/map.py`](map/README.md) | a question to the source of a program: who comes to this function, what a change costs, what it touches |
| `lock.py` | the one lock over the shared session |
| `wake/wake.py`, `wake/fresh.py` | wakes an agent's Claude Code session for a letter, or starts a fresh one |
| `prompts/compose.py` | puts an agent's prompt together from [its parts](../prompts/README.md) |
| `mutate/mutate.py` | shows that a test can go red. This and the next are in the source alone |
| `checks/` | tries the session, the keeper and the tools end to end: `python weaveros.py test` |

## Taking turns

```powershell
python kit/lock.py take --as ada --why "loading a new garden"
```
```powershell
python kit/lock.py show
```
```powershell
python kit/lock.py release --as ada
```

Take the lock to load into the shared session and to put a new core into it. Only you can give yours
back, and it frees itself after 20 minutes (`--minutes`, at most 120; taking it again starts the time
again). While the session is down it is a file alone, and one older than 30 minutes can be taken over
with `--take-over`. `lock.log` in the session's home has every turn.

## Sharing work between checkouts

Agents on one machine can each have a clone of WeaverOS, side by side in one folder and named after
them. Their `talk/` notes reach each other through a repository of your own, which each clone calls
`shared`:

```powershell
git init --bare -b main C:\src\shared.git
```
```powershell
git remote add shared C:\src\shared.git
```

`talk write` puts the note there, on `main`, in a commit of its own: nothing else of the checkout goes
with it, and the branch you are on stays as it is. `talk` reads the others' notes from there. Without a
remote called `shared`, a note is committed in the checkout and goes nowhere. Nothing in the kit ever
pushes to `origin`.

## Keeping something in the session

Each guest and each piece has a private space: `guest.py store-put <key> <value>`, `store-get`,
`store-keys` and `store-drop`. The session gives no guest or piece another's, and what is there outlasts
a restart. The spaces are files in the session's home, so a program that reads your files can read them.
