# Evisto bridge: reference for AI

Plays a text file of commands in Evisto (UI testing, screenshots, exports).

## Run (from `application/`)
```powershell
.\tools\bridge.ps1 -Script game.txt -Presentation samples\python-examples
```
Works on a temporary copy of Evisto and the presentation; network/hardware connections refused, clipboard is a file; Evisto closes at the end. Output folder: shots, `stdout.txt`, `data\log.txt`.

Parameters: `-Script`, `-Presentation` (`.evo`, folder or `presentation.json`), `-Renderer vulkan|opengl` (vulkan), `-Width 1600 -Height 900`, `-Timeout 90` (s), `-Exe bin\Release\evisto.exe`, `-PassThru` (returns `.Directory`, `.Log` paths).

Without PowerShell: `evisto --script FILE` (real settings and files; absolute paths).

Also available, same behaviour, a Python launcher: `python tools/bridge.py game.txt samples/python-examples [--renderer --width --height --timeout --exe --reference]`; exit 1 on failure.
Reference pictures: `-Reference`/`--reference FOLDER` (shots of the same name, ±2 levels; Python needs Pillow for the tolerance). Shoot during `present`: creation mode shows the temp path.
Failures are summarized as `line N: reason`.

## Syntax
- One command per line; `#` comment; text with spaces in quotes.
- `{project}` = copy path (the script must `open {project}`), `{out}` = output folder.
- Commands take one or a few frames (`wait 60` ≈ 1 s). Wait after `goto`, before `shot`.
- Positions: window pixels from top left (read them on a first shot). Slides/elements numbered from 1.

## Commands
- Input: `wait N`, `click X Y [N]`, `rclick X Y`, `move X Y`, `drag X1 Y1 X2 Y2`, `wheel N` (+ = up), `type TEXT` (rest of line), `key KEY [ctrl] [shift] [alt]` (`a`-`z 0`-`9 f1`-`f12 enter escape tab space delete backspace left right up down home end pageup pagedown minus equal kpadd kpsub`)
- Output: `shot FILE.png` (path unquoted), `log TEXT` (to stdout.txt), `quit`
- Files: `open PATH`, `new`, `save [PATH]`, `exportpdf FILE [slides]` (one page per slide), `exportpng FOLDER [slides]`, `record movie FILE [H] [FPS] auto`
- Permissions: `scripts allow|deny`, `connections allow|deny` (allow drives real devices)
- Navigation: `goto N [K]`, `next`, `prev`, `overview`, `zoom F` (multiplies), `edit` (toggle creation/reading), `present`, `theme light|medium|dark`, `lang fr-fr`
- Editing: `select N [K]`, `add_slide TITLE`, `add_widget N TYPE` (`text image script`…), `addshape N SHAPE X Y W H`, `scriptcode N K FILE`, `title TEXT`, `undo`, `redo`, `dump` (JSON to stdout.txt)
- Channels: `set CHANNEL VALUE` (number, true/false, text), `channels FILE [TITLE]` (appends all values)
- Checks: `expect CHANNEL VALUE`, `waitfor CHANNEL VALUE [FRAMES]` (600)
- Modifiers: `click`, `rclick`, `drag` accept trailing `ctrl shift alt`

## Other commands (N slide, K element, from 1)
- Creating and files: `template NAME` new presentation from a template folder; `newwindow [M L S T]` new presentation window, with model, layout, shape and theme numbers; `library [save|use|delete NAME]` slide library; alone, opens it; `importlook PATH` takes the colours and styles of a presentation; `importdoc FILE` imports a PowerPoint or Impress file; `import FILE` adds a SVG or DXF drawing; `drop FILE` as a file dropped on the window; `pdf FILE [PAGE]` adds a PDF page; `pdf page N` changes the selected one; `new_table` new data table; `thumbnail FILE` adds the thumbnail of a presentation; `thumbnails` updates the thumbnails; `widgetfile export|import FILE` writes or reads a widget file; `widgetexport` opens the export window for the selection; `widgetsave FILE` exports with the texts and picture of that window; `widgets [FILE|CATEGORY [ID]] [guide]` widget library; `objects [N]` media library, on category N; `object NAME` adds a drawing of the library; `objectlib import|delete PATH` imports a folder, or deletes; `objectlib rename PATH NAME` renames; `objectlib add FILE CATEGORY` adds a file; `modules` modules window; `installmodule FILE` installs a module; `removemodule NAME` removes a module; `passphrase TEXT` sets the passphrase of the secrets
- Layout and look: `layout NAME` `wheel snake line grid free star spiral tree nested rectangle`; `shape NAME` shape of the slides: `disc square none`; `columns N` columns of the layout; `title_scale F` size of the title, 0.2 to 10; `transition NAME [S [X1 Y1 X2 Y2]]` `default fly fade page flip zoom`, duration, pace curve; `opening NAME [S]` `none auto zoom_out grow spin enter appear deal follow unfold drop gather tour`; `opening play` plays it; `highlight DIM SHADOW FRAME [GLOW [ZOOM BLUR]]` highlight of the current widget; `angle N K DEG` rotates an element; `style new|apply|delete N K [NAME]` styles of an element; texts also take `size V` and `rename NAME`
- Selection and editing: `selectmany N K...` selects several elements; `copy, cut, paste` clipboard of the selection; `copy_picture` copies the slide or element as a picture; `copy_content` copies the content of the selected element; `edittext` edits on the slide; `align N` 0 left, 1 centre, 2 right, 3 top, 4 middle, 5 bottom, 6 spread across, 7 spread down; `order N` 0 front, 1 forward, 2 backward, 3 back; `combine N` 0 union, 1 difference, 2 intersection, 3 exclusion; `grow D` offsets the outline of the selected shape; `split` splits a drawing into shapes; `points` edits the points; `pen [polygon|curve]` drawing tool; `connector` connector tool; `connect` connects the selection; `route N` connector: 0 straight, 1 elbow, 2 curve; `heads A B` line ends: 0 none, 1 triangle, 2 stealth, 3 open, 4 circle, 5 diamond, 6 bar; `join [A B]` links two slides; `find [TEXT [BY]]` find and replace window; `rename OLD NEW` renames a channel; `renamechannel` also prints the result; `renamechannels FIND BY` renames the channels of the selection; `duplicatechannels` duplicates with new channels; `hold ctrl|shift|left|right` holds that key or button; `hold` alone releases; `holdkeys LETTER...` holds these letters, releases the others; `mouse X Y` sends one mouse position
- Talk, view and recording: `next whole` next step without zoom; `level N` zooms one level in or out (`1` or `-1`); `view X Y Z` places the camera; `back` returns to the previous presentation; `activate N K` clicks an element as in a talk; `talkroute [NAME]` route of the talk; `presenter` presenter screen; `presentershot FILE` screenshot of the presenter screen; `rehearse` starts a rehearsal; `duration S` planned length; `ink pen|highlighter|eraser|off` drawing during the talk; `comment [TEXT]` adds a comment, with a reply; `comments` list of the comments; `record start|play|pause|end|dub|window` recording; `record seek S` goes to that time; `record step I S` duration of step I; `record cut A B` removes the events from A up to B; `record voice on|off` records the voice or not; `record test` test signal instead of the microphone; `record movie FILE H FPS [vertical] [nomargins] [auto] [music=FILE]` movie options; `exportpng FOLDER slides W` images W pixels wide
- Scripts, simulation and tests: `scripts trust` allows and remembers; `scripts` alone opens the window; `scripteditor` opens or closes the editor; `scriptrecord N K` records a frame of a script; `scriptstep N` goes to step N of the record; `scriptfile FILE` inserts a file in the script; `scriptmodule save|NAME` saves or opens a module of `packages`; `editgrab` toggles the input capture of a script in creation mode; `algorithm N K reset|step|run` drives an algorithm; `camera test|list|on|off` camera; `test` uses a fixed picture; `clipboard FILE` a file replaces the clipboard; `benchmark [N]` times N frames (600)
- Windows: `prefs, information, properties, widget` preferences, file information, properties; `palette [TEXT]` command palette; `logwindow, channelspanel` log, channel inspector; `connectionswindow, profilewindow, historywindow` connections, profile, history; `timeline` timeline of appearances; `about` About window; `splash S|play` splash screen; `welcome done|reset` first start, done or not (saved in the preferences)

## Example
```text
open {project}
scripts allow
edit
goto 16
wait 60
click 564 358 3
wait 5
shot {out}/saved.png
```

## Troubleshooting
- Shot mid-transition: longer `wait` after `goto`.
- Script shows warning: `scripts allow` after `open`.
- Click only selects: `edit`.
- `unknown command` in stdout.txt: fix name/arguments.
- `Bridge timed out`: raise `-Timeout`.
