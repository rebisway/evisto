# Data: the guide

Eleven ways to show numbers: bars, curves, pie, scatter, table, combined chart, waterfall, radar, funnel and heat map. Everything is done by one widget, the **data widget**, with no script.

![Data: the guide](guide-title.png)

## Before you start

Open the example in Evisto and move through the slides with the arrow keys, or click a slide. **C** shows the whole talk.

The figures are invented. The first six slides read the **CSV files** of the `assets` folder; the last six hold tables that were **typed in the presentation**.

## 1. Bars

![Bars](guide-bars.png)

**What you see.** Quarterly sales in three regions, as bars with their values.

**How it is made.** A **data widget** reads the file `assets/sales.csv`: a header line, then one line per quarter. The first column gives the places on the axis, and each of the other three becomes a **series**, so a colour. The units come from the titles of the file (`Europe (k€)`): they are put on the axis and in the legend of each column.

**Try.** In creation mode (**Ctrl+E**), double-click the chart: the window of the data shows the table, the columns, the type of chart and the settings. Tick *values* to write the figures on the bars.

## 2. Stacked bars

![Stacked bars](guide-stacked.png)

The same file, the same columns: only the option *stacked* changes. The bars now show the total of each quarter and the share of each region. A file can feed as many widgets as you want.

## 3. Lines over dates

![Lines over dates](guide-line.png)

**What you see.** A year of temperatures, morning and afternoon, in two curves.

**How it is made.** The file has 365 rows. The first line is the name of the station, the titles are on the second line and the units on the third: the widget finds where the table starts. The first column holds **dates**, which Evisto recognises, and puts on a time axis (months, here).

## 4. Pie

![Pie](guide-pie.png)

A list of names and a share: one slice each, with its percentage and a legend.

## 5. Scatter plot

![Scatter plot](guide-scatter.png)

**What you see.** One point per runner: the hours of training in a week, and the time of a race.

**How it is made.** For this kind of chart, the column of the axis (`x_column`) is not the first one: the settings choose the hours of training for the horizontal axis, and the time as the one series. The trend appears by itself: the more one trains, the faster one runs.

## 6. Table

![Table](guide-table.png)

The same sales file as a table. It takes the rows that fit in its frame: make the frame taller to see more. The units are shown in the titles of the columns.

## 7. Bars and a line

![Bars and a line](guide-combo.png)

**What you see.** Orders in bars, and the margin as a line with **its own scale on the right**.

**How it is made.** This time there is **no file**: the figures were typed in the window of the data, and are kept inside the presentation (`data` in the widget, with `;` as the separator). The type of chart is *combo*, and each series chooses its way of being drawn and its axis.

## 8. Waterfall

![Waterfall](guide-waterfall.png)

Each step starts where the previous one ended: the money comes in (green) and goes out (red), and the last bar is the balance. Negative amounts go down by themselves.

## 9. Radar

![Radar](guide-radar.png)

One branch for each row of the table (here the skills), one outline for each column (here the athletes). The two profiles are compared at a glance.

## 10. Funnel

![Funnel](guide-funnel.png)

From visitors to customers, step by step. The share of the first step is worked out for you (37 %, 16 %, 6 %): you only type the numbers of people.

## 11. Heat map

![Heat map](guide-heatmap.png)

A table of numbers coloured by their value: the stronger the colour, the larger the number. Here, the visits of a week by the hour.

## Ideas to change

- Double-click a chart in creation mode, and change its type: the same data becomes a pie, a table, a radar.
- Replace `assets/sales.csv` by a file of your own: a header line, then one line per row.
- Copy a data widget onto another slide and show another column of the same file.
