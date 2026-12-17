# Dashboard: the guide

A control room whose numbers and colours change live: four tiles that turn red over a limit, a chart that follows a file, and a line of news. It has **no script**: fields, conditions and a data widget do everything.

## Before you start

Open the example in Evisto and move through the slides with the arrow keys, or click a slide. **C** shows the whole talk.

Use the button at the top of the first slide to open this guide.

## 1. The tiles

![The tiles](guide-tiles.png)

**What you see.** Four tiles (processor, memory, disk, response time) and a line for the last news. A tile is green when all is well and **red when its value is over the limit**.

**How it is made.** There is no script.

- The numbers are **fields** in the texts: `**{{cpu|--}}** %` shows the value named `cpu`, or `--` while there is none.
- The colour is chosen by **two shapes laid on each other**. Each has a condition in **Shown if**: the red one `cpu >= 90`, the green one `cpu < 90`. Only the one whose condition is true is drawn.
- The limits are in the conditions: 90 for the processor, 85 for the memory, 80 for the disk, 500 for the response time. Change them in the properties of the shapes.
- The values live in the data of the presentation (`script_data` in the file, the `ui.data` of the scripts), which is saved with it.

## 2. The chart

![The chart](guide-chart.png)

**What you see.** The visits of the day, hour by hour, as an area, and the total under it.

**How it is made.** A **data widget** reads `assets/visits.csv` (a line `Hour,Visits`, then one line per hour). When the file changes, the chart follows. The total is a field, `{{visits|--}}`.

## 3. Keeping it up to date

![Keeping it up to date](guide-howto.png)

The values can come from outside, while the presentation is open. In the preferences (**Ctrl+,**), tick **Let an assistant drive Evisto**. Then, from a terminal:

```
evisto --set cpu=93 memory=61
evisto --set "note=Backup finished"
```

The red tile appears at once, and the news line changes. A program of yours can do the same on a schedule, and an assistant can follow the instructions of the guide `docs/MCP.en.md`.

## Ideas to change

- Add a fifth tile: copy a tile, change its name and its limit.
- Change a limit: edit the condition of the two shapes of a tile (`cpu >= 90` and `cpu < 90`).
- Read the values from your own program with `evisto --set`.
