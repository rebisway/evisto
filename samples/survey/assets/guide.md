# Survey: the guide

A form on one slide, its answers on the next one, and not a line of code. The example shows the **form** widget, the **{{fields}}** of the texts and the **Shown if** condition.

![Survey: the guide](guide-title.png)

## Before you start

Leave the creation mode with **Ctrl+E**: a click then fills the form instead of selecting it. Move to the answers with **→**.

## 1. The form

**What you see.** A name to type, a role to choose, a number of people, a rating, a box to tick and a button.

**Try.** Type your name, choose your role, move the rating, press **Count me in** a few times, then tick **Send me the news**.

**How it is made.** One **form** widget. Its fields are listed in its properties: **text**, **choice**, **number**, **slider**, **check** and **button**. Each field has a **name**, such as `name` or `rating`: what is typed is kept under that name, with the presentation.

## 2. The answers

![The answers](guide-answers.png)

**What you see.** Your answers, written into sentences, and a thank-you line once the box is ticked.

**How it is made.**

- A text shows a value with its name between double braces: `**{{name|Someone}}**, {{role}}`. After the bar comes what is shown while the field is empty.
- The button counts the presses: `Pressed {{clicks}} times`.
- The green line has a condition, **Shown if** `news`: it appears only when the box is ticked. A condition can also compare, as `rating >= 8`.

## Ideas to change

- Add a line shown if `rating >= 8`: *"Thank you for the good mark!"*
- Add a field to the form, then show it on the answers slide with its name between braces.
- Use the answers in a **script**: they are in `ui.data`, under the same names.
