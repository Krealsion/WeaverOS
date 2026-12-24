# Your applications

## Summary

What runs in WeaverOS with a window of its own is an application of yours: you put it in once, and call it by its
name from then on. This page is about its whole life, in the words you type in [the terminal](terminal.md). It assumes that
somebody gave you a .zip with one in it. How such a .zip is made stands in
[starting out](start.md#hand-a-piece-to-somebody).

| To | Type |
|---|---|
| see what there is | `apps`, or `apps garden` for all of one |
| put one in, or a newer one | `take "C:\Users\ada\Downloads\garden.zip"` |
| open it, or bring its window back | `launch garden` |
| close it | `close garden` |
| return to the version before | `back garden` |
| be rid of it | `drop garden` |

A name may be typed in large or small letters. `open` is another word: it opens a text program. `close` with nothing
after it closes the terminal.

## Put one in

`take` unpacks the .zip, and the session's dialog asks you before anything of it runs. Its first line says which of two
kinds it is. A **boxed** one has its window and what it keeps, and reaches nothing else of yours. A **native** one is a program, and can do
on your PC what you can. [What that means](start.md#boxed-and-native) is worth reading once.

Say yes, and it is installed, and opens. Say no, and nothing of it is left. Until you answer, no other .zip by that name is
taken: your answer is about the one you read of.

An address (`https://...`) is not taken yet. Fetch the .zip with your browser, and `take` what that saves.

## See what there is

```text
garden    1.1  boxed   open since 2026-12-24 00:10    keeps 322 bytes  by ada: It counts what grows.
calendar  2.0  native  closed since 2026-12-23 21:40  keeps 1.2 MB     by ada: Days, and what is in them.
```

A row ends with who put it in, and with what its maker says it is. A second line stands under one that has a trouble, and under one
whose newer version waits for your answer. What runs from the folder it was built in is listed too, as `NOT INSTALLED`.

## A newer one

`take` the newer .zip. The dialog names both versions, and says so when the one you take is older. Until you answer, the one you have goes on.
Say no, and it stays. Say yes, and the newer one runs in its place, with what the other kept.

Was the other better? `back garden` returns to it, with what is kept now, and `back garden` once more brings the newer one again. If
the newer one has spoiled what was kept, `back garden --as-it-was` gives back what there was when it came. What you did
since then is gone with that, but for the pictures of its window. Each `back` asks you, as it changes what runs. The version before is there until the next newer one comes.

## Close it, or be rid of it

`close garden` puts down what it keeps, and it stays closed, after a restart too. The cross of its window only puts that away:
the application stands still, and `launch garden` shows it again.

`drop garden` takes it out: its files, the version before, and that you had allowed it. When it keeps something, `drop` first says
how much, and does nothing until you say one of these:

- `drop garden --keep` leaves what it kept. Whatever is put in as `garden` later goes on with that.
- `drop garden --delete-kept` deletes it. There is no way back.

What you **denied** stays denied. You take that back [as root](terminal.md#root).

## When something is wrong

| `apps` says | What to do |
|---|---|
| its files are gone | `take` its .zip again. What it kept is still there |
| it brought the session down twice within an hour | `back garden`, if that began with a newer one; or `launch garden` to try it once more |
| nothing by that name is here, and it keeps something still | nothing, or `drop garden --delete-kept` |

`take` refuses a .zip that is broken, that holds a link, a path out of its folder or two names that Windows takes for one, that is larger than 1 GB or holds more than
2,000 files or 2 GB, and one that was built for another version of WeaverOS. It says which, and what you had stays as it was. If the power goes while you put in, upgrade or take out,
the next start finishes that or undoes it.

## What an agent may do

An agent may look, put in, open, close and go back. Every new build waits for your answer in the dialog, whoever asks. Only you
take an application out, and only you say `--as-it-was`, as both lose something of yours. Only you put in one whose code is allowed
already and whose files are others, since nobody would ask you about those, and only you take a .zip from another PC.

## Closing summary

You should now be able to do the following:

- Put an application in, and say what your yes and your no do.
- Upgrade one, and return to the version before.
- Close one, open it again, and take it out with or without what it kept.
