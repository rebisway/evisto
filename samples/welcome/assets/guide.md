# A tour of Evisto: the guide

The guided tour is a presentation made with Evisto, and it shows a bit of everything: the wheel and the camera, rich text, code, images, highlights, transitions, shapes, live Python, links. This guide goes through it by theme and says how each effect is made, so that you can do the same.

![A tour of Evisto: the guide](guide-title.png)

## Before you start

Open the example in Evisto and move through the slides with the arrow keys, or click a slide. **C** shows the whole talk.

The tour has no script to allow, except the *Live Python* slide.

## 1. The wheel and the camera

![The wheel and the camera](guide-title.png)

**What you see.** Every slide is a disc on a wheel, and the whole talk is one big picture that the camera moves over.

**Try.**

- Zoom out with the mouse wheel to see the whole talk, click a slide to frame it, click again to focus on one element.
- **←** and **→** walk through the slides *and* their elements, in order. **↑** and **↓** go between the whole talk, a slide and an element.
- **C** shows the whole talk.

**How it is made.** The slides have no position of their own: the **layout** of the presentation places them. Slide 8, *Layouts*, tells the options: wheel, S path, line, grid, or free (drag the slides where you want them, in creation mode). The slides may be discs, squares or nothing at all.

## 2. Text in Markdown

![Text in Markdown](guide-markdown.png)

**What you see.** Headings, bold, italic, code, links, lists, quotes and a table, with a picture that the text flows around.

**Try.** Zoom in on the text: it stays sharp, and the lines break at the same words at any size. Slide 3 adds tables, numbered lists and a footnote that you only read when you zoom in.

**How it is made.** A **text widget** holds Markdown. The picture is an HTML tag in the text, `<img src="assets/chart.png" align="left" width="38%">`: `align` puts it on the left or the right and the text flows around it. Slide 14 adds the **text styles** (change one text, and every text of the same style follows).

## 3. Source code

![Source code](guide-code.png)

**What you see.** A piece of Python with its colours, and four more languages on the next slide.

**Try.** Zoom in on the code. Change the theme with the light/dark button of the toolbar: the colours follow.

**How it is made.** A **code widget** has a language and a size. The colours exist for ten languages, among them C++, Rust, JavaScript, SQL, JSON, shell and Python. The layout is kept: indentation and line breaks.

## 4. Several languages

![Several languages](guide-languages.png)

Four code widgets on one slide, each in its own language and slightly turned, like papers on a table.

## 5. Images, turned widgets

![Images, turned widgets](guide-images.png)

**What you see.** A picture that is cropped, turned and put in perspective, then, on the next slide, widgets turned at any angle on a table.

![On the table](guide-table.png)

**Try.** Click a turned widget: the camera turns to show it straight. Rest on the turn knob of a widget in creation mode: **Shift** turns it by steps of 15°. Turned text stays sharp at any zoom.

**How it is made.** Every widget has an angle (`angle` in the file), and an image widget can be cropped and put in perspective from its properties.

## 6. Highlight and transitions

![Highlight and transitions](guide-highlight.png)

**What you see.** Click an element: it comes **forward**. The rest of the talk fades, the element is lifted on a card with a shadow, and may get a frame or a glow.

![Transitions](guide-transitions.png)

**Try.** Click outside the slides to bring the whole talk back. On the *Transitions* slide, go through the steps: camera flight (the default), cross-fade, sliding page, turning card, zoom through. The last sentence also has an **appearance**: it stays hidden until its step, then rises into view. Any widget can do so, from its properties.

**How it is made.** The look of the highlight is a property of the presentation (dim, shadow, frame, glow, zoom, blur), and an element can have its own. A transition is set for the whole talk, for a slide or for one element.

## 7. Shapes and drawings

![Shapes and drawings](guide-shapes.png)

**What you see.** Twenty shapes, solid, dashed or dotted, with a text inside, and three tools that draw all the others: the **polygon**, the **curve** and the **pen**. The next slide shows SVG and DXF drawings.

**How it is made.** A **shape widget** has a kind, a fill, a stroke and a text. The `shapes` example goes further.

## 8. Live Python

![Live Python](guide-python.png)

**What you see.** A wave whose frequency and shape are set by the viewer, and a counter.

**Try.** Move the slider, choose another wave, tick *Animate*, click the button.

**How it is made.** A **script widget** holds Python code with a `draw(ui)` function, called at each frame. It needs Python 3.12 or later on the computer. The `python-examples`, `forms` and `interactive` examples are full of them.

## 9. Links

![Links](guide-links.png)

**What you see.** An element with a link: a web page, a file, or a command that runs a demo.

**Try.** **Alt+click** an element to follow its link. Rest the mouse on it: a tooltip appears. A link to a Markdown file (`.md`) opens it in a window of Evisto, like this guide.

**How it is made.** Each widget has a **link** (none, address, file, command or presentation) and a **tooltip**, in its properties.

## 10. Presenter screen and writing

On a second monitor, the **presenter screen** shows the elapsed time and the clock, the current step and the next one, and your notes in large type. The audience only sees the wheel. While you write, **spelling** and **grammar** are checked as you type, with suggestions on right click; the language of the texts is a property of the presentation.

## Ideas to change

- Open the properties of the presentation and change the layout to **Grid**, then **Free**.
- Select a widget and change its angle, its highlight or its transition.
- Start a talk of your own from *File > New from a template*.
