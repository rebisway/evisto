# A network of ideas: the guide

A presentation that is a network: four hubs, each with its satellites, and arrows between them. It shows the **star layout**, with its centres and its links between slides. Each hub also tells, in a few words, a part of what Evisto can do.

![A network of ideas: the guide](guide-title.png)

## Before you start

Open the example in Evisto and move through the slides with the arrow keys, or click a slide. **C** shows the whole talk.

## 1. The network

![The network](guide-overview.png)

**What you see.** Four hubs, *Create*, *Present*, *Share* and *Automate*, each with its satellites, which are the main features of Evisto. Dashed yellow arrows link slides of different hubs: for example *Shapes and drawings* leads to *Slides on a canvas*.

**Try.** Press **C** to see the whole network. Click a hub to frame it and its satellites. With **→** and **←**, walk through the talk hub after hub: first *Create* and its four slides, then *Present*, and so on.

**How it is made.**

- The layout of the presentation is **Star**.
- A slide with the **Centre** property ticked is a hub. The slides that follow it, up to the next centre, are placed around it.
- The links between hubs are drawn by the layout itself.

## 2. Links between slides

![Links between slides](guide-satellite.png)

**What you see.** A satellite is a simple slide: a title and a sentence (*Part of the Create star*), with nothing else.

**Try.** The dashed arrows are **links between slides**: each has a colour, a width, a dash, a bend and a head at each end (here one or two triangles). In creation mode, select a slide and press **Link to another slide...** in its properties, then click the target slide.

**How it is made.** In the file, a slide has `links`: a list of `{"to": number of the slide, "bend": ..., "color": ..., "dash": "dashed", "head_end": "triangle"}`. They show how ideas call each other, without any order.

## Ideas to change

- Mark another slide as a centre: it becomes a hub, and takes the slides that follow it.
- Add a link between two satellites, with a bend of your choice.
- Try the **Tree** or **Spiral** layout with the same slides.
