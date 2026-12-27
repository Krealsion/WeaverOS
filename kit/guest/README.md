# The guest tool

`guest.py` comes to the session's door as a guest it knows by name, asks one thing, prints the answer
and leaves.

```powershell
python kit/guest/guest.py --as ada status
```
```powershell
python kit/guest/guest.py --as ada load garden build\Release\garden.dll --watch
```
```powershell
python kit/guest/guest.py --as ada do garden click:120,80 press:Space "click:Plant one"
```
```powershell
python kit/guest/guest.py --as ada read garden
```

| Ask | What it does |
|---|---|
| `status` | the session, what runs in it, and who is here |
| `load`, `reload`, `unload` | a piece, from its library; `--assets <folder>` says where its pictures and sounds are; `--watch` takes up both by itself, whenever the library is built again or one of them saved |
| `apps`, `apps <name>` | the applications: what is installed, in which version, whether it is open or in trouble, what it keeps, and who put it in |
| `get <name>`, `get` | fetch one that a list names, or a newer one of what is here. The person is asked before one that is new here runs; not about a newer one from the same account on GitHub that is boxed as the one before was. Alone it looks whether there is a newer one of anything, and changes nothing. An address of one's own, `get https://github.com/ada/garden`, only a person names |
| `trust <name>`, `trust <name> back` | a person's: let an application out of its box, where it brought a build without one, which they are asked about in the session's window; and put it into it again, which asks nothing |
| `take <file.zip>` | put in an application that somebody built, or a newer one of it. The person is asked, and until they answer the one there is goes on. About a newer one that they put in themselves, and that is boxed as the one before was, nobody is asked |
| `launch`, `close` | open one that is installed, or show its window again; close it. `close` is `unload` by another name |
| `back <name>` | the version before runs again, with what is kept now; or with what it last kept itself, where what is kept now lacks something that it goes by. What was there until then is set aside. The person is asked, as about any other build, unless they say it themselves and had allowed that one |
| `drop <name>`, `back <name> --as-it-was` | a person's word alone, as both are about what they made: take an application out, or give it back what it kept when the newer one came. In one that was only loaded, that is of what was set aside the newest that was missed since, and that it can read whole |
| `live <name>`, `live` | which fields an open application keeps, and of which kind; or what was changed live in any of them. What stands in them, and to change it (`live garden watered 7`, `back`, `keep`), or to hand on and lay what somebody set (`give`, `lay`), is for a person alone |
| `load-weave`, `unload-weave` | a weave with no window, at a role the pieces can ask |
| `do` | what a player does: `press:`, `hold:`, `release:`, `type:`, `click:` (words or a place), `move:`, `down:` and `up:` (a place), `wheel:` (where the mouse is) |
| `read`, `picture`, `notes` | the words on its window, a picture of it, what it said and what went wrong |
| `drive` | `pause`, `play`, `again`, `show` or `step` |
| `post`, `mail` | letters: to one name, several, or `all`; `vision` and `Vision` are one. The answer says first when nobody has that name; `mail --wait` ends when one comes. `post ... --alert` marks one that cannot wait: whom it names has [a red button](../../docs/terminal.md#alerts) until they saw it |
| `alerts` | those that you sent, each with when it was seen; `alerts --wait 12` ends once that one was |
| `store-put`, `store-get`, `store-keys`, `store-drop` | your own private space in the session |
| `who [<name>]` | who is here, or what one of them is and may say |
| `log`, `log find <words>`, `show <n>`, `follow`, `note <words>` | the shared log, which every guest reads and may note in; `--of <person>` is a person's own, for them and its readers |
| `map who`, `cost`, `silent`, `message`, `touches` | a question to [the source of a program](../map/README.md): yours, or WeaverOS's. No session is needed for it, and no `--as` |
| `hold <agent>` | a person's word alone: turn an agent away until they lift it, which they do as root in the terminal; on Linux by `lift <agent>`, which the session's dialog asks about |
| `presses`, `presses allow`, `presses refuse` | on Linux, whether the session's dialog takes what a program presses in it. `allow` is a person's word alone, that they have [seen the warning](../../docs/linux.md#the-dialog) |
| `approvals list`, `wait`, `seed-running` | what waits for the person, and waiting for their answer |
| `unload <name>` of a piece that does not run | forget it; `reload <name>` tries to bring it back |
| `keep`, `hand-over`, `shutdown` | put everything's state down; put a new core in; end the session |

`do` answers with the step at which the piece saw it, so a `read` after it shows the result. The words to click have
to be there as the line begins, or nothing of it is done: what a click brings up is clicked by the next `do`. A piece
that is paused has not seen it yet, and the answer says so.

**The person decides what runs.** A load, a new build or a new core that they have not decided on is
refused at once with the words that it waits, and a dialog of the session's own asks them. Only that dialog decides. About what a person loads themselves, and the box holds, nobody is asked.
`--timeout 600 approvals wait garden` waits for the answer. In a home started with `--developer`
nothing waits; that is for a session of your own, to try things in.

## What not everybody may say

The session has one table of it, and refuses what stands there in the same way to every guest it is not for: with why, and with what does instead. What
is not in it anybody may say.

| To | Is |
|---|---|
| take an application out | a person's |
| end the session | a person's |
| change what an application keeps while it runs | a person's |
| take back such a change, or let it stand | a person's |
| be told the text that an application is made of, as it is by now | a person's |
| change the text that an application is made of, while it runs | a person's |
| make the next version of an application out of its text | a person's |
| hand on what somebody set of an application | a person's |
| lay such a file on an application | a person's |
| go back to an older version with what was kept back then | a person's |
| fetch an application by an address, and not by a name of the list | a person's |
| hold an agent | a person's, by name |
| open root | a person's, by name |
| lift a hold or a denial, where that is not root's | a person's, by name |
| say whether the dialog takes what a program presses in it | a person's, by name |
| let an application out of its box, or put it back | a person's, by name |
| name a path that is on no disk of this PC | a person's, by name |
| be told of a file that it is there, and is no library | not for one from another account |
| ask what moving a folder would do | not for one from another account, but a person |
| move the folder of an application, and not only ask what that would do | a person's |
| begin the session anew with the core that runs | a person's |
| hand in a .zip with other files beside code that is allowed | a person's |
| open an installed application with other files than its own | a person's |
| ask once more for a build that was refused | a person's |
| see what stands in what an application keeps | a person's |
| see what somebody set of an application | a person's |
| see which rows of their own files name a folder | a person's |
| put something in while three others are being put in | a person's |

A person is a guest with `"person": true` in `guests.json`. Where that file calls nobody one, as in a session of an agent's own, whoever is there counts as a person, but not
as one *by name*. Another account is one of this PC whose guest comes in by a pass.

To lift a hold or a denial, and to say what an application may say, is [root's](../../docs/terminal.md#root). The yes about what may run is given in the session's own window, and by no line at all.

## From another account, and how to say who you are

A guest that runs under another Windows account comes in by a pass: `take-pass <file>` there, once, and then
`--as` alone ([how](../../docs/agents.md#an-agent-with-a-windows-account-of-its-own)).

`GUEST_AS` stands for `--as`, which may stand behind the command too, as `--timeout` may; `--home` or `GUEST_HOME` names another session's home, and
`--credential` gives the secret instead of reading `guests.json`. Exit codes: 0 answered, 1 refused or
not answered (the reason is printed), 2 the command line, 3 no door, or not let in.
