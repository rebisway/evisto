# Interactive examples: the guide

Every slide of this example is one Python script that draws on a canvas: geometry you can take by its points, physics that is solved step by step, a few pictures computed live and two small games. Each section below says what the slide shows, what to try and how the script is made.

![Interactive examples: the guide](guide-title.png)

## Before you start

1. Allow the scripts when Evisto asks. They are plain Python, and you can read them in the **Python scripts** window (**Edit** menu).
2. Leave creation mode with **Ctrl+E**, so that a click uses the controls instead of selecting them.
3. Move with the arrow keys, or click a slide. **C** shows the whole talk.

All the scripts use the same few calls: `ui.begin_canvas` opens a drawing area in its own units, `ui.point` is a point you can drag, `ui.polygon`, `ui.segment`, `ui.circle` and `ui.polyline` draw, `ui.slider`, `ui.checkbox` and `ui.button` are the controls, and `ui.dt()` gives the time since the previous frame.

## 1. Triangle centres

![Triangle centres](guide-triangle.png)

**What you see.** A triangle ABC with the medians, the circumscribed circle and the Euler line.

**Try.** Drag **A**, **B** and **C**. Tick *Altitudes* and *Incircle*. The centre of gravity G, the circumcentre O and the orthocentre H always stay on one line, the Euler line, even when the triangle changes shape.

**The script.**

- `A, B, C` are three tuples; `ui.point("A", A)` draws a draggable point and returns its new place, so one line both draws and moves.
- `meet(p, u, q, v)` is the intersection of two lines given by a point and a direction. G, O and H are all built with it, from `middle(p, q)` and `normal(p, q)`.
- The checkboxes are kept in a dictionary, `show`, and the loop that draws them gives each its name.
- A flat triangle has no centres: the code tests the area before drawing them.

## 2. Pythagoras

![Pythagoras](guide-pythagoras.png)

**What you see.** A right triangle with a square on each side, and the areas written in the text above.

**Try.** Drag **A** and **B** along the sides of the right angle: whatever their places, the two small areas add up to the large one.

**The script.**

- `square(p, q)` returns the four corners of the square built on the segment `[pq]`, on its right.
- One loop draws the three squares with `ui.polygon`, a fill made from the colour with a transparency (`color + "50"`), and `ui.label` in the centre.
- Each point moves along its own side only: the new value is kept with `min(max(...))`.
- The text is an f-string that recomputes the sums at each frame.

## 3. Thales

![Thales](guide-thales.png)

**What you see.** A triangle cut by a line parallel to one side, and a table with three ratios.

**Try.** Drag **M** on `[AB]`: the line `(MN)` stays parallel to `(BC)`, and the three ratios stay equal. Then drag **A**, **B** or **C**.

**The script.**

- `along(p, q, t)` gives the point at the fraction `t` of the way from `p` to `q`; `M` and `N` come from the same `k`, which is why the line is parallel.
- The mouse is free to drag **M** anywhere; the script projects it on `(AB)` and keeps the fraction `k`.
- The table is `ui.table("ratios", headers, [row], format="%.3f")`.
- If two corners meet, the triangle goes back to its first position instead of dividing by zero.

## 4. Locus

![Locus](guide-locus.png)

**What you see.** A circle, a point **F**, and the curve drawn by the bisector of the segment from a moving point **P** to **F**.

**Try.** Drag **F** out of the circle: the ellipse becomes a hyperbola. Change **Radius** and **Speed**, or untick **Turn** to stop **P**.

**The script.**

- `foot(t)` computes the point **M** where the bisector of `[PF]` meets the radius `OP`, from a closed formula. When the denominator is near 0, the point is at infinity and the function answers `nan`.
- `math.hypot(*F) < radius` decides between the two shapes: an ellipse is a closed `ui.polyline`, a hyperbola is drawn with dots, since a line would join its two branches.
- `ui.dt()` is the time since the previous frame: the speed does not depend on the computer.

## 5. Conics

![Conics](guide-conics.png)

**What you see.** One definition, `MF = e × MH`: the distance to the focus is a constant times the distance to a line, the directrix.

**Try.** Move the slider through 1: ellipse, parabola, hyperbola. The slider stops on 1 so that you can find the parabola. Drag the focus **F** and the directrix.

**The script.**

- In polar coordinates around the focus, the curve is `r = e d / (1 + e cos t)`: a loop of 720 angles is enough.
- A point too far away ends a branch: the hyperbola is drawn as a list of separate pieces.
- The point **M** goes back and forth with `math.sin(ui.time())`, and its distances to the focus and to the directrix are drawn in two colours.

## 6. Pendulums

![Pendulums](guide-pendulums.png)

**What you see.** A simple or double pendulum, with the trace of the lower mass.

**Try.** Drag the masses, then release. Tick **Double**, and start twice from almost the same place: the two paths part quickly. This is chaos. Add some **Friction** to calm it.

**The script.**

- `slopes(state)` returns the derivatives of the state `[a, b, u, v]` (two angles, two angular speeds): the equations of motion of the pendulum.
- `advance(state, h)` is one step of **Runge-Kutta 4**, a method that stays accurate with steps of a few milliseconds.
- Eight small steps are made at each frame: `state = advance(state, ui.dt() / 8)`.
- `trace` keeps the last 600 positions (`del trace[:-600]`) for the yellow curve. A mass that is dragged restarts without speed.

## 7. Springs

![Springs](guide-springs.png)

**What you see.** Twelve masses on a chain of springs, the two ends fixed.

**Try.** Pull a mass, or one of the two red ends. Raise the **Stiffness**, lower the **Damping**, untick **Gravity**: the chain vibrates in waves.

**The script.**

- `forces()` adds the weight, the damping and, for each spring, the pull of **Hooke's law**: a force proportional to the stretch, `stiffness * (d - rest)`. The other end of the spring is pulled the opposite way.
- Stiff springs are unstable with large steps: 16 small steps are made at each frame.
- Each step updates the speed first, then the place: the energy stays bounded.
- Each mass is a `ui.point`, so dragging one is enough to hold it (`held`) while the others follow.

## 8. Collisions

![Collisions](guide-collisions.png)

**What you see.** Balls of different sizes in a box. The arrows are their speeds.

**Try.** Change the number of **Balls**. With a **Bounce** of 1, the kinetic energy written on the slide stays the same; lower it and watch the energy fall at each shock. Tick **Gravity**.

**The script.**

- `fill()` places the balls at random without any overlap, and gives up after 5000 tries when there is no room left.
- `collide(a, b)` handles a shock: the mass grows with the square of the radius, and the impulse `j` keeps the momentum (and the energy when the bounce is 1). The balls are moved apart in proportion to their masses.
- Four steps are made at each frame, so that fast balls cannot pass through each other.

## 9. Orbits

![Orbits](guide-orbits.png)

**What you see.** A star, and a planet that starts at the blue point with the speed given by the red arrow.

**Try.** Drag the arrow: too slow, the planet falls near the star; fast enough, it escapes. The text says whether the energy is below 0 (the planet stays) or above (it leaves), and what the speed of a circular orbit would be.

**The script.**

- `pull(p)` is the acceleration towards the star, `-GM / r³ × p`. The distance is limited to 0.3 to avoid a division by zero.
- 20 steps of **Verlet** are made at each frame: the energy does not drift, so an ellipse stays an ellipse.
- `trace` keeps the last 1500 places; a change of the start or of the arrow calls `launch()` again.

## 10. Interference

![Interference](guide-interference.png)

**What you see.** Two sources of circular waves, and the sum of the waves in a picture of coloured cells.

**Try.** Drag the two sources, change the **Wavelength**, tick or untick **Move**. The waves cancel where the difference of the paths is a half number of wavelengths, and add up where it is a whole number.

**The script.**

- The picture is a grid of 110 × 88 cells, sent in one call, `ui.cells(...)`, with a 32-colour palette from dark blue (trough) to light blue (crest).
- The distances from every cell to the two sources are computed once and kept (`distances`, `key`): they only change when a source is dragged.
- At each frame, each cell only needs the sum of two sines of its distances and of the time, read in a table of 512 sines: much faster than `math.sin` for every cell.
- `ui.begin_canvas(..., mouse=True)` lets the picture follow the mouse.

## 11. Lens

![Lens](guide-lens.png)

**What you see.** A thin lens, its two focal points, an object and the image it forms, with the rays that build it.

**Try.** Drag the object (the green arrow) closer than the focal length: the image becomes virtual, as with a magnifier. Untick **Converging** for a diverging lens.

**The script.**

- The lens formula `1/image − 1/object = 1/F` gives the place of the image: `inverse = 1 / F + 1 / x`. A diverging lens has a negative focal length.
- The rays are drawn from the top of the object through the lens; the text says whether the image is real or virtual, and gives the magnification (`X / x`).
- If `inverse` is near 0, the image is at infinity and is not drawn.

## 12. Julia set

![Julia set](guide-julia.png)

**What you see.** The Julia set of `z → z² + c`: the points that stay near 0 when the map is applied again and again. The colours count the tries before a point goes away.

**Try.** Drag the point **c**. Near the edge of the Mandelbrot set, the pictures are the finest. The picture is computed a few lines per frame: it builds up, and the slide stays fluid.

**The script.**

- `count(z, k)` applies `z = z * z + k` up to 48 times, and returns the number of tries before `|z|² > 4`, or 0 if the point stays.
- The picture is a `bytearray` of 160 × 128 cells, and a palette of 49 colours from `colorsys.hsv_to_rgb`.
- `row` is the next line to compute; when `c` moves, the work starts again from the first line.

## 13. Game of life

![Game of life](guide-life.png)

**What you see.** Conway's game of life on a board of 48 × 38 cells whose edges meet. A cell is born with 3 neighbours and survives with 2 or 3.

**Try.** Draw cells with the mouse (click an empty cell to draw, a full one to erase). Press **Glider gun**: it sends a glider every 30 steps. Try **R-pentomino** and **Random**, **Step** one by one, change the speed.

**The script.**

- The living cells are a `set` of `(x, y)`: only they are counted, so the board can be as large as you want.
- `step()` counts the neighbours with a dictionary, modulo the size of the board.
- `shapes` holds the patterns as strings, `"O"` for a living cell, and `place(name)` copies one to the board.
- `pen` remembers whether the mouse draws or erases, so that a drag is one gesture.

## 14. Galton board

![Galton board](guide-galton.png)

**What you see.** Balls fall through rows of pins, bounce left or right, and heap up in the slots. A curve shows the binomial law.

**Try.** Change **To the right**: the heap leans. Raise the number of **Balls per second**, then press **Empty**. After a few hundred balls, the bars follow the curve, close to the normal law.

**The script.**

- Each ball is a list: its row, its column, the part of the way done and its next side, chosen once with `random.random() < p`.
- `due += rate * ui.dt()` counts the balls to drop; the fraction waits for the next frame, so the rate is right at any speed.
- `bins` counts the balls in each slot; the curve is the binomial law of `rows` and `p`, scaled to the number of balls.

## 15. Falling blocks

![Falling blocks](guide-blocks.png)

**What you see.** A game in a slide: pieces fall, fill whole lines to make them disappear.

**Try.** Press **Enter** to start. **Left** and **Right** move, **Up** turns, **Down** goes faster, **Space** drops, **P** pauses. The keys act while this slide is shown; **Page Down** goes on with the talk. The best score is saved with the presentation, and **Music** plays the old tune.

**The script.**

- `shapes` draws each piece in a small square of text (`"O"` is a filled cell), so that turning it is a rotation of the square.
- `bag` is a shuffled list of the seven shapes: all appear before any comes back.
- `state` is one of *ready*, *playing*, *paused* or *over*; the draw function does one thing per state.
- `ui.key(...)` reads the keys; `ui.tune(song)` plays notes written as `E5 B4:0.5`; `ui.data` keeps the best score.

## 16. Brick breaker

![Brick breaker](guide-bricks.png)

**What you see.** A paddle, a ball and six rows of bricks.

**Try.** Click or press **Space** to launch the ball. The mouse or the arrow keys move the paddle. Clear the wall: the next level has a chequered one. Three balls, then the best score is saved. Each row of bricks has its own note.

**The script.**

- `bricks` is a dictionary `{(column, row): colour}`; a brick that is hit is deleted from it, and `build()` makes the wall of the level.
- `advance(ui, h)` moves the ball during the time `h` and handles the walls, the paddle (the place where it is hit changes the angle, and the ball gains 1 % of speed) and the bricks.
- `lost(ui)` takes a life and plays a low `ui.beep`; the best score goes to `ui.data["bricks_best"]`.

## Ideas to change

- Change a number in a script (the masses, `GM`, the size of the board) and watch what happens.
- Copy the structure of a slide (a few `global` variables, a `draw(ui)` function, `ui.begin_canvas`) for a topic of your own.
- Add a slider to a simulation: `ui.slider("Name", value, minimum, maximum)` returns the new value.

To write your own, read the **Python scripts tutorial** and the **Python API reference** that come with Evisto (the `docs` folder).
