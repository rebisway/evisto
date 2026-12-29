# Driving Evisto from a script: the bridge

The bridge plays a text file in Evisto as a person would: open, click, type, change slides, take screenshots. Use it to check a presentation after a change, or to make all its screenshots again at once.

*Français : [BRIDGE.fr.md](BRIDGE.fr.md).*

## A first script

Write `game.txt`, one command per line:

```text
# Three explorations, then a save
open {project}
scripts allow
edit
goto 16
wait 60
# three clicks on Explore, one on Save
click 564 358 3
click 645 358
wait 5
shot {out}/saved.png
```

Run it from the `application` folder of the repository:

```powershell
.\tools\bridge.ps1 -Script game.txt -Presentation samples\python-examples
```

It prints the folder which holds `saved.png`:

![Saved games](images/bridge.png)

## What `bridge.ps1` does

- It copies the presentation and Evisto to a temporary folder: the original and your settings do not change.
- `{project}` becomes the path of the copy, `{out}` that of the folder. The script has to open `{project}`.
- Network and hardware connections are refused, and a file stands in for the clipboard.
- Evisto closes at the end of the script.

| Parameter | Default | Role |
|---|---|---|
| `-Script` | | the file of commands |
| `-Presentation` | | an `.evo`, a folder or its `presentation.json` |
| `-Renderer` | `vulkan` | `vulkan` or `opengl` |
| `-Width`, `-Height` | 1600, 900 | size of the window, and so of the screenshots |
| `-Timeout` | 90 | seconds before it is stopped |
| `-Exe` | `bin\Release\evisto.exe` | another executable |
| `-PassThru` | | returns the paths in place of a message |

The folder also holds `data\log.txt`, the log of Evisto, and `stdout.txt`, what the commands print.

Without PowerShell, `evisto --script FILE` plays the same file with your own settings and your real files; write the paths in full.

## Writing a script

- A line which starts with `#` is a comment.
- Each command takes one frame or a few; `wait 60` lets 60 go by, about a second.
- Wait after `goto`, until the move is over, and before `shot`.
- Positions are in pixels from the top left corner of the window. Take a first screenshot to read them, and keep the same window size.
- Slides and elements are numbered from 1. Put a text with spaces in quotes.

## Mouse, keyboard and screenshots

| Command | Effect |
|---|---|
| `wait N` | waits N frames |
| `click X Y [N]` | left click, N times |
| `rclick X Y` | right click |
| `move X Y` | puts the mouse there |
| `drag X1 Y1 X2 Y2` | drags with the left button |
| `wheel N` | wheel, up when N is positive |
| `type TEXT` | types the text, up to the end of the line |
| `key KEY [ctrl] [shift] [alt]` | `a` to `z`, `0` to `9`, `f1` to `f12`, `enter`, `escape`, `tab`, `space`, `delete`, `backspace`, `left`, `right`, `up`, `down`, `home`, `end`, `pageup`, `pagedown` |
| `shot FILE.png` | screenshot of the window, without quotes around the path |
| `log TEXT` | writes the text to `stdout.txt` |
| `quit` | closes Evisto |

## Files and permissions

| Command | Effect |
|---|---|
| `open PATH` | opens a presentation |
| `new` | new presentation |
| `save [PATH]` | saves |
| `scripts allow` | allows the Python scripts of the presentation; `deny` refuses them |
| `connections allow` | allows its connections; `deny` refuses them. The devices which are plugged in then really react |
| `exportpdf FILE [slides]` | PDF; `slides` for one page per slide |
| `exportpng FOLDER [slides]` | PNG images in this folder |
| `record movie FILE [H] [FPS] auto` | movie of the presentation, H pixels high |

## Moving around

| Command | Effect |
|---|---|
| `goto N [K]` | slide N, or its element K |
| `next`, `prev` | next, previous step |
| `overview` | the whole presentation |
| `zoom F` | zoom multiplied by F |
| `edit` | goes from creation mode to reading, and back |
| `present` | starts the presentation, full screen |
| `theme light` | theme of the interface: `light`, `medium` or `dark` |
| `lang fr-fr` | language of the interface |

## Editing

| Command | Effect |
|---|---|
| `select N [K]` | selects a slide or an element |
| `add_slide TITLE` | adds a slide |
| `add_widget N TYPE` | adds an element to slide N: `text`, `image`, `script`… |
| `addshape N SHAPE X Y W H` | adds a shape |
| `scriptcode N K FILE` | replaces the code of a script |
| `title TEXT` | title of the presentation |
| `undo`, `redo` | undoes, does again |
| `dump` | writes the presentation as JSON to `stdout.txt` |

## Reading and writing the channels

| Command | Effect |
|---|---|
| `set CHANNEL N` | writes a number to a channel |
| `channels FILE [TITLE]` | appends the value of every channel to the file |

This script compares the channels before and after, then exports the slides:

```text
open {project}
channels {out}/values.txt before
set speed 12
wait 5
channels {out}/values.txt after
exportpdf {out}/slides.pdf slides
wait 120
```

With `-PassThru`, a PowerShell program reads the results:

```powershell
$r = .\tools\bridge.ps1 -Script channels.txt -Presentation samples\python-examples -PassThru
Get-Content "$($r.Directory)\values.txt"
Select-String "ERROR" $r.Log
```

## When the result is not what you expect

| What you see | What to do |
|---|---|
| the screenshot shows a move under way | raise the `wait` after `goto` |
| a script shows a warning and does not run | add `scripts allow` after `open` |
| the click selects the element and does not use it | add `edit` to leave creation mode |
| `unknown command` in `stdout.txt` | correct the name or the arguments of the command |
| `Bridge timed out` | raise `-Timeout` |

The commands for the mouse, the keyboard and the screenshots come from [imgui-app](../third/imgui-app/docs/guide.md#testing-the-interface-from-a-script) and work in any program built on it.
