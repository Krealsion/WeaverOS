# Prompts, in parts

An agent's prompt is a **role**, then any number of **add-ons**, then its **seat**. Each is one Markdown
file:

| Folder | What it says | There now |
|---|---|---|
| `roles` | how to think and work | `builder` |
| `addons` | what to keep in mind for one kind of task | `careful` |
| `seats` | who the agent is here, and what is its own | `sample` |

```powershell
python kit/prompts/compose.py sample
```
```powershell
python kit/prompts/compose.py sample --role builder --with careful
```

`sets.json` names each seat's role and add-ons. Write your own seats, and copies of the others that say
what you want: these are only here to begin from. What a task asks wins wherever it and these disagree.
