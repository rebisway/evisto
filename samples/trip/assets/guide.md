# Trip planner: the guide

A trip prepared on a table: a map, the days, the budget, the bag and the colours of the place, scattered like papers. The example shows the **free layout**, slides **without a shape**, turned widgets and two short **scripts**.

![Trip planner: the guide](guide-route.png)

## Before you start

1. Allow the scripts when Evisto asks: the budget and the bag are short Python scripts, which you can read in the **Python scripts** window (**Edit** menu).
2. Leave the creation mode with **Ctrl+E**: a click then moves the sliders and ticks the boxes instead of selecting them.
3. Move along with the arrow keys, or click a paper. **C** shows the whole table.

## 1. The table

![The table](guide-overview.png)

**What you see.** No discs and no squares: a map, a sheet of paper, two panels and a strip of colours, each at its own place and its own angle.

**How it is made.**

- The layout is **Free**: each slide stays where it was dropped. Drag a slide in the creation mode to move it.
- The **shape of the slides** is **None (widgets only)**: only the widgets are drawn, on the background, like papers on a table.
- The papers are turned with the **angle** of their widgets, a few degrees each way. During the talk the view turns with them, so each paper is read straight.

## 2. The route and the days

![The route](guide-route.png)

**What you see.** A map with the three stops, and a sheet with the plan of the eight days.

**How it is made.** The map is an **image**, turned by -3°; its caption is a text turned by the same angle. The sheet is a cream **rectangle** with a Markdown **text** on it, both turned by 4°.

![The days](guide-days.png)

## 3. The budget

![The budget](guide-budget.png)

**What you see.** Four sliders, the total per person, and a bar against a budget of 2000.

**Try.** Add nights, or a better hotel, and watch the bar fill up.

**How it is made.** A **script** widget:

```python
nights = ui.slider("nights", nights, 1, 21)
total = nights * (hotel + food) + transport
ui.text(f"Total: {total} per person", color="#E8A33D")
ui.progress(min(1.0, total / 2000), f"{total / 2000:.0%} of a 2000 budget")
```

## 4. The bag

![The bag](guide-packing.png)

**What you see.** A list of things to pack, and how many are already in the bag.

**Try.** Tick the items one by one: the bar follows.

**How it is made.** A list of names and a list of `True` and `False`, one per item. `ui.checkbox` draws a box and returns whether it is ticked; `sum(packed)` counts the ticked ones.

## Ideas to change

- Put your own trip on the table: replace the map with a picture of yours, with **+ Image**.
- Add an item to the bag: one more name in `ITEMS`.
- Turn a paper a little more, then drag it to another place on the table.
