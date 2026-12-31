# Python API reference

*Version française : [PYTHON-API.fr.md](PYTHON-API.fr.md).*

If you have never written one, begin with the [tutorial](SCRIPT-TUTORIAL.en.md). For complete, ready-to-run scripts, open the `forms`, `interactive` and `python-examples` examples from the **Help** menu.

![A triangle whose corners can be dragged](images/canvas.gif)

## Contents

1. [How a script works](#1-how-a-script-works)
2. [Text and layout](#2-text-and-layout)
3. [Controls](#3-controls)
4. [Forms](#4-forms)
5. [Saving and sharing data](#5-saving-and-sharing-data)
6. [Charts](#6-charts)
7. [Drawing on a canvas](#7-drawing-on-a-canvas)
8. [Time and animation](#8-time-and-animation)
9. [Moving around the talk](#9-moving-around-the-talk)
10. [Keyboard, gamepad and sound](#10-keyboard-gamepad-and-sound)
11. [Testing](#11-testing)
12. [Security](#12-security)

## 1. How a script works

A script needs Python 3.12 or later and one function, `draw(ui)`:

```python
clicks = 0

def draw(ui):
    global clicks
    if ui.button("Click me"):
        clicks += 1
    ui.text(f"{clicks} clicks")
```

Evisto runs the code once, then calls `draw` about 60 times a second while the script is on screen. Each `ui` function draws something straight away, below the previous item, and controls return their current value. There are no objects to create and no events to connect.

A few rules are worth knowing from the start:

- **Variables declared outside `draw`** keep their value from one frame to the next. Declare them `global` to change them. Each script has its own variables.
- **Labels** identify controls, so each one must be unique within a script. Whatever follows `##` stays hidden: `"OK##1"` and `"OK##2"` both display *OK*, and `"##name"` displays nothing.
- **Colours** are written `"#RRGGBB"`, or `"#RRGGBBAA"` in charts and on the canvas to add transparency.
- **Speed matters.** Keep `draw` light, and prepare heavy calculations once, outside it.
- **In creation mode**, the mouse selects and moves the script. Press **Ctrl+E** to leave that mode and use its controls.

The size of the text and of every control comes from the **Size** property of the script.

## 2. Text and layout

| Function | Effect |
|---|---|
| `ui.text(text, color=None)` | writes a paragraph that wraps to the width of the widget |
| `ui.shader(code, width=1, height=None, params=(), images=(), name="", repeat=False)` | a picture computed on the graphics card; see below |
| `ui.mesh(shape="cube", width=1, height=None, turn=0, tilt=0.5, ...)` | a solid in 3D; see below |
| `ui.mesh_upload(vertices, indices=None)`, `ui.mesh_shape(shape, *size)`, `ui.mesh_update(handle, ...)`, `ui.mesh_release(handle)` | geometry kept on the graphics card |
| `ui.scene3d(draws, eye=..., target=..., fov=45, near=0.1, far=500, ...)` | kept meshes in one view; see below |
| `ui.read(name, places)` | the values of a pass; see below |
| `ui.save_picture(name, scene)` | keeps the picture of a pass; see [Showing and keeping a pass](#showing-and-keeping-a-pass) |
| `ui.gpu_time(scene=None)` | the time the graphics card takes; see [below](#the-time-of-the-graphics-card) |
| `ui.physics_world(name, ...)`, `ui.physics_spawn(...)` and the others | bodies which fall, collide and hold together; see [Physics](#physics) |
| `ui.image(file, width=1, opacity=1, button=False)` | shows an image of the presentation; see below |
| `ui.same_line()` | puts the next item on the same line |
| `ui.copy(text)` | puts a text in the clipboard, for example when a button is pressed |
| `ui.separator()` | draws a horizontal line |
| `ui.spacing()` | leaves some vertical space |
| `ui.begin_columns(widths)` | starts columns: a number, or relative widths such as `[3, 1]` |
| `ui.next_column()` | moves on to the next column |
| `ui.end_columns()` | ends the columns |
| `ui.begin_overlay(name, width=0.27, edge=2.5, opened=False, pinned=False)` | opens a child panel over the right edge of the preceding item |
| `ui.end_overlay()` | closes the panel and restores the layout cursor |
| `ui.message_box(title, text, buttons=("OK",), size=1, fixed=False)` | opens a dialog; returns the button chosen, else `None` |
| `ui.input_box(title, question, value="", buttons=("OK", "Cancel"), size=1, fixed=False)` | the same box with a text field; returns `(accepted, text)`, else `None` |
| `ui.toast(text, seconds=3)` | short message at the bottom of the screen, gone by itself |
| `ui.tooltip(text)` | help bubble on the preceding item |
| `ui.tabs(label, index, names)` | row of tabs; returns the index of the tab chosen |

`ui.message_box` does not block the script: call it at each frame while the question stands, and stop once it returns a button. **Enter** takes the first button, **Escape** the last one. It only opens in presentation or reading mode, when the script receives input.

```python
def draw(ui):
    if ui.button("Clear"):
        ui.data["ask"] = True
    if ui.data.get("ask"):
        answer = ui.message_box("Clear", "Clear the best score?", ("Clear", "Cancel"))
        if answer:
            ui.data["ask"] = False
            if answer == "Clear":
                ui.data["best"] = 0
```

`size` sets the text of both boxes: 1 is the text of the script, 0.7 a smaller one, from 0.25 to 4. This text follows the zoom of the slide; with `fixed=True`, it is measured against the text of the interface of Evisto instead, and stays as large on screen whatever the zoom: `ui.message_box("Clear", "Clear the best score?", ("Clear", "Cancel"), size=1.1, fixed=True)`.

`ui.input_box` is called like `ui.message_box`. `value` fills the field when it opens, the first button or **Enter** accepts. Call `ui.toast` once, when the event happens: called at each frame, it would stay. Like `ui.radio`, `ui.tabs` takes the current index and returns the chosen one; the script then draws the content of the tab.

Use the overlay immediately after the item it covers, such as a `scene3d` view, outside a column layout, and after `end_canvas()` or `end_chart()` for a canvas or a chart. The item retains its size. `width` is a fraction of that item, and `edge` is the collapsed strip width in font sizes. The result is `(visible, expanded, hovered)`. Pass the last `expanded` result as `opened` to keep the panel open while the pointer is over it, or use `pinned=True` to hold it open. Only draw content when `visible` is true. Always call `end_overlay()`. When `hovered` is true, ignore any pointer action returned by the item beneath the panel.

```python
def draw(ui):
    ui.begin_columns([2, 1])
    ui.text("This column is twice as wide.")
    ui.next_column()
    ui.text("As this one.", color="#FFC84A")
    ui.end_columns()
```

### Images

`ui.image` shows a PNG, JPEG, BMP, GIF or TGA file kept with the presentation. To add one, use the **Insert a file** button of the script editor: it copies the file into the presentation and writes its name where you are typing.

Wherever an image file is expected, `"gen:name"` is the picture of the Generative widget named `name`.

`width` is a share of the room left on the line, from 0 to 1, and the height follows. `opacity` goes from 0 to 1. With `button=True`, the image reacts to the mouse and the function returns `True` when it is clicked.

```python
clicks = 0

def draw(ui):
    global clicks
    # half the width of the widget; True when it is clicked
    if ui.image("assets/bird.png", width=0.5, button=True):
        clicks += 1
    ui.text(f"{clicks} clicks")
```

## 3. Controls

Pass the current value to a control and store what it returns.

| Function | Returns |
|---|---|
| `ui.button(label)` | `True` when it is clicked |
| `ui.checkbox(label, value)` | `True` or `False` |
| `ui.slider(label, value, low, high)` | the value: whole numbers if you pass an `int`, decimals if you pass a `float` |
| `ui.combo(label, index, items)` | the index chosen in a drop-down list |
| `ui.radio(label, index, items, inline=False)` | the index chosen; pass -1 to start with no answer |
| `ui.input(label, text)` | the text typed on one line |
| `ui.progress(fraction, text=None)` | nothing: it draws a bar filled from 0 to 1 |

```python
wave, steps = 0, 10

def draw(ui):
    global wave, steps
    wave = ui.combo("Wave", wave, ["sine", "square", "triangle"])
    steps = ui.slider("Steps", steps, 1, 50)
    ui.progress(steps / 50, f"{steps} of 50")
```

## 4. Forms

![A quote, a quiz, survey results and a summary](images/forms.png)

### `ui.number(label, value, low=None, high=None, step=None, format="%.2f")`

A number to type, kept between `low` and `high`. `step` adds - and + buttons. An `int` stays an `int`.

### `ui.date(label, value, days=None)`

A date written `"2026-01-15"`, with a calendar to choose it from. `days` takes seven short names, from Monday, to translate the calendar.

### `ui.text_area(label, text, lines=4)`

A text field with several lines.

### `ui.table(label, columns, rows, edit=False, new_row=None, widths=None, format="%.2f")`

A table. `rows` is a list of lists, and each cell takes the form that suits its value: text, number or check box.

| Argument | Meaning |
|---|---|
| `edit` | `True` to make every column editable, or a list of column indexes |
| `new_row` | the row added by the **+** button; also adds an **x** button to remove rows |
| `widths` | the relative widths of the columns |
| `format` | how decimal numbers are written |

The table changes `rows` directly and returns `True` when it does.

```python
lines = [["Design", 2, 450.0], ["Training", 1, 600.0]]

def draw(ui):
    ui.table("quote", ["Item", "Days", "Price"], lines, edit=True,
             new_row=["", 1, 0.0], widths=[3, 1, 1.5])
    total = sum(days * price for _, days, price in lines)
    ui.text(f"Total: {total:.2f} €", color="#FFC84A")
```

**Packages of a presentation.** A `packages` folder next to the presentation is added to `sys.path` of its scripts once they are allowed. It holds what the talk needs, without installing anything on the computer: `python -m pip install --target packages <name>`, run in the folder of the presentation, with the same Python version as Evisto. Copy the folder with the presentation. These files are not part of the review of the scripts: only allow presentations whose origin is known. The script editor opens them: the list beside the script chooses a `.py` file of `packages`, or creates one. **Save** writes it and restarts the scripts; a `.evo` file is saved with it.

The script editor shows the time taken by `draw` and `step` under the code.

## 5. Saving and sharing data

Two dictionaries are common to all the scripts of a presentation:

| Dictionary | How long it lasts | Use it for |
|---|---|---|
| `ui.data` | saved with the presentation | answers, quotes, high scores |
| `ui.shared` | until the presentation is closed | results passed to other slides |

For a game, see [`ui.save`](#saving-a-game-in-several-versions).

`ui.data` holds anything that can be written as JSON: text, numbers, booleans, lists and dictionaries.

A list or a dictionary kept in `ui.data` or `ui.shared` is stored as a copy which notes its writes (`append`, `rows[i] = …`, `sort`, `ui.table` with `edit=True`). Change it through the value read in `ui.data`, not through the object you assigned.

An array channel (the **Array** block) reads as a list of numbers in `ui.shared` and `ui.data`, and a list of numbers written there can be read by the **Array reading** block and the **Array bars** instrument: `ui.shared["doubled"] = [2 * v for v in ui.shared.get("history", [])]`.

```python
ui.register("answers", "inout")
ui.register("people", "out")
answers = ui.data.setdefault("answers", [])
name = ""

def draw(ui):
    global name
    name = ui.input("Your name", name)
    if ui.button("Send") and name:
        answers.append(name)
        name = ""
    ui.shared["people"] = len(answers)
    ui.text(", ".join(answers))
```

### Saving a game, in several versions

`ui.data` keeps one value, inside the presentation. `ui.save` keeps several numbered versions under one name, apart from it: the presentation is not modified.

```python
game = {"level": 1, "gold": 0}

def draw(ui):
    global game
    if ui.button("Explore"):
        game["gold"] += 5
    if ui.button("Save"):
        ui.save("adventure", game, label=f"{game['gold']} gold", keep=10)
    for saved in ui.saves("adventure"):
        if ui.button(f"{saved['version']}: {saved['label']}"):
            game = ui.load("adventure", saved["version"])
    ui.text(str(game))
```

![A list of saved games, to load or delete](images/saves.png)

| Function | Effect |
|---|---|
| `ui.save(name, value, version=None, label="", keep=0)` | saves, and returns the number of the version |
| `ui.load(name, version=None, default=None)` | reads a version, the newest one by default; `default` when there is none |
| `ui.saves(name)` | list of the versions: `{"version", "label", "time"}`, `time` in seconds like `time.time()` |
| `ui.saves()` | list of the names |
| `ui.delete_save(name, version=None)` | deletes a version, or all of them |

- Without `version`, each `save` makes the next one; `version=1` replaces the first. `keep=10` only keeps the ten newest ones.
- `value` holds what JSON can write: texts, numbers, booleans, lists, dictionaries. A tuple comes back as a list, and the keys of a dictionary as texts.
- The same functions are in `io`, to save from `step(io)`.
- Each presentation has its own saves, found by the location of its file, so it must have been saved once. They are kept in the `saves` folder of the data of Evisto.

Example: the "Saved games" slide of `samples/python-examples`.

### Filling in other slides

Any text or shape can display these values between double braces: `{{people}}`, `{{answers.0}}` for the first item of a list, `{{quiz.score}}` for a value inside a dictionary. Evisto uses the latest write to a channel, regardless of its source. Both name lookups (`ui.shared["speed"]`, `ui.data.get("speed")`) read that value. Writes to `ui.data` are saved; writes to `ui.shared` remain temporary. The global constants `on`, `true` (1), `off`, `false` (0), `pi`, `tau`, `e` and `g` (9.80665 m/s²) are available by name in both dictionaries and remain fixed.

| Written in the text | Displayed |
|---|---|
| `{{total:.2f}}` | two decimals |
| `{{total:d}}` | a whole number |
| `{{rate:.1%}}` | a percentage |
| `{{name\|to be completed}}` | the text after the bar until the value exists |

The same names work in the **Shown if** property of a widget, with conditions such as `quiz`, `!quiz`, `quiz.score >= 3` or `city == Paris`. The [manual](MANUAL.en.md#8-interactive-slides) shows how to use them.

### Channels, properties and data

| Need | Function | Where the value is set |
|---|---|---|
| link the script to other widgets | `ui.register` | wires and channel lists |
| a setting of this widget | `ui.property` | properties of the Script widget |
| keep or share a result | `ui.data`, `ui.shared` | in the code |

### `ui.print_slide(slide=None)`, `ui.print_widget(element, slide=None)` and `ui.print_setup()`

On Windows, `ui.print_slide` prints one slide per sheet: the current one by default, `ui.print_slide(3)` the third, `ui.print_slide(0)` all of them. `ui.print_widget(2)` prints the second widget of the slide, alone. `ui.print_setup` opens the print dialog (printer, paper, orientation); without it the default printer is used, in landscape. Call it from a button: one document at a time, at least 5 s apart.

```python
if ui.button("Print the chart"):
    ui.print_widget(2)
```

### `ui.lang`

Language of the texts of the presentation (`"fr-fr"`, `"en-us"`…), read and set in `draw(ui)`; an empty string goes back to the one of the interface.

```python
if ui.button("English"):
    ui.lang = "en-us"
```

### Declaring the channels of a script

`ui.register(name, direction="inout", kind=None, label=None, low=None, high=None)` shows a channel in the properties of the Script widget and on its connectors. It returns the channel name and leaves its value as it is.

| Argument | Content |
|---|---|
| `name` | name of the channel |
| `direction` | side of the connector, see below |
| `kind` | nature of the value, see below |
| `label` | text of the tooltip, unit in brackets: `"Pressure (bar)"` |
| `low`, `high` | announced range; without `kind`, the channel is a number |

| `direction` | The script | Connector |
|---|---|---|
| `"in"` | reads the channel | on the left |
| `"out"` | writes the channel | on the right |
| `"inout"` | reads and writes | on both sides |

| `kind` | Expected value |
|---|---|
| `"switch"` | 0 or 1 |
| `"number"` | real number |
| `"index"` | position in a list |
| `"note"` | MIDI note |

```python
ui.register("pressure", "in", kind="number", label="Pressure (bar)", low=0, high=10)
ui.register("alarm", "out", kind="switch")

def draw(ui):
    ui.shared["alarm"] = ui.shared.get("pressure", 0) > 8
```

`kind`, `label` and the range feed the tooltips: the value is not clamped. Declarations written with literal values show before the script runs; computed names show when it runs. Declared channels appear in the channel lists of the other widgets.

Drag a wire from a script output to the input of another widget. Dropping an editable output onto a script input gives that output the name of the declared channel.

### Declaring properties

`ui.property(name, default="", kind=None, options=None)` adds a row to the properties of the Script widget and returns the value typed there, or `default`.

| `kind` | Field in the properties | Value returned | Deduced without `kind` when |
|---|---|---|---|
| `"text"` | text box | `str` | `default` is a text, or absent |
| `"number"` | number | `int` or `float` | `default` is a number |
| `"check"` | check box | `bool` | `default` is `True` or `False` |
| `"color"` | colour picker | `str` `"#RRGGBB"` | never |
| `"file"` | file chooser, the file is copied into the presentation | `str`, path of the file | never |
| `"choice"` | drop-down list | `str`, one of the `options` | `options` is given |
| `"list"` | one item per line | `list` of `str` | `default` is a list |

Write the arguments as literal values for the rows to show before the script runs.

```python
def draw(ui):
    title = ui.property("title", "Hello")
    color = ui.property("color", "#3090E0", kind="color")
    unit = ui.property("unit", "km", options=["km", "mi"])
    ui.text(f"{title} ({unit})", color=color)
```

### Computing without drawing: `step(io)`

A `step(io)` function, defined at the start of a line, is called about 60 times a second once scripts are allowed, whatever slide is shown.

| Call | Effect |
|---|---|
| `io.read(channel)` | value of the channel |
| `io.take(channel)` | value of the next event of the channel, `True` for an event without a value, `None` when there is none |
| `io.write(channel, value)` | writes the value; without one, empties the channel |
| `io.add(channel, value)` | adds to the current value |
| `io.emit(channel, value)` | sends an event |
| `io.log(*values)` | writes a line in the log, like `print` and `ui.log` |
| `io.dt` | time elapsed, in seconds |
| `io.save(name, value)`, `io.load(name)`, `io.saves(name)`, `io.delete_save(name)` | [save and load](#saving-a-game-in-several-versions), as in `ui` |
| `io.physics_world(name, ...)` and the others | the functions of the [physics](#physics), the same as in `ui` |

| Value of a channel | In Python |
|---|---|
| switch | `bool` |
| number | `float` |
| text | `str` |
| signal, table of numbers | `list` of `float` |
| undriven wire, unknown state | `"Z"`, `"X"` |
| no value yet | `None` |

`step` has its own global variables, apart from those of `draw(ui)`: the two talk through channels. A `step` lasting more than half a second is stopped by a `TimeoutError` and is not called again until the code changes. `io.emit("midi:keys", [0x90, 60, 100])` sends a MIDI message to the instruments of the bus `keys`.

The events of a channel are received from the first `io.take` of it on, and each one is given once: two scripts taking the same channel share them. A property declared at the top level (`speed = ui.property("speed", 2)`) has in `step` the value set in the panel.

```python
ui.register("temperature", "in")
ui.register("heater", "out")

def step(io):
    io.write("heater", (io.read("temperature") or 0) < 20)

def draw(ui):
    ui.text(str(ui.shared.get("heater", False)))
```

### Driving instruments

An **Instrument** widget shows the value of a name of `ui.shared` or `ui.data`, given in its **Channel** property. A script that writes the value moves the needle, with no drawing code:

```python
import math

ui.register("speed", "out")
ui.register("overheat", "out")

def draw(ui):
    ui.shared["speed"] = 100 + 60 * math.sin(ui.time())
    ui.shared["overheat"] = ui.shared["speed"] > 150
```

Numbers are shown as they are; `True` and `False` count as 1 and 0, so a LED lights up with a condition. The instruments of every slide read these values, even when the script is on another slide. The [manual](MANUAL.en.md#instruments) describes their properties.

The **Control** widgets (switch, button, slider, knob, selector) work the other way: they write their value in `ui.data` under the name of their channel. A script reads it, for example `if ui.data.get("pump"): ...`, and may write it too, to move the control.

The **Block** widgets write their output at each frame in `ui.shared`, where a script reads it; a script value can feed a block too, by the name given to its input. The values received by a **Connection** (MQTT) arrive in `ui.shared` the same way.

## 6. Charts

![Bars, lines, points and a pie](images/charts.gif)

### `ui.plot(ys, xs=None, color=None, height=0.5)`

The quickest way to draw a curve. `height` is a fraction of the width.

### `ui.begin_chart(...)` and `ui.end_chart()`

A full chart, with axes and a legend. Add as many series as you like between the two calls.

```python
import math

def draw(ui):
    xs = [i / 20 for i in range(127)]
    if ui.begin_chart("Waves", x_label="x", y_range=(-1.2, 1.2)):
        ui.line("sine", [math.sin(x + ui.time()) for x in xs], xs)
        ui.line("cosine", [math.cos(x + ui.time()) for x in xs], xs)
        ui.end_chart()
```

`begin_chart` accepts these arguments:

| Argument | Meaning |
|---|---|
| `title=None` | shown above the chart; use a different one for each chart of a script |
| `height=0.5` | as a fraction of the width |
| `x_label=None`, `y_label=None` | the names of the axes |
| `legend=True` | shows the names of the series |
| `equal=False` | uses the same scale on both axes |
| `x_range=None`, `y_range=None` | fixed limits, as `(low, high)`; otherwise they follow the data |

| Series | Drawing |
|---|---|
| `ui.line(label, ys, xs=None, color=None, width=2, markers=False)` | a line |
| `ui.scatter(label, ys, xs=None, color=None, size=4)` | points |
| `ui.bars(label, values, positions=None, color=None, width=0.67, horizontal=False)` | bars |
| `ui.shade(label, ys, xs=None, color=None, base=0, alpha=0.35)` | a filled area |

### `ui.pie(labels, values, title=None, height=0.5, format="%.0f")`

A pie chart with its legend, in a single call. `format` sets how the values are written, for example `"%.0f %%"`.

## 7. Drawing on a canvas

![Pendulum, orbits, interference, lens, Julia set and Galton board](images/interactive.png)

A canvas is a drawing area with its own coordinates: x goes to the right and y goes up, as in mathematics. Points are `(x, y)` pairs. Sizes and line widths are in the units of the slide.

```python
import math

A, B, C = (-4, -3), (5, -3), (-1, 4)

def draw(ui):
    global A, B, C
    ui.begin_canvas((-8, 8), (-6, 6), grid=True)
    ui.polygon([A, B, C], fill="#5AA0FF40", color="#5AA0FF")
    ui.angle(B, A, C, color="#FFC84A")
    A = ui.point("A", A)
    B = ui.point("B", B)
    C = ui.point("C", C)
    ui.label(f"AB = {math.dist(A, B):.1f}", ((A[0] + B[0]) / 2, (A[1] + B[1]) / 2 - 0.6))
    ui.end_canvas()
```

### Opening a canvas

`ui.begin_canvas(x_range=(-10, 10), y_range=None, height=None, grid=False, axes=False, background=None, equal=True, mouse=False, over=False)`

| Argument | Meaning |
|---|---|
| `x_range`, `y_range` | the part of the plane to show |
| `height` | as a fraction of the width; by default the canvas fills the rest of the widget |
| `grid`, `axes` | draws a grid, or graduated axes |
| `background` | a background colour |
| `equal` | keeps circles round; set it to `False` to stretch the drawing over the whole canvas |
| `mouse` | lets `ui.mouse()` follow the pointer |
| `over` | draws on the preceding item, a `ui.scene3d` for example, instead of below it: texts, a mini-map, a target. The item stays visible and keeps the mouse |

Close it with `ui.end_canvas()`. Between the two, `ui.view()` returns the visible area as `(x0, x1, y0, y1)`.

### Figures

| Function | Drawing |
|---|---|
| `ui.segment(a, b, color=None, width=2, dashed=False)` | a segment |
| `ui.straight(a, b, color=None, width=2, dashed=False)` | the whole line through two points |
| `ui.arrow(a, b, color=None, width=2)` | an arrow |
| `ui.polyline(points, color=None, width=2, closed=False, dashed=False)` | a path through several points |
| `ui.polygon(points, fill=None, color=None, width=2)` | a filled polygon |
| `ui.circle(center, radius, color=None, width=2, fill=None, dashed=False)` | a circle |
| `ui.arc(center, radius, start, end, color=None, width=2)` | an arc, with angles in radians |
| `ui.angle(a, vertex, b, color=None, size=1, text=None)` | the mark of an angle; a right angle gets a square |
| `ui.dot(p, color=None, size=4, label=None)` | a dot, with an optional name |
| `ui.label(text, p, color=None, size=1, align="center")` | a text; `align` is `"left"`, `"center"` or `"right"` |
| `ui.cells(values, columns, palette, low=None, high=None)` | a grid of coloured cells |
| `ui.sprite(file, center, width=1, height=None, angle=0, flip=False, part=None, opacity=1)` | an image of the presentation |

`ui.cells` is made for images and game boards. `values` gives, row by row from the top, the index of each colour in `palette`; -1 leaves the cell empty. `low` and `high` are the bottom-left and top-right corners of the grid, which otherwise fills the canvas. For large grids, pass `bytes`: it is the fastest form.

### Images on the canvas

`ui.sprite` places an image by its centre, in the units of the canvas. Without `height`, it keeps its proportions. `angle` is in radians, counterclockwise, and `flip=True` turns the image to face the other way.

One file can hold several pictures side by side, such as the poses of a character. `part=(column, row, columns, rows)` chooses one of them, counting from 0 at the top left. Past the last one, it starts again at the first, so time alone is enough to animate it:

```python
import math

def draw(ui):
    t = ui.time()
    ui.begin_canvas((-10, 10), (-5, 5), background="#16202E")
    # four poses side by side in the file: the column goes round by itself
    ui.sprite("assets/bird.png", (7 * math.sin(t), 2), width=4,
              flip=math.cos(t) < 0, part=(t * 10, 0, 4, 1))
    ui.end_canvas()
```

![A bird that follows the mouse](images/pictures.png)

### The mouse

- `ui.point(label, p, color=None, size=7)` draws a point that can be dragged, and returns its new position.
- `ui.mouse()` returns `(x, y, pressed)` while the pointer is over a canvas opened with `mouse=True`, and `None` otherwise.

- `ui.wheel()` returns the notches of the mouse wheel during this frame (positive away from you), while the slide of the script is shown. Called every frame, it keeps the wheel from zooming the view.

- `ui.capture_keys(enabled=True, keys=None)` takes keys from Evisto, which no longer reacts to them: all of the keyboard, or the names listed in `keys`. **F5** and **F6** always stay with Evisto. Call it every frame; it works while the slide of the script is shown. `ui.key` then also reads `escape`, `home`, `end`, `pageup`, `pagedown` and `f1` to `f12`.

- `ui.capture_mouse(enabled=True, button="left")` captures the mouse after a left click on a canvas opened with `mouse=True` on the active slide. It hides the pointer and returns `(dx, dy, left, right)` with relative movement in canvas units and the two button states. It returns `None` without capture.

Call `ui.capture_mouse()` every frame to keep the capture. Pass `False` to release it explicitly. Escape and loss of focus also release the mouse.

Without an open canvas, `ui.capture_mouse()` applies to the `ui.scene3d(..., hover=True)` view drawn just before: the click is made in the view, and the moves are parts of its width (1 = the whole width). With `button="right"`, a press of the right button in the view begins the capture: to turn a camera while it is held, pass `False` once the last value, the right button, is `False`. The pointer comes back where it was.

```python
trail = []

def draw(ui):
    ui.begin_canvas((-10, 10), (-10, 10), background="#12151C", mouse=True)
    m = ui.mouse()
    if m and m[2]:
        trail.append((m[0], m[1]))
    ui.polyline(trail, "#FFC84A", 3)
    ui.end_canvas()
```

## 8. Time and animation

![A double pendulum and a planet in orbit](images/physics.gif)

- `ui.time()` gives the time in seconds. Use it when a position depends only on time.
- `ui.dt()` gives the time since the previous frame. Use it to move a simulation forward at the same pace on every computer.

Both stop while the script is paused.

```python
y, speed = 8.0, 0.0

def draw(ui):
    global y, speed
    speed -= 9.81 * ui.dt()
    y += speed * ui.dt()
    if y < 1:
        y, speed = 1.0, abs(speed) * 0.9
    ui.begin_canvas((-5, 5), (0, 10), axes=True)
    ui.circle((0, y), 1, fill="#F2785C")
    ui.end_canvas()
```

## 9. Moving around the talk

| Function | Where it goes |
|---|---|
| `ui.goto(slide, element=None)` | to a slide, given by its number or its title, and to one of its elements if you give its number |
| `ui.next()`, `ui.previous()` | to the next or previous step |
| `ui.overview()` | to the whole talk |
| `ui.quit(always=False)` | out of the talk |

`ui.quit` leaves the talk the way it was entered: a talk which started by itself on opening closes Evisto, one started by hand goes back to creation mode. With `always=True`, it closes Evisto in both cases. What is kept in `ui.data` is saved as when the window is closed, and Evisto still asks about unsaved changes.

`ui.goto` also opens a slide whose **Visible** box is unticked: a simple way to keep answers or extra details up your sleeve.

```python
def draw(ui):
    if ui.button("Show the solution"):
        ui.goto("Solution")
```

## 10. Keyboard, gamepad and sound

![Falling blocks and a brick breaker](images/games.gif)

### Keys

| Function | Returns |
|---|---|
| `ui.key(name, repeat=False)` | `True` when the key is pressed; with `repeat=True`, again while it is held |
| `ui.key_down(name)` | `True` for as long as the key is held |
| `ui.active()` | `True` while the slide of the script is the current one |
| `ui.action(name)` | `True` once after a click on a widget whose **Link** is **Script action** with this name |

The names are the letters, the digits, `+`, `-`, `left`, `right`, `up`, `down`, `space`, `enter`, `tab`, `backspace`, `delete`, `shift`, `ctrl` and `alt`.

**Buttons drawn on the slide.** Any widget, a shape, a picture or an object, can act on a script: give it the **Link** **Script action** and a name, such as `next`. During the talk, a click on it makes `ui.action("next")` return `True` once, in every script that asks. The button keeps the look you gave it, and the script stays a plain drawing.

Keys reach the script while its slide is the current one. A key used by the script no longer moves the talk, and Page Up, Page Down, Home and Escape always remain yours.

### Gamepads and joysticks

`ui.gamepad(name, device=0)` reads an input on the active slide. Controller slots start at 0. The function returns `None` if the slide is inactive, the controller is absent or the input is unavailable.

| Inputs | Values |
|---|---|
| `left_x`, `left_y`, `right_x`, `right_y` | −1 to 1. Right and up are positive. |
| `left_trigger`, `right_trigger` | 0 to 1. |
| `a`, `b`, `x`, `y`, `start`, `back`, `guide`, `left_bumper`, `right_bumper`, `left_thumb`, `right_thumb`, `up`, `right`, `down`, `left` | 0 when released, 1 when held. |
| `axis0`, `button0`, `hat0`, etc. | Raw joystick inputs. Hat bits are up 1, right 2, down 4 and left 8, combined by addition. |

A script can apply a dead zone to axes and compare a button's state with the previous frame to detect a press. The [Gamepad example](../samples/gamepad/) shows the axes and primary button.

### Sounds

| Function | Sound |
|---|---|
| `ui.sound(file, volume=1, loop=False, pan=0, pitch=1)` | a sound file of the presentation, for example `"assets/bell.wav"` |
| `ui.beep(frequency=440, duration=0.15, volume=0.3, wave="sine")` | a single note |
| `ui.tune(notes, tempo=120, volume=0.3, wave="square", loop=False)` | a melody |
| `ui.stop_sound(file=None)` | stops the sounds of the script, or only those of this file |
| `ui.sounding()` | nothing: returns `True` while a sound is playing |

A melody is a text: `"C4 E4:0.5 -:1 G4:2"`. Each note has a name, an octave and a length in beats; `-` is a rest, `#` and `b` raise or lower a note, and `|` may separate the bars. The available waves are `sine`, `square`, `triangle` and `noise`.

Looped sounds stop when you leave the slide, and scripts stay silent in creation mode.

`pan` places a sound between the left speaker (-1) and the right one (1). `pitch` is its speed, from 0.25 to 4: 2 is an octave higher and twice as short. Call `ui.sound` again with `loop=True` and the same file to move a looped sound: it goes on with the new volume, pan and pitch.

```python
import math

def draw(ui):
    side = math.sin(ui.time())
    ui.begin_canvas((-10, 10), (-5, 5))
    ui.circle((9 * side, 0), 1, fill="#6FCF97")
    ui.end_canvas()
    ui.sound("assets/engine.wav", volume=0.5, loop=True, pan=0.8 * side, pitch=1 + 0.1 * side)
```

```python
x = 0.0

def draw(ui):
    global x
    if ui.key_down("left"):
        x -= 8 * ui.dt()
    if ui.key_down("right"):
        x += 8 * ui.dt()
    if ui.key("space"):
        ui.tune("C5:0.25 E5:0.25 G5:0.5")
    ui.begin_canvas((-10, 10), (-5, 5))
    ui.circle((x, 0), 1, fill="#6FCF97")
    ui.label("Left, Right, Space", (0, -4))
    ui.end_canvas()
```

## 11. Testing

Double-click the script in creation mode to open the [script editor](MANUAL.en.md#writing-and-testing-a-script). The script restarts as soon as you change it, and the line to fix is underlined in red.

![The script editor](images/script-editor.png)

- `print(...)` or `ui.log(...)` writes to the log, which **Ctrl+L** opens.
- **Pause** freezes the animation.
- **Record a frame** records one run of `draw`. Step through it line by line and watch the value of each variable.

## 12. Security

A script runs with your rights, like any program on your computer. That is why Evisto shows you the scripts of a presentation you receive before running them. **Allow those that come from people you trust.**

To help you read them, the **Python scripts** window (also in the **Edit** menu) points out anything that deserves attention:

| Colour | Meaning |
|---|---|
| red | access to files, to the system or to the network (`open`, `os`, `subprocess`, `socket`...), or code built on the fly (`exec`, `eval`...) |
| orange | a module Evisto does not know, or an indirect way of reaching objects (`getattr`, `globals`...) |

Scripts built on the usual modules come out clean: `math`, `random`, `statistics`, `time`, `datetime`, `itertools`, `functools`, `collections`, `fractions`, `decimal`, `colorsys`, `string`, `re`, `json`, `dataclasses` and a few others.

Tick **Always allow these scripts while they do not change** and Evisto will remember your choice, until a single character changes. You can take it back in **Preferences > Trusted scripts**.

## Shaders

`ui.shader` draws a fragment shader: GLSL defining `vec4 shade(vec2 uv)`, with `uv` from (0, 0) at the top left. `width` is a part of the room left, `height` is in the units of `ui.image` sizes (square when omitted). The shader reads `param[0].xyz` (time, width, height); `params` fills the following floats, from `param[0].w` to `param[7].w`. A compile error raises `ValueError` with the log of the compiler. `images` lists up to four image files of the presentation, read as `sampler2D image0` to `image3`, for example `texture(image0, uv)`. With `name`, the picture is a pass: an entry `"@name"` of `images` reads its last picture, including from the same call (feedback: trails, ripples). A pass keeps 16-bit floats, negative values included, so it can hold the state of a simulation.

```python
RINGS = '''
vec4 shade(vec2 uv)
{
    float d = length(uv - 0.5);
    return vec4(vec3(0.5 + 0.5 * sin(d * param[0].w - 3.0 * param[0].x)), 1.0);
}
'''

def draw(ui):
    ui.shader(RINGS, width=0.5, params=[60])
```

## 3D solids

Two functions draw in space: `ui.mesh` for one solid, given at each frame, and `ui.scene3d` for a scene of several meshes kept on the graphics card.

### A solid

```python
def draw(ui):
    for i, shape in enumerate(("cube", "sphere", "torus", "relief")):
        if i:
            ui.same_line()
        ui.mesh(shape, width=1 / (4 - i), turn=0.1, tilt=0.65, color="#2E7D6B", accent="#FFC857")
```

![Cube, sphere, torus and relief](images/solids.png)

| Parameter | Effect |
|---|---|
| `shape` | `"cube"`, `"sphere"`, `"torus"`, `"relief"`, or a list of points |
| `turn`, `tilt` | the view: `turn` goes around the vertical (1 = a full turn); `tilt` is 0.5 level, 1 from above |
| `color`, `accent`, `background` | colours of the bottom, of the top and behind |
| `detail`, `seed` | of the relief: finesse from 1 to 10, and which one |
| `image` | an image file laid on the solid |

A solid of your own is a list of points, three per triangle (60,000 at most), between about -1.3 and 1.3. With `(x, y, z, u, v)`, a point also places the image.

```python
PYRAMID = [(-0.75, -0.7, -0.75), (0.75, -0.7, -0.75), (0, 0.75, 0),   (0.75, -0.7, -0.75), (0.75, -0.7, 0.75), (0, 0.75, 0),
           (0.75, -0.7, 0.75), (-0.75, -0.7, 0.75), (0, 0.75, 0),     (-0.75, -0.7, 0.75), (-0.75, -0.7, -0.75), (0, 0.75, 0)]

def draw(ui):
    ui.mesh(PYRAMID, turn=0.1, tilt=0.65)
```

### Copies

`instances` draws the solid many times: a list of `(x, y, z)`, followed if wanted by a scale and a turn (20,000 copies at most).

```python
import math

def draw(ui):
    ring = [(3 * math.cos(a), 0, 3 * math.sin(a), 0.5, a / math.tau)   # x, y, z, scale, turn
            for a in (i * math.tau / 12 for i in range(12))]
    ui.mesh("cube", instances=ring, distance=11, tilt=0.7)
```

![Twelve cubes in a circle and a striped sphere](images/solids-copies.png)

### Camera

| Parameter | Effect |
|---|---|
| `distance` | from the solid, 4 by default |
| `target` | the point looked at |
| `fov` | field of view, in degrees |
| `eye` | places the camera freely; replaces `turn`, `tilt` and `distance` |
| `smooth` | seconds the camera takes to follow `target` and `eye` |
| `path`, `at` | a path of the camera, and where it is on it, from 0 to 1 |

Once the solid is clicked, the mouse and the keys move the camera, unless `eye` places it:

| `camera` | Drag | Right button | Wheel | Keys |
|---|---|---|---|---|
| `"orbit"` | turns | pans | zooms | |
| `"iso"`, without perspective | pans | pans | zooms | left and right arrows: a quarter turn |
| `"fps"` | looks around | looks around | | arrows, WASD or ZQSD: move |

Following an object:

```python
import math

def draw(ui):
    car = (6 * math.cos(ui.time()), 0, 6 * math.sin(ui.time()))
    ui.mesh("cube", instances=[car, (0, 0, 0)], target=car, distance=10, tilt=0.7, smooth=0.4)
```

Along a path, a list of places or of pairs `(place, target)`:

```python
PATH = [((0, 1, -6), (0, 0, 0)),
        ((6, 2, 0), (0, 0, 0)),
        ((0, 4, 6), (0, 0, 0))]

def draw(ui):
    at = ui.slider("Along the path", ui.data.get("at", 0.0), 0.0, 1.0)
    ui.data["at"] = at
    ui.mesh("torus", path=PATH, at=at)
```

### Its own shader

`shader` replaces the lighting: GLSL code which defines `shade` and returns a colour.

```python
STRIPES = """
vec4 shade(vec3 position, vec3 normal, vec2 uv)
{
    float light = 0.3 + 0.7 * max(dot(normal, param[0].xyz), 0.0);
    float stripe = step(0.5, fract(position.y * param[3].x + param[0].w));
    return vec4(mix(param[1].rgb, param[2].rgb, stripe) * light, 1.0);
}
"""

def draw(ui):
    ui.mesh("sphere", shader=STRIPES, params=[4], color="#1B4965", accent="#FFC857")
```

| Read by the shader | Content |
|---|---|
| `position`, `normal`, `uv` | the point drawn |
| `param[0]` | `xyz`: direction of the light, `w`: time in seconds |
| `param[1]`, `param[2]` | `color` and `accent` |
| `param[3]` | the four numbers of `params` |
| `image0` to `image3` | the files of `images`; `image` is the first, and `"@name"` reads a pass |

With `name`, the picture of the solid becomes a pass, which a `ui.shader` can process: `ui.mesh("torus", name="ring")`, then `ui.shader(BLUR, images=["@ring"])`.

### Clicks

`ui.mesh` returns `(i, x, y, z)` when the solid is clicked: the number of the copy, then the point in its space. Otherwise it returns `None`.

```python
BOXES = [(-2, 0, 0), (0, 0, 0), (2, 0, 0)]
hit = None

def draw(ui):
    global hit
    click = ui.mesh("cube", instances=BOXES, distance=9)
    if click:
        hit = click[0]
    ui.text("Click on a cube" if hit is None else f"Cube {hit}")
```

With `hover=True`, it returns `(i, x, y, z, pressed)` as long as the pointer is over the solid. The left button then belongs to the script, and the right one moves the camera.

### A scene of several meshes

Keep the meshes once, then give their numbers and their places at each frame.

```python
meshes = {}

def draw(ui):
    if not meshes:   # sent once, then kept on the graphics card
        meshes["ground"] = ui.mesh_shape("box", 12, 0.2, 12)
        meshes["trunk"] = ui.mesh_shape("cylinder", 0.2, 1.5)
        meshes["leaves"] = ui.mesh_shape("sphere", 0.9)
    draws = [{"mesh": meshes["ground"], "at": (0, -0.1, 0), "color": "#4E7A45"}]
    for x in (-3, 0, 3):
        draws.append({"mesh": meshes["trunk"], "at": (x, 0.75, 0), "color": "#8A5A33"})
        draws.append({"mesh": meshes["leaves"], "at": (x, 2.1, 0), "color": "#7FB069"})
    ui.scene3d(draws, eye=(5, 5, -9), target=(0, 1, 0), background="#1B2430")
```

![Three trees on a lawn](images/scene3d.png)

| Function | Effect |
|---|---|
| `ui.mesh_shape(shape, *size)` | keeps a basic shape: `("box", width, height, depth)`, `("sphere", radius)`, `("capsule", radius, height)`, `("cylinder", radius, height)` |
| `ui.mesh_upload(vertices, indices=None)` | keeps your own triangles |
| `ui.mesh_update(handle, vertices, indices=None)` | replaces them under the same number |
| `ui.mesh_release(handle)` | frees them |
| `ui.copies_upload(transforms)` | keeps copies, see `transforms` below |
| `ui.copies_update(handle, transforms)` | replaces them under the same number |
| `ui.copies_release(handle)` | frees them |
| `ui.scene3d(draws, eye, target, fov, near, far, ...)` | draws the scene |

A shape is around its centre, its axis vertical; the height of a capsule includes its round ends. `vertices` is a buffer of 32-bit floats (`array("f")`, `memoryview`), 8 per vertex: position, normal, uv. `indices` holds unsigned integers of 16 or 32 bits. A script keeps 8192 meshes at most, freed when its code changes or the presentation is closed.

Each element of `draws` is the number of a mesh, or a dict:

| Key | Content |
|---|---|
| `mesh` | its number |
| `at` | `(x, y, z)` |
| `turn` | in turns: yaw, or `(yaw, pitch, roll)` |
| `scale`, `color` | size and colour |
| `params` | four numbers for the shader |
| `transforms` | many copies at once: a buffer, or the number of kept ones |
| `bodies` | `"world/group"`: one copy per body of the [physics](#physics) |
| `soft` | `"world/name"`, in place of `mesh`: a [soft body](#soft-bodies) |
| `buffer` | name of a buffer: one copy per [computed](#drawing-the-computed-elements) element |
| `blend` | `True`: [see-through](#see-through-elements) |
| `shadow` | `False`: casts no [shadow](#light-and-shadows) |
| `shown` | `False`: only its [shadow](#light-and-shadows) is there |
| `pick` | `False`: not found by [the pointer](#pointing-at-a-scene) |

`transforms` is a buffer of 32-bit floats, 8 per copy: `x, y, z, scale`, then a unit quaternion `x, y, z, w` (`0, 0, 0, 1`: not turned), for 1,000,000 copies at most. `at`, `turn` and `scale` then place the whole group. OpenGL draws the copies one by one, more slowly. Copies which do not change from a frame to the next are better kept by `ui.copies_upload`: they are sent only once.

`shader`, `images` and `name` work as for `ui.mesh`, for the whole scene. With `name` and `shown=False`, the scene is only a pass: it takes no room, `width` and `height` give the size of its picture, and another scene drawn afterwards can read it (mirror, screen, reflection on water).

### Moving the vertices

`vertex` is GLSL defining `vec3 move(vec3 position, vec3 normal, vec2 uv, vec3 at)`, called for each vertex: it returns its new place. `position` is in the scene, `at` is the place of its copy, and `param[]` is the one of the shader. Wind in the leaves, waves or a flag then cost nothing to the script. The pointer and the normals do not follow the move. It works with or without `shader`.

```python
WIND = """
vec3 move(vec3 position, vec3 normal, vec2 uv, vec3 at)
{
    float high = position.y - at.y;
    return position + vec3(0.2 * high * high * sin(2.0 * param[0].w + at.x), 0.0, 0.0);
}
"""
ui.scene3d([{"mesh": grass, "transforms": field}], vertex=WIND)
```

### See-through elements

With `"blend": True`, the alpha of the colour (`"#66CCFF66"`) lets what is behind be seen: glass, water, smoke. A `shader` finds it in `param[1].a`, which is 1 otherwise, and decides by the alpha it returns. These elements are drawn after the others, the furthest first; the copies of a same element are not sorted.

### Light and shadows

`light=(x, y, z)` is the direction of the sun, from the scene. `shadow=(x, y, z, radius)` has it cast shadows inside this ball, best placed around what is looked at: the smaller it is, the sharper they are. A fifth number sets the pixels of the picture they are read in, from 64 to 8192 (2048 by default). Everything is drawn once more for it.

```python
ui.scene3d(draws, light=(0.5, 0.7, -0.4), shadow=(0, 0, 0, 14))
```

A `shader` calls `float sunlight()`: 0 in the shadow, 1 in the light. Vulkan only: elsewhere it is always 1. See-through elements cast no shadow.

With `"shown": False`, an element casts its shadow without being drawn, nor found by the pointer. A simple mesh can then cast the shadow of a detailed one: draw the tree with `"shadow": False`, and a rough tree at the same place with `"shown": False`.

### Repeating images

An image read by a shader ends at its edges: past them, its last pixels go on. With `repeat=True`, in `ui.scene3d` and `ui.shader`, the image files go round instead, without a seam: a small picture of grass or stone covers a whole ground. The passes (`"@name"`) always end at their edges.

```python
GROUND = "vec4 shade(vec3 position, vec3 normal, vec2 uv) { return texture(image0, position.xz * 0.5); }"
ui.scene3d([ground], shader=GROUND, images=["assets/grass.png"], repeat=True)
```

### Pointing at a scene

With `hover=True`, `ui.scene3d` tells what is under the pointer: `(draw, copy, x, y, z, left, right)`, or `None` when there is nothing.

| Value | Content |
|---|---|
| `draw` | the place of the element in `draws`, from 0 |
| `copy` | the number of the copy in `transforms` or `bodies`, 0 without copies |
| `x`, `y`, `z` | the point, in the scene |
| `left`, `right` | `True` while the button is held |

```python
meshes = {}
TREES = [(-3, 0, 0), (0, 0, 2), (3, 0, 0)]
hit = chosen = None

def draw(ui):
    global hit, chosen
    if not meshes:
        meshes["ground"] = ui.mesh_shape("box", 12, 0.2, 12)
        meshes["tree"] = ui.mesh_shape("capsule", 0.7, 3)
        meshes["mark"] = ui.mesh_shape("cylinder", 0.4, 0.05)
    draws = [{"mesh": meshes["ground"], "at": (0, -0.1, 0), "color": "#4E7A45"}]
    for i, (x, y, z) in enumerate(TREES):
        draws.append({"mesh": meshes["tree"], "at": (x, 1.5, z), "color": "#FFC857" if chosen == i + 1 else "#7FB069"})
    if hit and hit[0] == 0:                       # a mark on the ground, under the pointer
        draws.append({"mesh": meshes["mark"], "at": hit[2:5], "color": "#FFFFFF", "pick": False})
    hit = ui.scene3d(draws, eye=(5, 6, -9), target=(0, 1, 0), background="#1B2430", hover=True)
    if hit and hit[5]:                            # left button
        chosen = hit[0]
```

![The chosen tree is yellow, a mark follows the pointer on the ground](images/scene3d-hover.png)

`"pick": False` leaves an element out: the pointer goes through it, as here through the mark. The copies of a `buffer` are always left out: their places are only on the graphics card.

### Smooth edges

`samples` smooths the edges, in `ui.mesh` as in `ui.scene3d`: 1 (as it is), 2, 4 or 8. The more there are, the smoother the edges, and the more the graphics card works.

```python
def draw(ui):
    ui.mesh("cube", width=0.5, turn=0.1, tilt=0.6, distance=9)
    ui.same_line()
    ui.mesh("cube", turn=0.1, tilt=0.6, distance=9, samples=8)
```

![The same cube, enlarged: jagged edges, then smooth ones](images/smooth-edges.png)

A graphics card which has fewer takes the nearest number below.

### A lighter picture

`resolution`, from 0.1 to 1, has `ui.scene3d` work out a smaller picture, then stretch it to its place. The scene keeps its size on the slide, and the pointer still finds what is under it. At 0.7, the graphics card works out half of the pixels: the picture is a little softer, and a heavy scene much faster. Edges stay clean with `samples`.

```python
cube = None

def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 1, 1, 1)
    sharp = ui.slider("Resolution", ui.data.get("sharp", 1.0), 0.1, 1.0)
    ui.data["sharp"] = sharp
    ui.scene3d([{"mesh": cube, "turn": 0.1}], eye=(2, 2, -3), height=300, samples=4, resolution=sharp)
```

## Physics

A *world* holds *groups* of bodies of the same shape. Both are designated by a name, the same everywhere in the presentation: the `step(io)` of a script can move what the `draw(ui)` of another one shows. The functions are the same in `ui` and in `io`.

```python
cube = None

def step(io):
    if io.physics_world("demo"):   # True when it has just been made: the moment to fill it
        io.physics_spawn("demo", "ground", ("box", 40, 1, 40), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("demo", "cubes", ("box", 1, 1, 1), [(i % 10, 2 + i // 10, 0) for i in range(200)])
    io.physics_push("demo", "cubes", force=(io.read("wind") or 0, 0, 0))

def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 1, 1, 1)
    ui.scene3d([{"mesh": cube, "bodies": "demo/cubes", "color": "#CC9933"}], eye=(5, 12, -30), target=(5, 6, 0))
```

Units are metres, seconds, kilograms and newtons; Y goes up. The worlds follow the clock of the simulation: they pause with it, go step by step or faster. When a step takes longer to compute than the 1/60 s it covers, the simulation slows down and the display stays fluid. The result of a step is read at the next one. A world goes with the script which made it, when its code changes and when the simulation is reset; it stands still while this script is not enabled, or no longer drawn for a world made by `draw(ui)`. The `physics` example shows cubes, joints, a motor, a sensor and a ray.

| Function | Effect |
|---|---|
| `physics_world(name, gravity=(0, -9.81, 0), bodies=4096, plane=False, manual=False, precision=1)` | opens a world, `True` when it has just been made; `bodies`: how many it can hold; `plane`: bodies stay in the X, Y plane; `manual`: it only moves with `physics_step`; `precision`: collision steps per step |
| `physics_spawn(world, group, shape, places, motion="dynamic", mass=1, friction=0.5, bounce=0, fast=False)` | makes a group, one body per place; `fast`: for bodies which would go through a wall between two steps |
| `physics_remove(world, group=None)` | removes a group, or the whole world; `False` when there is none |
| `physics_body(world, group, index=0)` | `{"at", "turn", "velocity", "spin", "active"}`, or `None` |
| `physics_set(world, group, index=0, at=None, turn=None, velocity=None, spin=None)` | sets what is given |
| `physics_push(world, group, force=None, torque=None, impulse=None, index=None, forces=None)` | pushes a body, or the whole group without `index`; a force lasts one step, an impulse is a blow; `forces`: a buffer of 32-bit floats, 8 per body (force x, y, z, 0, torque x, y, z, 0), or the name of a [buffer of the graphics card](#forces-of-the-physics) |
| `physics_joint(world, name, kind, a, b=None, at=(0, 0, 0), to=None, axis=(0, 0, 1), limits=None, spring=0, damping=0, collide=False, over=None, ratio=1)` | holds `a` to `b`, or to the world |
| `physics_unjoin(world, name)` | removes a joint |
| `physics_motor(world, joint, speed=None, target=None, limit=0, spring=2, damping=1)` | drives a hinge or a slider to a speed or to a place; neither: off |
| `physics_reel(world, joint, length)` | sets the greatest length of a `"distance"` or a `"pulley"`: a winch, called at each step |
| `physics_joint_value(world, joint)` | angle of a hinge (radians), place of a slider, length of a distance or a pulley, or `None` |
| `physics_ray(world, origin, direction, distance=1000)` | first body met: `{"body", "distance", "at", "normal"}`, or `None`; a list of origins gives a list |
| `physics_around(world, center, radius)` | the bodies in a sphere, `[(group, index), ...]` |
| `physics_contacts(world, group=None, state=None)` | contacts of the last step: `{"a", "b", "at", "normal", "state", "sensor"}`; `state` is `"began"`, `"stays"` or `"ended"` |
| `physics_transforms(world, group)` | array of 32-bit floats, 8 per body, as in `transforms`; or `None` |
| `physics_step(world, dt)` | moves a manual world |
| `physics_stats(world)` | `{"bodies", "active", "contacts", "ms", "full"}`, or `None` |

- **Shapes**: `("box", width, height, depth)`, `("sphere", radius)`, `("capsule", radius, height)`, `("cylinder", radius, height)`, `("hull", points)`, `("mesh", points, indices)`, `("relief", width, height, depth, columns, heights)`. The first four are those of `ui.mesh_shape`, with the same measures. Meshes and reliefs are static.
- **Places**: a list of `(x, y, z)`, `(x, y, z, scale)` or `(x, y, z, scale, qx, qy, qz, qw)`, or a buffer of 32-bit floats, 8 per body.
- **Motion**: `"dynamic"` falls and is pushed, `"static"` never moves, `"kinematic"` goes where `physics_set` sends it and pushes the others, `"sensor"` stops nothing and only reports its contacts.
- **Joints**: `"fixed"`, `"point"` (ball joint), `"hinge"`, `"slider"`, `"distance"`, `"pulley"`. A body is `"group"` (its first one) or `("group", index)`; `at`, `to` and `axis` are places and a direction of the world, when the joint is made. `limits` are `(low, high)`, in radians or metres. A pulley is a rope from `at` on `a` to `to` on `b`, over the two points of `over`, `((x, y, z), (x, y, z))`, on the side of `a` then of `b`; its length is that of `b` to its point, plus `ratio` times that of `a`: with a ratio of 2, `a` moves half as much and is pulled twice as hard. The rope may go slack.
- **Turns**: a quaternion of the physics and `turn` of `ui.scene3d` go the same way: about an axis pointing at you, a positive angle turns clockwise.
- For a whole group, `bodies` and `physics_push` do the work without a Python loop.

A script also reaches the bodies of a **Physics** widget, by the name of its world and the names of its bodies. Here, a button throws the ball of the example *Physics* into the air:

```python
def draw(ui):
    ball = ui.physics_body("cubes and ball", "ball")
    if ball and ui.button("Throw"):
        ui.physics_push("cubes and ball", "ball", impulse=(0, 200, 0))
```

### Characters

A character is a capsule which walks, climbs steps, slides down steep slopes, jumps and pushes what is in its way.

```python
meshes = {}

def step(io):
    if io.physics_world("yard"):
        io.physics_spawn("yard", "ground", ("box", 20, 1, 20), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("yard", "stairs", ("box", 1, 0.3, 3), [(2 + i, 0.15 + 0.3 * i, 0) for i in range(6)], motion="static")
        io.physics_character("yard", "hero", at=(-2, 1, 0))

def draw(ui):
    if not meshes:
        meshes["ground"] = ui.mesh_shape("box", 20, 1, 20)
        meshes["stairs"] = ui.mesh_shape("box", 1, 0.3, 3)
        meshes["hero"] = ui.mesh_shape("capsule", 0.3, 1.8)
    ui.capture_keys(keys=["left", "right", "space"])
    way = ui.key_down("right") - ui.key_down("left")
    if ui.physics_body("yard", "hero"):
        ui.physics_walk("yard", "hero", (4 * way, 0, 0), jump=1.2 if ui.key("space") else 0)
    colors = {"ground": "#4E7A45", "stairs": "#8D99AE", "hero": "#6FC3F7"}
    ui.scene3d([{"mesh": meshes[k], "bodies": f"yard/{k}", "color": c} for k, c in colors.items()], eye=(1, 5, -13), target=(1, 1, 0))
```

![A character at the top of a staircase](images/physics-character.png)

| Function | Effect |
|---|---|
| `physics_character(world, name, at, radius=0.3, height=1.8, mass=70, strength=100, step=0.4, slope=50)` | places a character, `at` being its centre |
| `physics_walk(world, name, velocity=(0, 0, 0), jump=0)` | makes it walk at this velocity, until the next call; `jump`: height of a jump, in metres. `True` when its feet are on the ground |

| Setting | Meaning |
|---|---|
| `mass` | its weight on what carries it |
| `strength` | the force it pushes with, in newtons |
| `step` | the highest step it climbs, in metres |
| `slope` | the steepest slope it stands on, in degrees |

- It is also a group of one body: `"world/name"` draws it, `physics_body` gives its place, `physics_contacts` tells which sensors it goes through, `physics_remove` removes it.
- `physics_set` moves it at once with `at`, and throws it with `velocity`.
- A `"kinematic"` body carries it along: a lift, a conveyor, a platform.

Example: the "Walk and jump" slide of `samples/physics`, with coins to pick up, crates and a lift.

### Vehicles

A vehicle is a `"dynamic"` body with wheels hung under it: suspension, engine, automatic gearbox, steering and brakes. It goes towards the z of its body.

```python
meshes = {}
WHEELS = [(-0.9, -0.35, 1.3), (0.9, -0.35, 1.3), (-0.9, -0.35, -1.3), (0.9, -0.35, -1.3)]

def step(io):
    if io.physics_world("track"):
        io.physics_spawn("track", "ground", ("box", 200, 1, 200), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("track", "car", ("box", 1.6, 0.7, 4), [(0, 0.8, 0)], mass=1200)
        io.physics_vehicle("track", "wheels", "car", WHEELS)

def draw(ui):
    if not meshes:
        meshes["ground"] = ui.mesh_shape("box", 200, 1, 200)
        meshes["car"] = ui.mesh_shape("box", 1.6, 0.7, 4)
        meshes["wheels"] = ui.mesh_shape("cylinder", 0.35, 0.2)
    ui.capture_keys(keys=["left", "right", "up", "down"])
    car = ui.physics_body("track", "car")
    if not car:
        return
    gas = ui.key_down("up") - ui.key_down("down")
    turn = ui.key_down("right") - ui.key_down("left")
    state = ui.physics_drive("track", "wheels", gas, turn)
    ui.text(f"{state['speed'] * 3.6:.0f} km/h")
    colors = {"ground": "#4E7A45", "car": "#C83E4D", "wheels": "#20242C"}
    x, y, z = car["at"]
    ui.scene3d([{"mesh": meshes[k], "bodies": f"track/{k}", "color": c} for k, c in colors.items()], eye=(x, y + 5, z - 12), target=(x, y, z))
```

![A car in front of a ramp and a wall of crates](images/physics-vehicle.png)

| Function | Effect |
|---|---|
| `physics_vehicle(world, name, body, wheels, radius=0.35, width=0.2, drive="all", steer=35, torque=0, travel=0.3, suspension=1.5, grip=1)` | hangs wheels under a body; `wheels`: their centres `(x, y, z)` at rest, seen from the body, three or more |
| `physics_drive(world, name, gas=0, turn=0, brake=0, handbrake=0)` | drives until the next call, and returns `{"speed", "rpm", "gear", "ground"}` |

| Setting | Meaning |
|---|---|
| `radius`, `width` | size of the wheels, in metres |
| `drive` | driven wheels: `"all"`, `"front"` or `"rear"` |
| `steer` | how far the front wheels turn, in degrees |
| `torque` | of the engine, in newton metres; 0: from the mass |
| `travel` | of the suspension, in metres |
| `suspension` | how hard it is: 1 soft, 3 firm |
| `grip` | of the tyres: 0.3 on ice |

- `gas` and `turn` go from -1 to 1, `brake` and `handbrake` from 0 to 1. Gas against the movement brakes first, then goes the other way. The handbrake locks the rear wheels.
- `speed` is in metres per second, negative backwards; `gear` is -1 in reverse; `ground` counts the wheels which touch the ground.
- The faster the car, the less its wheels turn: it keeps its grip.
- `"world/name"` draws the wheels with a `ui.mesh_shape("cylinder", radius, width)`. `physics_remove` removes them and leaves the body.

Example: the "Drive a car" slide of `samples/physics`, with a ramp, crates and a handbrake.

### Soft bodies

A cloth hangs, folds and drapes over what it meets. A balloon gives way a little, then bounces. Both are drawn with the `"soft"` key of `scene3d`: there is no mesh to prepare.

```python
meshes = {}

def step(io):
    if io.physics_world("yard"):
        io.physics_spawn("yard", "ground", ("box", 20, 1, 20), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("yard", "crate", ("box", 1, 1, 1), [(2, 0.5, 0)], motion="static")
        io.physics_cloth("yard", "flag", 2.4, 1.5, (-2, 2.5, 0), pins="left", mass=0.3)
        io.physics_cloth("yard", "sheet", 2, 2, (2, 1.6, 0), turn=(0.7071, 0, 0, 0.7071), mass=0.5)   # lies flat
        io.physics_balloon("yard", "balloon", 0.5, (0, 1.5, -1), mass=2)
    io.physics_wind("yard", (3, 0, 1))

def draw(ui):
    if not meshes:
        meshes["ground"] = ui.mesh_shape("box", 20, 1, 20)
        meshes["crate"] = ui.mesh_shape("box", 1, 1, 1)
    draws = [{"mesh": meshes["ground"], "bodies": "yard/ground", "color": "#4E7A45"},
             {"mesh": meshes["crate"], "bodies": "yard/crate", "color": "#C08552"}]
    for name, color in {"flag": "#C83E4D", "sheet": "#6FA8DC", "balloon": "#F2C14E"}.items():
        draws.append({"soft": f"yard/{name}", "color": color})
    ui.scene3d(draws, eye=(0, 4, -8), target=(0, 1.2, 0))
```

![A flag, a stretched sheet and balloons in the wind](images/physics-soft.png)

| Function | Effect |
|---|---|
| `physics_cloth(world, name, width, height, at, pins=None, turn=(0, 0, 0, 1), mass=1, grid=(25, 25), stretch=0, stiffness=0.1, friction=0.5, thickness=0.02)` | a cloth around `at`, hanging along x and y |
| `physics_balloon(world, name, radius, at, mass=1, hardness=1, bounce=0.3, friction=0.5, detail=3)` | a balloon full of air |
| `physics_wind(world, velocity)` | velocity of the air, until the next call |
| `physics_pin(world, name, point, at=None)` | holds a point, where it is or at `at` |
| `physics_unpin(world, name, point=None)` | lets it go; without a number, all of them |
| `physics_points(world, name)` | the `x, y, z` of every point, as an `array("f")` |

| Setting | Meaning |
|---|---|
| `pins` | points which are held: `"top"`, `"bottom"`, `"left"`, `"right"`, `"corners"`, or their numbers |
| `grid` | points across and down, numbered row after row from the top left corner |
| `stretch` | how much its own weight lengthens it: 0.1 for a tenth |
| `stiffness` | of the folds: 0 for silk, 1 for card |
| `hardness` | of the balloon: 0.3 soft, 5 hard |
| `detail` | how fine the balloon is, from 1 to 5 |

- `turn=(0.7071, 0, 0, 0.7071)` lays the cloth flat, its front facing up.
- `physics_body`, `physics_set`, `physics_push`, `physics_remove`, the contacts and the searches work as they do for a group of one body.
- An image given to `scene3d(images=...)` covers the whole cloth.
- To hold a heavy object which falls on it, make the cloth heavier, or open the world with `precision=2`.

Example: the "Soft bodies" slide of `samples/physics`, with a wind to set and balls to drop on the sheet.

## Computing on the graphics card

A compute shader draws nothing: it reads and writes lists of numbers, for thousands of elements at once. It needs Vulkan. The functions are the same in `ui` and in `io`; called from `step(io)`, the computation goes on when the slide is not shown.

| Function | Effect |
|---|---|
| `gpu_buffer(name, count, vectors=2, data=None)` | keeps a list of `count` elements of `vectors` vec4 on the graphics card; `True` when it has just been made. It is full of zeros, or holds `data`, a buffer of 32-bit floats |
| `gpu_compute(code, buffers, count, params=())` | runs the shader for `count` elements, on 4 buffers at most, given by name |
| `gpu_read(name)` | array of the values of a buffer, or `None` until they arrive |

Calling `gpu_buffer` at every step costs nothing: the list is made the first time, and keeps its values.

### The shader

It is GLSL which defines `void compute(uint i)`, called once per element.

| In the shader | Contents |
|---|---|
| `i` | number of the element, from 0 to `count` - 1 |
| `buffer0` to `buffer3` | the `buffers`, in their order: arrays of `vec4`, read and written |
| `param[0].x`, `param[0].y` | time, and `count` |
| `param[0].w` to `param[7].w` | the numbers of `params` |

Heat spreads along a bar. Each step reads a list and writes the other one, then they change places:

```python
from array import array

HEAT = """
void compute(uint i)
{
    float left = buffer0[max(i, 1u) - 1u].x, right = buffer0[min(i + 1u, uint(param[0].y) - 1u)].x;
    buffer1[i] = vec4(mix(buffer0[i].x, 0.5 * (left + right), param[0].w));   // the mean of its neighbours
}
"""
turn = 0

def draw(ui):
    global turn
    ui.gpu_buffer("bar0", 200, vectors=1, data=None if turn else array("f", [100.0 if 80 <= i < 120 else 0.0 for i in range(200) for k in range(4)]))
    ui.gpu_buffer("bar1", 200, vectors=1)
    ui.gpu_compute(HEAT, [f"bar{turn % 2}", f"bar{(turn + 1) % 2}"], 200, params=(0.9,))   # from one to the other
    turn += 1
    values = ui.gpu_read("bar1")
    if values:
        if ui.begin_chart("Temperature", y_range=(0, 100)):
            ui.line("bar", list(values[0::4]))
            ui.end_chart()
```

The computation does not hold up the slide: `gpu_read` gives the last values which came back, one or two frames late.

### Forces of the physics

Two names link a computation to the [physics](#physics):

- `"world/group"` among the `buffers` gives the places of a group: `buffer0[2 * i]` holds x, y, z and the scale, `buffer0[2 * i + 1]` the quaternion.
- `physics_push(..., forces="name")` applies the forces of a buffer to a group: two vec4 per body, the force then the torque.

A whirlwind lifts 2,000 cubes:

```python
WHIRL = """
void compute(uint i)
{
    vec3 at = buffer0[2 * i].xyz;                                             // place of the cube
    vec3 around = vec3(-at.z, 0.0, at.x) / (1.0 + length(at.xz));
    buffer1[2 * i] = vec4(around * param[0].w * sin(param[0].x) + vec3(0.0, 20.0, 0.0) - 1.5 * at, 0.0);
    buffer1[2 * i + 1] = vec4(0.0);                                           // no torque
}
"""
cube = None

def step(io):
    if io.physics_world("whirl"):
        io.physics_spawn("whirl", "ground", ("box", 60, 1, 60), [(0, -0.5, 0)], motion="static")
        io.physics_spawn("whirl", "cubes", ("box", 1, 1, 1), [(i % 20 - 10, 1 + i // 400, i // 20 % 20 - 10) for i in range(2000)])
    io.gpu_buffer("whirl.forces", 2000)
    io.gpu_compute(WHIRL, ["whirl/cubes", "whirl.forces"], 2000, params=(12,))
    io.physics_push("whirl", "cubes", forces="whirl.forces")

def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 1, 1, 1)
    ui.scene3d([{"mesh": cube, "bodies": "whirl/cubes", "color": "#6FC3F7"}], eye=(0, 25, -45), target=(0, 6, 0))
```

![2,000 balls attract each other](images/gpu-swarm.png)

In the "Swarm" slide of the `physics` example, each of the 2,000 balls is attracted by all the others: four million forces, 60 times a second.

### Drawing the computed elements

The `buffer` key of an entry of `ui.scene3d` draws one copy of the mesh per element of a buffer. The places stay on the graphics card, from the computation to the picture: 100,000 cubes ask next to nothing of the processor.

Each element is two vec4: x, y, z and the scale, then a unit quaternion. At scale 0, the copy is not seen.

```python
WAVES = """
void compute(uint i)
{
    int side = int(param[0].w);
    vec2 at = 0.3 * (vec2(int(i) % side, int(i) / side) - 0.5 * side);
    float r = length(at), phase = 0.8 * r - 2.0 * param[0].x;
    float half_turn = 0.4 * cos(phase);
    buffer0[2 * i] = vec4(at.x, 3.0 * sin(phase) / (1.0 + 0.08 * r), at.y, 1.0);   // x, y, z, scale
    buffer0[2 * i + 1] = vec4(sin(half_turn), 0.0, 0.0, cos(half_turn));            // quaternion
}
"""
SIDE = 320
cube = None


def draw(ui):
    global cube
    if cube is None:
        cube = ui.mesh_shape("box", 0.22, 0.22, 0.22)
    ui.gpu_buffer("waves", SIDE * SIDE)
    ui.gpu_compute(WAVES, ["waves"], SIDE * SIDE, params=(SIDE,))
    ui.scene3d([{"mesh": cube, "buffer": "waves", "color": "#6FC3F7"}], eye=(0, 22, -40), background="#0B1020")
```

![A wave of 102,400 cubes](images/gpu-waves.png)

Example: the last slide of `samples/gpu-tutorial`.

## Showing and keeping a pass

`ui.image` and `ui.sprite` show the last picture of a pass when the file is `"@name"`: a small map, the view of a second camera, a before and after.

`ui.save_picture(name, scene)` keeps this picture apart from the presentation, with the [saves](#saving-a-game-in-several-versions): show it again as `"saved:name"`, also the next time the presentation is opened. It returns `False` while the pass has not been drawn. Another picture under the same name replaces the first one; `ui.delete_save(name)` deletes it. With the name of a saved game, it makes its thumbnail.

```python
def draw(ui):
    ui.scene3d(draws, eye=(5, 5, -9), name="view")
    if ui.button("Take a photograph"):
        ui.save_picture("photograph", "view")
        ui.data["taken"] = True
    if ui.data.get("taken"):
        ui.image("saved:photograph", width=0.4)
```

## The time of the graphics card

`ui.gpu_time("view")` returns the milliseconds the graphics card spent on the last picture of a named scene or shader; without a name, on those of all the scenes and shaders shown. It is known one or two frames later, and tells what slows a slide down: at 60 frames per second, everything has to fit in 16.7 ms. Vulkan only: elsewhere it is 0.

## Reading a pass

`ui.read(name, places)` returns the values of the last picture of a pass at places `(u, v)` (0 to 1 from the top left, 10,000 at most): a list of `(r, g, b, a)`, or `None` while the pass is not shown. A pass of `ui.shader` gives its floating numbers, a solid colours from 0 to 1. Reading waits for the graphics card: a few places per frame cost little more than one.

```python
def draw(ui):
    value = ui.read("water", [(0.5, 0.5)])
    if value:
        ui.data["height"] = value[0][0]
```
