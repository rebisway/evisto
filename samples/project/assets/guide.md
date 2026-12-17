# Project kick-off: the guide

The first meeting of a project: the plan, the work of the team, the risks, and five minutes for questions. The example shows two ready-made slides of the library, the **Gantt chart** and the **kanban board**, the **clock** widget, and widgets that **appear step by step**.

![Project kick-off: the guide](guide-title.png)

## Before you start

Leave the creation mode with **Ctrl+E**, then press **F5**: the talk opens, and **→** goes from step to step. **C** shows the whole line.

## 1. The line

![The line](guide-overview.png)

**What you see.** Five square slides side by side, joined by a thin blue band.

**How it is made.** The layout is **Line**, the **shape of the slides** is **Square**, and the **opening** is **Suited to the layout**.

## 2. The title and the clock

![The title](guide-title.png)

**What you see.** The name of the project and the time of the day, which keeps going.

**How it is made.** **+ Clock** placed a clock, set to **Figures** with no seconds, on a half-transparent background.

## 3. The schedule

![The schedule](guide-schedule.png)

**What you see.** Six weeks, five tasks, the release on its diamond, and a dashed line for today.

**How it is made.** The slide comes from the library: in the slide panel, **Add**, then **Gantt chart**. Only the texts were changed, and the bars moved and stretched to their weeks. The bars, the names and the lines are not **steps of the talk**: the view stays on the whole plan.

**Try.** Drag the end of the *Build* bar one week further: the plan slips, and *Test* must follow.

## 4. The work in progress

![The board](guide-work.png)

**What you see.** The board of the team: four columns, cards with a coloured label and the initials of the person in charge.

**How it is made.** The **Kanban board** of the library. Each card is a step: **→** goes from card to card.

**Try.** Drag a card to the next column, and change the number in the title of both columns.

## 5. The risks, one by one

![The risks](guide-risks.png)

**What you see.** Three risks, which come into view one after the other as you speak.

![The second step: the third risk is not there yet](guide-risks-step.png)

**How it is made.** Each text and the frame behind it have an **Appearance** in their properties: **From below**, **From the left**, **From the right**. A widget with an appearance stays hidden until the talk reaches it. The frames are not steps: each one comes with the text that follows it. Going back hides them again, and the PDF shows one more risk on each page.

**Try.** Choose another appearance, such as **Pop**: in the creation mode, the widget plays it at once.

## 6. Questions

![Questions](guide-questions.png)

**What you see.** A countdown of five minutes, whose ring empties as the time goes.

**How it is made.** A **clock** set to **Countdown**, with a **duration** of 5 minutes. It starts when the talk reaches the slide, and starts again each time you come back. Once the time is over, the figures blink.

## Ideas to change

- Add a stopwatch to time a demonstration: **+ Clock**, then **Stopwatch**.
- Give the kanban cards an appearance, to show the work column after column.
- Chain this talk to the next meeting: in the properties of the presentation, **After** opens another file after the last step.
