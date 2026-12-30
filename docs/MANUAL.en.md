# Evisto user manual

*Version française : [MANUAL.fr.md](MANUAL.fr.md).*

Evisto brings talks, dashboards, simulation and device control into one tool. Your slides show text and pictures, and they can also compute, measure, react and command while you speak.

| You want to | Evisto offers |
|---|---|
| present | slides on a wheel, a timeline, a grid, a spiral, a tree or anywhere you like, a camera that goes from the big picture down to one sentence, a presenter screen, timed rehearsals and freehand annotations |
| create | Markdown written on the slide, shapes and connectors, SVG and DXF drawings, tables and charts, highlighted code, pictures, video and sound |
| simulate and control | instruments, controls, logic and control blocks, drawn algorithms and an inspector of the channels which link them |
| plug in real things | MQTT, HTTP, Modbus, serial ports, MIDI, gamepads, audio inputs and outputs |
| program | Python scripts which draw and compute in the slides |
| run a project | Gantt charts and Kanban boards sharing the same tasks |
| involve the audience | forms, quizzes, polls and live votes |
| share | a single `.evo` file, PDF, picture and video exports, and a recorded talk which replays by itself |

![From the whole talk to a slide, then to one of its elements](images/navigation.gif)

Five [tutorials](TUTORIALS.en.md) build dashboards, simulations and connected slides step by step. Python scripts have their own [tutorial](SCRIPT-TUTORIAL.en.md) and [reference](PYTHON-API.en.md).

## Contents

1. [Getting started](#1-getting-started)
2. [Finding your way around](#2-finding-your-way-around)
3. [Giving a talk](#3-giving-a-talk)
4. [Creating slides](#4-creating-slides)
5. [Setting up the presentation](#5-setting-up-the-presentation)
6. [Widgets](#6-widgets)
7. [Shapes and drawings](#7-shapes-and-drawings)
8. [Interactive slides](#8-interactive-slides)
9. [Links and tooltips](#9-links-and-tooltips)
10. [Spelling and grammar](#10-spelling-and-grammar)
11. [History and versions](#11-history-and-versions)
12. [Sharing and exporting](#12-sharing-and-exporting)
13. [Themes and preferences](#13-themes-and-preferences)
14. [Keyboard and mouse](#14-keyboard-and-mouse)
15. [Working with an assistant](#15-working-with-an-assistant)

## Domain manuals

- [Simulation and logic](domains/simulation.en.md)
- [Audio and MIDI](domains/audio.en.md)
- [Instrumentation and data](domains/instrumentation.en.md)
- [Editing](domains/edition.en.md)

## 1. Getting started

Run `Evisto-<version>-setup.exe`, or unzip the portable archive and launch `evisto.exe`. The first time, Evisto asks which language you prefer, offers to open your `.evo` files with a double click, and checks whether Python 3.12 or later is installed. Python powers the interactive slides and the advanced grammar checker; a button takes you to python.org if you need it.

The best introduction is the guided tour: **Help > Examples > welcome**. Made with Evisto, it gives an overview of everything it can do. The same menu holds more examples. Each one has a **guide**: a button on its first slide opens it in a window, with pictures, what to try and, for the scripts, how they work.

| Example | Content |
|---|---|
| `timeline`, `roadmap`, `cheatsheet`, `trip` | the different layouts |
| `survey` | a form built with the mouse, without Python |
| `blocks` | the signal blocks on curves: limits, analysis and contacts |
| `instruments` | dials, displays and LEDs driven by a form or a script |
| `home` | sensors and a lamp of a home, through MQTT |
| `tutorials` | the result of each [tutorial](TUTORIALS.en.md) |
| `plant` | a simulated pumping station, then hooked up to a Modbus PLC |
| `lab` | pendulum, spring, function plot, Lissajous figures and mechanisms |
| `studio` | piano keyboard, mixing desk and MIDI keyboard |
| `project` | a kick-off meeting: a Gantt chart, a kanban board, a clock, risks that appear one by one and a countdown |
| `network` | the star layout: four centres, each with its slides around it, and links across them |
| `nested` | the nested layout: ideas inside ideas, a zoom into each one |
| `planets` | the spiral layout, with slides of different sizes and one lying on its side |
| `orchestra` | the tree layout |
| `shapes` | shapes, connectors, freehand drawing, SVG and DXF |
| `data` | tables and charts, from CSV files or typed in the presentation |
| `forms` | a quote, a graded quiz, a budget, a survey and its results |
| `interactive` | geometry, physics, fractals and two games |
| `signals` | two function generators, a multiplexer and an oscilloscope |
| `heating` | the heating of a room, one block per slide |
| `japanese` | the four seasons of Japan, in Japanese: animated drawings, a chart and a reading quiz |
| `python-examples` | short scripts to learn from |

To start your own talk, choose **File > New presentation...** (**Ctrl+N**). The window shows each choice as a picture: a **Model**, blank or ready-made, then its **Layout**, the **Shape of the slides** and the **Colour theme**; **=** keeps the model's own setting. The **Result** on the right shows the whole presentation before you press **Create**. Then replace the texts with yours:

| Template | Ready for you |
|---|---|
| **Talk**, **Sections**, **Timeline**, **Cards** | a simple outline for each layout |
| **Pitch** | problem, solution, market, key figures, team, request |
| **Project** | goals, schedule, live budget, risks, next steps |
| **Report** | key figures, a chart that follows its table, highlights |
| **Meeting** | agenda, decisions, and a list of actions that counts what is done |
| **Lesson** | goals, idea, example, exercise and a quiz |
| **Quiz** | your questions, the score and an encouraging word |
| **SWOT analysis** | strengths, weaknesses, opportunities, threats |
| **Gantt planning** | the plan of the weeks, one slide per phase, the milestones, risks, next steps |
| **Kanban board** | the board of the team, how it works, what blocks, what is done, next steps |
| **Mind map** | one idea and six branches that stay connected when you move them |

![Pitch, project, report, meeting, lesson and mind map](images/templates.png)

## 2. Finding your way around

- **Toolbar**: new, open, save, undo, redo, creation mode, overview, previous and next step, zoom, presenter screen, recording, theme, log and preferences. Hover over an icon to see its shortcut.
- **View**: your presentation, in the middle of the window.
- **Creation panel**, on the left: the list of slides, then the widgets of the current slide. **Ctrl+E** shows or hides it.
- **Properties**, on the right: the settings of whatever is selected, whether a widget, a slide or the whole presentation. **F4** shows or hides them. The arrow at the top turns the panel into a floating window.
- **Log**: messages from Evisto and from your scripts. **Ctrl+L** opens it.
- **Channel inspector** (**Ctrl+I**): live values, curves and settings of the channels; see [The channel inspector](#the-channel-inspector).

![Creation mode: slides and widgets on the left, properties on the right](images/editor-medium.png)

### The channel inspector

A **channel** is a named value which some widgets write and others read.

```
 slider ──┐                                              ┌── dial
 sensor ──┼──►  arbitration  ──►  rate, threshold  ──►  channel ──┼── curve
 script ──┘                                              └── condition
```

**Ctrl+I** opens the inspector as a tab beside the log, in creation mode or during the presentation (hidden when it starts). Drag its top edge to resize it.

#### Channel list

Each row gives the value, type, unit, the widgets which write and read the channel, and its **State**: value of the wrong type, no source, several sources, used both as a number and as audio or MIDI, loop of blocks without memory. **Problems only** keeps those. A double click shows the widget of the channel; a click shows its last changes and its settings.

| Setting | Effect |
|---|---|
| **Force** | the channel keeps the typed value until you release it |
| **initial** | value taken at the opening and at each restart; the round arrow brings it back at once |
| Pencil | renames the channel in widgets, conditions, texts, algorithms and quoted names of the scripts |

The buttons at the top pause the simulation, step it, change its speed and restore the initial values.

#### Several sources

**Arbitration** chooses the value of the channel: last written, priority, minimum, maximum or sum. **Sources** lists who writes what and sets the order of priority. Each source keeps its last value; going back to the initial value forgets them.

```
 pump A: 30 ──┐      last written → the most recent
              ├──►   minimum → 30    maximum → 50    sum → 80
 pump B: 50 ──┘      priority → the first source of the list
```

#### Rate and threshold

**Max rate** limits the changes per second: the last value is published once the delay has passed. **Threshold** ignores smaller variations of a number. 0: no limit.

```
 threshold 1:   20.0   20.3   20.8   21.2
 channel    :   20.0   20.0   20.0   21.2
```

#### Curves

Tick **Plot** on channels, then switch to **Curves** (last ten minutes).

| Command | Effect |
|---|---|
| Pause | zoom, move, two measuring cursors |
| Export | samples to CSV |
| **Scales** | gain and offset of a channel, on screen only |
| **Trigger** | holds the view on a rising or falling edge at the level of the yellow line, which can be dragged |
| **Single** | pauses on the first capture |

## 3. Giving a talk

Press **F5** to present full screen from the beginning, or **Shift+F5** to start where you are. **F5** brings you back to the window; **Escape** is left to the widgets. **F11** shows the current widget alone, as large as the screen allows, and F11 again brings the slide back.

Two settings of the presentation properties act at launch. With **Start automatically**, the talk begins as soon as the presentation is opened, after the permission request of the scripts if there is one. With **Full-screen script**, a talk holding a single script widget begins on that widget, as with **F11**. In both cases **F5** goes back to the window.

The arrow keys do most of the work. **→** moves to the next step: a slide, then each of its widgets in turn, then the next slide. **←** goes back. A remote control works the same way. **Alt+→** also moves to the next step, but without zooming: the widgets appear one after another and the whole slide stays in view; **←** takes them away the same way. To get this with **→** or a remote control, tick **Steps without zoom** in the properties of the slide; **↑** then zooms on the current widget. The PDF and the PNG pictures show the whole slide too.

In a hurry? **Space** goes straight to the next slide, and **Ctrl+Space** to the previous one.

At any moment you can step back and show the audience where they are:

| To... | Do this |
|---|---|
| show the whole talk | press **Home** or **C**, or click outside the slides |
| zoom in or out one level | press **↑** or **↓** |
| zoom freely | turn the mouse wheel |
| move the view | drag with the right button |
| go straight to a slide or a widget | click it |
| open the link of a widget | **Alt+click** it |

The current widget stands out while the rest fades into the background. Text stays sharp however far you zoom, so you can tuck a footnote into a corner and reveal it when the question comes up.

### Drawing on the slides

During the talk, press **P** for the pen, **H** for the highlighter or **E** for the eraser, and draw on the slides with the mouse. A small bar at the bottom of the screen lets you choose the colour and the thickness, undo the last stroke (**Ctrl+Z**), clear everything or close the tool. While a tool is on, a click does not move the talk; the arrows still do. **Escape** puts the tool away first, and a second press leaves the talk.

![A highlighted title and a circled slide, with the bar of the annotations](images/annotations.png)

Strokes move with the slides when the view moves, and the audience sees them. They are not saved with the presentation, unless you press **Keep**: they then become free shapes on the slides they start on. The eraser removes a whole stroke when it passes over it. The presenter screen has a **Pen** button too. While a talk is recorded, the strokes are recorded with it: the playback and the video draw them again at the same moments, and erase them when you did.

### The presenter screen

**Ctrl+P** opens a second window for you alone, on the other monitor when there is one. It shows the elapsed time, the clock, the current step, the next one and your notes in large type. It also recalls the keys of the talk; the **Shortcuts** button hides them.

![The presenter screen](images/presenter.png)

### Review comments

**View > Add a comment** (**Ctrl+Alt+M**) pins a note on the current slide, signed with your name and the date. Drag the bubble to the place it is about; click it to read the comment, reply, mark it **Settled** or delete it. **View > Comments** lists them all, slide by slide: a click brings you to one. The comments are saved with the presentation, so whoever opens it can read and answer them, but they are only seen in creation mode: never in a talk, a PDF, the pictures or a video.

Its **Layout** button picks what it shows (timer and clock, next view, notes), the width of the current view and the size of the notes. The choices are kept in the preferences.

### Rehearsing

**View > Rehearse the talk** (**Ctrl+F5**) starts the talk from the beginning and times each slide. When you leave it, a window shows the time of each slide, the longest ones in red, and the whole talk. Give the presentation a **planned length** in its properties: the window says how much time is left or how much is over, and the presenter screen shows it beside the timer. The times are kept with the presentation. During the next talks, the presenter screen shows the time spent on the current slide, the time it took at the rehearsal, and how far ahead or behind the rehearsal you are.

### Recording a talk

Record your talk once, with your voice if you like, and Evisto gives it again by itself: at a stand, on a screen in a hall, or for those who missed it.

![A recorded talk playing by itself, then paused](images/playback.gif)

1. Open **View > Recording...** (**Shift+F6**) and click **Record**. The presentation starts full screen.
2. Give your talk as usual. Your steps, their timing, the moves of the view and what you do in the interactive slides are all recorded.
3. Press **F5** to finish, then save the presentation: the recording is saved with it.

**F6** plays the recording. Meanwhile:

| To... | Do this |
|---|---|
| pause or resume | press **Space**, or click |
| go to the previous or next step | press **←** or **→** |
| jump to any moment | pause, then drag the slider of the bar |
| leave | press **Escape** |

Tick **Loop** to start over at the end, and **Show the pointer** to see the mouse move as yours did.

Stayed too long on a slide? The **Recording** window lists every step: type another **Duration** and the rest of the talk follows.

To **edit** the recording, open the **...** button of a step: **Cut this step**, **Start here** or **End after this step**. What follows comes earlier and the narration stays with its steps. **Undo the cut** takes back the last one.

![The steps of a recording and their durations](images/recorder.png)

#### Adding your voice

Tick **Record my voice** in the **Recording** window, choose your microphone and say a few words: the green bar shows that it hears you. Your voice is then recorded with the talk, and plays along with it.

Rather speak afterwards? Click **Record the narration**: the recorded talk plays, and you comment on it as it goes. **Space** pauses both while you catch your breath, and **Escape** finishes. Not happy with a take? Record the narration again, the steps stay as they are.

Your words stay with the step they were spoken on, even when you change its duration. The narration is saved with the presentation.

#### Making a video of it

Turn the recorded talk into a video that anyone can watch, on a phone or on a website. Choose **File > Export as a video...**, or **Video...** in the **Recording** window, pick a size (up to 3840 x 2160) and a number of frames per second, then name the file.

![The video being written, with the picture and the time left](images/video.png)

Evisto plays the talk again frame by frame and writes an MP4 file. Everything is in it: the moves of the view, the interactive slides, the videos, the sounds and your voice. **Escape** cancels.

#### A vertical video for social networks

Tick **Vertical video (9:16)** to get a picture made for phones (1080 x 1920 for instance), the format of Instagram, TikTok and YouTube Shorts. It is your presentation as it is: no other layout to build.

- **Automatic durations.** Without a recording, each slide stays as long as its text takes to read, and the elements that appear one after another share that time. With a recording, tick **Automatic durations** to ignore it.
- **Music.** **Choose...** picks a sound file (MP3, WAV, M4A) that plays under the video, again and again until the end.
- **Safe margins.** The slides stay clear of the top, the bottom and the right edge, where those applications put their title, their caption and their buttons.

The `timeline` example comes with a recording: open it and press **F6**. During the playback, forms fill in as you filled them, and get their own content back at the end.

## 4. Creating slides

Press **Ctrl+E** to enter creation mode. In the panel on the left, add a slide, then add text, images, code, shapes, drawings, videos or scripts to it.

![Moving a shape: the guides show when it lines up with the others](images/editing.gif)

### Starting from a model

**Add** shows a library of slides: title, agenda, list, columns, comparison, problem and solution, key figures, quotation, picture and text, steps, timeline, team, SWOT, table, actions, pie chart, curve, code, quiz question, form, takeaways, questions, and freer ones: scattered papers, kanban, instant photos, sticky notes, mind map, pyramid, cycle, checklist, offers, priority matrix, overlapping circles, quotation card, Gantt chart, kanban board with labels and owners. Click one, or **Blank**, and it goes after the current slide. The pictures already have the shape, the colour and the text styles of your presentation, so what you see is what you get.

![The library: each model wears the look of the presentation](images/library.png)

Add your own: right-click a slide and choose **Save as a model**. It is kept with its images and offered in all your presentations, under **My models**. Right-click it there to delete it. If a model holds a script, Evisto shows it to you before it runs, as usual.

### Bringing in a PowerPoint or Impress presentation

**File > Import PowerPoint or Impress...** (or drop a `.pptx` or `.odp` file on the window) turns a PowerPoint or LibreOffice Impress presentation into an Evisto one: one slide for each slide of the original, with its texts (bold, italic, bullet lists, links, tables), pictures, shapes, lines, arrows and speaker notes. Hidden slides stay hidden. Each page keeps its colours and its proportions on a square slide, and the talk goes from slide to slide. The result opens as a new presentation next to the original file, under the same name with `.evo`: save it to keep it. The files `samples/office/quarterly-review.pptx` and `quarterly-review.odp` are there to try.

### Selecting and moving

- **Click** to select, **double-click** to zoom in on a slide or a widget.
- **Drag** a widget to move it, or drag its edges and corners to resize it. The round handle above it rotates it; hold **Shift** to turn by steps of 15°.
- Pink **guides** appear when the widget lines up with another one or with the centre of the slide, and it snaps into place. Hold **Ctrl** to move freely.
- Double-click a text, a piece of code or a closed shape, or press **Enter**, to **type directly on the slide**. Press **Escape** when you are done.

### Working with several widgets

Hold **Ctrl** or **Shift** and click to add widgets to the selection, or hold **Shift** and drag around them. **Ctrl+A** selects everything on the slide.

From there, move, copy, duplicate or delete them together. **Ctrl+G** groups them so that one click selects them all, and **Ctrl+Shift+G** separates them again. The right-click menu also lets you align them, space them evenly and choose which ones are in front.

In the properties, the size, the angle and the **Behaviour** settings you change apply to every selected widget. The values shown are those of one of them.

**Copy style** then **Paste style** (right-click) give other widgets the transition, appearance and highlight of a widget, and those of the same type its colours and sizes. A **Grid** (Preferences, editing tab: its step in slide units) is drawn in creation mode and attracts the moved edges; **Ctrl** moves freely.

**Guides** are placed with a right-click on the slide (*Vertical guide here*, *Horizontal guide here*); drag them with the mouse, the edges of the widgets snap to them, and a guide dragged off the slide disappears.

With several widgets selected, **Channels: find** and **Replace with** rename at once the channels they use, everywhere in the presentation; with nothing to find, the replacement is a prefix.

A box surrounds the selection. Drag a **corner** to enlarge or shrink everything in proportion, texts and outlines included. Drag an **edge** to stretch the whole in one direction, with the texts keeping their size. The round handle turns it all around its centre, by steps of 15° with **Shift**. Arrows between widgets follow, and locked widgets stay where they are.

![Four linked widgets turned together](images/group.png)

### Showing, hiding and locking

Every slide and every widget has two switches, in its properties, in the right-click menu and in the lists of the panel, where an eye and a padlock appear as you hover:

- **Visible**: untick it to keep something aside. It stays faintly visible while you work and disappears during the talk and from the PDF. This is ideal for a backup slide: the arrows skip it, and a script button can still open it.
- **Locked**: tick it to protect something you have finished. You can still select and copy it, and a background or a logo stays put while you work around it. Locking a slide protects everything on it.

![The second slide is hidden, the selected shape is locked](images/visible-locked.png)

**Layers** group widgets across the whole presentation: type the same name in the **Layer** property of each. Above the widget list, every layer has its eye and its padlock; a hidden layer disappears from the slides, the talk and the exports, a locked one cannot be changed. Click its name to select its widgets on the slide.

### Organising the slides

Drag the thumbnails to reorder the slides, and drag the widgets in their list to change the order in which they are shown. The same order decides which widget is in front.

Each slide has a title, notes for the presenter screen and a transition. Untick **Step of the talk** on a title or a decoration, and the arrows will go straight to what matters.

A **route** is a shorter talk, or one for another audience. Write its name in **Routes** on each slide which belongs to it (several names are separated by commas), then pick it in **View > Route** before presenting: the talk only shows those slides. Example: the `short` route of `samples/trip`.

The talk stops on the widgets in the order of their list. To change it without touching the drawing order, use the arrows of **Order of steps** in the slide properties; **Order of the list** goes back to it. Example: the “Mood” slide of `samples/trip`.

**View > Timeline of appearances** shows, step by step, the widgets of the slide which come into view with an effect. Drag a bar to delay it after its step, drag its end to set how long it takes; **Play**, or the number of a step, plays it again in place.

## 5. Setting up the presentation

Click outside the slides with the properties open, or choose **Edit > Presentation properties**.

**Colour theme.** A whole palette in one click: Evisto, Night, Ocean, Forest, Sunset, Black and white, Paper or Light. The slides, their border, the titles, the texts and the accents of the shapes, charts and clocks take the colours of the theme, and keep their meaning: what was blue stays the first accent, a text stays readable. A colour you chose yourself stays as it is.

**Take from a presentation...**, below the theme, copies the colours and styles of another presentation: choose its folder.

![Timeline, roadmap, cheat sheet and free layout](images/layouts.png)

**Stars.** With this layout the first slide is a centre, and the slides that follow it go around it, joined to it by a line. Tick **Centre** on a slide to start another star: the slides after it, up to the next centre, gather around it, and the centres are joined to one another, like a network. The stars never overlap and no line crosses a slide. The distance from a centre to its slides is the radius of the wheel setting. The order of the talk stays the order of the slides.

![Four stars joined by their centres](images/network.png)

**Spiral.** The first slide sits in the middle and the next ones wind around it, farther and farther away. It suits a talk that starts from one idea and widens it.

**Tree.** The first slide is at the top, and the **Level** of each other slide says where it hangs: a slide of level 1 goes under the first one, a slide of level 2 under the last slide of level 1 before it, and so on, like the headings of an outline. Tick **Grow to the right** in the properties of the presentation to lay the tree on its side.

**Nested.** The same outline as the tree, but each slide sits inside the one it hangs from: the slides of level 1 go round in the lower part of the first slide, the slides under one of them go round inside it, and so on. Going from one step to the next zooms into the slide, then back out. Keep the top of a slide free for its own title: the slides inside it take the rest. The `nested` example shows it.

![The planets on a spiral, the orchestra as a tree](images/spiral-tree.png)

**Links of your own.** Besides the line that follows the layout, you can join any two slides: a cause and its effect, two ideas that answer each other, a return to the beginning. Right-click a slide, choose **Link to another slide**, then click the other one. The line runs behind the slides it meets on its way.

![Three dashed links between slides of different stars](images/free-links.png)

Click a link to change its curve, its colour, its width, its style and its heads in the properties of the slide it starts from. It stays attached when you reorder the slides or choose another layout. The same panel also lists the links that arrive at a slide, and a click takes you to the other end.

**Slide placement.** In the placement properties, choose **Linked** (default) to follow the presentation layout or **Free** to move the slide with the mouse and adjust its X/Y coordinates, scale and angle. Free slides do not occupy a slot in the automatic layout and keep their presentation order and links. For example, place a summary slide in the centre of a wheel of chapters. In a presentation using the free layout, this setting has no effect. A free slide also has its own **Width** and **Height** (for example 2133 × 1200 for 16:9); when they differ from the others, it is a rectangle even if the slides are discs.

**Size and angle of a slide.** In any layout, the properties of a slide hold its **Scale** and its **Angle**. A slide at 200 % is twice as large in the whole view, with everything on it, and its neighbours make room for it. The view turns and zooms to reach each slide, so the audience always sees it upright and full size: the movement in between is what they notice.

| Setting | Effect |
|---|---|
| **Title** | appears in the middle of the wheel and in the title bar |
| **Language of the texts** | used by the spelling and grammar checkers |
| **Layout** | a square or rectangle (the default), a wheel, an S-shaped path, a line, a grid, free placement with the mouse, stars, a spiral, a tree or nested slides |
| **Shape of the slides** | squares (the default), discs, or none: the widgets then lie like papers on a table |
| **Colours, outline, numbers** | the look of the slides |
| **Link between the slides** | the line that joins them in order; yours are in the properties of each slide |
| **Background image** | stays still behind the talk, with adjustable opacity |
| **Veil, blur, enlargement, shadow, frame, glow** | how the current widget stands out |
| **Transition** | a camera flight, a cross-fade, a sliding page, a turning card or a zoom through |
| **Pace** | how the movement starts and ends |
| **Start again at the end** | after the last step, the talk goes back to the first slide |
| **After** | the presentation that follows the last step, such as the next chapter; `next.evo#3` starts at its third slide |
| **Before** | the presentation that opens when you go back before the first slide, at its last slide |

A slide or a widget can have its own transition; otherwise it uses the one of the presentation.

**Build a slide step by step.** Give a widget an **Appearance** in its properties: it stays out of view until the talk reaches it, then fades in, rises from below, slides in from the left or the right, grows, or pops. A widget that is not a step of the talk, such as a picture or an arrow, comes with the next step after it, or with its slide when no step follows. Going back hides it again. The PDF and the PNG images follow: each step shows what has appeared so far.

![A card that turns over, a zoom through the slide, then a page that slides away](images/transitions.gif)

With **Turning card**, the picture turns over and the next step is on the other side. With **Zoom through**, the view dives into the current step and comes out on the next one. Going back plays the same movement the other way.

**Pace** applies to all the transitions and to the camera flights of the talk. Pick a ready-made curve (steady, speeds up, slows down, soft at both ends, overshoots then settles) or drag the two handles to draw your own. Hover over the curve to see a dot move at that pace.

### Making a widget stand out

When the talk reaches a widget, the rest fades and the widget is lifted on a card. In the presentation properties, mix the effects to taste: a **veil** darkens the rest, the **blur** softens it, the **enlargement** brings the widget a little closer, and a **shadow**, a **frame** or a **glow** sets it off.

![A paragraph in front of a blurred slide](images/highlight.png)

To give one widget an effect of its own, tick **Its own highlight** in its properties. The same settings appear there, starting from those of the presentation: a red frame around a warning, a strong blur behind a key figure.

### Making an entrance

The first seconds set the tone. In the presentation properties, choose an **Opening** and press **F5**: the whole talk comes on screen in motion.

![A wheel slowing down, slides following their path, papers dealt on a table, slides falling into place](images/openings.gif)

| Opening | Effect |
|---|---|
| **Suited to the layout** | the effect that goes best with your layout, whichever it is |
| **Zoom out** | the title in close-up, then the whole talk as the view moves back |
| **A point that grows** | a distant point that becomes the presentation |
| **Turns and slows down** | the slides circle, then settle into place |
| **Comes in from the left** | the slides glide in under the title |
| **Slides one by one** | each slide appears in turn |
| **Slides dealt from a pile** | the slides leave the middle one after another, like cards |
| **Follows the path** | the slides come in one behind the other and follow their path, perfect with an S path |
| **Unfolds from the centre** | the talk opens like a flower |
| **Falls into place** | the slides drop from the top and bounce slightly |
| **Gathers from all sides** | the slides rush in from every edge of the screen |
| **Flies over the slides** | a quick pass over each slide, then the whole talk |

Set its duration (a flight over many slides deserves 8 to 10 seconds), and click **Preview** to see it without leaving the creation mode. In a hurry? Press **→**: the opening gives way to the first slide.

## 6. Widgets

### The widget library

**+ Widget**, in the creation panel, opens the library: every widget of the list below (PDF, video, object, camera, script, form, poll, clock, presentation, thumbnail, data, QR code...) is there, with a preview, a description and a search. Double-click a widget, or use **Add to slide**. Drag the separators to resize the panes, and use the button at the top right to enlarge or reduce the window.

The star under the preview puts a widget in **Favourites**; **Recent** keeps the last ones added.

- **Evisto**: the built-in widgets, sorted into *Content*, *Media*, *Interactive* and *Data*, then by type to build a dashboard or a simulation piece by piece: *Instruments* (each kind on its own: dial, display, thermometer...), *Controls* (switch, push button, slider, knob, selector), *Simulation* (each calculation block, gears, physics) and *Inputs / outputs* (connections to real devices). Each one shows its small picture in the list.
- **Examples**: widgets delivered as `.evw` files, to use as they are or as a starting point:
  - *Quiz*, *Function plotter*, *Random draw*, and *Wheel and buttons*, a wheel driven by three shapes of the slide;
  - *SNMP port traffic*, *Disk usage* and *Machine ping*, for networks. They start in **simulation**, to show something without a network: untick **Simulate**, then type the address, the SNMP community or the machines to test.
- **Imported**: your `.evw` files. **Import a file...** keeps them in the library, and a right-click deletes them.

A widget file shows its picture, its name and its description in the language of the interface, and its author. **Guide** opens its instructions. Before you add a widget that holds scripts, unfold **Code of the scripts**: Evisto shows what each script reaches (network, files, other programs) and its numbered lines, as when a presentation opens.

A widget added from a file keeps its guide: select it, and the **Guide** button is in its properties.

#### Make your own widget

Select the widgets that make it (a script, and the shapes that drive it, for instance), then **Export as a widget...** in the library, or **Edit > Export the selection as a widget file...**. A window asks for:

- its **name**, a **description** and a **guide** in Markdown, for each language in turn: choose the language at the top, write, then choose another. Every language written travels in the file, which can then be shared with no help from Evisto's translations. A ✓ marks the languages already written. The comment at the top of a script gives a first draft of the guide;
- its **author** and its **version**;
- its picture, taken from the slide as the widget looks now. **Capture again** takes it once more, **Choose a picture...** uses one of yours.

**Keep in my library** writes it among your widgets; **Save as...** writes the file where you want, to share it.

### Text

Text is written in Markdown: `# Title`, `**bold**`, `*italic*`, `` `code` ``, lists with `-` or `1.`, quotes with `>`, tables with `|`, links with `[text](address)`.

![Markdown on a slide](images/markdown.png)

**Insert an image...** places a picture inside the text, which flows around it. Set its side with `align="left"` or `align="right"`, and its width in pixels or percent.

**Formulas** are written as in LaTeX between two `$$`, on their own line: `$$ x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a} $$`. Fractions `\frac{a}{b}`, roots `\sqrt{x}`, exponents `x^2`, indices `a_n`, Greek letters (`\pi`, `\Omega`) and the signs `\sum \int \le \ge \pm \to \times`. Between two single `$`, the formula sits inside the sentence: `the energy $E = mc^2$`.

**Styles** keep your talk consistent. Give a text the style *Title*, *Body* or *Note*, or create your own. Change the font, size or colour of one text and every text with the same style follows.

Shapes, instruments, controls, blocks and code have styles too: **New style**, in the properties, keeps their colours and sizes. Choose that style on other widgets of the same type; changing one of them updates them all.

### Image

PNG, JPEG, BMP, GIF and TGA images are copied into the presentation. You can crop them (**Crop…** in the properties: drag the sides, the inside or a new rectangle), give them a **Mask** (ellipse, rounded corners, hexagon, star, soft edge) and an **Opacity**, rotate them, or drag their four corners to put them in perspective. Give a transparent image a **background colour**, or let the slide show through.

**+ PDF** (or a `.pdf` file dropped on the window) puts a page of a PDF file in the slide, as a picture. The file is copied into the presentation; choose the page in the properties of the widget (**PDF page**), and put several widgets on a slide to show several pages. The file `samples/office/quarterly-review.pdf` is there to try.

### Code

Choose the language and Evisto colours the code: C, C++, C#, Java, JavaScript, JSON, Python, Rust, shell or SQL.

![Code on a slide](images/code.png)

### Video and sound

Add a video or a sound, and it plays by itself when its step comes, then pauses when you move on. Click it to pause or resume. You can also set its volume and make it loop. Evisto plays the formats supported by Windows, including MP4, MOV, WebM, MP3, WAV and FLAC.

### QR code

Let the audience open a page on their own phones: **+ QR code** turns an address, or any text, into a code to scan. Type the address in the properties and Evisto draws the code at once, sharp at every zoom. Choose its colours, and its **Tolerance** if you want to lay a logo over it: up to 30 % of the code can be hidden. A name between double braces works here too, so a code can follow the answer to a form (`https://example.com/{{choice}}`).

![A QR code, and the picture of a camera with its buttons](images/qr-camera.png)

### Live vote

Ask the room a question and watch the answers come in: **+ Vote** places a question, its answers and the QR code of a page. During the talk, the audience scans the code with their phones and taps an answer; the bars grow on the slide as the answers arrive. Each phone answers once per question, and the page always shows the question of the slide you are presenting.

Everything stays in the room: the page is served by Evisto itself on your local network, without an account or an Internet connection. The phones must be on the same Wi-Fi as the computer. The first time, Windows may ask whether Evisto may use the network: allow it on private networks. The port of the page is in the preferences; when it is taken by another program, Evisto takes one of the next ones, and the QR code follows.

Write one answer per line in the properties. Tick **Hide the results** so the first answers do not sway the others: only their number is shown. The answers are saved with the presentation; **Clear the answers** before the next talk.

![A live vote: the answers as bars, and the code to scan](images/poll.png)

### Clock, countdown and stopwatch

**+ Clock** places the time of the day, on a dial or in figures, or a **countdown** or a **stopwatch**. The countdown and the stopwatch start when the talk reaches their slide, and start again each time you come back: give five minutes to an exercise, or time a demonstration. The ring of the countdown empties as the time goes, and its figures blink once it is over. Choose the colours, the accent of the seconds hand and of the ring, and a background.

![A dial, the time in figures, a countdown and a stopwatch](images/clocks.png)

### Camera

**+ Camera** puts a live picture in the slide: your face in a corner, an experiment under the lens, an object you turn in your hands. Make it a rectangle with rounded corners or a disc, zoom in, add a border.

The camera waits for you: press **Turn the camera on**, on the picture itself. Move the mouse over the picture to find the button that turns it off, and the **Mirror** button next to it: the mirror suits your face, take it off to show a text. The camera also stops when you leave its slide, and starts again when you come back. Nothing is saved: the picture appears neither in the file nor in what you export.

If you have several cameras, choose one in the properties, or the usual one for all your presentations in the preferences. The preference **Camera starts with its slide** saves you the click.

### Form

A **Form** collects answers without any code. Add one with **+ Form**, then build it in its properties: **Add** a field, choose its kind (text, number, choice, check box, slider, button or copy button), give it a name and a label, and set its first value, its range or its choices. Move the fields with the arrows.

![A form with its fields, and the slide that shows the answers](images/form.png)

Each field keeps its value under its name. Write that name between double braces in any text (`{{name}}`), use it in a **Shown if** condition (`news`, `rating >= 8`), or read it from a script as `ui.data["name"]`. A button adds 1 to its name each time it is pressed. A **copy button** puts all the answers in the clipboard, ready to paste into a message or a spreadsheet. The `survey` example shows it all.

### Instruments

Trends, the XY oscilloscope, the alarm log and visual programs keep running while another slide is shown.

**+ Instrument** (in the library, *Instruments*) places a measuring instrument drawn by Evisto, sharp at every zoom. Choose its **Kind**:

| Kind | Shows |
|---|---|
| Dial with a needle | a speed, a pressure: graduated scale, needle, value under it |
| Digital display | the figures alone, large, with their unit |
| Thermometer | a tube that fills up, with its scale |
| Bar graph | a bar, across in a wide frame, upright in a tall one |
| Ring gauge | an arc that fills up around the value |
| LED | a lamp, lit or not |
| Multimeter | a case, a screen with the figures and a small bar graph |
| Panel meter | a light face, a needle over a scale of 100 degrees and the unit in large, as a voltmeter or an ammeter |
| Tank | a vessel whose liquid rises with the value |
| Recorder | the last 30 seconds as a curve |
| Compass | a direction over a full turn, north at the top (0 to 360 by default) |
| VU meter | a row of segments, green, then orange and red in the zones; with an **Audio bus**, the peak of the sound, from -60 to 0 dB |
| Seven segments | the figures of a seven-segment display, its unlit segments faint behind them |
| XY oscilloscope | a spot at the place given by **Channel X** across and **Channel Y** up, its trail fading behind it: Lissajous figures, trajectories |
| Traffic light | red in the alarm zone, orange in the warning zone, else green; without zones, 0 green, 1 orange, 2 red |
| Pipe | liquid running along it as fast as the value, backwards below 0: the flows of a synoptic |
| Pump | an impeller turning as fast as the value |
| Valve | open by the value between the minimum and the maximum, red once closed |
| Alarm log | the time of each move of the value into the warning or alarm zone; entries blink until the **Acknowledge** channel goes to 1, for example from a push button |
| Formatted display | the value inside a text: `{}` the value, `{x}` in hexadecimal, `{b}` in binary, `{t}` seconds as a time |
| Position indicator | a list of names, the one whose rank is the value is lit (the first is 0) |
| Live table | one row per channel of the list, with its value of the moment, its unit and the colour of its zone |
| Audio analyzer | peak, RMS, clipping light and spectrum of the chosen **Sound bus** (or wired to it); the sound must reach a speaker or the recorder |
| Audio oscilloscope | waveform of the **Sound bus** over 23 ms, triggered on a rising edge; **Multiply by** sets the gain |
| Spectrogram | spectrum of the **Sound bus** over the last six seconds, from 40 Hz (bottom) to 16 kHz |
| Timing diagram | the channels of the list, one lane each, over the last fifteen seconds |
| Key figure | the figure, its gap in % to the **Target** (fixed or read from a channel) and its course over thirty seconds |
| Array bars | one bar per number of an array channel |

The library also offers ready-made instruments, with their unit, scale and zones already set: voltmeter, ammeter, wattmeter, pressure gauge, tachometer, speedometer, hygrometer, tank level, wind direction and sound level.

![The seven instruments](images/instruments.png)

#### The value shown: a channel

An instrument shows the value of a **channel**: a name, such as `speed` or `temperature`, typed in its **Channel** property. The same name connects widgets that know nothing of each other:

- **a control** (see below): a switch, a knob, a slider... that writes in the channel;
- **a field of a form**: the field `speed` of a form drives every instrument whose channel is `speed`, with no code;
- **a value written by a script** in `ui.shared` (or `ui.data`): `ui.shared["speed"] = 87` moves the needle (see [the Python reference](PYTHON-API.en.md));
- several instruments may read the same channel, on the same slide or on others.

The global constants `on` and `true` are 1, `off` and `false` are 0. `pi`, `tau` (2π), `e` (Euler’s number) and `g` (9.80665 m/s²) are also available. They appear in the channel list and remain read-only, even if an output uses their name. For logical inputs, zero means false and any nonzero value means true.

If several outputs write to a channel, the last write processed by Evisto wins, regardless of its source. A block or generator that writes every frame can therefore replace a value written by a control or script.

The arrow beside the field offers all channels configured in the presentation's widgets or declared with `ui.register()`, even before their first value. The line below shows the current value. With no channel, or while the channel is empty, the instrument shows its **Fixed value**, so you can lay out the slide before the data are available. A value `True` or `False` counts as 1 or 0, and a text that reads as a number counts as that number.

![Instruments driven by a script](images/instruments-script.png)

#### Scale, figures and colours

- **Minimum** and **Maximum**: the ends of the scale. A value outside it stays shown as a figure; the needle stops at the end, and the multimeter shows *OL*.
- **Decimals**, **Unit** and **Label**: how the figure is written, and the name of the instrument.
- **Multiply by** and **Then add**: the value of the channel is converted before it is shown. `100` and `0` turn a fraction into a percentage, `1.8` and `32` turn Celsius into Fahrenheit, `0.001` shows thousands.
- **Warning from** and **Alarm from**: from these values the scale turns orange, then red, and the needle, the bar or the figures take that colour. An alarm lower than the warning watches values that fall: a tank that empties, a pressure that drops.
- A LED is lit when its value is above **Lit above**: 0.5 lights it for a box that is ticked or a condition that holds. Choose its **Colour when lit**: red, green, blue...
- **Colour** (texts and scale), **Needle and bar**, and a **Background**.

Needles and bars move smoothly to each new value.

The *Instruments* example presents the main kinds, driven in turn by a fixed value, a form and a script that simulates an engine.

### Controls

**Controls** (*Controls* category in the library) are operated with the mouse during the talk, by you or by the audience. Each one writes its value to the **channel** set in its properties, and every instrument, text or script using that channel follows it.

| Kind | Writes |
|---|---|
| Switch | 0 or 1, at each click |
| Push button | 1 while held down, then 0; with **Stays pressed**, toggles between 1 and 0 on each click |
| Slider | a number between **Minimum** and **Maximum**, by **Step** (0 = any value); vertical in a frame taller than it is wide |
| Knob | like the slider, over three quarters of a turn |
| Selector | the number of the position chosen among **Positions** (one name per line): 0 for the first one |
| Stepper (− +) | a number decreased or increased by its step (1 by default) on each click of − or + |
| Row of buttons | the number of the button pressed among **Positions**, side by side or one under the other |
| Emergency stop | 1 once pressed, until a second click releases it |
| Toggle lever | 0 or 1, lever up when on |
| Joystick | two values, **Channel X** across and **Channel Y** up, between the minimum and the maximum; when released, the stick returns to the centre |
| Range | two grips on the same travel: the low value in **Low channel**, the high one in **High channel** |
| Logarithmic | option of the slider, the knob and the range: the travel follows ratios (20, 200, 2000), for a minimum above 0 |
| Keypad | the number typed, confirmed with **OK**; **C** clears the entry |
| Piano keyboard | the note held, as a MIDI number (60 is middle C), 0 once released; slide along the keys for a glissando. **Lowest note** and **Highest note** set its range |
| Mixing desk | a fader per channel listed in **Strips**, one per line, and a master fader writing the channel of the control; each strip has its own wire |

The library also offers ready-made controls: dimmer, thermostat, volume fader, operating mode and setpoint.

![A control panel](images/controls.png)

- **Value at the start**: the channel's value before anyone touches the control.
- The value is kept with the presentation, like the answers of a form. A script reads it as `ui.data["name"]`, a text as `{{name}}`, a condition **Shown if** as `name` or `name >= 50`.
- A new control automatically gets a free channel name (`switch1`, `switch2`…). The → key does not stop on it during the talk.
- In creation mode, a click selects the control; to use it, leave that mode with **Ctrl+E**.

The last slide of the example *Instruments* is a control panel built this way.

### Wires

In creation mode, each control shows an output dot on its right edge, each instrument an input dot on its left edge, and a wire links a control to every instrument that reads its channel. A form has an output for each field (except the copy button). A gear has an output for its angle and, when it turns by itself, an input for its speed. A physics widget has a dot for each of its channels, and one to reset it.

![Wires between controls and instruments](images/wires.png)

- **Connect**: drag a control's output onto an instrument. The instrument takes the control's channel; if the control has none, it is given a name.
- **Disconnect**: drag an instrument's input onto an empty area. To move the wire, drop it on another instrument.
- The channel name appears beside each output, beside inputs without a drawn source, and beside script inputs.
- **View > Channel wires** offers **Hidden**, **Permanent** and **Activity**. The toolbar button and `Ctrl+W` cycle through the three modes. Each channel keeps its colour, including across slides. In Activity mode, a change in value lights its wires, which fade over 500 ms by default (adjustable in the editing preferences). Use Permanent mode to connect ports. In creation mode the setting is remembered in preferences. The presentation's **Wires during the talk** option sets the initial mode. During the talk, the command changes the mode immediately for the current session.

In creation mode, double-click a wire to add a waypoint, drag it to route the wire, and double-click it to remove it. The preferences give the shape of the wires (curved, straight, right angles, around the widgets) and show the channel names on them, and each slide may choose otherwise in its properties; **Isolate its wires** in the channel inspector fades all the others. **Around the widgets** draws a right-angle wire which avoids the widgets of the slide; a wire with waypoints follows them.

**Click a wire** to see its properties in the properties window; its display: as the presentation, always shown, on activity or hidden. A wire always shown stays visible when the presentation hides the others; a hidden wire stays faint in creation mode. **Wire animation** (Preferences) makes dots run from the source to the input while the channel changes.

A wire represents a channel: typing the same channel name in the properties of two widgets connects them too.

### Blocks of calculation

**Blocks** (*Simulation* category in the library) read channels and compute a new one on every frame, without code. Their inputs are on the left and their output on the right, and they are wired like controls and instruments. An input with no channel uses the fixed value shown beside it.

The **Truth table** widget (Simulation category) evaluates combinational logic and highlights the current input combination. Logic mode includes the eight gates, half/full adders, multiplexer, demultiplexer and decoder. Custom mode supports 1–6 inputs and 1–8 outputs; check each output bit in the properties table. The inputs read channels and the outputs publish 0 or 1. See the **logic** sample.

Use the **Logic** category for the gates, truth table, relays, flip-flops, shift register and binary counter. The last two have 1–16 configurable bits, one channel per bit, an unsigned numeric output N and asynchronous reset R.

| Kind | Inputs | Writes |
|---|---|---|
| Generator | EN (optional activation) | a sine, square, triangle, saw tooth or random wave: offset + amplitude × the wave, over its period |
| Relay | Signal, Trigger | passes the Signal when the contact is closed, otherwise 0; a non-zero Trigger energizes the coil (NO or NC contact) |
| Threshold | A | 1 when A goes above the threshold, 0 when it goes below; the hysteresis avoids flickering |
| Logic gate | A, B | AND, OR, XOR, NOT, NAND, NOR, XNOR, BUF: 1 or 0 (any nonzero value counts as on) |
| Flip-flop RS, D, JK, T | S/R or D/CLK/R, J/K/CLK/R, T/CLK/R | RS stores asynchronously with reset priority. D, JK and T update on the rising edge of CLK; R resets asynchronously. Q and its complement are channel outputs. |
| Shift register | D, CLK, R | Shifts towards the high bit and stores D in Q0 on the rising edge of CLK. |
| Binary counter | EN, CLK, R | Counts rising edges while enabled, modulo 2 to the power of the bit count. |
| Operation | A, B | A + B, A − B, A × B, A ÷ B, min, max, \|A\| |
| Timer | A | delay (1 once A has been on for the duration), pulse (1 during the duration after A turns on), blinker |
| Smoothing | A | follows A slowly, by its time constant |
| Integrator | A, R | adds A × gain each second, between its limits; R resets it |
| Counter | A, R | the number of times A has turned on; R resets it |
| PID regulator | SP, PV | the command that brings the measure PV to the setpoint SP, between its limits (Kp, Ki, Kd) |
| Formula | A, B, C | any calculation written in **Formula** with `a`, `b`, `c`, the time `t`, the frame `dt` and its last value `out`: `sqrt(a^2 + b^2)`, `a > 50 ? 1 : 0`, `out + a * dt` |
| Stopwatch | A, R | the seconds while A is on, or from a press on A to the next one; R puts it back to 0 |
| Pendulum oscillator | L, D, R | the angle in degrees of a real pendulum of length L (m) with damping D, let go from its **Start angle**; R lets it go again |
| Spring | K, M, D | the position of a mass M (kg) on a spring of stiffness K (N/m) with damping D, let go from its **Start position** |
| Saturation | A | A kept between the minimum and the maximum |
| Dead zone | A | 0 while A stays within the width around 0, then A less that width |
| Ramp | A | moves towards A no faster than the rate, in units per second |
| Derivative | A | the change of A per second |
| Moving average | A | the mean of A over the duration |
| Peak hold | A, R | the highest or lowest value of A; R starts again from A |
| Edge detector | A | 1 for one step when A rises, falls or either |
| Debounce | A | A once it has stayed the same for the duration |
| Delay | A | A as it was one duration earlier; 0 before that |
| RMS | A | the root mean square of A over the duration |
| Sample and hold | A, T | the value of A when T rises, kept until the next time |
| Multiplexer | A, B, S | A while S is 0, B otherwise |
| Interpolation | A | the value read on the curve of **Points** (`x:y` pairs), straight from point to point, flat beyond them |
| Sliding window | A | the highest, lowest or spread of A over the given duration |
| Noise | A | A plus a random noise: uniform within the **Amplitude**, or gaussian with it as standard deviation |
| Array | A, B, C | an **array** channel: the last values of A, taken at a regular interval, or A, B and C side by side |
| Array reading | A, B | of an array A: the item of rank B (the first is 0), the size, sum, mean, minimum or maximum |
| Conversion | A | A in another unit (°C, °F, K; degrees, radians; m/s, km/h; bar, psi; ratio, dB) or rounded to the **Step** |
| Channel quality | A | of channel A: its quality (0 valid, 1 old after the chosen duration, 2 absent, 3 simulated, that is forced in the channel inspector), the age of its last write or its timestamp in seconds |
| Adder | A, B, CI | S: sum of the words; CO: carry |
| Word comparator | A, B | GT, EQ, LT: A > B, A = B, A < B |
| Register | D, CLK, R | Q: D kept on a rise of CLK; R clears |
| RAM | ADR, D, WE | Q: word at ADR; D is written there on a rise of WE (256 words) |
| ROM | ADR | Q: fixed word at ADR, from **First content** |
| ALU | A, B, OP | Q and C: OP 0 A+B, 1 A−B, 2 AND, 3 OR, 4 XOR, 5 NOT A, 6 shift left, 7 shift right |
| Quartz clock | EN | clock: **Frequency** (Hz) and **Duty cycle**; limited by the computing rate |
| Programmable counter | CLK, LOAD, P | Q counts 0 to P or P to 0, shown in octal, decimal or hexadecimal; TC at the end |
| State machine | A, B, C, R | state number; **Transitions** `from>to:condition` (A, B, C, `!A`, `3s`); R goes back to 0 |
| Time schedule | EN | 1 during the **Time ranges** of the local time (`08:00-12:00, 22:00-06:00`) |
| Transfer function | U | H(s) given by the **Coefficients** `numerator / denominator` (`1 / 1 2 1`), up to order 4 |
| ADSR envelope | GATE | 0 to 1; **Envelope** `attack decay sustain release` |
| Encoder | I0 to In | Q: number of the highest active input; V: an input is active |
| Decoder | A, EN | Q0 to Qn: only output number A is 1 |
| Bus merge | I0 to In | word made of the bits |
| Bus split | A | one channel per bit (1 to 16) |

Three instruments in the *Simulation* category go with them: **Pendulum** and **Spring and mass** draw the output of these blocks, and **Function plot** draws `y = f(x, a, b)` from the formula typed in **y =**, with a and b read from two channels. A slider wired to a or b reshapes the curve live.

Other instruments of the same category draw mechanisms. Their dimensions are typed in **Dimensions**, as `key=value`.

| Instrument | Value read | Dimensions | Matching block |
|---|---|---|---|
| **Slider-crank** | angle of the crank, in degrees | `radius` (crank), `length` (rod) | **Slider-crank**: stroke X, from 0 to twice `radius`, and angle ROD of the rod |
| **Cam and follower** | angle of the cam, in degrees | `base` (base radius), `lift`, `rise`, `dwell`, `fall` | **Cam**: lift H |
| **Rack and pinion** | position of the rack, between min and max | `radius` (pinion) | **Rack**: position from the turns of the pinion |
| **Belt and pulleys** | angle of the driving pulley, in degrees | `d1`, `d2` (diameters) | **Belt**: angle of the driven pulley and ratio |
| **Screw and nut** | position of the nut, between min and max | `pitch` | **Screw and nut**: travel from the turns of the screw |
| **Cylinder** | how far the rod is out, between min and max | none | **Cylinder**: the rod goes out while CMD is 1; stroke X, end switches S0 and S1 |

The block and the instrument each take their dimensions: type the same ones. The angle may come from a gear, which writes its own in a channel.

![Blocks of calculation regulating a tank](images/blocks.png)

- In **Behavior**, **Visible** and **Enabled** read independent channels or conditions, `on` by default. The generator EN port maps to **Enabled**. A disabled block writes 0, a gear stops, and scripts, controls and connections are suspended.
- The **Visible** property controls the visibility of every block; older special visibility settings are migrated automatically.
- The values of the blocks are computed again each time the presentation is opened; they are not saved. A script reads them in `ui.shared`.
- Blocks are computed in the order of the widget list; a loop (an output wired back to an earlier input) lags by one frame.

The example *Instruments* shows a tank regulated by a PID, made of blocks only.

### Gears

The **gear** (*Simulation* category) is a spur gear with a true involute tooth profile; its frame matches its tip circle.

- **Teeth**, **Pressure angle** (20° is the standard), **Dedendum**, and two modifiers for the pitch and the tip diameters (a profile shift) shape its teeth. **Spokes** opens lightening windows (0 for a full disc), **Bore** sets the hole of the axle.
- **Meshes with**: *nothing*, and it turns by itself at its **Speed**, in turns per minute (negative: the other way), or at the speed read in a **Channel**, a knob for example. Or the output of another gear: it then turns the other way, at the ratio of the teeth, its teeth between those of the other one, wherever it stands around it.
- Choosing the gear it meshes with places it against that one, at the same module and at the distance of their pitch circles; **Place against it** does it again after a change of teeth.
- **Output**: its angle, in degrees, written in a channel; another gear meshes with it by this name, an instrument can show it.

![A gear train](images/gears.png)

The library offers it ready to use: **Gear train**, beside **Control panel** and **Tank under PID control**.

### Physics

The **Physics** widget (*Simulation* category) is a scene of bodies which fall, collide and hold together. It is set in its properties, without code, and joins the other widgets through channels.

![A ball falls through a gate onto cubes](images/physics-ball.png)

The library adds it with cubes, a ball and the ground. Measures are in metres, kilograms, seconds and degrees; y goes up.

**The world**

| Property | Effect |
|---|---|
| **World name** | how scripts reach the bodies; two widgets with the same name show the same world |
| **Gravity** | along x, y and z |
| **In a plane** | the bodies only move along x and y |
| **Precision** | more steps of calculation, for tall piles and long chains |
| **Reset** | a channel, a button for example, which puts everything back where it started |

**Bodies**

Choose a body in the list to set its shape, its place, its mass, its friction and its bounce. **Copies** repeats it along x, y and z, **Spacing** apart. **Motion** says how it behaves:

| Motion | Behaviour |
|---|---|
| Fixed | never moves: ground, walls |
| Free | falls and is pushed |
| Guided | follows its channels and pushes the others: a lift, a conveyor |
| Sensor | stops nothing, reports what crosses it |

**Joints**

A joint holds **Body A** to **Body B**, or to the world.

| Joint | Allows |
|---|---|
| Fixed | nothing: the two bodies are one |
| Ball joint | every turn around a point |
| Hinge | a turn around an axis |
| Slider | a slide along an axis |
| Distance | what the distance between two points leaves free |

**Limits** stop a hinge, a slider or a distance; **Spring** makes them soft. A hinge and a slider can have a **Motor**, which holds a speed or a position without going over its **Greatest force**.

**Channels**

| Inputs | Outputs |
|---|---|
| force, torque | position, speed |
| speed or position, imposed | angle, turning speed |
| target of a motor | position of a joint |
| | contact (an event), touches (true or false) |

A force pushes every copy of a body; the other quantities are those of its first copy.

**View**

The camera is that of the [3D solid](#3d-solid), with the same moves during the talk, and **Code** holds a shader of its own. A body whose colour is transparent is not drawn: handy for a sensor.

**Example: an inverted pendulum**

![A pole held upright on its cart by a PID](images/physics-pendulum.png)

1. The *cart* slides on a rail (**Slider** joint, whose motor holds a speed). The *pole* turns on the cart (**Hinge** joint).
2. Two outputs give the angle of the pole and the place of the cart.
3. A PID block reads the angle and writes the speed the motor must hold.
4. A formula tilts the setpoint a little, so that the cart goes where the slider asks.

It is the first slide of the example *Physics*. Scripts can act on the same bodies: see [Physics](PYTHON-API.en.md#physics) in the Python reference.

### Making widgets fall

A text, a picture or a shape can become a body of its slide: during the talk, it falls, bounces and gets pushed around.

![Texts and shapes fall on two tilted planks](images/physics-widgets.png)

1. Select the widget, then choose **Free** in **Behaviour > Physics**.
2. Choose **Fixed** for those which hold the others: a plank, a floor.
3. Leave the creation mode (**Ctrl+E**) and go to the slide: the fall starts when you get there.

| Widget setting | Effect |
|---|---|
| **Physics** | *None*, *Fixed* or *Free* |
| **Friction** | 0: it slides; 1: it grips |
| **Bounce** | 0: it stays down; 1: it goes back up almost as high |

| Slide setting | Effect |
|---|---|
| **Gravity** | 9.81 as on Earth; negative, the widgets rise; 100 slide units are 1 m |
| **Closed edge** | the edge of the slide holds the widgets |

An ellipse rolls; the other widgets collide by their frame. These can fall: texts, pictures, code, shapes, drawings, QR codes, clocks and generative pictures.

**During the talk**

- A widget with an appearance effect falls when its step comes.
- Clicks, links, tooltips and connectors follow the widget.
- A step shows the whole slide while its widget falls, then zooms in on it where it came to rest, set upright.
- Everything goes back in place when you leave the slide. Exported pages show the widgets where you placed them, and a video shows them falling.

Example: the last slide of `samples/physics`.

### Connecting real devices

Reference of every link, with examples: [Connectors](CONNECTORS.en.md).

The connections in the *Inputs / outputs* category link the presentation's channels to real equipment, without code. Sensors feed the instruments, and controls drive the devices.

**+ MQTT (home automation)** uses **MQTT**, a protocol widely used in home automation and industry (Home Assistant, Zigbee2MQTT, Tasmota, Shelly, ESPHome, Node-RED…).

- **Broker** and **Port**: the address of the MQTT broker on the network (`1883` in most cases). **User** and **Password**, when the broker asks for them, are kept on this computer for this broker, never in the presentation.
- Each **topic** row has a **direction**:
  - **Receive**: each message of the topic writes the channel. The topic may hold wildcards, `+` for one level and `#` for all those that follow. A message is read as a number; `ON`, `true`, `open` count as 1, `OFF`, `false`, `closed` as 0. For a JSON message, the **JSON field** names the value: `temperature`, or a path such as `sensor.value`.
  - **Send**: every change of the channel is published to the topic. **Send ON / OFF** writes the words that lamps and plugs expect; with a **JSON field**, the message becomes `{"state": "ON"}`. **Kept by the broker** makes it a retained message.
- The card of the connection, drawn in the creation mode, shows a light (green: connected, orange: connecting, red: failed, with the reason in the properties) and the value of each row. The properties show the last message received, to check a topic.
- **Nothing connects until you allow it**: a presentation that holds connections asks again each time it is opened (**Allow the connections** in the properties). A connection you add yourself is allowed at once.
- The values received are not saved; a script reads them in `ui.shared`.

![Sensors and a lamp through MQTT](images/mqtt.png)

**+ Modbus TCP** polls a PLC, an energy meter or an inverter on the network. Enter its **Host**, **Port** (usually 502), **Unit** number and the interval between readings, then add a **Point** for each value to read: `hr100` for holding register 100, `ir5` for an input register, `co3` for a coil, `di2` for a discrete input. The `s` suffix reads a signed register (`hr100s`) and `f` a floating-point number spread over two registers (`hr100f`). A sending row writes to a holding register or a coil.

**Modbus RTU**, chosen in the **Link** list, reads the same points over a serial line (USB to RS-485 adapter): choose the **Port**, the **Speed**, **Even parity** if the device asks for it, and the **Unit**.

**+ HTTP (Shelly, Tasmota)** regularly polls a device that answers in JSON. The **Path** is the page to read (`/rpc/Switch.GetStatus?id=0` on a Shelly) and each row picks a value out of it (`apower`, `temperature.tC`). A sending row calls an address whenever its channel changes: `{on}` is replaced by on or off, and `{value}` by the value. So `/relay/0?turn={on}`, wired to a switch on the slide, turns a Shelly relay on and off. As with MQTT, these connections only start once you have allowed them.

**+ Serial port** (*Inputs / outputs* category) reads an Arduino or any other board plugged in over USB, on Windows, Linux and macOS. Choose the **Port** and **Speed**, then add a **Value** for each number the board sends. If it prints `t=21.5 h=40` (or `t:21.5`, or a line of JSON), each value is picked by name; if it prints `21.5,40`, by position (`0`, `1`). **+ Value** suggests the next name from the last line received. A sending row writes `name=value` whenever its channel changes, for instance to light an LED on the board from a switch. If the board is unplugged, the port reopens by itself when it comes back.

**UDP and OSC** are chosen in the **Link** list of any connection, for instance to talk to TouchOSC on a phone, a sound desk, a lighting program or a home-made sensor. **Listen on port** receives; **Host** and **Port** are the target of sending rows. A UDP message holds lines read like those of a serial port (`t=21.5 h=40`, JSON or `21.5,40`). With OSC, each row names an **Address** (`/1/fader1`), followed by `:2` for its second argument, as with an XY pad; a sent value is a number. These connections start once you have allowed them.

**WebSocket**, also in the **Link** list, keeps a connection open with a server (`ws://`), such as a home automation hub, a game or a program of your own: enter **Host**, **Port** and **Path**. A receiving row names a value of each message (`temp`, or a JSON path such as `data.temp`); left empty, it takes the whole message. A sending row named `speed` sends `{"speed": 3}`; written as a whole message with `{value}` or `{on}`, it is sent as is.

A sending row of HTTP that starts with `POST` or `PUT` sends a body: `POST /api/light {"on":{value}}`. A **User** and **Password** protect both HTTP and MQTT; they stay on your computer.

**Safety**, at the bottom of a connection: **Read only** sends nothing to the device. **Silent after** watches it: with no message for that long, it is shown as silent and each receiving row gives its **Safe value** to its channel. The safe value of a sending row is sent when the connection closes, to switch a motor or a lamp off for instance. With MQTT, the broker also publishes the first of these values if the computer is cut off.

**Buttons to drive the talk**: give a receiving row the channel `talk.next` or `talk.previous`, and a gamepad button, a MIDI pad or a switch on a board moves forward or back.

**Serial port (binary)**, in the **Link** list, is for boards that send bytes instead of text. Frames have a fixed **Length**, start with a **Header** (`AA 55`) and can end with a **Checksum**. A receiving row names a **Field** by its position and type: `2:u16`, `4:i16be`, `6:f32`. A sending row is a **Message** such as `AA 55 01 {u8}`, where `{u8}` takes the value.

**HID**, in the **Link** list, reads and writes a USB or Bluetooth device such as a custom button box, a dial or a scale, on Windows and Linux. Choose the **Device**; the last report received is shown in bytes. A receiving row names a **Field** of it (`1:u8`, `2:i16`), position 0 being the report ID. A sending row is a report such as `00 01 {u8}`. These connections start once you have allowed them.

**Bluetooth LE**, in the **Link** list, talks to a sensor or a board such as a heart-rate belt or an ESP32, on Windows. Pair it in the Windows settings, then choose it as **Device**. A receiving row names a **Characteristic** by its UUID (`2a19`, battery level), followed by `/position:type` for one field of it (`2a37/1:u8`, heart rate). A sending row is the UUID then the bytes to write: `ff01 01 {u8}`.

**TLS** encrypts an MQTT link (port 8883) or an HTTP one (HTTPS, port 443), on Windows. The certificate of the server must be trusted by Windows and name the host typed; a self-signed one is refused until its authority is installed. **Delivery** 1 (MQTT) sends a message again until the broker acknowledges it.

**+ MIDI** (*Inputs / outputs* category) connects a MIDI keyboard or controller to the presentation's channels, on Windows, Linux and macOS. Choose the **MIDI input** and **MIDI output**, then add a **Message** for each knob, fader or key: click **?**, move the control, and the row recognises the message. `cc7` is controller 7 (0 to 127), `note60` is middle C (its velocity, then 0 on release), `bend` is the pitch bend (-1 to 1) and `keys` is the note being played (0 when no key is down). With `keys`, a piano keyboard on the slide plays a synthesizer, and a real keyboard lights up the keys on screen. Add `/2` to listen to MIDI channel 2 only. A sending row transmits its channel's value: a slider adjusts a synthesizer controller, a switch holds a note.

**+ Joystick / gamepad** (in *Inputs / outputs*) reads a joystick or a gamepad plugged into the computer, by USB or Bluetooth, on Windows, Linux and macOS alike: no network, so nothing to allow. Choose the **Device**, then add an **Input** per stick or button: press **?** and move the stick or press the button, the row takes its name. A stick gives -1 to 1 (up positive), a trigger 0 to 1, a button 0 or 1. Wire the channels to an XY oscilloscope, a gear or a block: a real controller drives the simulation. Each input of a connection has its own port on the card, as each row sent by MQTT has its own input port; a joystick has an output for X and one for Y, an XY oscilloscope an input for each.

The example *My home* reads a temperature and humidity sensor and drives a lamp of Zigbee2MQTT; its guide shows how to set it up.

#### Files

The **Connection** widget with the **File** link (library, *Connections*) joins channels to a `.txt`, `.log`, `.csv` or `.json` file of the folder of the presentation, read again when it changes. Three modes:

- **Text**: the content goes to the channels received; the channels sent are written into it, one a line.
- **Log**: a dated line with the values sent, at each change, or at each rise of the **Trigger** channel.
- **JSON**: each row joins a key (`limits.max`) to a channel, received or sent.

Writing needs **Allow writing on this computer** to be ticked; **Read only** forbids it. The former *File* instrument is converted when opened. Example: `files`.

## 7. Shapes and drawings

![Line styles, and text inside shapes joined by arrows](images/shapes.png)

### Ready-made shapes

**+ Shape** offers rectangles, ellipses, arrows, stars, speech bubbles, clouds, cylinders and many more. Set the fill, the outline and the rounded corners, and type text inside closed shapes. **Proportion** adjusts what makes each shape special: the points of a star, the tip of a bubble, the head of an arrow.

On a **Trapezoid**, increasing **Proportion** narrows the top edge. On a **Chevron**, it deepens the point and notch. On a **Parallelogram**, it increases the horizontal offset between the top and bottom edges. Open the **Shapes** example to compare two settings side by side.

**Arc**, **Sector** and **Ring** have a start angle and a sweep. Angles run clockwise from the right. Use the stroke width to set the width of an arc or the outline of a sector. A ring has a transparent centre, and **Ring thickness** sets the width of its band as a percentage of the outer radius. A sweep of 360° makes a complete sector or ring.

**Curved arrow** and **Circular arrow** are filled arrows with a short or nearly complete sweep by default. **Sweep angle** controls how far they turn, from 15° to 350°. **Start angle** rotates the shape around its centre, and **Shaft thickness** sets the width of the band as a percentage of the outer radius.

An **Elbow arrow** turns 90°, and a **U-turn arrow** turns 180°. **Shaft thickness** is a percentage of the shorter side of the shape’s frame. **Bend radius** sets the inside rounding, from a square inside corner at 0% to the largest radius available at the current thickness and frame size at 100%.

A **T-arrow** has a stem and two opposing arrowheads. A **Four-way arrow** has a head on each arm. **Shaft thickness** is a percentage of the shorter side of the frame. **Arrowhead size** increases both the length and width of all the heads. At 0%, the heads are at their smallest.

A **Y-arrow** splits into two diagonal branches from a common stem. A **Three-way arrow** points up, left and right. Both use the same **Shaft thickness** and **Arrowhead size** settings.

### Arrows and connectors

Lines can end with a triangle, an open arrow, a circle, a diamond or a bar, at either end.

A **connector** stays attached to the widgets it joins. Choose it in **+ Shape**, then drag from one widget to another: when you move them, the line follows. Aim at the white dot in the middle of a side to attach it there. On a symbol (resistor, valve, pump, switch, ground…), these dots are its terminals, and the connector always plugs into one. To join several widgets at once, select them, right-click and choose **Connect**. Connectors can be straight, bent or curved.

### Drawing your own

- **Pen**: draw freehand, directly on the slide.
- **Polygon** and **Curve**: click to place each point, then double-click or press **Enter** to finish. Click the first point to close the shape.
- **Edit the points**: drag a point to move it, drag the small circle between two points to add one, press **Delete** to remove one. **Convert to points** lets you do the same with a polygon or an ellipse.

### Combining shapes

Select several closed shapes, right-click and choose **Combine the shapes**: join them, cut one out of another, keep what they share or keep what they do not. **Offset the outline** makes a shape thicker or thinner all around.

### SVG and DXF drawings

**+ SVG/DXF** imports an illustration or a technical drawing with its colours, sharp at any zoom. You can also copy SVG code from a web page or an editor and paste it onto a slide with **Ctrl+V**.

**+ Image** (or **+ Object**) opens the **media library**. **Browse...** takes a file of the computer: an image becomes an image widget, a SVG or a DXF a drawing; tick **Add to my elements** to find it again later. The library also offers drawings made for Evisto, by theme. Type a word to search all the categories; a click adds the element to the slide. An object is a drawing like any other: tick **One colour** in its properties to give it the colour of your choice.

Build your own library under **My elements**: **Import a folder...** turns the images, SVG and DXF files of a folder into a new category, named after the folder, and **Add a file...** adds one file to the selected category. Right-click one of your categories or elements to rename or delete it. They are kept in the `objects` folder of your data, for all your presentations.

![The media library](images/objects.png)

Give it a background colour, or use **One colour** to match it to your slides. **Split into shapes** turns it into separate shapes and texts that you can edit one by one.

### Tables and charts

Click **+ Data** and choose where your figures come from:

- **From a CSV file**: or drop the file on a slide.
- **Paste a table**: copy cells in Excel, LibreOffice or Google Sheets first. **Ctrl+V** on a slide does the same.
- **New table**: type the figures yourself.

Files in UTF-8, UTF-16 or Windows-1252 are read. The type detected for a column (text, number, date) can be imposed with a click under its name. **Follow the file**, in the properties, reads the file again each time it changes.

**Computed** adds columns, one per line: `total = price * quantity`. **Filter** keeps only the wanted rows: `total > 100`, `Name ~ an` (contains) or `Name !~ an`. A column is named `c1`, `c2`… or by its title, each sign other than an unaccented letter or a digit written `_` (`Unit price` becomes `Unit_price`); `row` is the number of the line.

On a line, area, bar or scatter chart, hovering with the mouse shows the values of the nearest point. The context menu of the widget, in creation mode, exports it **as an image** (PNG) or **as CSV** (the table as shown, computed columns and filter included).

Evisto reads them and suggests the tables and charts you can make from them, the most suitable ones first.

![Trying the suggestions on a CSV file, then inserting one](images/data-import.gif)

1. **Check the columns.** Evisto finds the line that holds the titles, the units, the dates and the way numbers are written. Change any of these at the top of the window, and rename columns or units directly above the values.
2. **Pick a suggestion**, or choose another view in **Show as**.
3. **Adjust it.** Choose the column for the **abscissa**, one or more for the **ordinates**, the colours and the titles. The preview follows.
4. Click **Insert**.

Everything stays adjustable in the properties of the widget. Double-click it to come back to its data and columns.

The file is copied into your presentation, so your charts travel with it. When the figures change, **Reload** takes the original file again and keeps all your settings.

#### Changing the figures

The window of the data works like a small spreadsheet, whether the figures come from a file or not. Click a cell and type: the chart follows at once. **Enter** goes to the cell below and adds a row at the end, **Tab** goes to the next cell.

![Figures typed in the window, with the chart that follows](images/data-table.png)

- **+ Row** and **+ Column** make the table grow. Click the number of a row, or the arrow under the name of a column, to insert or delete one.
- **Ctrl+V** in a cell fills the table from there with the cells you copied. The **Paste** button replaces everything.

Figures typed or changed this way are kept in the presentation, and your original file stays as it was. **Reload** goes back to the file.

#### Choosing a chart

| To show | Choose |
|---|---|
| amounts side by side | **Bars**, or **Horizontal bars** for long names |
| a change over time | **Line**, **Area** |
| two quantities in different units | **Bars and line**: the last column becomes the line, with its own scale on the right |
| the parts of a whole | **Pie**, **Donut**, **Treemap**, stacked bars |
| how a total is reached | **Waterfall**: each step starts where the previous one ended |
| the steps of a process | **Funnel** |
| how values are spread | **Histogram**, **Box plot** |
| a link between two measures | **Scatter plot**, or **Bubbles** to add a third one as the size |
| several profiles to compare | **Radar** |
| a whole grid at a glance | **Heat map** |

![Bars and line, waterfall, radar, funnel and heat map](images/data-charts.png)

![The data example: bars, curves, pie, scatter plot and table](images/data.png)

## 8. Interactive slides

A **script** is a short Python program that lives in a slide. It can show buttons, sliders, forms, tables, charts and moving drawings.

![A quiz fills in the summary slide and chooses the badge](images/quiz.gif)

### Uses

- **Forms**: quotes, quizzes, budgets, surveys. What people type is saved with the presentation.
- **Charts** that follow your data as it changes.
- **Geometry** with points to drag, **physics** simulations, probability experiments.
- **Games**, with the keyboard, the mouse and sound.

| Forms | Geometry, physics and more |
|---|---|
| ![Quote, quiz, survey results and summary](images/forms.png) | ![Pendulum, orbits, interference, lens, Julia set, Galton board](images/interactive.png) |

Open the `forms` and `interactive` examples, allow the scripts, leave creation mode with **Ctrl+E** and try them. Feel free to copy a script into your own slides. To write one, start with the [tutorial](SCRIPT-TUTORIAL.en.md).

### Showing a result on another slide

A value calculated by a script can appear in any text or shape, anywhere in the presentation. Write its name between double braces:

```
Right answers: {{quiz.score|none yet}}
To pay: {{quote.total:.2f}} €
```

The text after `|` is shown until the value exists. `:.2f` keeps two decimals, `:d` rounds to a whole number and `:.1%` displays a percentage.

### Chaining slides into a simulation

Scripts also share live values, and even functions, through `ui.shared`. Change a setting on one slide and the next ones react.

Two examples chain scripts this way, each with a **guide** that opens from its first slide: what each slide shows, what to try and how each script works. In `signals`, two **function generators** feed a **multiplexer**, then an **oscilloscope** with a trigger, a time base and an X-Y mode. In `heating`, a winding line of slides simulates a **heated room**: schedule, controller, heater, room and recorder, each with its own settings. Open the window on one slide, and watch the heater struggle on another.

![Oscilloscope, block diagram, room with its window open, recorder](images/simulation.png)

### Showing a widget at the right moment

Fill in **Shown if** in the properties of a widget, and it appears only when the condition is true:

| Condition | The widget appears... |
|---|---|
| `quiz` | once the quiz has been finished |
| `!quiz` | until the quiz has been finished |
| `quiz.score >= 3` | from three right answers |
| `city == Paris` | when the answer is Paris |

This is how a single slide can congratulate one person and encourage another. In creation mode, every widget stays visible so that you can edit it.

### Allowing scripts

A script is a real program and runs with your rights, so Evisto asks before running the ones you receive. It shows the code of each script and points out anything that deserves attention, such as access to files or to the network. Allow the scripts of people you trust, and tick **Always allow these scripts while they do not change** to be asked only once. Your own scripts run straight away. The light at the right of the menu bar shows the mode, and a click changes it (**Scripts** preference):

- red: no script and no shader runs, including your own and the trusted ones;
- orange, at first: you allow the scripts presentation by presentation;
- green: all scripts run without asking, those of the presentations you receive too.

### Writing and testing a script

Double-click a script in creation mode, or select it and press **Enter**, to open the script editor. The slide follows as you type.

Typing `ui.` or `io.` lists what follows, with its help: **↑** **↓** choose, **Enter** or **Tab** insert, **Esc** closes and **Ctrl+Space** opens the list again. The help also shows when the mouse rests on a name. **Code templates** inserts a ready-made piece of script.

Click the margin of a line to set a **breakpoint**: a recording opens on the first one reached, and **|<** **>|** go from one to the next. The script is not stopped while it runs: the recording is read afterwards, with the values at each line. **Record a step** does the same for `step(io)`.

![The script editor, going through a script line by line](images/script-editor.png)

**`ui.lang`** reads and changes the language of the texts of the presentation (`"fr-fr"`, `"en-us"`…), the same as the list at the right of the bar; an empty string goes back to the one of the interface.

- The list at the top takes you from one script of the presentation to another.
- The line to correct is underlined in red. Rest the mouse on it to read the message, or click the message at the bottom to go to the line.
- **Pause** freezes the animation.
- **Record a frame** records one run of the script. Follow it with the arrows: the current line is highlighted, with the value of every variable beside it.
- **Insert a file** copies an image or a sound into the presentation and writes its name in the script, ready for `ui.image`, `ui.sprite` or `ui.sound`.

| Key | Action |
|---|---|
| **Enter** | new line, with the right indentation |
| **Tab** / **Shift+Tab** | indent / unindent the selected lines |
| **Ctrl+K** | turn the lines into comments, and back |
| **Ctrl+Z** / **Ctrl+Y** | undo / redo |

**Connections.** **View > Connections** shows each connection of the presentation: its state and error, the messages received and sent, how long since the last one, and the last hundred exchanged.

**Virtual device.** In this window, **Record** keeps the values a connection receives, and **Stop and replay** saves them in the presentation and plays them in a loop in place of the device: the talk works without the hardware. A file written by hand does the same (**Replay a file...**), one line per value: `seconds,channel,value`. **Use the device** goes back.

**Units and ranges.** Each line of a connection may carry a **Unit**, and **Convert** the range of the device into the range of the channel (0 to 1023 into 0 to 100, for instance): a value received stays within the range, and a value sent is converted back.

## 9. Links and tooltips

Give a widget a **Link** and **Alt+click** it during the talk to:

- open a web page;
- open a file, for example a spreadsheet kept in the folder of the presentation;
- read a Markdown file (`.md`) in a window of Evisto, with its pictures: a click is enough during the talk, and no confirmation is asked. **Full screen** widens the window and **Reduce** puts it back;
- run a command, such as the demo you are about to show;
- open another presentation, in the same window;
- start an action of a script: the scripts of the presentation read it with `ui.action("name")`, so a shape or a picture becomes a button that drives a simulation. One click is enough during the talk.

Evisto asks for confirmation before opening a file or running a command. A Markdown file kept in `assets` travels with the presentation; if `guide.fr.md` sits beside `guide.md`, it is the one read when the interface is in French (`.de`, `.es`... likewise). A **tooltip** shows a short text when the mouse rests on the widget.

**From one presentation to another.** Press **+ Presentation** and choose a file: Evisto places a button on the slide. **+ Thumbnail** places a picture of the whole presentation instead: Evisto draws it each time a presentation is saved. It updates itself when you open the presentation, if the linked one has changed, or on demand with **Edit > Update the thumbnails**. To use an image or any other widget instead, choose **Open another presentation** as its **Link**. During the talk, one click opens the other presentation in the same window, full screen if you are presenting, from its beginning and with its opening, as **F5** would. A whole slide can lead there too: fill in **Leads to** in its properties, then click the slide once it is in front of you, or press **Enter**.

Keep the two files in the same folder and the name is enough: `details.evo`, or `details.evo#3` to arrive on its third slide: its opening plays, then the view flies there. When the other presentation ends, the next step brings you back to the slide you left; **Alt+Left** does so at any time. You can build a menu this way, with one slide for each chapter, or keep a detailed version at hand for questions.

To open a presentation at a given slide from a shortcut or a command line, add its number after the file name: `evisto talk.evo#3`.

## 10. Spelling and grammar

Spelling mistakes are underlined in red and grammar issues in blue as you type. Right-click to see the suggestions or to ignore a rule. Choose the language of your texts in the presentation properties, and turn either checker on or off in the preferences.

Evisto comes in two editions. The usual one checks the spelling. The **grammar** edition (`Evisto-<version>-grammar-setup.exe`) adds the grammar checker, for a larger download.

## 11. History and versions

**Ctrl+Z** undoes and **Ctrl+Y** redoes. To go further back, **Ctrl+H** opens the history:

- **Changes** lists everything you did in this session, by name. Point at a line to see what it changed, click it to return to it.
- **Versions** keeps the last 100 states of the presentation, saved as you work. Select one to see what would change, then click **Restore this version**.

![What a step of the history changed](images/history.png)

For texts, scripts, tables and notes, the words removed are struck through in red and the new ones are in green.

What has been typed into forms is kept when you undo a change or restore a version.

**After a crash.** While changes are not saved, a copy is kept every 20 seconds. If Evisto did not close normally, the next start offers to restore it; save it to keep it. A file named by the presentation and no longer there is reported when it is opened, and listed in the log.

**Profile.** **View > Profile** lists the time of each slide and widget: drawing, for what is on the screen, and a tick of the simulation. Use it to find what makes a talk slow.

Large pictures are read a few at a time after opening: an empty frame stands in until its turn comes. Exports wait for all of them.

## 12. Sharing and exporting

**One file.** By default, a presentation is a single `.evo` file that contains its images, videos and sounds, ready to send. Double-click it to open it in Evisto. It is an ordinary zip archive; its content is described in [the file format](FORMAT.en.md).

**A folder.** **File > Save in a folder...** keeps the same content as separate files, which is handy with git or with large videos. Put the documents opened by your links in its `assets` folder, so that they travel with the presentation.

**Information about the file.** **File > Information...** opens an optional form: author, organization, copyright, license, version, keywords, description, comment and sources. Evisto only writes the day of creation and the day of the last save, never your name. Review comments, however, keep the names of their authors.

**A PDF.** **File > Export as PDF** gives you one page per step, as the audience sees it, or one page per slide. Its text can be selected, copied and searched in any PDF reader.

Scripts and forms appear as you left them: choose the curve or set the slider before you export, and the page shows that result. The same goes for PNG images.

**PNG images.** **File > Export as PNG images** asks for a folder and writes one image per step, or per slide, plus one of the whole layout. The files are numbered in the order of the talk (`001-overview.png`, `002-slide-1.png`...). The width of the images (1280 to 7680 pixels, always 16:9) is set in the preferences.

**A widget.** **Edit > Export the selection as a widget file...** packs the selected widgets, with their scripts and the files they use, into one `.evw` file. In another presentation, **Edit > Import a widget file...** (or drop the file on the window) adds them to the current slide. Scripts that come from a file wait for your review before they run, like any script from outside. In the library a component exists once: importing a new version updates it, while another component of the same name is added beside it. Each insertion on a slide gets ports of its own: a channel written by the component and already taken is renamed (`pump`, then `pump_2`), and its inner links follow.

**A video.** A recorded talk becomes an MP4 file, with its narration: see [Making a video of it](#making-a-video-of-it).

**Copy and paste.** Copy one or several widgets, or whole slides, from one window of Evisto and paste them into another. Their images follow.

**Copying to another program.** **Ctrl+Shift+C** copies the current slide as a picture, or the selected widget when there is one: paste it into an e-mail, a document or a chat. It works during the talk too, and forms and scripts appear as you see them. Right-click a widget to copy what it holds instead: the text, the code, the table with its columns, the answers of a form. During the talk, **Ctrl+C** does the same for the widget you are on.

### On a USB key

The portable version is a folder (and a zip of it) to copy onto a USB key or any folder, and to run from there with `evisto.exe`: nothing to install, and Python for the scripts is inside. The file named `portable` beside `evisto.exe` is what makes it portable: the preferences, the history, your models and objects, and the temporary files are kept in the `data` folder next to the program, and nothing is written in your profile, in the temporary folder of the computer or in its registry. Taking the key to another computer takes everything with it; the double-click on `.evo` files is not set up there, so use **File > Open** or drop a file on the window. `tools\portable.ps1` makes the folder and the zip.

## 13. Themes and preferences

Choose between the dark, medium and light themes with the icon in the toolbar.

| Dark | Light |
|---|---|
| ![Dark theme](images/overview.png) | ![Light theme](images/overview-light.png) |

**Ctrl+,** opens the preferences:

| Preference | Effect |
|---|---|
| **Language** | the language of the interface |
| **Size of the interface text** | applied the next time Evisto starts |
| **Background colour** | the colour behind the slides |
| **Duration of the moves** | how long a camera flight takes |
| **Zoom step** | how far one notch of the wheel zooms |
| **Fast zoom** | how many notches count for one while **Shift** is held (4 by default) |
| **Slide click threshold** | the size from which a click aims at a widget rather than the whole slide |
| **Margin around the framing** | the space left around what you zoom in on |
| **Hide the pointer after** | the delay before the mouse pointer disappears during a talk |
| **Video size, Video frames per second** | the videos made from your recordings |
| **Camera** | the one used when a slide does not name another |
| **Camera starts with its slide** | during a talk, without a click |
| **Open .evo files with Evisto** | a double click on a presentation opens it in this copy of Evisto |
| **Let an assistant drive Evisto** | lets an assistant or one of your programs in: see [Working with an assistant](#15-working-with-an-assistant) |
| **Play recordings in a loop** | starts the talk again at its end |
| **Show the pointer of recordings** | shows the moves of the mouse during the playback |
| **Alignment guides** | turns the guides on or off |
| **Size of the slide thumbnails** | in the creation panel; 0 shows the titles only |
| **Reopen the last presentation at start** | picks up where you left off |
| **Presenter screen** | opens it with every presentation |
| **Spelling check, Grammar check** | turns them on or off, and restores the rules you ignored |
| **Scripts** | forbidden, allowed presentation by presentation, or all run |
| **Trusted scripts** | the scripts you always allow, which you can revoke |

You can also add your own material next to `evisto.exe`: fonts in `fonts`, templates in `templates` and slide models in `templates/slides`, interface languages in `lang` ([how to](LANGUAGES.md)). Your preferences, versions and own slide models are kept in `data`.

**Graphics.** Evisto draws with Vulkan when your system has it, and with OpenGL otherwise; the About window shows which one and the graphics card. If Vulkan does not start, Evisto goes on with OpenGL by itself. To force one, start Evisto with `--renderer opengl` or `--renderer vulkan`, or set the environment variable `IMGUI_APP_RENDERER` to `opengl` or `vulkan`. With Vulkan, `evisto --gpus` gives the numbered list of the graphics cards, and `evisto --gpu radeon` starts on one of them: its number or a part of its name, which wins over the preference. On Windows, type `evisto --gpus | more` in a terminal to wait for the list. To compare their speed, run `tools\benchmark.ps1` from the folder of Evisto: the camera flies over the slides of a presentation while the frames are timed, once with each API (`-Presentation`, `-Frames` and `-Runs` change the test).

## 14. Keyboard and mouse

### Presenting

| Key | Action |
|---|---|
| **→**, **Page Down** | next step |
| **Alt+→** | next step without zooming: the widget appears, the whole slide stays in view |
| **Space** / **Ctrl+Space** | next / previous slide |
| **←**, **Page Up** | previous step |
| **↑** / **↓** | closer / further back |
| **Home**, **C** | whole talk |
| **+** / **-**, mouse wheel | zoom |
| **Shift** + wheel or **+** / **-** | zoom faster, for large presentations; release Shift to come back to normal |
| right-button drag | move the view |
| **Alt+click**, **Enter** | follow the link of a widget or of a slide |
| **Alt+Left** | back to the presentation you came from |
| **F5** / **Shift+F5** | present from the start / from here |
| **F5** | leave the full screen |
| **F11** | current widget in full screen |
| **F12** | frames per second and graphics card, at the top right |
| **Ctrl+P** | presenter screen |
| **P** / **H** / **E** | pen / highlighter / eraser on the slides |
| **F6** / **Shift+F6** | play the recording / recording window |

When a script uses the arrows or the space bar, for example in a game, **Page Up**, **Page Down**, **Home** and **F5** always stay available to run the talk.

### Creating

| Key | Action |
|---|---|
| **Ctrl+E** | creation mode |
| **F4** | properties |
| click / double-click | select / zoom in |
| **Space** | frame the selected slide |
| **Enter** | edit the text |
| **Ctrl+click**, **Shift+drag** | select several widgets |
| **Ctrl+A** | select all |
| **Ctrl+C**, **Ctrl+X**, **Ctrl+V** | copy, cut, paste |
| **Ctrl+Shift+C** | copy the slide or the widget as a picture |
| **Ctrl+D** | duplicate |
| **Delete** | delete |
| **Ctrl+G** / **Ctrl+Shift+G** | group / ungroup |
| **Shift** while rotating | steps of 15° |
| **Ctrl** while dragging | ignore the guides |
| **Ctrl+Z** / **Ctrl+Y** | undo / redo |

### Files and windows

| Key | Action |
|---|---|
| **Ctrl+N**, **Ctrl+O** | new, open |
| **Ctrl+S**, **Ctrl+Shift+S** | save, save as |
| **Ctrl+Shift+D** | duplicate with new channels: the copied outputs write `name_2`, and the copy reads its own, leaving the original alone |
| **Ctrl+F** | find and replace in titles, texts, notes and scripts; `{{channels}}` are left alone, and **Rename everywhere** appears when the search is the name of a channel |
| **Ctrl+H** | history |
| **Ctrl+L** | log |
| **Ctrl+I** | channel inspector |
| **Ctrl+K** | command palette: type a few words to reach an action, a slide, a widget or a channel |
| **Ctrl+,** | preferences |

## 15. Working with an assistant

An AI assistant which speaks **MCP**, the Model Context Protocol, can create slides in Evisto.

### Connecting it

1. In the preferences (**Ctrl+,**), tick **Let an assistant drive Evisto**.
2. Click **Copy the settings**, and paste them into the MCP settings of your assistant.
3. Restart the assistant, then ask: *"Make a five-slide presentation about the water cycle in Evisto."*

The text copied looks like this, with the folder of your own copy of Evisto:

```json
{
  "mcpServers": {
    "evisto": {
      "command": "C:/Evisto/evisto.exe",
      "args": ["--mcp"]
    }
  }
}
```

### Requests

| Ask for... | For example |
|---|---|
| a presentation | *"Turn this report into ten slides, with speaker notes."* |
| a change | *"Make slide 3 lighter, and put the figures in a chart."* |
| a check | *"Look at every slide and fix the texts that overflow."* |
| a move | *"Show the slide about the budget."* |
| a live dashboard | *"Keep the server figures up to date, and show me the alert if there is one."* |
| a ready-made slide | *"Add a kanban after slide 2."* |
| an export | *"Write the talk as a PDF on my desktop."* |

You stay in charge: each change is a step you can undo with **Ctrl+Z**, locked slides stay as they are, and a presentation with unsaved changes is never replaced. The Python scripts an assistant writes wait until you have read and allowed them.

### A dashboard that updates itself

![A dashboard turns red, then goes back to normal](images/dashboard.gif)

A text such as `{{cpu}}` shows a value by its name, and the **Shown if** condition of a widget, such as `cpu >= 90`, makes an alert appear. Your assistant can change these values at any time: the slide follows at once, even full screen.

Your own programs can too, with a single command:

```
evisto --set cpu=93 memory=61 "note=Backup finished"
```

Give the full path of `evisto.exe` if its folder is not in your `PATH`. Run the command from a scheduled task or a script, as often as you like. The values last until the presentation is closed.

Open the `dashboard` example from the **Help** menu to try it.

A program can do everything an assistant does, without any AI: create slides, move the view, read the answers of a form. [Driving Evisto from outside](MCP.en.md) explains how, with examples ready to run.

## Channel-controlled sound

The **Speaker** in Media plays an audio file on a rising trigger, or loops it while enabled. Tone and MIDI note modes sustain a waveform while enabled; note 0 is silence. The volume input accepts 0–100%. The **View > Media library** window has Sounds and Images tabs. Add files, audition sounds, preview images, insert them into a slide or remove them from the library. The Speaker and Image file selectors open the same window and replace the selected widget resource. Files used in a project are copied into its assets. Mixers write volume channels; a formula `a*b/100` combines a strip and master level. The **audio** example contains a piano, mixer, tone and sampler. The current native sound playback uses the Windows audio backend.

## Audio and MIDI routing

The Audio category includes a file player, polyphonic synth, buzzer, mixer, amplifier, distortion pedal, echo, delay, reverb, chorus, three-band equalizer, WAV recorder, live audio input and speaker. Small circles carry control values, diamonds carry MIDI events, squares carry stereo audio. A wire only joins ports of the same type. Play the piano with the mouse or the keys A W S E D F T G Y H U J K; several keys can sound together. A MIDI connection can receive and send the event bus, and a synth receives note on/off, velocity, sustain and pitch bend. Audio inputs are summed in the mixer with its strip and master faders. Amplifier gain is in dB; distortion has drive and wet mix; delay adds a delayed copy and echo adds feedback. Reverb controls decay time and mix, chorus controls modulation rate, depth and mix, and the equalizer adjusts bass, midrange and treble in dB (250 Hz and 4 kHz crossovers). Disabling an effect bypasses it. The synthesizer also has a **Wavetable** wave: in its patch, `table=0` to `table=4` slides from a sine to a rounded wave, a sawtooth, a square and a vowel like tone, and `morph=2` makes the low frequency oscillator sweep that position. The **SoundFont** widget plays the instruments of an `.sf2` file: choose the file, copied beside the presentation, then the instrument. The sampler plays a sound file at the pitch of the notes it receives: give the **original note** of the file, and tick the loop to hold the sound as long as the key is down. The **MIDI quantize** block puts the notes played on the beat, and **MIDI learn** lets the first controller you move drive a channel. To mix two MIDI sources, give them the same bus. The phaser sweeps notches through the spectrum (rate, depth, mix); the de-esser turns down the hissing above its frequency when it passes the threshold; convolution gives the sound the response of a room or a cabinet, taken from a sound file of 4 seconds at most. The Mirror connections option in widget properties places inputs on the right and outputs on the left. Speaker bus mode plays its input and may publish a pass-through. Each speaker can select its own output device; speakers assigned to the same device are mixed together. The offline export mixes all speakers. The audio sample demonstrates both routes.

The **audio player** shows the waveform of the file and the part played. Its **Speed** goes from 0.25 to 4 (the pitch follows), set by hand or by a channel; a **Position channel (%)** makes playback jump when it changes.

Under each strip of the **mixer**, the pan cursor places the sound left or right, **M** mutes the strip and **S** leaves only the soloed strips. These are the channels `name_pan` (-100 to 100), `name_mute` and `name_solo`, where `name` is the channel of the strip. Example: last slide of `samples/audio`.

For a speaker or an audio input, **Channels** picks stereo, left, right or mono; an input set to a single channel is heard on both sides. The speaker shows the **Estimated latency** while it plays, and the **Audio buffer** preference shortens it (at the risk of crackles) or lengthens it. An unplugged device is picked up again when it comes back.

The WAV recorder captures an audio bus while its record channel is high and passes the signal to its output. Choose the output file in the properties before recording. Audio is written directly to disk (stereo PCM, 16-bit, 44.1 kHz) without a time limit; above 4 GiB the header uses RF64. Switching the channel off updates the WAV header and pauses recording. Switching it on resumes the same file. Choose a new file to start another recording. The destination must be selected again after the audio engine is reset. The speaker file, tone and MIDI modes also use the portable audio graph. The routed audio engine uses miniaudio at 44.1 kHz on Windows, Linux and macOS. The Audio Input widget selects a microphone or audio interface and publishes stereo samples to an audio bus. Connect the input explicitly in its properties after opening the project, then control its gate and volume through channels. Live capture is disabled during offline video export. WAV, MP3 and FLAC use the portable decoder; additional formats use Media Foundation on Windows or GStreamer codecs on Linux and macOS.

### Markdown formatting

The Markdown editor includes buttons for bold, italic, strikethrough, inline code, headings, lists, task lists, quotes, links, code blocks and horizontal rules; the ▦ button inserts a table whose columns and rows you pick. They act on the selection or the current line and share the editor undo history.

### Visual algorithms

**Algorithm** widgets (Start, End, Assignment, Condition, Loop, End loop, Run control) form a program on a slide. Give each block a unique name within its program and specify the next block names (true and false for branches). Operands accept a number, a local variable or a channel prefixed with `$`. Assignments can publish their result to a channel. Reset, step, resume, pause and inspect variables from the Start block. See the `algorithms` sample.

The Run control targets the Start node and offers start/stop, reset and single stepping. End loop returns to the Loop node to test its condition again. Coloured arrows show execution flow.

In creation mode, drag between the square execution ports. Conditions and loops have True and False outputs. Data ports read the left and right channels and publish assignment results to other compatible widgets, such as an LED. Function, Call and Return support an optional argument, parameter and return value; program variables are shared across calls. The run control provides step, slow, normal and instant modes. Instant mode limits instructions per frame to remain responsive.

Delay and Wait for event suspend the flow while keeping the presentation responsive. For uses an initial value, an inclusive end and a step. Repeat until tests the condition after the body: connect False to the body start and True to the following block. Break and Continue target a loop. List, Append and Set list item use zero-based indexes. Expressions accept, for example, `2*(x+1)`, `sqrt(x)`, `sin(pi/2)`, `min(a,b)`, `list[0]`, `len(list)` and `$channel`. Breakpoints pause before a node; the execution history displays recorded numeric values without changing channels. Build a reusable function library by selecting a complete function group and exporting it as an `.evw` widget; select a node of the destination program before importing the group, where its internal links are retained and conflicting names are renamed.

#### Flowcharts

The **Flowchart** category of the library has the standard shapes: **Start** and **End** as ovals, **Assignment** as a rectangle, **Condition** as a diamond, **Input** and **Output** as parallelograms. Wire the bottom of a box to the top of the next one; the **False** output of a condition leaves from the side, and a wire going back up draws the loop.

A flowchart runs like an algorithm: add **Run control** to follow it step by step. **Input** puts into a variable a value typed or read from a channel; **Output** writes a result to a channel. The **Flowchart shapes** box of the properties changes how an existing block is drawn.

#### Grafcet

The **Grafcet** category has the **Initial step**, the **Step**, the **Transition** and the **Action**. Wire step, transition, step, from top to bottom, and an action to the side of its step.

A transition fires when every step before it is active, after the delay asked for, and its **Receptivity** is true: an expression on the channels, such as `start && !stop` or `level > 80`. Several steps after a transition open simultaneous branches (double bar), and the next transition waits for all of them. Several transitions after a step offer a choice.

An action writes to its channel while the step is active, or sets or resets it. The active step is green, and its channel `program.step` is 1. A grafcet runs by itself; add **Run control**, of the same program, to stop and reset it.

### Project management

The **Gantt** and **Kanban** widgets share the tasks of a project saved in the presentation. Create a project in their properties, then add tasks or groups from either view. Double-click a task to edit its owner, dates, progress, predecessors and other properties. The wheel scrolls a list or a board which overflows and zooms the view otherwise; Shift+wheel scrolls the Gantt chart through time and Ctrl+wheel always zooms. Kanban supports drag and drop between columns and grouping by status, owner, priority or group. The list beside it adds swimlanes by owner, priority or group: dropping a task in another lane changes that value too. In Gantt, drag or resize a bar, save a baseline, or drag a predecessor task name onto its successor to create a dependency. Finish-to-start dependencies are checked and recalculated in automatic mode. Both views share selection and edits. The `<prefix>_progress`, `_remaining`, `_late`, `_work` and `_milestones` channels feed instruments and scripts. The `project-management` sample includes a dashboard, planning view, Kanban board and group review. The colour of the bar of a group is set in its properties (**Colour**, **Default** to go back to the original one).

## Applications

Evisto can be used as a true application environment.

A slide can be used as a program of its own. **Applications > Configure...** gives it a name, chooses the slide and says whether it opens with the presentation. Each application opens in a tab, beside the **Presentation** tab. A tab shows the widgets of its slide alone, without the slide around them, and works as during a talk: nothing of the design can be changed there. When a Gantt chart, a Kanban board, a script or a form is the only widget of the slide, it fills the tab. What is entered in a tab does not change the presentation: the first save asks for another file, `<name>-data.evo`, a full copy which remembers its presentation and receives the following saves. It opens on any computer; when the presentation was changed after it, it shows the changed presentation with its own data (script data, poll votes, projects). The widgets of different tabs stay linked by their channels, and the scripts of the open tabs keep running while another is shown. With **Open in application mode**, the presentation opens on its tabs alone, without the **Presentation** tab; **Applications > Normal mode** gives the design back. The **Anchors** of a widget (its behaviour properties) lay the slide out in its tab: a side keeps its distance to that side, two opposite sides stretch the widget, none keeps it centred. A free slide of the shape of the tab is the easiest start. A slide serves one application only. The `project-management` example declares two.

![A project planning open in an application tab](images/application-tabs.png)

![The same tasks on the Kanban board](images/application-board.png)


**Applications > Models** opens the delivered applications (`applications` folder). `project-management`: a Planning and a Board sharing one project, whose buttons, lists and search are widgets of the slide. To do the same, remove the trimmings of a Gantt or Kanban (`"chrome": false`) and give it a prefix (`"commands": "plan"`): it then follows the channels `plan_scale`, `plan_filter`, `plan_search`, `plan_group`, `plan_lanes` and the buttons `plan_add_task`, `plan_add_group`, `plan_edit`, `plan_baseline`, `plan_settings`.

**Fixed size** keeps anchored widgets at the same size on screen: a larger window gives room to the stretched ones instead of bigger buttons.

A text written `@KEY` (label, choice, application name) is shown in the language chosen for the texts, by default the one of the interface (see `translations`). A **button** with an **Icon** (`add`, `group`, `edit`, `delete`, `flag`, `settings`) is drawn flat. To delete a task or a group, click its name then **Delete** (prefix `_delete`); with nothing selected, the filtered group goes. The tasks of a deleted group are kept.

The presentation carries its translations: `"translations": {"fr-fr": {"APP_BOARD": "Tableau"}}`; a missing key takes the English of the presentation, then the `lang` files.

**Radio** buttons can also be a drop-down list (`"style": "combo"`) or a button which opens a selection window (`"style": "window"`).

**Text** and **Form** widgets have a **Translations** button: **Translate** replaces the text with a `@…` key, then each language is typed in the same window.

When the presentation carries several languages, a list at the right of the shortcut bar (or of the tabs) picks the one of the texts shown.

The languages of a presentation are declared in its properties (**Translations**); the window of the widgets and the list of the bar offer those only, and the file keeps only the translations typed.

In application mode, a **Zoom** list next to the language one sets the display size: a value of the list, or one typed from 10 to 400 % (Enter to apply). With **Fixed size**, making the window smaller no longer shrinks the widgets: what does not fit is cut off.

An **Action** link `lang:fr-fr` chooses the language of the texts; `lang:fr-fr|plan.evo` then opens that presentation.

## Generative pictures

The **Generative** widget draws a picture computed by a rule, with no file: fractal (Julia set), noise, Truchet tiling, particles, reaction-diffusion or plant (L-system). **Parameter A** and **Parameter B** change it, set by hand or by a channel (a slider, a sensor, a script); **Full scale** is the channel value that stands for 1. **Speed** 0 freezes the picture. For fractal, noise and reaction-diffusion, **Combined with** adds a second engine (noise, fractal or relief): **Operation** mixes it, multiplies by it, takes the difference or distorts the first picture, and **Strength** (0 to 1, or a channel) sets how much.

A picture given a **Picture name** (**Pass name** for a shader) can be used elsewhere as `gen:name`: an Image widget offers it under **Generated picture**, and scripts read it as a file (`ui.image("gen:name")`, images of `ui.shader` and `ui.mesh`). It follows the settings of its widget, even on another slide.

Channels can also take over **Detail** (1 to 10), **Speed** (0 to 10), **Seed** and the colours (a text `#RRGGBB`, or a hue from 0 to 1). The **Output** channel receives a measure of the picture from 0 to 1: mean brightness (fractal, noise, reaction-diffusion), share of turned tiles, share of particle paths inside the frame, or width of the plant.

**Landscape (2.5D)** draws mountains, a valley or a canyon in perspective, still (**Speed** 0) or flown over. **Parameter A** becomes **Relief**, **B** **Water**; **Altitude**, **Heading** and **Fog** set the camera and the air, each able to follow a channel. The colours are those of the low ground, the high ground and the sky. The **Data** channel receives an array of 64 heights from 0 to 1 across the view, for scripts and other widgets (the middle row for fractal, noise and reaction-diffusion).

**Frame rate**, in the library (*Instruments*), shows the frames per second of the display; a **Channel** gives the value to scripts and other widgets.

A **Camera** widget can show another slide instead: choose it as **Source**. The slide keeps running and is seen live; during the talk, a click on a switch seen there toggles it. See *Examples*, *Caméra de quai*.

The **Shader (GPU)** kind of the generative widget runs a fragment shader: a GLSL function `vec4 shade(vec2 uv)`, edited in the properties. It reads `param[0]` (time, width, height, seed), `param[1]` (parameter A, parameter B, detail) and `param[2]` to `param[4]` (the three colors). A shader saved in a presentation runs only once its scripts are trusted. See *Examples*, *Shaders*.

### 3D solid

The **3D solid** kind draws a cube, a sphere, a torus or a relief in perspective.

![Cube, sphere, torus and relief](images/solids.png)

| Property | Effect |
|---|---|
| **Shape** | the solid |
| **Turn**, **Tilt**, **Distance** | place the camera around it; each can follow a channel |
| **Speed** | keeps the solid turning; 0 stops it |
| **Camera** | orbit, isometric or first person |
| **Camera path** | takes the place of the camera; one step per line |
| **Along the path** | from 0 to 1, by hand or by a channel |
| **Smoothing** | softens the moves along the path |
| **Image** | laid on the solid |
| **Code** | its own shader; see [the shader of a solid](PYTHON-API.en.md#its-own-shader) |

During the talk, click on the solid, then:

| Camera | Drag | Right button | Wheel | Keys |
|---|---|---|---|---|
| Orbit | turns | pans | zooms | |
| Isometric | pans | pans | zooms | left and right arrows: a quarter turn |
| First person | looks around | looks around | | arrows or WASD: move |

A step of a camera path is a place `x y z`, followed if wanted by the point looked at. This one goes from the front to above, looking at the centre:

```
0 1 -6   0 0 0
6 2 0    0 0 0
0 4 6    0 0 0
```

Scripts draw solids with [`ui.mesh` and `ui.scene3d`](PYTHON-API.en.md#3d-solids).

### Graphics card

On a computer with two graphics cards, **Preferences > General > Graphics card** picks the one Evisto uses with Vulkan (the most capable by default), from the next start. With several cards, **Test** measures the pictures per second of each.
