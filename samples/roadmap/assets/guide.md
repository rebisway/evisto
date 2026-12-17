# Product roadmap: the guide

The eight steps of a product, from the idea to the review, along an S path, and a last slide that works out the cost. The example shows the **S path layout**, the **opening** of a presentation and a small **script**.

![Product roadmap: the guide](guide-title.png)

## Before you start

1. Allow the scripts when Evisto asks: the last slide is a short Python script, which you can read in the **Python scripts** window (**Edit** menu).
2. Leave the creation mode with **Ctrl+E**: a click then moves the sliders instead of selecting them.
3. Move along with the arrow keys, or click a slide. **C** shows the whole path.

## 1. The path

![The path](guide-overview.png)

**What you see.** Ten round slides along a wide green road: four per row, then the road turns and comes back. The presentation opens with an animation that lays the slides out.

**Try.** Press **F5** to watch the opening, then **→** to follow the road. Press **C** to see where you are.

**How it is made.**

- The layout is **S path**, with 4 **slides per row**: the fifth slide goes under the fourth and the row runs back.
- The road is the **link between the slides**: a width of 60 and a green half transparent.
- The **opening** is **Suited to the layout**, over 4 seconds.

## 2. One step

![Idea](guide-idea.png)

**What you see.** The number and name of the step, three questions to answer, and the week in a green oval.

**How it is made.** A **text** for the title, a **text** for the questions (a Markdown list), an **ellipse** shape and a text for the week. The title and the week are not a **step of the talk**: the talk stops on the questions only. The **notes** of each slide hold what to say.

## 3. The budget

![Budget](guide-budget.png)

**What you see.** Three sliders, the total over sixteen weeks, and the cost growing week after week.

**Try.** Move **people** from 3 to 5: the total and the curve follow at once.

**How it is made.** A **script** widget. Its `draw(ui)` function runs at each frame:

```python
people = ui.slider("people", people, 1, 10)
total = people * weeks * 5 * rate + extra
ui.text(f"{weeks} weeks: {total:,.0f}", color="#4CC38A")
ui.plot([...], color="#4CC38A", height=0.5)
```

`ui.slider` draws the slider and returns its new value; `ui.plot` draws the curve from a list of numbers.

## Ideas to change

- Change the **slides per row** to 3 or 5, and see the road wind differently.
- Try another **opening**, such as **Slides dealt from a pile** or **Falls into place**.
- Add a step: duplicate a slide, change its title and its week.
