# Python examples: the guide

Twelve short scripts to learn from: a button, a quiz, a timer, plots, a game of chance, a sort, charts and a flying bird. Each is a **script widget** in its slide: read it, run it, change it.

![Python examples: the guide](guide-title.png)

## Before you start

1. Allow the scripts when Evisto asks. They are plain Python, and you can read them in the **Python scripts** window (**Edit** menu).
2. Leave creation mode with **Ctrl+E**, so that a click uses the controls instead of selecting them.
3. Move with the arrow keys, or click a slide. **C** shows the whole talk.

In the creation mode, select a script and look at its code in the **Python scripts** window: the **Test** section pauses it or records one frame, to read it line by line. The slides are in the order of the difficulty, from the first button to the pictures.

## 1. Hello, button

![Hello, button](guide-hello.png)

**What you see.** A button and a counter: the smallest live script.

**Try.** Click the button, then open the log with **Ctrl+L**: each click wrote a line.

**The script.**

- Evisto calls `draw(ui)` at each frame. The widgets are drawn by calls on `ui`, in order, from the top.
- `clicks` is a **global** variable: it keeps its value from one frame to the next, as long as `draw` declares it `global` before changing it.
- `ui.button("Click me")` returns `True` during the frame in which it is clicked, so `if ui.button(...)` is all it takes to react.
- `ui.same_line()` puts the next widget on the same line; `print()` goes to the log.

## 2. Quiz

![Quiz](guide-quiz.png)

**What you see.** A question, a list of answers and a **Check** button, then **Next**.

**Try.** Choose an answer and press **Check**: the answer is corrected at once, in green or in red, and the right one is given when you are wrong. The score appears after the last question.

**The script.**

- `QUESTIONS` is a list of tuples `(question, answers, number of the right one)`: to change the quiz, change the list.
- `number`, `choice`, `checked` and `score` are the state of the quiz, kept between frames.
- `ui.combo("##answer", choice, answers)` is a drop-down list; the `##` hides its label.
- `score += choice == right` adds 1 when the comparison is true, 0 otherwise.

## 3. Countdown

![Countdown](guide-countdown.png)

**What you see.** A timer for an exercise, with a progress bar that goes down.

**Try.** Choose the minutes, press **Start**, then **Pause** and **Start** again: the time already spent is kept. The last ten seconds turn red.

**The script.**

- `ui.time()` is the time in seconds. The script keeps `start` (the time of the last start) and `spent` (what was counted before the pauses): `elapsed = spent + (ui.time() - start)`.
- The slider is only shown while the timer is stopped, so the duration cannot change while the time runs.
- The text is written with an f-string: `f"{int(left) // 60}:{int(left) % 60:02d}"`.

## 4. Plotter

![Plotter](guide-plotter.png)

**What you see.** A curve chosen from a list, with two parameters **a** and **b**.

**Try.** Choose another function and move the sliders.

**The script.**

- `FUNCTIONS` is a dictionary of `lambda`s: to add a function, add a line, and its name appears in the list.
- `ui.plot(values, positions, color=..., height=...)` draws a curve in a single call. `height=0.45` is a fraction of the width of the widget.
- The 201 points between -5 and 5 are made with a list comprehension: `[-5 + i / 20 for i in range(201)]`.

## 5. Fourier series

![Fourier series](guide-fourier.png)

**What you see.** A square wave built by adding sines.

**Try.** Raise the number of **terms**, or tick *add the terms one by one* to watch them come. With 25 terms, the wave is almost square, with small ripples at the jumps.

**The script.**

- Only the odd harmonics count: `(4/π) × sin(kx) / k` for `k = 1, 3, 5...`.
- One line adds them: `sum(math.sin((2 * k + 1) * x) / (2 * k + 1) for k in range(terms))`.
- In animation, `terms = 1 + int(ui.time() * 2) % 25` adds two terms per second and starts again after 25.

## 6. Projectile

![Projectile](guide-projectile.png)

**What you see.** The path of a ball thrown at an angle, with the reach, the height and the duration of the flight.

**Try.** Choose an angle and a speed, then press **Throw**: the path is drawn as the ball flies. At 45°, the reach is the longest.

**The script.**

- The formulas of the parabola give the duration `2 v sin(a) / g`, the reach `v² sin(2a) / g` and the top `(v sin a)² / 2g`.
- `launched` keeps `ui.time()` at the moment of the throw; the time reached is `min(flight, ui.time() - launched)`, so the path grows and stops at the landing.

## 7. Poll

![Poll](guide-poll.png)

**What you see.** One button per answer, and the results as bars.

**Try.** Click the buttons: each is a vote. **Clear** empties the count.

**The script.**

- A button is made in a loop: `ui.button(f"{name}##vote{i}")`. The text after `##` is not shown, but tells the buttons apart.
- `votes[:] = [0] * len(OPTIONS)` replaces the contents of the list itself, so that `global` is not needed.
- `ui.progress(fraction, text)` draws each bar; `max(1, sum(votes))` avoids a division by zero.

## 8. Unit converter

![Unit converter](guide-units.png)

**What you see.** A value, a quantity (length, mass, speed) and two units.

**Try.** Type `100`, choose *speed*, from `km/h` to `mph`. A comma is accepted as well as a point. Type a word: the script says it wants a number.

**The script.**

- `UNITS` gives, for each unit, its value in the first unit of its group: converting is `value × from / to`.
- `ui.input("value", text)` returns the text typed; `float(...)` in a `try` catches what is not a number.
- The groups do not have the same number of units, so the choices are brought back with `min(source, len(names) - 1)`.

## 9. Random draw

![Random draw](guide-random.png)

**What you see.** A list of names to draw from, and dice that show the law of large numbers.

**Try.** Change the names, press **Pick one**. Press **Roll 100 dice** several times: the curve of the mean comes close to 3.5.

**The script.**

- `names.split(",")` cuts the text at the commas; `n.strip()` removes the spaces, and the empty names are dropped.
- `random.choice(people)` draws one; `random.randint(1, 6)` rolls a die.
- `means` is the mean of the first `i` rolls for every `i`; `ui.plot(means)` draws it, and `statistics.mean` gives the final mean.

## 10. Bubble sort

![Bubble sort](guide-sort.png)

**What you see.** A list of 40 numbers drawn as a curve, sorted one comparison at a time.

**Try.** Press **Shuffle**, change the speed. Each pass brings the largest value left to the end of the list.

**The script.**

- `step()` makes one comparison: two neighbours in the wrong order swap places. It returns `False` when the list is sorted.
- The animation does not use `sleep`: at each frame, `while now - last > 1.0 / speed` runs as many steps as the time elapsed calls for.
- After a long stop, `last` is brought back to `now`, so that the script does not rush to catch up.

## 11. Charts

![Charts](guide-charts.png)

**What you see.** Three kinds of charts, chosen in a list: lines with a legend, bars with points, and a pie.

**Try.** Choose each in turn. In *Lines*, change the amplitude: the curves move with the time.

**The script.**

- Every curve goes between `ui.begin_chart(...)` and `ui.end_chart()`; `begin_chart` returns `False` when the chart is not visible, hence the `if`.
- `ui.shade` and `ui.line` with the **same name** share one legend entry.
- `ui.bars`, `ui.scatter` and `ui.line` can be mixed in one chart; `ui.pie(labels, values, format="%.0f %%")` stands alone.

## 12. Pictures

![Pictures](guide-pictures.png)

**What you see.** A bird that follows the mouse, and the file of its four poses.

**Try.** Move the mouse in the black area. Click the four small birds at the bottom: they sing.

**The script.**

- `ui.sprite(file, place, width=..., part=(column, row, columns, rows))` draws one part of an image: here one image holds the four poses, and `part=(ui.time() * 10, 0, 4, 1)` goes round the columns by itself.
- The bird moves a part of the distance to the target at each frame, `pull = min(1.0, 3 * ui.dt())`, which gives a soft movement at any frame rate.
- `flip` mirrors it, `angle` leans it. `ui.image(file, button=True)` makes the whole file a button, and `ui.tune(...)` plays notes.

## 13. Buttons on the slide

![Buttons on the slide](guide-buttons.png)

**What you see.** A wheel drawn by a script, and three buttons under it: slower, reverse, faster.

**Try.** During the talk, click the three buttons. In creation mode, select one: its **Link** is **Script action**, with the name `slower`, `reverse` or `faster`.

**The script.**

- The buttons are not part of the script: they are plain shapes of the slide. Any widget can be one, a picture or an object as well.
- `ui.action("faster")` is `True` once after each click on the shape whose action is `faster`.
- The speed is kept in `ui.data`, so it stays the same when you come back to the slide.

## Ideas to change

- Add a function to the plotter, or a unit to the converter: one line each.
- Change the questions of the quiz, then add a score that is kept in `ui.data`.
- Combine two examples: a timer that shows a chart of the answers.

To write your own, read the **Python scripts tutorial** and the **Python API reference** that come with Evisto (the `docs` folder).
