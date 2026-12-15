# Python script API reference

*Version française : [PYTHON-API.fr.md](PYTHON-API.fr.md).*

New to scripts? Start with the [tutorial](SCRIPT-TUTORIAL.en.md); eleven finished scripts are in the presentation `samples/python-examples`.

This is the reference for anyone who writes a **script widget**: Python code, stored in the presentation, that draws live controls and plots inside a slide. It lists every function of the `ui` module, the life cycle of a script, the security rules and the test tools, with examples. The demo (`samples/welcome`, slide *Live Python*) is the reference implementation. The user manual is in [MANUAL.en.md](MANUAL.en.md).

## 0. Conventions

| Item | Rule |
|---|---|
| Python | 3.12 or later, installed on the computer (python.org). Without it, the widget shows its panel and an error |
| Where the code lives | in `presentation.json`, in the widget (`"type": "script"`, `"code"`); edited in the **Code** field of the widget window, in creation mode |
| Entry point | the code defines a function `draw(ui)` |
| `ui` | the module `evisto_ui`, also available as the global name `ui` |
| Text size | the **Size** field of the widget (slide units): every control and text scales with it and with the zoom |
| Output | `print()` writes to the log of Evisto (**View > Log**, Ctrl+L), prefixed by the slide and the element |
| Errors | shown in red inside the widget, with the Python traceback; also written once to the log |
| Encoding | strings are UTF-8 |
| Colours | `"#RRGGBB"` strings, for example `"#FFC84A"` |

### Who calls whom

```
Evisto (C++)  ->  your code (once)  ->  draw(ui) at each frame  ->  ui.* (ImGui, drawn at once)
```

The functions of `ui` work in **immediate mode**: each call draws its control now, in order, from top to bottom, and returns the value the user left in it. There are no objects to create or callbacks to register; the state lives in your own variables.

## 1. Life cycle

```
the presentation is opened          scripts disabled until allowed (section 5)
the widget becomes visible          the code runs once in its own globals: imports, variables, functions
each frame (about 60 per second)    draw(ui) is called while the widget is on screen
the code is changed                 the globals are dropped, the code runs again
the presentation is closed          every state is dropped
```

- **State.** Module-level variables keep their value from one frame to the next. Declare them `global` in `draw` to change them. Each widget has its own globals: two script widgets do not share variables.
- **When `draw` is called.** Only while the widget is visible, upright on screen (neither it nor the camera turned), large enough (its text at least 7 pixels) and during *fly* transitions. Otherwise the slide shows the empty panel. The PDF export and the presenter screen also show the panel only.
- **Creation mode.** The script runs but its controls do not take the mouse: a click selects and drags the widget.
- **Cost.** `draw` runs at every frame: keep it short (a few milliseconds). Compute heavy data once, at module level or when a value changes.

## 2. Text and layout

### `ui.text(text, color=None)`

A paragraph, wrapped at the width of the widget.

| Argument | Type | Meaning |
|---|---|---|
| `text` | `str` | the text |
| `color` | `str` or `None` | `"#RRGGBB"`; `None` keeps the colour of the theme |

```python
ui.text("Results", color="#FFC84A")
```

### `ui.same_line()`

The next control goes on the same line as the previous one.

### `ui.separator()`

A horizontal line.

### `ui.spacing()`

Some vertical space.

## 3. Controls

Every control takes a **label**. The label is shown on the right of the control (sliders, lists, fields) or inside it (buttons). Two controls of one script must not have the same label: add a hidden suffix with `##`, as in `"OK##1"` and `"OK##2"`. A label that starts with `##` is not shown at all.

### `ui.button(label) -> bool`

A button. Returns `True` on the frame it is clicked.

```python
clicks = 0

def draw(ui):
    global clicks
    if ui.button("Click me"):
        clicks += 1
    ui.same_line()
    ui.text(f"{clicks} clicks")
```

### `ui.slider(label, value, low, high) -> int | float`

A slider between `low` and `high`. An `int` value gives an integer slider and returns an `int`; a `float` value returns a `float`.

| Argument | Type | Meaning |
|---|---|---|
| `label` | `str` | the label, on the right |
| `value` | `int` or `float` | the current value |
| `low`, `high` | numbers | the bounds |

```python
freq = 1.5
steps = 10

def draw(ui):
    global freq, steps
    freq = ui.slider("Frequency", freq, 0.2, 5.0)
    steps = ui.slider("Steps", steps, 1, 50)
```

### `ui.checkbox(label, value) -> bool`

A check box; returns its state.

### `ui.combo(label, index, items) -> int`

A drop-down list. `items` is any iterable (each item is shown with `str()`); returns the index chosen.

```python
shape = 0

def draw(ui):
    global shape
    shape = ui.combo("Wave", shape, ["sine", "square", "saw"])
```

### `ui.input(label, text) -> str`

A one-line text field (up to 1023 bytes); returns its text.

### `ui.progress(fraction, text=None)`

A progress bar filled to `fraction` (0 to 1), with an optional text inside it.

```python
ui.progress(0.65, "65 %")
```

## 4. Plots and time

### `ui.plot(ys, xs=None, color=None, height=0.5)`

A curve on the whole width of the widget, with the axis `y = 0` when it is in range and the minimum and maximum written on the left.

| Argument | Type | Meaning |
|---|---|---|
| `ys` | iterable of numbers | the values (at least two) |
| `xs` | iterable of numbers or `None` | the abscissas; `None`, or a length different from `ys`, gives 0, 1, 2… |
| `color` | `str` or `None` | `"#RRGGBB"`, blue by default |
| `height` | `float` | height as a fraction of the width (at least two lines of text) |

The ranges are computed from the data at each call.

```python
import math

def draw(ui):
    xs = [i / 50 * math.pi for i in range(101)]
    ui.plot([math.sin(x + ui.time()) for x in xs], xs, color="#5AA0FF")
```

### `ui.begin_chart(title=None, height=0.5, x_label=None, y_label=None, legend=True, equal=False, x_range=None, y_range=None) -> bool`

Opens a chart with graduated axes and a legend, on the whole width of the widget (ImPlot). The series that follow go into it, until `ui.end_chart()`.

| Argument | Type | Meaning |
|---|---|---|
| `title` | `str` or `None` | above the chart; two charts of one script need different titles |
| `height` | `float` | height as a fraction of the width |
| `x_label`, `y_label` | `str` or `None` | names of the axes |
| `legend` | `bool` | shows the names of the series |
| `equal` | `bool` | same unit on both axes |
| `x_range`, `y_range` | `(low, high)` or `None` | fixed bounds; `None` follows the data |

The chart takes no mouse input: the wheel and the drag stay to the view.

| Series | Draws |
|---|---|
| `ui.line(label, ys, xs=None, color=None, width=2, markers=False)` | a curve |
| `ui.scatter(label, ys, xs=None, color=None, size=4)` | points |
| `ui.bars(label, values, positions=None, color=None, width=0.67, horizontal=False)` | bars |
| `ui.shade(label, ys, xs=None, color=None, base=0, alpha=0.35)` | the area between the curve and `y = base` |

`label` names the series in the legend; series with the same label share a colour. Without `xs`, or with another length, the positions are 0, 1, 2… `color` is `"#RRGGBB"` or `"#RRGGBBAA"`; by default each series takes the next colour.

```python
import math

def draw(ui):
    xs = [i / 20 for i in range(127)]
    if ui.begin_chart("Waves", x_label="x", y_range=(-1.2, 1.2)):
        ui.line("sine", [math.sin(x + ui.time()) for x in xs], xs)
        ui.line("cosine", [math.cos(x + ui.time()) for x in xs], xs)
        ui.end_chart()
```

### `ui.pie(labels, values, title=None, height=0.5, format="%.0f")`

A pie chart, complete by itself (no `begin_chart`), with its legend on the right. `format` writes the value of each part, printf style: one number (`%f`, `%e` or `%g`), for example `"%.1f"` or `"%.0f %%"`; any other format raises `ValueError`.

### `ui.time() -> float`

Seconds of animation of the script. It counts from the first script drawn since Evisto started, and it is frozen while the script is paused (section 6). Use it to animate.

### `ui.log(*values)` and `print(*values)`

Writes the values, separated by spaces, as one line of the log. `print` is `ui.log` in a script.

## 5. Security

A script is a Python program: once allowed, **it runs with your rights** and can read, change or delete your files, or use the network. Evisto therefore never runs the scripts of a presentation you open until you allow them.

- **On opening.** When a presentation contains scripts, they stay disabled and the **Python scripts** window opens. It lists each script with its risks and its code. Choose **Allow the scripts** or **Keep them disabled**. The window can be opened again from **Edit > Python scripts…**.
- **Trust for good.** The box *Always allow these scripts while they do not change* keeps the SHA-256 hash of the scripts in your preferences. The next time, they run at once, as long as not one character of any script has changed. **Preferences > Trusted scripts** lists these hashes and revokes them.
- **Your own scripts.** A new presentation, and the first script added to a presentation without scripts, are trusted: they are yours. Saving a trusted presentation records the hash of its new version.
- **Pasted scripts.** A script pasted from another presentation disables the scripts and opens their review.

### Risk analysis

The review reads the syntax tree of the code, **without running it**:

| Level | Found |
|---|---|
| high (red) | import of a system module: `os`, `sys`, `subprocess`, `shutil`, `socket`, `ctypes`, `pathlib`, `urllib`, `http`, `requests`, `pickle`, `importlib`, `threading`, `multiprocessing`, `tempfile`, `glob`, `io`, `webbrowser`, `sqlite3`, `zipfile`, `asyncio`… |
| high | `open()`: reads or writes files |
| high | `exec`, `eval`, `compile`, `__import__`, `input`, `breakpoint`: dynamic code |
| high | any name or attribute in `__…__` (except `__name__`): Python internals, the usual way round an analysis |
| to check (orange) | a module outside the safe list |
| to check | `getattr`, `setattr`, `delattr`, `globals`, `vars`, `locals`, `type`, `object`, `memoryview`: dynamic access |
| high | a syntax error |

Safe modules: `math`, `cmath`, `random`, `statistics`, `time`, `datetime`, `calendar`, `itertools`, `functools`, `collections`, `fractions`, `decimal`, `colorsys`, `string`, `re`, `json`, `bisect`, `heapq`, `operator`, `dataclasses`, `enum`, `typing`, `textwrap`, `numbers`, `copy`.

The analysis only finds what is written plainly: obfuscated code can get past it. It helps you read a script; it is **not a sandbox**. Allow only the presentations you trust.

## 6. Testing a script

In creation mode, select the script widget: the **Test** section of its window gives:

- **The risks** found in the code, updated as you type.
- **Pause / Resume.** Freezes `ui.time()`: the animation stops on one picture, the controls still work. Resume goes on from where it stopped.
- **Record a frame.** The next run of `draw(ui)` is recorded line by line (up to 2000 lines), with the values of the variables at each line. The arrows and the slider move through the steps: the line run is shown between its neighbours, then a table of the local variables (names in white) and of the globals of the script (names in grey). Values are shown with `repr()`, cut at 120 characters. The widget must be visible for the recording to happen.
- **The log** (Ctrl+L) gives the loading of each script, its `print` lines and the traceback of its first error. It can be docked at the bottom of the window (arrow on its right) or left free.

An error stays shown until the code changes: fix the code and the script runs again at once.

## 7. Examples

### Counter and quiz

```python
answer = 0
checked = False

def draw(ui):
    global answer, checked
    ui.text("Which planet is the largest?")
    answer = ui.combo("##planet", answer, ["Mars", "Jupiter", "Venus"])
    if ui.button("Check"):
        checked = True
    if checked:
        ok = answer == 1
        ui.text("Right!" if ok else "Try again", color="#5AC85A" if ok else "#F06E64")
```

### Countdown

```python
total = 60.0
start = None

def draw(ui):
    global start
    if ui.button("Start##timer"):
        start = ui.time()
    left = total if start is None else max(0.0, total - (ui.time() - start))
    ui.progress(left / total, f"{left:.0f} s")
```

### Function plot with its parameters

```python
import math

a, b = 1.0, 0.0
log_scale = False

def draw(ui):
    global a, b, log_scale
    a = ui.slider("a", a, -3.0, 3.0)
    b = ui.slider("b", b, -3.0, 3.0)
    log_scale = ui.checkbox("log", log_scale)
    xs = [i / 20 for i in range(1, 101)]
    ys = [a * x * x + b * x for x in xs]
    if log_scale:
        ys = [math.log10(abs(y) + 1e-9) for y in ys]
    ui.plot(ys, xs, color="#FFC84A", height=0.45)
```

### Random sample

```python
import random, statistics

values = [random.gauss(0, 1) for _ in range(200)]

def draw(ui):
    global values
    if ui.button("New sample"):
        values = [random.gauss(0, 1) for _ in range(200)]
    ui.text(f"mean {statistics.mean(values):+.3f}   stdev {statistics.stdev(values):.3f}")
    ui.plot(sorted(values))
```

## 8. Limits

- Videos and sounds are not driven by scripts: they are **media widgets** (see the [manual](MANUAL.en.md#6-widgets)).
- Controls cannot turn: a script widget is live only while it is upright on screen.
- The state is lost when the presentation is closed or its code changes.
- One frame records at most 2000 lines; a list comprehension counts one line per item.
- `ui.input` holds up to 1023 bytes.
- No sandbox: see section 5.
