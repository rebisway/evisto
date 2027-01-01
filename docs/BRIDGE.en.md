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

Without PowerShell but with Python: `python tools/bridge.py game.txt samples/python-examples` (options `--renderer`, `--width`, `--height`, `--timeout`, `--exe`, `--reference`).

## Checking the result

| Command | Effect |
|---|---|
| `expect CHANNEL VALUE` | fails unless the channel has this value |
| `waitfor CHANNEL VALUE [FRAMES]` | waits for this value, 600 frames at most, then fails |

Failures and unknown commands are summed up with their line number, and the launcher fails. `-Reference FOLDER` compares each PNG of the folder with the shot of the same name, within 2 levels per pixel. Shoot during `present`: creation mode shows the path of the temporary copy.

`set` writes a number, `true`, `false` or a text. `click`, `rclick` and `drag` take `ctrl`, `shift` and `alt` at the end of the line.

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
| `key KEY [ctrl] [shift] [alt]` | `a` to `z`, `0` to `9`, `f1` to `f12`, `enter`, `escape`, `tab`, `space`, `delete`, `backspace`, `left`, `right`, `up`, `down`, `home`, `end`, `pageup`, `pagedown`, `minus`, `equal`, `kpadd`, `kpsub` |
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
| `set CHANNEL VALUE` | writes a number, a boolean or a text to a channel |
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

## Other commands

N is a slide and K an element, both numbered from 1.

### Creating and files

| Command | Effect |
|---|---|
| `template NAME` | new presentation from a template folder |
| `newwindow [M L S T]` | new presentation window, with model, layout, shape and theme numbers |
| `library [save\|use\|delete NAME]` | slide library; alone, opens it |
| `importlook PATH` | takes the colours and styles of a presentation |
| `importdoc FILE` | imports a PowerPoint or Impress file |
| `import FILE` | adds a SVG or DXF drawing |
| `drop FILE` | as a file dropped on the window |
| `pdf FILE [PAGE]` | adds a PDF page; `pdf page N` changes the selected one |
| `new_table` | new data table |
| `thumbnail FILE` | adds the thumbnail of a presentation |
| `thumbnails` | updates the thumbnails |
| `widgetfile export\|import FILE` | writes or reads a widget file |
| `widgetexport` | opens the export window for the selection |
| `widgetsave FILE` | exports with the texts and picture of that window |
| `widgets [FILE\|CATEGORY [ID]] [guide]` | widget library |
| `objects [N]` | media library, on category N |
| `object NAME` | adds a drawing of the library |
| `objectlib import\|delete PATH` | imports a folder, or deletes |
| `objectlib rename PATH NAME` | renames |
| `objectlib add FILE CATEGORY` | adds a file |
| `modules` | modules window |
| `installmodule FILE` | installs a module |
| `removemodule NAME` | removes a module |
| `passphrase TEXT` | sets the passphrase of the secrets |

### Layout and look

| Command | Effect |
|---|---|
| `layout NAME` | `wheel snake line grid free star spiral tree nested rectangle` |
| `shape NAME` | shape of the slides: `disc square none` |
| `columns N` | columns of the layout |
| `title_scale F` | size of the title, 0.2 to 10 |
| `transition NAME [S [X1 Y1 X2 Y2]]` | `default fly fade page flip zoom`, duration, pace curve |
| `opening NAME [S]` | `none auto zoom_out grow spin enter appear deal follow unfold drop gather tour`; `opening play` plays it |
| `highlight DIM SHADOW FRAME [GLOW [ZOOM BLUR]]` | highlight of the current widget |
| `angle N K DEG` | rotates an element |
| `style new\|apply\|delete N K [NAME]` | styles of an element; texts also take `size V` and `rename NAME` |

### Selection and editing

| Command | Effect |
|---|---|
| `selectmany N K...` | selects several elements |
| `copy, cut, paste` | clipboard of the selection |
| `copy_picture` | copies the slide or element as a picture |
| `copy_content` | copies the content of the selected element |
| `edittext` | edits on the slide |
| `align N` | 0 left, 1 centre, 2 right, 3 top, 4 middle, 5 bottom, 6 spread across, 7 spread down |
| `order N` | 0 front, 1 forward, 2 backward, 3 back |
| `combine N` | 0 union, 1 difference, 2 intersection, 3 exclusion |
| `grow D` | offsets the outline of the selected shape |
| `split` | splits a drawing into shapes |
| `points` | edits the points |
| `pen [polygon\|curve]` | drawing tool |
| `connector` | connector tool |
| `connect` | connects the selection |
| `route N` | connector: 0 straight, 1 elbow, 2 curve |
| `heads A B` | line ends: 0 none, 1 triangle, 2 stealth, 3 open, 4 circle, 5 diamond, 6 bar |
| `join [A B]` | links two slides |
| `find [TEXT [BY]]` | find and replace window |
| `rename OLD NEW` | renames a channel; `renamechannel` also prints the result |
| `renamechannels FIND BY` | renames the channels of the selection |
| `duplicatechannels` | duplicates with new channels |
| `hold ctrl\|shift\|left\|right` | holds that key or button; `hold` alone releases |
| `holdkeys LETTER...` | holds these letters, releases the others |
| `mouse X Y` | sends one mouse position |

### Talk, view and recording

| Command | Effect |
|---|---|
| `next whole` | next step without zoom |
| `level N` | zooms one level in or out (`1` or `-1`) |
| `view X Y Z` | places the camera |
| `back` | returns to the previous presentation |
| `activate N K` | clicks an element as in a talk |
| `talkroute [NAME]` | route of the talk |
| `presenter` | presenter screen |
| `presentershot FILE` | screenshot of the presenter screen |
| `rehearse` | starts a rehearsal |
| `duration S` | planned length |
| `ink pen\|highlighter\|eraser\|off` | drawing during the talk |
| `comment [TEXT]` | adds a comment, with a reply |
| `comments` | list of the comments |
| `record start\|play\|pause\|end\|dub\|window` | recording |
| `record seek S` | goes to that time |
| `record step I S` | duration of step I |
| `record cut A B` | removes the events from A up to B |
| `record voice on\|off` | records the voice or not |
| `record test` | test signal instead of the microphone |
| `record movie FILE H FPS [vertical] [nomargins] [auto] [music=FILE]` | movie options |
| `exportpng FOLDER slides W` | images W pixels wide |

### Scripts, simulation and tests

| Command | Effect |
|---|---|
| `scripts trust` | allows and remembers; `scripts` alone opens the window |
| `scripteditor` | opens or closes the editor |
| `scriptrecord N K` | records a frame of a script |
| `scriptstep N` | goes to step N of the record |
| `scriptfile FILE` | inserts a file in the script |
| `scriptmodule save\|NAME` | saves or opens a module of `packages` |
| `editgrab` | toggles the input capture of a script in creation mode |
| `algorithm N K reset\|step\|run` | drives an algorithm |
| `camera test\|list\|on\|off` | camera; `test` uses a fixed picture |
| `clipboard FILE` | a file replaces the clipboard |
| `benchmark [N]` | times N frames (600) |

### Windows

| Command | Effect |
|---|---|
| `prefs, information, properties, widget` | preferences, file information, properties |
| `palette [TEXT]` | command palette |
| `logwindow, channelspanel` | log, channel inspector |
| `connectionswindow, profilewindow, historywindow` | connections, profile, history |
| `timeline` | timeline of appearances |
| `about` | About window |
| `splash S\|play` | splash screen |
| `welcome done\|reset` | first start, done or not (saved in the preferences) |

## When the result is not what you expect

| What you see | What to do |
|---|---|
| the screenshot shows a move under way | raise the `wait` after `goto` |
| a script shows a warning and does not run | add `scripts allow` after `open` |
| the click selects the element and does not use it | add `edit` to leave creation mode |
| `unknown command` in `stdout.txt` | correct the name or the arguments of the command |
| `Bridge timed out` | raise `-Timeout` |

The commands for the mouse, the keyboard and the screenshots come from [imgui-app](../third/imgui-app/docs/guide.md#testing-the-interface-from-a-script) and work in any program built on it.
