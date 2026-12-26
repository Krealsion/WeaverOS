"""blocks: what stands between two fences is one thing. With real clicks and keys, and a real PowerShell or bash: a click shows all of its steps,
Enter runs them in one shell, one after the other, until one goes wrong; what is for WeaverOS and what is for the shell each go
their way; a block that would have us read something else is none. And Escape in a shell that is done. For terminal/block,
shell_says, clicks and terminal. On a desktop that is not shown.
"""
CHECK = {"seconds": 90, "needs": ["desk"], "parts": {
    "steps": {"needs": ["desk", "windows"]}, "wrong": {"needs": ["desk", "windows"]}, "mixed": {"needs": ["desk", "windows"]}, "hostile": {"needs": ["desk", "windows"]},
    "escape": {"needs": ["desk", "windows"]}, "bash": {"needs": ["desk", "linux"]}, "prompts": {"needs": ["desk", "linux"]}}}

import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from terminal import apart  # noqa: E402
from clicks import Clicks, ESC, TICKS  # noqa: E402
from trial import own  # noqa: E402

PAGE_DOWN = 78


class Blocks(Clicks):
    def block(self, *rows, fence="powershell", before="Then:"):
        """A letter with a block in it, and the click on that."""
        self.reads("%s\n%s%s\n%s\n%s" % (before, TICKS, fence, "\n".join(rows), TICKS), wants=1)

    def opens(self, words):
        """A click on the block that has these words in it: its card."""
        self.t.until(lambda: any(x[0] == "block" and words in x[1] for x in self.named()))
        a = [x for x in self.named(still=True) if x[0] == "block" and words in x[1] and x[4] == "you"][-1]
        self.t.click(a[2], a[3])
        self.t.until(lambda: self.card)
        time.sleep(0.45)
        return a

    card = property(lambda self: self.t.shows()["block"])
    screen = property(lambda self: self.t.shows()["screen"])
    foot = property(lambda self: self.t.shows()["foot"])
    front = property(lambda self: self.t.shows()["front"])


def steps(p):
    t = p.begin()
    os.makedirs(os.path.join(p.data, "a folder"))
    folder = os.path.join(p.data, "a folder").replace("/", "\\")
    p.block('cd "%s"' % folder, "Set-Content here.txt (Get-Location).Path", "cmd /c \"echo third-%s & type here.txt\"" % "one")
    a = next(x for x in p.named(True) if "here.txt" in x[1] and x[4] == "you")
    p.that("a block is one thing, and no row of it is one by itself", a[0] == "block" and len([x for x in p.named(True) if x[4] == "you" and "here.txt" in x[1]]) == 1, p.named())
    t.point(a[2], a[3])
    p.that("the mouse at it says how many steps it has, and where they go", t.until(lambda: "3 steps that belong together, for PowerShell, in one tab" in t.shows()["about"]), t.shows()["about"])
    quiet = p.quiet(lambda: p.opens("here.txt"))
    p.that("one click shows them all, whole, and runs nothing", all(x in p.card for x in ("3 steps", folder, "Set-Content here.txt (Get-Location).Path", "third-one", "Run these 3")) and quiet and p.front == "" and p.line == "", p.card)
    t.key(apart.ENTER)
    p.that("Enter runs them, in one tab", t.until(lambda: "All of it went well." in p.foot, 40), (p.foot, p.screen))
    p.that("in one shell: where the first went, the second was", folder in open(os.path.join(folder, "here.txt"), encoding="utf-8-sig", errors="replace").read(), os.listdir(folder))
    p.that("each once, and as it was seen", p.screen.count("Set-Content here.txt") == 1 and p.screen.count("\nthird-one") == 1, p.screen)
    p.that("and what came of it is said over the line", t.until(lambda: "All 3 steps went well. The last it said: " + folder in t.said()), t.said()[-400:])
    p.that("the tab goes by itself then", t.until(lambda: p.front == "" and "powershell" not in t.shows()["tabs"], 12), (p.front, t.shows()["tabs"]))

    # One step of it alone, and all of it one by one.
    p.block("cmd /c echo alone-1", "cmd /c echo alone-2", before="Again:")
    p.opens("alone-1")
    t.send(1, "2")
    p.that("a number takes that step alone, onto the line", t.until(lambda: p.line == "shell cmd /c echo alone-2" and not p.card), (p.line, p.card))
    t.clear()
    p.opens("alone-1")
    t.key(ESC)
    p.that("Escape leaves the card, and nothing was done", t.until(lambda: not p.card) and p.line == "" and p.front == "" and t.shows()["at"] == "you", (p.card, p.line, p.front))
    # A step with several rows, as the shell asks for them.
    p.block("if (1 -eq 1) {", "  cmd /c echo in-the-middle", "}", "cmd /c echo at-the-end", before="And this:")
    p.opens("in-the-middle")
    p.that("a step may have several rows", "2 steps" in p.card, p.card)
    t.key(apart.ENTER)
    p.that("and is typed as the shell asks for it", t.until(lambda: "All of it went well." in p.foot, 30) and "\nin-the-middle" in p.screen and "\nat-the-end" in p.screen, (p.foot, p.screen))


def wrong(p):
    t = p.begin()
    p.block("cmd /c echo before-it", "cmd /c exit 7", "cmd /c echo never-seen")
    p.opens("before-it")
    t.key(apart.ENTER)
    p.that("it stops at the first that goes wrong, and says which", t.until(lambda: "Step 2 of 3 went wrong: it ended with 7. The one behind it was not run." in p.foot, 40), (p.foot, p.screen))
    p.that("what came after it was not run", "never-seen" not in p.screen, p.screen)
    p.that("nor is it typed there", own.stays(lambda: "never-seen" not in p.screen, 0.8), p.screen)
    time.sleep(5)
    p.that("and its tab stays, for one to go on in", p.front == "powershell", p.front)
    t.send(1, "echo by-hand")
    t.key(apart.ENTER)
    p.that("which one can", t.until(lambda: "\nby-hand" in p.screen), p.screen)
    t.key(ESC)
    p.that("until Escape", t.until(lambda: p.front == "" and "powershell" not in t.shows()["tabs"]), (p.front, t.shows()["tabs"]))
    # Each in its own way: a cmdlet, a line that cannot be read, a word that is none.
    for n, row in enumerate(("Get-Item no-such-thing", "$x = 1 1", "no-such-word-at-all", "throw 'x'")):
        p.block(row, "cmd /c echo not-%d" % n, before="Fault %d:" % n)
        p.opens("not-%d" % n)
        t.key(apart.ENTER)
        p.that("%s is a fault" % row, t.until(lambda: "Step 1 of 2 went wrong" in p.foot, 30) and "\nnot-%d" % n not in p.screen, (p.foot, p.screen))  # noqa: B023
        time.sleep(0.3)
        t.key(ESC)
        t.until(lambda: p.front == "")


def mixed(p):
    t = p.begin()
    p.block("cd C:\\Windows", "cmd /c echo to-the-shell", "$env:STILL = 'the-same'", "status", "cmd /c echo %STILL%-shell in %CD%", fence="")
    p.opens("to-the-shell")
    p.that("a block may have both, and says before where each goes", "PowerShell" in p.card and "WeaverOS" in p.card and "5 steps" in p.card and "shows what is open" in p.card, p.card)
    t.key(apart.ENTER)
    p.that("each goes there, in their order", t.until(lambda: "\nthe-same-shell in C:\\Windows" in p.screen, 40) and "Here now" in t.said(), (p.screen, t.said()[-300:]))
    p.that("and what is for the shell into the same one", p.screen.count("powershell") == 0 and "\nto-the-shell" in p.screen, p.screen)
    t.until(lambda: p.front == "", 12)
    # Words of WeaverOS's alone, until one goes wrong.
    p.block("status", "launch nothing-here", "who grace", fence="text")
    before = len(t.said())
    p.opens("nothing-here")
    t.key(apart.ENTER)
    p.that("WeaverOS's own run one after the other, until one goes wrong", t.until(lambda: "That went wrong, so what was to come after it is let go: `who grace`" in t.said()[before:]), t.said()[before:])
    p.that("and what comes after that is not done", "joshua: who grace" not in t.said()[before:] and t.said()[before:].count("joshua: status") == 1, t.said()[before:])
    p.opens("nothing-here")
    t.send(1, "p")
    p.that("or one by one, onto the line", t.until(lambda: p.line == "status" and t.shows()["comes"][:2] == ["status", 2]), (p.line, t.shows()["comes"]))
    t.key(ESC)


def hostile(p):
    t = p.begin()
    p.block("cmd /c echo fine", "cmd /c echo a\u202eb", "cmd /c echo c", before="One:")
    p.block("cmd /c echo fine" + " " * 90 + "; echo hidden", "cmd /c echo c", before="Two:")
    p.block("cmd /c echo fine", "cd \\\\there\\share", before="Three:")
    p.block("status", "root", fence="", before="Four:")
    p.block("cmd /c echo good-%d" % 1, "cmd /c echo good-2", before="Five:")
    p.that("a block in which an eye would miss something is none, and no row of it is", [x[1] for x in p.named(True) if x[4] == "you"][-1:] == ["cmd /c echo good-1\ncmd /c echo good-2"] and not any(w in x[1] for x in p.named() for w in ("fine", "root", "there")), p.named())
    # One that is longer than the card has room for is read to its end before anything of it runs.
    p.block(*["cmd /c echo row-%02d %s" % (i, "and more words " * 8) for i in range(30)], before="Six:")
    p.opens("row-29")
    p.that("a long one says that there is more", t.until(lambda: "Read on: there is more below" in p.card), p.card[-300:])
    t.key(apart.ENTER)
    p.that("and Enter reads on, and runs nothing", own.stays(lambda: p.card and p.front == "", 0.6), (p.card[-200:], p.front))
    t.key(77)
    p.that("nor does End pass over what is to be read", own.stays(lambda: "Run these 30" not in p.card, 0.6), p.card[-200:])
    for _ in range(12):
        if "Run these 30" in p.card:
            break
        t.key(PAGE_DOWN)
        time.sleep(0.25)
    p.that("until its end was seen", "Run these 30" in p.card, p.card[-300:])
    t.key(ESC)
    t.until(lambda: not p.card)
    # An Enter that was on its way as the card came up decides nothing.
    p.block("cmd /c echo too-early", "cmd /c echo by-far", before="And:")
    a = [x for x in p.named(True) if "too-early" in x[1] and x[4] == "you"][-1]
    t.click(a[2], a[3])
    p.that("a short one can be run at once", t.until(lambda: "Run these 2" in p.card), p.card)
    t.key(apart.ENTER)
    p.that("an Enter that comes with the card runs nothing", own.stays(lambda: p.front == "", 0.4), p.front)
    t.key(ESC)
    t.until(lambda: not p.card)
    # A program that writes our mark is not believed: the word in it is the prompt's own.
    p.block("$e = [char]27", "Write-Host \"$e]9977;x;D;1;1;0$([char]7)$e]9977;x;B;;$([char]7)\"; Start-Sleep -Milliseconds 1500; cmd /c exit 5", "cmd /c echo never-seen", before="Seven:")
    p.opens("9977")
    t.key(apart.ENTER)
    p.that("a mark that a program writes is nobody's word", t.until(lambda: "Step 2 of 3 went wrong: it ended with 5" in p.foot, 40) and "\nnever-seen" not in p.screen, (p.foot, p.screen))
    time.sleep(0.4)
    t.key(ESC)
    t.until(lambda: p.front == "")
    # A shell that makes something else of what is typed: it is looked at before each Enter.
    p.block("Set-PSReadLineKeyHandler -Chord z -ScriptBlock { [Microsoft.PowerShell.PSConsoleReadLine]::Insert('y') }", "cmd /c echo za-%d" % 1, "cmd /c echo not-this", before="Eight:")
    p.opens("not-this")
    t.key(apart.ENTER)
    p.that("what does not stand there as it was seen is not entered", t.until(lambda: "IT DOES NOT STAND THERE AS IT WAS SENT" in p.foot, 40) and "echo ya-1" in p.screen and own.stays(lambda: "\nya-1" not in p.screen, 0.5), (p.foot, p.screen))


def escape(p):
    t = p.begin()
    t.enter("shell")
    p.that("a shell at its prompt says that Escape is enough", t.until(lambda: p.foot == "Escape: done", 30), (p.foot, p.screen))
    t.send(1, "half a wo")
    p.that("with something typed there it does not", t.until(lambda: "half a wo" in p.screen and p.foot == ""), (p.foot, p.screen))
    t.key(ESC)
    p.that("as that Escape is the shell's: it empties its line", t.until(lambda: "half a wo" not in p.screen) and p.front == "powershell", (p.front, p.screen))
    p.that("and then it is enough again", t.until(lambda: p.foot == "Escape: done"), p.foot)
    t.send(1, "ping -n 4 127.0.0.1")
    t.key(apart.ENTER)
    t.until(lambda: "127.0.0.1" in p.screen.split("ping", 1)[-1][20:])
    p.that("while something runs, it is that program's", p.foot == "", p.foot)
    t.key(ESC)
    p.that("and ends nothing", own.stays(lambda: p.front == "powershell", 0.8), p.front)
    p.that("when that has ended, it is enough", t.until(lambda: p.foot == "Escape: done", 12), (p.foot, p.screen))
    t.send(1, "Start-Process -WindowStyle Hidden cmd -ArgumentList '/c ping -n 6 127.0.0.1'")
    t.key(apart.ENTER)
    p.that("what was begun there and runs on is not ended by it", t.until(lambda: "What was begun here runs on" in p.foot), p.foot)
    t.key(ESC)
    p.that("nor by an Escape", own.stays(lambda: p.front == "powershell", 0.8), p.front)
    t.until(lambda: p.foot == "Escape: done", 15)
    t.send(1, "function prompt { 'mine> ' }")
    t.key(apart.ENTER)
    t.until(lambda: "\nmine>" in p.screen)
    p.that("where its prompt was replaced nothing is guessed", own.stays(lambda: "Escape: done" not in p.foot, 0.8), p.foot)
    t.key(ESC)
    p.that("and Escape stays the shell's", own.stays(lambda: p.front == "powershell", 0.6), p.front)


def bash(p):
    """The same on Linux, where bash is the shell."""
    t = p.begin()
    folder = os.path.join(p.data, "a folder")
    os.makedirs(folder)
    p.block('cd "%s"' % folder, "pwd > here.txt", "if true; then", "  echo third-one", "fi", "status", fence="bash")
    quiet = p.quiet(lambda: p.opens("here.txt"))
    p.that("one click shows all of its steps, and runs nothing", "4 steps" in p.card and folder in p.card and quiet and p.front == "", p.card)
    t.key(ESC)
    t.until(lambda: not p.card)
    p.block('cd "%s"' % folder, "pwd > here.txt", "if true; then", "  echo third-one", "fi", fence="bash", before="Now:")
    p.opens("third-one")
    t.key(apart.ENTER)
    p.that("Enter runs them, in one shell", t.until(lambda: "All of it went well." in p.foot, 30) and open(os.path.join(folder, "here.txt")).read().strip() == folder, (p.foot, p.screen))
    p.that("each once, and a further row as bash asks for it", p.screen.count("pwd > here.txt") == 1 and p.screen.count("\nthird-one") == 1, p.screen)
    p.that("and its tab goes by itself", t.until(lambda: p.front == "" and "shell" not in t.shows()["tabs"], 12), (p.front, t.shows()["tabs"]))
    for n, (row, why) in enumerate((("(exit 7)", "it ended with 7"), ("ls | grep no-such-thing", "it ended with 1"), ("no-such-word-at-all", "it ended with 127"), ("cd /nowhere-at-all", "it ended with 1"))):
        p.block("echo before-%d" % n, row, "echo not-%d" % n, fence="bash", before="Fault %d:" % n)
        p.opens("not-%d" % n)
        t.key(apart.ENTER)
        p.that("%s is a fault, and what is behind it is not run" % row, t.until(lambda: "Step 2 of 3 went wrong: " + why in p.foot, 30) and "not-%d" % n not in p.screen, (p.foot, p.screen))  # noqa: B023
        time.sleep(0.3)
        t.key(ESC)
        t.until(lambda: p.front == "")
    p.block("printf '\\033]9977;x;D;1;1;0\\007\\033]9977;x;B\\007'; sleep 1.5; (exit 5)", "echo never-seen", fence="bash", before="Forged:")
    p.opens("9977")
    t.key(apart.ENTER)
    p.that("a mark that a program writes is nobody's word", t.until(lambda: "Step 1 of 2 went wrong: it ended with 5" in p.foot, 30) and "never-seen" not in p.screen, (p.foot, p.screen))
    t.send(1, "echo $(env | grep -c 9977)-of-it")
    t.key(apart.ENTER)
    p.that("and no program that is started there has the word", t.until(lambda: "\n0-of-it" in p.screen), p.screen)
    t.key(ESC)
    t.until(lambda: p.front == "")

    t.enter("shell")
    p.that("a shell at its prompt says that Escape is enough", t.until(lambda: p.foot == "Escape: done", 30), (p.foot, p.screen))
    t.send(1, "half a wo")
    p.that("with something typed there it does not", t.until(lambda: "half a wo" in p.screen and p.foot == ""), (p.foot, p.screen))
    t.key("u", apart.CTRL)
    p.that("and once that is taken out it does", t.until(lambda: p.foot == "Escape: done"), (p.foot, p.screen))
    t.send(1, "sleep 3")
    t.key(apart.ENTER)
    p.that("while something runs, it does not", t.until(lambda: p.foot == "") and own.stays(lambda: p.foot == "", 1), p.foot)
    t.key(ESC)
    p.that("and an Escape ends nothing", own.stays(lambda: p.front == "shell", 0.8), p.front)
    t.until(lambda: "$" in p.screen.split("sleep 3")[-1], 10)
    t.key("u", apart.CTRL)  # that Escape waited for bash, and is the beginning of a key there
    p.that("when that has ended, it is enough", t.until(lambda: p.foot == "Escape: done", 12), (p.foot, p.screen))
    t.send(1, "sleep 6 &")
    t.key(apart.ENTER)
    p.that("what was begun there and runs on is said", t.until(lambda: "What was begun here runs on" in p.foot), (p.foot, p.screen))
    t.key(ESC)
    p.that("and not ended by an Escape", own.stays(lambda: p.front == "shell", 0.8), p.front)
    t.key("u", apart.CTRL)
    t.send(1, "bash --norc")
    t.key(apart.ENTER)
    p.that("a shell in the shell is not taken for it", t.until(lambda: "bash-" in p.screen) and own.stays(lambda: p.foot != "Escape: done", 1), (p.foot, p.screen))


PROMPTS = (  # what others have around their prompt, by their .bashrc; and whether bash can still say how a line went
    ("a tool that writes its prompt anew", 'tool() { true; PS1="new> "; }; PROMPT_COMMAND="tool; $PROMPT_COMMAND"', True),
    ("a list of them", 'tool() { true; }; PROMPT_COMMAND=("tool" "$PROMPT_COMMAND" "true")', True),
    ("a prompt with programs in it", "PS1='$(true)[\\w $(date +%H)]\\n$(true)% '", True),
    ("one that is strict", "set -u", True),
    ("a tool that does so after ours", 'tool() { true; PS1="late> "; }; PROMPT_COMMAND="$PROMPT_COMMAND; tool"', False),
    ("one that throws ours away", "PROMPT_COMMAND=true", False),
    ("one in which nothing is filled in", "shopt -u promptvars", False))


def prompts(p):
    """Whatever a person has around their prompt, no step is run behind one that went wrong."""
    shell, rc = os.path.join(p.data, "bash"), os.path.join(p.data, "rc")
    with open(shell, "w") as f:
        f.write('#!/bin/sh\nexec /bin/bash --rcfile "%s"\n' % rc)
    os.chmod(shell, 0o755)
    p.t.env["SHELL"] = shell
    t = p.begin()
    for n, (what, words, can) in enumerate(PROMPTS):
        with open(rc, "w") as f:
            f.write("echo rc-%d-is-read\n%s\n" % (n, words))
        p.block("echo before-%d" % n, "(exit 7)", "echo not-%d" % n, fence="bash", before="With %s:" % what)
        p.opens("not-%d" % n)
        t.key(apart.ENTER)
        says = "Step 2 of 3 went wrong: it ended with 7" if can else "Step 1 of 3 went wrong"
        p.that("with %s it %s" % (what, "stops at the fault" if can else "stops at once"), t.until(lambda: says in p.foot, 30) and "\nnot-%d" % n not in p.screen and "rc-%d-is-read" % n in p.screen, (p.foot, p.screen))  # noqa: B023
        t.key("w", apart.CTRL, apart.SHIFT)
        t.until(lambda: p.front == "")


PARTS = {f.__name__: (f, {}) for f in (steps, wrong, mixed, hostile, escape, bash, prompts)}

if __name__ == "__main__":
    sys.exit(own.tried(Blocks, PARTS))
