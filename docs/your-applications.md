# Your applications

## Summary

An application is put in once, and called by its name from then on. This page is about its whole life, in the words you type in WeaverOS: how you
have one, from the list or from a .zip that somebody gave you, how you get a newer one or go back, and how you are rid of it.

| To | Type |
|---|---|
| see what you have, and what you could have | `apps`, or `apps garden` for all of one |
| have one of these, or a newer one | `get garden` |
| look whether there is a newer one of anything | `get` |
| put one in from a .zip that somebody gave you | `take "C:\Users\ada\Downloads\garden.zip"` |
| open it, or bring its window back | `launch garden` |
| close it | `close garden` |
| return to the version before | `back garden` |
| be rid of it | `drop garden` |

`close` with nothing after it closes WeaverOS's own window.

While you move the window of one, or pull it larger by an edge, it goes on, and so do all the others. One that uses the room it has is
laid out anew for each size on the way, and you see at once how it takes it.

## Have one from the list

With nothing in it yet, `apps` shows what you could have:

```text
No application is here yet.

To be had, by `get <name>`; each asks you before it runs:
  field  The Field  Tower defense: hire recruits, send them where the foes come by, and hold the keep.
  realm  The Realm  Four heroes, a keep and a dark land: plan each turn, and play it second by second.
```

`get realm` fetches the newest one from its page on GitHub. A window of the session then asks you whether it may run, and says from
which page and which release it is. Say yes, and it opens. You need no account there.

- **`get realm` once more** looks whether there is a newer one, and puts that in the place of the one you have. You are not asked again
  while it is from the same account and stays in its box. `get` alone looks for all that you have, and changes nothing.
- **Nobody on the network is asked before you type `get`.** What is asked then is GitHub, which hears which page is wanted and the
  address that your network has. The name of the program goes along, `WeaverOS`, and nothing that says who you are.
- **From a page that is not in the list**: `get https://github.com/ada/garden`, with the address as your browser shows it. Once you said yes to it,
  the list has it as well, in `places.json` in the session's home. Know whose page it is: what is there is theirs.

| It says | What it is |
|---|---|
| `not to be had yet, or not for you` | nobody has put anything there yet, or its maker keeps it private. GitHub says the same of both |
| `no release yet: there is only its source` | it is not finished. Who [builds](start.md) can have it all the same |
| `is ... now` | the page has another name, or is another account's. Take it from there only when you know who that is |
| `could not show that it is GitHub` | somebody stands between you and GitHub, as the network of a hotel or an office may |
| `answers no more for now` | many have asked from your network. It says when to try again |
| `its sum (sha256) is another` | what came is not what its maker put there. It was thrown away |
| `wants WeaverOS ...` | it was made for a newer WeaverOS than yours |

## Put one in from a .zip

`take` unpacks the .zip, and then a window asks you, as below, before anything of it runs. About a newer one of what you have it [mostly does not](#a-newer-one). A .zip that is elsewhere on the web your browser
fetches, and `take` puts in what that saves.

## What the window asks you

It says in a few lines what comes in, where it is from, and what it can do. There are two kinds. A **boxed** one has its window and what it
keeps, and reaches nothing else of yours. A **native** one is a program, and can do on your PC what you can: the window then has a yellow sign, and says
so. [What that means](agents.md#what-asks-you) is worth reading once. A line that begins with **CAREFUL** is a reason to say no, unless you know better.

- **Yes** installs it, and it opens.
- **No** leaves nothing of it here. It is a no for now: ask for it again yourself, by `get` or `take`, and you are asked again. No agent can bring it up meanwhile.
- **Cancel**, Escape or Enter decide nothing: it waits, and asks again when it is opened, or when the session starts.
- **More about it** has all that is known, such as its build and where its files are, and two more answers. One is for who builds: its rebuilds may run for a day.
  The other is **Deny**, a no for good: whatever is called so stays out, whoever asks, until you take that back [as root](terminal.md#root).

When an agent asked for it, the window says that first, and its No is the one for good. Until you answer, no other .zip by that name is taken: your answer is
about the one you read of.

## See what there is

```text
garden    1.1  boxed   open since 2026-12-24 00:10    keeps 322 bytes  by ada: It counts what grows.
calendar  2.0  native  closed since 2026-12-23 21:40  keeps 1.2 MB     by ada: Days, and what is in them.
```

A row ends with who put it in, and with what its maker says it is. A second line stands under one that has a trouble, and under one
whose newer version waits for your answer. What runs from the folder it was built in is listed too, as `NOT INSTALLED`.

## A newer one

`get garden` fetches it, or `take` the newer .zip. It runs in the place of the one you have, with what that kept. **Your yes to the first was about the application, so you are not asked again**, when all of this is so:

- It is from the same account on GitHub as the one you have, whoever says `get`; or you put the .zip in yourself.
- It is boxed, as the one you have is.
- It wants nothing that the one you have may not. That it says of itself; one that keeps it to itself does not get it either, as the box holds.

It is the same where only its files are others, as with an application that is a text.

Otherwise the window comes, names both versions, and says why, as when it is from elsewhere or has no box any more. Until you answer, the one you have goes on. Say no, and it stays.

**Whose page it is goes by a number.** A name on GitHub can be given up, and be somebody else's afterwards; the number of an account stays with it. So WeaverOS writes the number down as you get an application, and asks GitHub for it again at each newer one:

- **It is the same number**: nobody asks you. If the account is called otherwise by now, `get` says so and goes on from its new address.
- **It is another one**: the window says that this address is somebody else's now.
- **It cannot be found out**, as GitHub is in trouble or has answered too many from your network: you are asked, and are told why.
- **It was not written down**, as for all that you got with WeaverOS 0.1.0: you are asked once.

Of what stands on WeaverOS's own list the number is there from the beginning, so that the first question says whether it is from that account.

Was the other better? `back garden` returns to it, with what is kept now, and `back garden` once more brings the newer one again. `back garden --as-it-was` gives it what it kept when the
newer one came; what there was until then is set aside, and the same line brings that back. `back` asks you nothing, as you had that very one; when an agent says it, you are asked. The version before is there until the next newer one comes.

**Nothing that you made is lost by a newer version, or by any other.** Before another build is given what was kept, that is set aside, whole, in `copies` in the session's home. A newer one that knows nothing of
something the one before kept says so: in the answer, in `apps`, and for a minute at the foot of its window, with the line that brings it back.

- **`back` sees to it by itself.** Where what is kept now lacks something that the older one goes by, it has what it last kept itself, and what was there until then is set aside.
- **`apps garden` says what was set aside**, of which version and when. The last five stay, and of those before one for each hour of a day, and one for each day of a month.
- **What nobody can tell** is that a number means something else in the newer one. It is set aside all the same, so when something looks odd, `back garden --as-it-was` has it as it was.
- **Where it cannot be set aside**, as when the disk is full, the newer one is not put in, and the one you have goes on.

### How much one may keep

There is an end to it, and you hear of it before anything is lost. For a boxed one it lies at some 8 MB of text, or at some 30,000 small things of six values each; for a native one at 256 MB. When it holds more than it could have again, that stands in `apps` and at
the foot of its window, with since when: whole for a minute, and then in one row. **Take something out of it, and it is kept again.** `close` asks for a second word then, as closing would lose the rest. After a restart it has the last that was seen to come back, and says where the other lies.

The same is said where nothing can be written, as when the disk is full.

## Out of its box

A package can bring two builds of the same version: one for the box, and one that is a program. What runs once you put it in is the one in the box. Where there is another, `apps garden` says so, and `trust garden` lets it out.

That is worth thinking about. **Out of its box it can do on this PC whatever you can**: read and delete your files, use the internet, start other programs. A window of the session asks you, and says where it is from. `Enter` leaves it in its box, and so does everything but
`Yes, I trust who made it`.

- **Only you can say it.** An agent that does is refused, and the window does not come up.
- **It is for the version that you have.** A newer one begins in its box, and asks you, as the one before had none any more. `trust` is said anew for it.
- **`trust garden back`** puts it into its box again, with all that it keeps, and asks nothing. What it did on your PC meanwhile stays done.

Its title says `out of its box` for as long as that is so. An application that came as a program alone has no box, and says so when it is put in.

**What you set of it stays yours.** Where the newer version has no such thing any more, or it is of another kind, that row is set aside in your file with why, and `live` says so. Nothing of it is lost, and
what the newer one brings besides is as its maker meant it.

Another program that comes under the same name begins with none of it, and says so. `back` gives each its own again. A newer version is told from another program by the names that its maker gave: what its pages are called, what they keep, and what can be
set. As long as one of the three is mostly as it was, it is the same application. Should WeaverOS be wrong there, `live garden lay 1.0` has what you set of 1.0.

## Set it as you like

`live garden` shows first what its maker lets you set: how fast it grows, how large its letters are. Change one, and the garden has it at once. It is yours from then on, `b` brings back what was meant, and
`config garden open` opens the file in which all of it stands. What an application does not name there cannot be set.

`live garden give spring` makes a small file of what you set, to hand on. Whoever drops it on the window of their garden has it so too. [The terminal's page](terminal.md#live) has the keys.

## Look inside while it runs

`live garden` shows what it keeps, by name, as it changes: how many cans, which plants. You can take hold of a value there and make it another, and take that back with one key. [The terminal's page](terminal.md#live) has
all of it.

## Open it, and change it

Some applications are made of a text and nothing else. `open answers` opens that text in your own editor, or on [your table](options.md#the-session) when you have one, and says so when an application is made in C++ and has none. In `F11` it is `e` on its row in Status, or in the menu of the right mouse button there.

```text
open answers
answers 1.0 lies on your table. What you change there counts here at once.
```

- **What you write counts in the one that runs**, with all that it has counted, each time the file is saved. A text that it falls over is refused, and it goes on by the one from before.
- **A row that you typed away takes with it what was counted by its name.** That is set aside before, and you are told. The text of before has it again, also when you only undo it.
- **What a row says can be set is as the text means it now.** What you set yourself stays yours, whatever the text says.
- **`open answers back`** has the text as it was when you opened it.
- **`open answers keep`** makes the next version of it, which nobody asks you about, as it is yours. Out of 1.0 comes 1.0.1, so that the next one of its maker is newer still. `back answers` returns to the one before.

Only you can do this. An agent is not told the text as you have it by now, and can write to you what it would change.

## Close it, or be rid of it

`close garden` puts down what it keeps, and it stays closed, after a restart too. The cross of its window only puts that away:
the application stands still, and `launch garden` shows it again.

`drop garden` takes it out: its files, the version before, and that you had allowed it. When it keeps something, `drop` first says
how much, and does nothing until you say one of these:

- `drop garden --keep` leaves what it kept. Whatever is put in as `garden` later goes on with that. Where that is something else, which cannot read it, what the garden kept is set aside, and is there again with the garden.
- `drop garden --delete-kept` deletes it, with all that was set aside of it. There is no way back.

What you **denied**, under "More about it" or when an agent asked, stays denied. You take that back [as root](terminal.md#root).

## When something is wrong

| `apps` says | What to do |
|---|---|
| its files are gone | `take` its .zip again. What it kept is still there |
| it brought the session down twice within an hour | `back garden`, if that began with a newer one; or `launch garden` to try it once more |
| nothing by that name is here, and it keeps something still | nothing, or `drop garden --delete-kept` |

`take` refuses a .zip that is broken, that holds a link, a path out of its folder or two names that Windows takes for one, that is larger than 1 GB or holds more than
2,000 files or 2 GB, and one that was built for another version of WeaverOS. It says which, and what you had stays as it was. If the power goes while you put in, upgrade or take out,
the next start finishes that or undoes it.

## What `get` guards you from, and what not

- **It refuses** an address that is not GitHub's or not `https`, a page that sends it on to anybody else, a page that another account has now, a file that is not what its release says (its
  sum, size, name, version, or whether it is boxed), and a .zip that unpacks to more than 2 GB. Nothing of these is left on your PC.
- **The window tells you**, and leaves it to you: which page and release it is from; that it comes from elsewhere than the one you have, or is not the one that WeaverOS's list means; that its name is nearly another's, as `rea1m` is; and that it is
  native.
- **The box holds** what runs then, whoever made it: it reaches no network, starts no program, and reads none of your files but its own.
- **Nothing tells you whether its maker means well.** If somebody has got into a maker's GitHub account, what they put there has the right sum too. A boxed one can then show you what it likes in its own window, so type no password into it. A native one can do
  what you can.

## What an agent may do

An agent may look, put in, open, close and go back, and `get` what the list has by its name. Every new build that it brings waits for your answer. Only you name another address, as one
can carry words out. Only you see and change what one keeps while it runs, take an application out, say `--as-it-was`, take a .zip from another PC, and put in one whose code you allowed already and whose files are others.

## Closing summary

You should now be able to do the following:

- See what you could have, have it, and look whether there is a newer one.
- Put an application in, and say what your yes, your no and the no under "More about it" do.
- Upgrade one, and return to the version before.
- Close one, open it again, and take it out with or without what it kept.
