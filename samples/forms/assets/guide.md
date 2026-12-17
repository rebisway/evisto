# Forms: the guide

Small applications that live in slides: a quote, a quiz, a budget and a survey. What is typed is **saved with the presentation**, and a last page, with no script, gathers it all.

![Forms: the guide](guide-title.png)

## Before you start

1. Allow the scripts when Evisto asks. They are plain Python, and you can read them in the **Python scripts** window (**Edit** menu).
2. Leave creation mode with **Ctrl+E**, so that a click uses the controls instead of selecting them.
3. Move with the arrow keys, or click a slide. **C** shows the whole talk.

The four applications share two stores: `ui.data`, saved with the presentation, and `ui.shared`, which only lives while it is open.

## 1. Quote

![Quote](guide-quote.png)

**What you see.** A quote: a customer, a date, an editable table of items, the discount and the VAT, and the totals.

**Try.** Edit a quantity or a price in the table: the totals follow. **+** adds a line, **x** removes one. Change the discount or the VAT with the arrows or by typing.

**The script.**

- `ui.data` is a dictionary that is **saved with the presentation**. `ui.data.setdefault("quote", {...})` gives the first values and returns the dictionary: what is typed stays.
- `ui.input`, `ui.date` and `ui.number` are the fields; each returns the new value, which is stored straight back in the dictionary.
- With `edit=True`, `ui.table(...)` changes the list it is given; `new_row` is the line added by **+**, and `widths` the relative widths of the columns.
- The total is stored in `quote["total"]`: the *Summary* slide reads it.

## 2. Graded quiz

![Graded quiz](guide-quiz.png)

**What you see.** One question at a time, with a progress bar, then a report with the score.

**Try.** Choose an answer: the **Next** button appears. **Back** goes to the previous question. At the end, the report compares each answer with the right one; **Start again** empties the quiz.

**The script.**

- `questions` is a list of `(question, choices, number of the right one)`.
- `step` is the number of the current question; when it reaches the number of questions, the same `draw` function shows the report instead.
- `ui.radio(question, answer, choices)` returns the index chosen, `-1` while there is none. The score is a sum of comparisons: `sum(a == q[2] ...)`.
- `ui.shared["quiz"] = {"score": ..., "total": ...}` hands the score to the *Summary* slide.

## 3. Budget

![Budget](guide-budget.png)

**What you see.** The budget of a month: a table on the left, a bar chart and a pie chart on the right.

**Try.** Change a figure, add a category with **+**: the totals, the progress bar and the two charts follow at once. The bar turns yellow and the text red when you spend more than planned.

**The script.**

- `rows = ui.data.setdefault("budget", [...])` is both the table and the data of the charts, and it is saved.
- The charts are drawn **after** the table, in the same frame, so they always show the figures just typed.
- `ui.begin_chart(...)` opens a chart; `ui.bars(name, values, positions, color=..., width=...)` draws a series, and shifting the positions by ±0.2 puts two bars side by side.
- `ui.pie(labels, values, title=..., height=...)` draws the pie.

## 4. Survey and results

![Survey and results](guide-survey.png)

**What you see.** A survey: a question with four choices, a score from 0 to 10, a comment. After **Send**, a thank-you message replaces the form, and the next slide shows the results.

**Try.** Answer the survey and press **Send**, then **See the results**: the pie chart, the histogram and the last comments include your answer. **Next person** gives the form to someone else. **Erase the answers** empties the list.

![The results](guide-results.png)

**The scripts.**

- The two slides share the **same data**: `ui.data.setdefault("survey", [...])` in one, `ui.data.get("survey", [])` in the other. One writes, the other reads.
- `thanks` tells which of the two screens is shown, so that the form and its thanks live in one `draw` function.
- `ui.text_area` is the comment, `ui.radio` the choice, `ui.slider` the score.
- `ui.goto("Survey results")` jumps to a slide **by its title**; the title must be unique.
- In the results, `sum(a[1] == i + 1 for a in answers)` counts the answers of each level for `ui.pie`, and the same idea feeds `ui.bars`.

## 5. Summary

![Summary](guide-summary.png)

**What you see.** A page that has no script, and still shows what the other slides did: the customer and the amount to pay, the score of the quiz, the first comments of the survey, and a badge.

**Try.** Change the customer in *Quote*, take the quiz, then come back here: the page has changed.

**How it is made.**

- The texts contain **fields** between double braces: `{{quote.customer|not chosen yet}}` shows `quote["customer"]` of `ui.data`, or the text after `|` while there is none. `{{quote.total:.2f|0.00}}` formats the number with two decimals.
- `{{quiz.score}}` comes from `ui.shared`, which the quiz fills at the end.
- `{{survey.0.3}}` is the fourth column of the first answer.
- The three **badges** are three shapes at the same place. Each has a condition in **Shown if** (in its properties): only the one whose condition is true appears.

## Ideas to change

- Add a question to `questions` in the quiz, or a line to the quote.
- Make the survey ask something else, and show it in the results.
- Add a field to the summary: `{{budget.0.1}}` is the planned amount of the first category.

To write your own, read the **Python scripts tutorial** and the **Python API reference** that come with Evisto (the `docs` folder).
