# Shapes and drawings: the guide

The tools to draw in Evisto, with no script: the shape library, strokes, text in shapes, free shapes, connectors, combined shapes, and SVG and DXF drawings that you can even split into shapes.

![Shapes and drawings: the guide](guide-title.png)

## Before you start

Open the example in Evisto and move through the slides with the arrow keys, or click a slide. **C** shows the whole talk.

## The library

![The library](guide-title.png)

**What you see.** The twenty-five shapes of the library, each with its name.

**Try.** In creation mode (**Ctrl+E**), press **+ Shape** to open the library and add a shape to a slide. The proportions of most shapes (the point of a star, the corner of a rectangle) can be changed in their properties.

**How it is made.** A **shape widget** has a kind (`rectangle`, `ellipse`, `star`...), a fill, a stroke and, if you want, a text.

## 1. Strokes

![Strokes](guide-strokes.png)

Solid, dashed or dotted, thin or thick. The dashes follow the **width of the stroke**, and join up around closed shapes: look at the star. Dash, width and colour are properties of every shape.

## 2. Text in shapes

![Text in shapes](guide-text.png)

**What you see.** A small flowchart: an idea, a box, a question, a loop and an answer.

**Try.** Walk through it with the arrow keys: each box is a step of the talk. The text of a shape is centred and wrapped, and the shape can be of any kind: an ellipse, a diamond, a cloud.

## 3. Free shapes

![Free shapes](guide-free.png)

**What you see.** Three tools that draw all the other shapes: the **polygon**, the **curve** and the **pen**.

**Try.** With **+ Shape**, choose one of them. Click to place the points, double-click to finish. Tick **Edit the points** to move one, add one (click between two points) or remove it (**Delete**). A polygon, a star or an ellipse can be **converted to points** too.

## 4. Connectors and heads

![Connectors and heads](guide-connectors.png)

**What you see.** A diagram whose lines follow the boxes, and six kinds of arrow heads.

**Try.** In creation mode, move a box: its lines follow. To make a connector, choose **+ Shape**, then *Connector*, and drag from one widget to another. Drag an end near the middle of a side to attach it there. The heads (triangle, stealth, open, circle, diamond, bar) are in the properties of the line.

## 5. Combined shapes

![Combined shapes](guide-combined.png)

**What you see.** Six results of combining closed shapes: union, difference, intersection, exclusion, offset and holes.

**Try.** Select several closed shapes, right-click, and choose **Combine the shapes**: the result is one free shape, with holes when there are some. **Offset the outline**, in the properties, grows or shrinks a shape: it gave the star on the right of the second row.

## 6. SVG drawings

![SVG drawings](guide-svg.png)

**What you see.** A night landscape with a rocket, from an SVG file.

**Try.** Zoom in on the windows of the rocket: the drawing stays sharp at any size, with its colours and gradients.

**How it is made.** A **drawing widget** (**+ SVG/DXF**) refers to a file of the `assets` folder, here `assets/night.svg`. The whole picture is one element.

## 7. One colour

![One colour](guide-colour.png)

One file, three looks. The property **One colour** (`tint`) replaces all the colours of a drawing; its holes remain. A black drawing turns white at once: it would not be seen on a dark slide.

## 8. DXF plans

![DXF plans](guide-dxf.png)

**What you see.** The plan of a flange: the layers with their colours and dashed lines, the centre lines, the hatches, a block and its texts.

**How it is made.** A DXF file from a CAD program is read the same way as an SVG. *Thin lines* sets the width of the strokes. In the light theme, white turns dark.

## 9. Split into shapes

![Split into shapes](guide-split.png)

This rocket was an SVG: **Split into shapes** (right click) made one free shape of each of its parts. Now each part can be moved, recoloured, or have its points edited.

## 10. Moving around

![Moving around](guide-moving.png)

A reminder of the keys of the talk: **↑** closer (whole talk, slide, element), **↓** back one level at a time, **→** next step, **←** previous step, **C** the whole talk, centred again.

## Ideas to change

- Draw your own diagram with **+ Shape**: three boxes and two connectors.
- Open the `rocket.svg` drawing, split it into shapes and recolour the flame.
- Combine two shapes into one logo.
