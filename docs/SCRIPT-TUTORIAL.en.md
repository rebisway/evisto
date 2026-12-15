# Tutorial: your first live scripts

*Version française : [SCRIPT-TUTORIAL.fr.md](SCRIPT-TUTORIAL.fr.md).*

In half an hour, this tutorial takes you from an empty slide to an animated plot that the audience can play with. Each step adds one idea. The full list of functions is in the [API reference](PYTHON-API.en.md); eleven finished scripts are in the presentation `samples/python-examples` (**File > Open**).

You need Python 3.12 or later (python.org). The first start window of Evisto tells whether it was found.

## 1. Add a script widget

1. Open or create a presentation, and press **Ctrl+E** for the creation mode.
2. Select a slide in the list on the left.
3. Click **+ Script**. A widget appears with a sample script: a slider, a check box and a moving sine.
4. The window of the widget opens (later, a click on the widget in the **Widgets** list of the panel opens it again). The **Code** field holds the script; **Size** sets the size of its text.

Change a number in the code: the widget runs the new code at once.

## 2. Hello

Replace the whole code by:

```python
def draw(ui):
    ui.text("Hello from Python!")
```

`draw(ui)` is the only thing Evisto asks for. It is called at every frame (about 60 times a second) while the widget is on screen. Each call to a function of `ui` draws something now, under the previous one.

Add a colour and a second line:

```python
def draw(ui):
    ui.text("Hello from Python!", color="#FFC84A")
    ui.text("This line is drawn again at every frame.")
```

## 3. Keep a state: a button

Variables written at the top of the code keep their value from one frame to the next. To change one inside `draw`, declare it `global`.

```python
clicks = 0

def draw(ui):
    global clicks
    if ui.button("Click me"):
        clicks += 1
    ui.same_line()
    ui.text(f"{clicks} click(s)")
```

`ui.button` returns `True` on the frame of the click. `ui.same_line()` puts the next item on the same line.

Leave the creation mode (**Ctrl+E**) to click: in creation mode a click selects and moves the widget instead.

## 4. A value the audience sets: the slider

Controls return the value the user left in them. Store it back in your variable:

```python
speed = 1.0

def draw(ui):
    global speed
    speed = ui.slider("speed", speed, 0.0, 5.0)
    ui.text(f"speed is {speed:.2f}")
```

The type of the value chooses the slider: `1.0` gives decimals, `1` gives whole numbers. The same pattern works for `ui.checkbox`, `ui.combo` and `ui.input`.

## 5. A plot

`ui.plot(ys, xs)` draws a curve on the width of the widget:

```python
import math

freq = 1.0

def draw(ui):
    global freq
    freq = ui.slider("frequency", freq, 0.2, 5.0)
    xs = [i / 50 * math.pi for i in range(101)]
    ui.plot([math.sin(freq * x) for x in xs], xs)
```

The ranges follow the data. `height=0.3` makes the plot flatter, `color="#5AC85A"` changes its colour.

For graduated axes, several series and a legend, open a chart and close it:

```python
def draw(ui):
    if ui.begin_chart("Visitors", x_label="day"):
        ui.bars("this week", [12, 19, 15, 24, 31])
        ui.line("last week", [10, 14, 16, 18, 22], markers=True)
        ui.end_chart()
```

`ui.scatter`, `ui.shade` and `ui.pie` complete the set. To show a video or play a sound, no script is needed: use **+ Video/sound** in creation mode.

## 6. Animate with time

`ui.time()` gives seconds. Put it in the formula and the curve moves:

```python
import math

freq = 1.0
moving = True

def draw(ui):
    global freq, moving
    freq = ui.slider("frequency", freq, 0.2, 5.0)
    moving = ui.checkbox("animate", moving)
    t = ui.time() if moving else 0.0
    xs = [i / 50 * math.pi for i in range(101)]
    ui.plot([math.sin(freq * x + t) for x in xs], xs, color="#FFC84A")
```

Keep `draw` light: it runs 60 times a second. Compute what does not change once, at the top of the code.

## 7. When something goes wrong

Make a mistake on purpose: write `ui.plot(ys)` with `ys` undefined. The widget turns into a red message with the Python traceback: the line and the name at fault. The same message is written once in the log (**Ctrl+L**). Fix the code: the script runs again at once.

Three tools help to understand a script, in the **Test** section of its window (creation mode):

- **`print()`** writes to the log, with the slide and the element in front. Print in a branch that does not run at every frame (after a click), or the log fills fast.
- **Pause** freezes `ui.time()`: the animation stops on one picture while the controls keep working.
- **Record a frame** records the next run of `draw` line by line. Move through the steps with the arrows: you see the line run and the value of each variable at that moment, locals in white, globals in grey.

## 8. Share it safely

A script can do anything a program can do on a computer. When you open a presentation that holds scripts, Evisto keeps them disabled and shows them with what it finds risky: system modules, files, dynamic code. Your own scripts run without asking. To give a presentation to someone:

- use the modules of the safe list (`math`, `random`, `statistics`, `datetime`, `json`…): the review then shows *no risk found*;
- tell them to tick *Always allow these scripts while they do not change*, so that they are asked only once.

## 9. Going further

Open `samples/python-examples` and read the scripts. Each one shows a pattern:

| Slide | Pattern |
|---|---|
| Hello, button | state in a global, `print` to the log |
| Quiz | a small state machine: question, check, next |
| Countdown | time measured from a click, pause and resume |
| Plotter | a dictionary of functions chosen in a list |
| Fourier series | a parameter driven by the time or by the user |
| Projectile | physics, and a curve that grows while it is drawn |
| Poll | one button per answer, results as progress bars |
| Unit converter | text input, conversion, error message |
| Random draw | `random` and `statistics`, a running mean |
| Bubble sort | an algorithm run step by step at a set speed |
| Charts | lines, bars, scatter and pie chosen in a list |

Then the [API reference](PYTHON-API.en.md) gives every function, its arguments and its limits.
