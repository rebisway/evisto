# Evisto user manual

*Version française : [MANUAL.fr.md](MANUAL.fr.md).*

Evisto is a presentation tool where the whole talk is one picture: the slides sit on a wheel (or another layout), and the camera flies and zooms from the whole talk down to a single sentence. This manual describes every function. Scripts have their own pages: the [tutorial](SCRIPT-TUTORIAL.en.md) and the [API reference](PYTHON-API.en.md).

## Contents

1. [Getting started](#1-getting-started)
2. [The window](#2-the-window)
3. [Giving a talk](#3-giving-a-talk)
4. [The creation mode](#4-the-creation-mode)
5. [The presentation and its slides](#5-the-presentation-and-its-slides)
6. [Widgets](#6-widgets)
7. [Links and tooltips](#7-links-and-tooltips)
8. [Writing help](#8-writing-help)
9. [The presenter screen](#9-the-presenter-screen)
10. [PDF export](#10-pdf-export)
11. [History and versions](#11-history-and-versions)
12. [Copy and paste](#12-copy-and-paste)
13. [Python scripts](#13-python-scripts)
14. [Themes and preferences](#14-themes-and-preferences)
15. [Files and folders](#15-files-and-folders)
16. [Keys](#16-keys)

## 1. Getting started

**Install.** Run `Evisto-<version>-setup.exe`, or unzip the portable archive anywhere and run `evisto.exe`.

**First start.** A window asks for the language of the interface, says whether Python 3.12 or later was found (needed by the scripts of the slides and the advanced grammar checker; a button leads to python.org when it is missing), and whether the last presentation opens at start.

**The demo.** **Help > Examples > welcome** (or **File > Open a folder** and the folder `samples/welcome` beside `evisto.exe`): a tour of Evisto, made with Evisto, with an example of each function. The other folders of `samples` show the other layouts: `timeline` (line), `roadmap` (S path), `cheatsheet` (grid), `trip` (free, no slide shape); `shapes` shows all the shapes and the SVG and DXF drawings, `python-examples` holds eleven live scripts.

**A presentation is a `.evo` file or a folder.** Both hold the same things: `presentation.json` (the text, the slides, the widgets) and `assets/` (the images, the videos, the sounds).

- **`.evo` file** (the default, **Save as...**): everything in one file, easy to send. It is an ordinary zip archive. When it is opened, Evisto extracts it into a temporary folder, deleted on exit; each save writes the file again (4 GB at most).
- **Folder** (**Save in a folder...**): handy to change the files with other tools, to follow the versions with git, or for large videos, which are not copied at each save.

**Open...** takes a `.evo` file or the `presentation.json` of a folder; **Open a folder...** takes the folder. These two save commands switch from one mode to the other: `presentation.json` and `assets/` follow, the other files of the folder do not. So put the documents opened by your links in `assets/`.

## 2. The window

- **Menu bar**: File, Edit, View, Help.
- **Bar of icons** (View > Bar of icons): new, open, save, undo, redo, creation mode, overview, previous, next, zoom out, zoom in, presenter screen, theme (moon, half disc, sun: a click goes to the next theme), log, preferences. Each icon gives its key in its tooltip.
- **The view**: the presentation itself, on the background colour of the preferences.
- **Panel of the creation mode** on the left (Ctrl+E), and the **properties** of the selected widget, of the slide when no widget is selected, or of the presentation after a click outside the slides, docked on the right (**View > Properties**, **F4** or right click). The arrow at the top of the panel frees them in a window or docks them again; its left edge resizes it.
- **Log** (Ctrl+L): messages of Evisto, of the scripts and errors. The arrow on its right docks it at the bottom of the window or frees it as a window; its top edge resizes the docked panel. **Clear**, a filter, and *Errors and warnings only*.
- **Status line** at the bottom left: the result of the last action.

## 3. Giving a talk

**F5** starts the **presentation mode**: the slides alone, full screen, without title bar, menus or panels. The talk starts from the whole view; **Shift+F5** starts from the current step. **Escape** goes back to the window, in creation mode. The pointer disappears when the mouse rests, and comes back as soon as it moves (delay in the preferences).

| Action | How |
|---|---|
| Next step | → , Space, Page Down |
| Previous step | ← , Page Up |
| Whole talk | Home, or a click outside the slides |
| Zoom | mouse wheel, + and -, toward the mouse |
| Move around | drag with the right button |
| Frame a slide | click it while it is small on screen |
| Frame a widget | click it once its slide is large |
| Follow a link | Alt+click on the widget |

A **step** is a slide, then each of its widgets in turn (except those that are not steps of the talk, section 6), then the next slide. The camera goes from one to the next with the **transition** of the target: a flight of the camera, a cross-fade or a sliding page (section 5).

The **focused widget stands out**: the rest of the talk fades behind a veil, the widget is lifted on a card with a shadow, and may get a frame or a glow (section 5). A turned widget straightens the camera when it is focused.

**Hidden details.** Text keeps the same line breaks at every zoom, so a tiny note in a corner stays unreadable from afar and appears when you zoom in.

## 4. The creation mode

**Ctrl+E**, the pencil icon or **Edit > Creation mode**. A new presentation opens in this mode.

**Templates.** **File > New from a template** starts from a ready outline, in the language of the interface: *Talk* (wheel), *Timeline* (line), *Cards* (grid), *Sections* (S path). The result is a new, unsaved presentation. A template is a folder of `templates` beside `evisto.exe` holding a `presentation.json`, where `{{KEY}}` is replaced by the translation of the key: add your own folders there.

The **panel** on the left holds:

- the **list of the slides**: Add, Duplicate, Delete, ▲ ▼ to reorder; a click selects a slide and frames it; drag a thumbnail to move the slide. The bottom edge of the list resizes it;
- the **slide**: its title, its notes (for the presenter screen), its transition;
- the **widgets** of the slide: + Text, + Image, + Code, + Script, + Shape, + Video/sound, the **Pen**, Duplicate, Delete, ▲ ▼ (the order is the order of the steps and of the drawing: the last one is on top). A click on a widget selects it and opens its window; with Ctrl, it is added to the selection; drag it to change the order.

**On the view**:

- a **click** selects a slide or a widget, the view stays in place; a click outside the slides clears the selection;
- a **double click** frames the slide or the widget; outside the slides it shows the whole talk;
- a double click (or **Enter**) on a **text**, a code or a closed shape edits its text in place, in Markdown for a text; Escape or a click elsewhere ends it;
- **several widgets**: Ctrl+click or Shift+click adds or removes a widget, **Shift+drag** from an empty place surrounds the widgets to take, Ctrl+A takes them all. They are moved, copied, duplicated and deleted together; to resize one, select it alone;
- **Ctrl+G** groups them: a click on one selects them all; **Ctrl+Shift+G** ungroups;
- **guides** appear when an edge or the centre lines up with another widget or with the centre of the slide, and the widget snaps to them; Ctrl during the drag ignores them;
- a **right click** opens the menu: add, edit, copy, duplicate, group, order, align and distribute. A widget alone is aligned on the slide, several between them;
- **drag** a widget to move it; drag an edge or a corner of the selected one to resize it;
- the **knob** above the selected widget turns it; with **Shift**, by steps of 15°;
- in the **Free** layout, drag a slide by its empty part to move it;
- **Delete** removes the selection;
- outside the creation mode, **Ctrl+Shift+drag** moves a widget as well.

**Undo and redo**: Ctrl+Z, Ctrl+Y (or Ctrl+Shift+Z). The Edit menu tells what will be undone. A text field being typed in has its own undo.

## 5. The presentation and its slides

**Edit > Presentation properties**, or the properties panel when nothing is selected, sets the whole talk:

| Property | Effect |
|---|---|
| Title | shown at the centre of the wheel and in the title bar |
| Language of the texts | language of the spelling and grammar checks |
| Layout | **Wheel** (slide 1 at the top, clockwise), **S path**, **Line**, **Grid**, **Free** (you place the slides) |
| Slides per row, Spacing | for the S path and the grid; spacing in slide diameters |
| Shape of the slides | **Disc**, **Square**, or **None**: only the widgets are seen, like documents on a table |
| Diameter of the slides, Radius of the wheel | sizes in presentation units; the radius is automatic by default |
| Colour of the slides, of the title | |
| Circle of the slides, its colour | the outline of each slide; 0 for none |
| Link between the slides, its colour | the line joining the slides in order; 0 for none |
| Link the slides | Free layout only, off by default: the links go under the slides |
| Slide numbers | the number at the bottom of each slide |
| Background image | an image behind the talk, fixed on the screen: it moves neither with the zoom nor with the view. Stretched, filled (cropped, proportions kept), tiled, or centred at its own size; its opacity lets the colour of the background through |
| Veil, Shadow, Frame, Glow (with their colours) | the highlight of the focused widget; 0 turns an effect off |
| Transition, Duration | the default transition of the talk |

**Transitions.** *Camera flight* moves the camera; *Cross-fade* shows the new view over the old one; *Sliding page* slides the old view away (forward to the left, backward to the right). A slide or a widget may choose its own transition; *Default* takes the one of the slide, then of the presentation.

## 6. Widgets

Every widget has a frame (X, Y, Width, Height in slide units, the origin at the top left of the slide), an **Angle**, an **Alt+click** action, a **Tooltip**, a **Transition** and **Step of the talk**. Untick *Step of the talk* for a title or a decoration: the arrows skip it, a click on it frames its slide, the PDF export gives it no page, and it is greyed in the list of the widgets.

### Text

Markdown, drawn sharp at any zoom:

- headings `#`, `##`…; **bold** `**…**`, *italic* `*…*`, `inline code`;
- lists with `-` or `1.`, quotes with `>`, tables with `|`, links `[text](url)`;
- a horizontal rule `---`.

Properties: font (from the `fonts` folder), size, colour, alignment. **Floating images**: **Insert an image...** copies an image into the assets and inserts it in the text; its `align="left"` or `"right"` floats it and the text flows around it, its width is given in pixels or in %.

**Text styles.** A style is a name for a font, a size, a colour and an alignment shared by several texts; a new presentation has *Title*, *Body* and *Note*. Choose one in **Style**; changing the font, size, colour or alignment of a styled text updates the style and every text that uses it. **New style** makes one from the current text, **Rename** and **Delete** act on the chosen one (the texts keep their look). *(none)* detaches a text.

### Image

A file of the assets (PNG, JPEG, BMP, GIF, TGA), chosen with **Choose...** (the presentation must be saved first: the image is copied into its folder). **Crop** keeps a part of it (fractions x, y, w, h), **Rotation** turns it inside its frame, and the four **corners** move to put it in perspective (**Reset the perspective** undoes it). **Background colour** fills the transparent parts of the image; unticked, they show the slide.

### Code

Code with its colours: C, C++, C#, Java, JavaScript, JSON, Python, Rust, shell, SQL. Properties: language, size, the code itself (mono font).

### Shape

**+ Shape** shows the shapes as pictures: rectangle, ellipse, line, arrows, triangle, diamond, parallelogram, trapezoid, regular polygon, star, cross, block arrows, chevron, speech bubble, cloud, heart, cylinder, brace; then the free shapes. Properties: kind, fill (closed shapes), stroke colour, width and style (solid, dashed, dotted), corner radius (rectangle, bubble), number of sides or branches, and **Proportion**: top of the triangle or tip of the bubble, slant of the trapezoid, hollow of the star, width of the cross, length of the arrow heads...

**Text**: written in the centre of the closed shapes, with its size and colour; it wraps by itself. For bold text, lists or images, put a text widget over the shape instead.

**Heads** (lines, arrows, connectors, open free shapes): one at the start, one at the end: triangle, stealth, open, circle, diamond, bar or none; their size follows the width of the stroke.

**Connector** (menu **+ Shape**): drag from a widget to another one; the line then follows both widgets when they move. Near the middle of a side (a white dot), the end is attached to that side, else it takes the best one; outside the widgets, it stays free. Drag an end to attach it elsewhere. **Connect**, in the right-click menu, joins the selected widgets, each to the next one. The path is straight, bent or curved.

**Combine the shapes** (right click, several closed shapes selected): union, difference (the lowest one without the others), intersection, exclusion. The result is a free shape, which may have holes, with the look of the lowest one. **Offset the outline**, in the properties, grows a shape by a distance, or shrinks it when negative.

**Convert to points** turns a polygon or an ellipse into a free shape of the same look, whose points are edited with the mouse.

**Polygon and curve** (menu **+ Shape**): each click on the slide places a point. A double click or **Enter** finishes, a click on the first point closes the shape, **Backspace** removes the last point, **Escape** cancels. Properties: *Closed* (with a fill) and *Curve* (a curve goes through the points, else straight segments).

**Edit the points** (check box in the properties of a free shape): drag a point to move it, a small circle between two points to add one; **Delete** removes the selected point, **Escape** ends.

**The pen** (button **Pen**, with its colour and width): in creation mode, draw freehand on a slide; each stroke becomes a *Drawing* curve that can be moved, resized, turned and recoloured like the others.

### SVG or DXF drawing

**+ SVG/DXF** copies a drawing into the assets and puts it on the slide as a single element, sharp at any zoom, with its colours.

- **SVG**: paths, holes, gradients, transparency, simple style sheets, texts (in the font of Evisto). Ignored: clips, masks, filters, embedded images; a pattern becomes grey. A compressed SVG (`.svgz`) is not read.
- **DXF** (text, not binary): lines, polylines, circles, arcs, ellipses, splines, hatches, texts, blocks and dimensions, with the colours and the dashes of the layers. White becomes dark in the light theme. Pattern hatches are shown as a veil.

Properties: **Background colour** puts a colour behind the drawing, transparent otherwise; **One colour** replaces all those of the drawing (ticked at once for an all black drawing, which would not be seen on a dark slide); **Thin lines** is the width of the lines that have none in the file.

**SVG code**: copy `<svg ...>` code from an editor or a page, then **Ctrl+V** on a slide: it becomes a drawing, saved in `assets`.

**Split into shapes** replaces the drawing by free shapes and texts, which can be edited one by one (400 at most). Gradients become plain colours. These elements are not steps of the talk; tick *Step of the talk* for those that should be.

### Video and sound

**+ Video/sound** copies a file into the assets (MP4, MOV, WMV, AVI, MKV, WebM, MP3, WAV, M4A, AAC, WMA, FLAC; what plays depends on the codecs of Windows). **Plays by itself** starts it when it becomes the active step and pauses it when the talk moves on; during the talk, a click on the active widget plays or pauses it. **Loop**, **Volume** and, in creation mode, **Playback** with a position slider. Windows only.

### Script

Python code that draws live controls and plots: see section 13.

## 7. Links and tooltips

**Alt+click** on a widget runs its action:

- **Open a web address**;
- **Open a file**, relative to the folder of the presentation, with the program the system chooses;
- **Run a command**, in the folder of the presentation (start the demo you are talking about).

A file or a command asks for confirmation first, since a presentation may come from someone else; *Do not ask again for this presentation* trusts it until it is closed. A **tooltip** is shown when the mouse rests on the widget.

## 8. Writing help

The text fields underline spelling mistakes in red (Hunspell dictionaries) and grammar issues in blue ([grammar-engine](https://github.com/rebisway/grammar-engine) with Python, a smaller set of rules without it). A right click gives the suggestions and can ignore a rule; **Preferences > Ignored grammar rules > Restore them all** brings them back. Both checks can be turned off in the preferences. The language is the one of the presentation.

## 9. The presenter screen

**Ctrl+P**, or **View > Presenter screen**. On a second monitor when there is one (or in a window), it shows the timer, the clock, the current step, the next one and the notes of the slide in large type. The audience only sees the main window. **Preferences > Presenter screen** opens it with each presentation.

## 10. PDF export

**File > Export as PDF**:

- **One page per step**: every step of the talk, as the audience sees it;
- **One page per slide**: each slide framed whole.

Pages are 1920×1080 pictures (widescreen). The text of the PDF is not selectable. Scripts show their panel only.

## 11. History and versions

**Ctrl+H** or **Edit > History** opens a window with two tabs.

- **Changes**: every change of this session, named after what it changed (*Slide 3: element added*, *Properties of the presentation*…). A click on a step goes back to it; the later steps stay within reach until something else changes.
- **Versions**: copies of the presentation kept on disk, outside its folder: at each save, every two minutes of changes, at each opening (which catches a change made outside Evisto) and before each restore; the 100 latest are kept. Choose a version to see what restoring it would change, then **Restore this version**. A restore is itself a change: Ctrl+Z undoes it.

## 12. Copy and paste

In creation mode, **Ctrl+C**, **Ctrl+X** and **Ctrl+V** (or the Edit menu) copy, cut and paste the selected widget, or the selected slide when no widget is selected. A widget is pasted into the selected slide, a slide after the selected one.

The clipboard is the one of the system: copy in one window of Evisto and paste in another. The images used by the pasted content are copied into the assets of the target presentation (which must be saved). A script pasted from another presentation disables the scripts until you review them.

## 13. Python scripts

A **script widget** (**+ Script**) holds Python code that draws, at each frame, text, buttons, sliders, check boxes, lists, text fields, progress bars, curves and charts. It needs Python 3.12 or later. The **Code** field holds the code, **Size** the size of its text; the **Test** section shows the risks found in the code, pauses the animation and records one frame to read it step by step.

**Security.** A script runs with your rights. The scripts of a presentation you open stay disabled until you allow them in the **Python scripts** window (also **Edit > Python scripts…**), which lists each script with its risks and its code. *Always allow these scripts while they do not change* remembers them by their SHA-256 hash; **Preferences > Trusted scripts** lists and revokes them.

Learn to write them with the [tutorial](SCRIPT-TUTORIAL.en.md); every function is in the [API reference](PYTHON-API.en.md).

## 14. Themes and preferences

**Themes**: dark, medium (grey) and light, from the icon of the bar, **View > Theme** or the preferences. The windows always stand apart from the background of the presentation. A background colour you chose yourself is kept when the theme changes.

**Preferences** (Ctrl+, or **Edit > Preferences**):

| Preference | Effect |
|---|---|
| Language | of the interface; *Language of the system* follows Windows |
| Size of the interface text | applied at the next start |
| Background colour | behind the slides |
| Duration of the moves | of the camera, in seconds |
| Zoom step | factor of one notch of the wheel or one + / - |
| Slide click threshold | below this diameter on screen, a click frames the slide whole; above, it frames the widget |
| Theme | dark, medium, light |
| Margin around the framing | space left around a framed slide or widget |
| Hide the pointer after | in presentation mode, without moving the mouse; 0: always visible |
| Alignment guides | the snap of the moved widgets |
| Size of the slide thumbnails | in the panel of the creation mode; 0: titles only |
| Reopen the last presentation at start | when Evisto starts without a folder |
| Presenter screen | opens with each presentation |
| Spelling check, Grammar check | the underlines of the text fields |
| Ignored grammar rules | restores the rules turned off from a menu |
| Trusted scripts | the scripts allowed for good, each with **Revoke** |

## 15. Files and folders

| Where | What |
|---|---|
| `.evo` file or folder of the presentation | `presentation.json`, `assets/` |
| `data/` beside `evisto.exe` | `preferences.json`, `log.txt`, `history/` (the versions, one folder per presentation), `grammar/` (languages added to the grammar engine) |
| `lang/` beside `evisto.exe` | the languages of the interface: one `code.txt` file each, see [LANGUAGES.md](LANGUAGES.md) |
| `fonts/` beside `evisto.exe` | the fonts offered to the text widgets |

## 16. Keys

| Key | Action |
|---|---|
| → / Space / Page Down | next step |
| ← / Page Up | previous step |
| ↑ / ↓ | closer / back, one level at a time: overview, current slide, widget |
| Home or C | overview, centred again |
| Mouse wheel, + / - | zoom |
| Click | frame a slide or a widget; outside the slides, the overview |
| Click / double click in creation mode | select / frame |
| Alt+click | follow the link of a widget |
| Right-button drag | move the view |
| Ctrl+Shift+drag | move a widget outside the creation mode |
| Shift while turning | steps of 15° |
| Delete | delete the selected widget (creation mode) |
| Ctrl+N / Ctrl+O / Ctrl+S / Ctrl+Shift+S | new, open, save, save as |
| F4 | properties of the widget, the slide or the presentation |
| F5 / Shift+F5 | present full screen, from the start / from the current step |
| Escape | leave the presentation, back to the creation mode |
| Ctrl+E | creation mode |
| Ctrl+P | presenter screen |
| Ctrl+L | log |
| Ctrl+H | history |
| Ctrl+Z / Ctrl+Y | undo / redo |
| Ctrl+C / Ctrl+X / Ctrl+V | copy / cut / paste (creation mode) |
| Ctrl+A / Ctrl+D | select all / duplicate (creation mode) |
| Ctrl+G / Ctrl+Shift+G | group / ungroup (creation mode) |
| Enter | edit the text of the selected widget (creation mode) |
| Ctrl+, | preferences |
