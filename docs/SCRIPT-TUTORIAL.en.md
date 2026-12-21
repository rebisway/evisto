# Tutorial: bring a slide to life

*Version française : [SCRIPT-TUTORIAL.fr.md](SCRIPT-TUTORIAL.fr.md).*

In this tutorial you will build a button, a curve that moves, a quiz that fills in another slide, a triangle you can drag and a tiny game. Each step takes a few lines of Python and adds a single idea.

You need Python 3.12 or later, from [python.org](https://www.python.org). When you want more detail, the [API reference](PYTHON-API.en.md) describes every function.

![The triangle from step 6, with a few more lines drawn on it](images/canvas.gif)

## 1. Add a script to a slide

1. Press **Ctrl+E** to enter creation mode and select a slide.
2. Click **+ Script**. A small example appears on the slide, with a slider and a moving wave.
3. Double-click it to open the script editor. Change a number: the slide follows immediately.

Now replace all the code with this:

```python
def draw(ui):
    ui.text("Hello from Python!", color="#FFC84A")
```

That is a complete script. Evisto calls `draw` about 60 times a second, and each `ui` function draws something, from top to bottom.

## 2. Make a button

```python
clicks = 0

def draw(ui):
    global clicks
    if ui.button("Click me"):
        clicks += 1
    ui.same_line()
    ui.text(f"{clicks} clicks")
```

`clicks` lives outside `draw`, so it keeps its value from one frame to the next. The word `global` allows `draw` to change it.

Press **Ctrl+E** to leave creation mode, then click the button.

## 3. Let the audience choose

Give a control its current value, and keep the one it returns:

```python
speed = 1.0

def draw(ui):
    global speed
    speed = ui.slider("Speed", speed, 0.0, 5.0)
    ui.text(f"Speed: {speed:.1f} km/h")
```

Check boxes, lists, radio buttons and text fields all work this way.

## 4. Draw a curve that moves

```python
import math

frequency = 1.0

def draw(ui):
    global frequency
    frequency = ui.slider("Frequency", frequency, 0.2, 5.0)
    xs = [i / 20 for i in range(127)]
    if ui.begin_chart("Wave", y_range=(-1.2, 1.2)):
        ui.line("sine", [math.sin(frequency * x + ui.time()) for x in xs], xs)
        ui.end_chart()
```

`ui.time()` counts the seconds: adding it to the formula sets the wave in motion. Replace `ui.line` with `ui.bars`, `ui.scatter` or `ui.shade` to see the other kinds of charts.

## 5. Fill in another slide

Here is a quiz with a single question:

```python
ui.register("quiz", "out")
answer = -1

def draw(ui):
    global answer
    answer = ui.radio("Which planet is the largest?", answer, ["Mars", "Jupiter", "Venus"])
    if answer >= 0 and ui.button("Check"):
        ui.shared["quiz"] = {"score": 1 if answer == 1 else 0}
        ui.goto("Results")
```

`ui.shared` passes values to the rest of the presentation. Create a second slide called *Results* and write this in a text:

```
Your score: {{quiz.score|take the quiz first}}
```

Then add a shape that says *Well done!* and type `quiz.score >= 1` in its **Shown if** property. Answer the quiz: the score is filled in, and the shape appears only for the right answer.

To keep the answers when the presentation is saved, use `ui.data` instead of `ui.shared`.

![The quiz from the forms example](images/quiz.gif)

## 6. Drag a triangle

A canvas is a drawing area with its own coordinates:

```python
import math

ui.register("perimeter", "out")
A, B, C = (-4, -3), (5, -3), (-1, 4)

def draw(ui):
    global A, B, C
    ui.begin_canvas((-8, 8), (-6, 6), grid=True)
    ui.polygon([A, B, C], fill="#5AA0FF40", color="#5AA0FF")
    A = ui.point("A", A)
    B = ui.point("B", B)
    C = ui.point("C", C)
    ui.end_canvas()
    perimeter = math.dist(A, B) + math.dist(B, C) + math.dist(C, A)
    ui.shared["perimeter"] = perimeter
```

`ui.point` returns the new position of a point when someone drags it. Everything else follows, because the drawing is redone at every frame. Write `{{perimeter:.1f}}` in a text to display the result.

## 7. Make a tiny game

Catch the falling ball with the arrow keys:

```python
import random

basket, ball, score = 0.0, [0.0, 10.0], 0

def draw(ui):
    global basket, score
    if ui.key_down("left"):
        basket -= 12 * ui.dt()
    if ui.key_down("right"):
        basket += 12 * ui.dt()
    ball[1] -= 6 * ui.dt()
    if ball[1] < 0:
        if abs(ball[0] - basket) < 1.5:
            score += 1
            ui.beep(880)
        else:
            score = 0
            ui.beep(200, wave="square")
        ball[:] = [random.uniform(-8, 8), 10.0]
    ui.text(f"Score: {score}")
    ui.begin_canvas((-10, 10), (-1, 10), background="#12151C")
    ui.circle(ball, 0.4, fill="#FFC84A")
    ui.segment((basket - 1.5, 0), (basket + 1.5, 0), width=10)
    ui.end_canvas()
```

`ui.dt()` is the time since the previous frame, so the game runs at the same pace on every computer. **Page Down** takes you to the next slide whenever you have had enough.

![Falling blocks and a brick breaker, from the interactive example](images/games.gif)

## 8. Find a mistake

When something is wrong, the editor underlines the line in red and shows the message at the bottom. Correct the code and the script starts again.

![The script editor](images/script-editor.png)

The left side of the editor helps you understand what happens:

- **Pause** freezes the animation.
- **Record a frame** lets you go through the code line by line and see the value of each variable.
- `print(...)` writes to the log; open it with **Ctrl+L**.

## 9. Share your presentation

When someone opens your presentation, Evisto shows them its scripts and asks for their agreement. Scripts that use only everyday modules, such as `math`, `random` or `datetime`, are reported as free of risk, which makes the decision easy.

## Where to go next

Open these presentations from **Help > Examples** and borrow whatever you like:

| Example | Ideas to pick up |
|---|---|
| `python-examples` | short scripts: countdown, converter, poll, sorting, charts |
| `forms` | tables, dates, saved answers, results on another slide |
| `interactive` | geometry, physics, fractals, games |
