# Signals: the guide

This example shows what a few lines of Python can do in a slide. Two function generators feed a multiplexer, which chooses what reaches an oscilloscope: design signals, mix them, then look at the result as you would on a bench. Everything runs live: move a slider, and the next slides follow.

![The signals](guide-signals-title.png)

## Before you start

1. Allow the scripts when Evisto asks. They are plain Python, and you can read them in the **Python scripts** window (**Edit** menu).
2. Leave creation mode with **Ctrl+E**, so that a click uses the controls instead of selecting them.
3. Move with the arrow keys, or click a slide. **C** shows the whole talk.
4. Visit the two generators and the multiplexer before the oscilloscope: each one publishes its signal when it is on screen.

Each slide carries a short note under its controls. This guide goes further: what you see, what to try, and how each script works.

## The map

| Slide | What it is |
|---|---|
| Generator 1 | a signal you design: 440 Hz at first |
| Generator 2 | the same generator, at 660 Hz |
| Multiplexer | chooses what goes to each input of the oscilloscope |
| Oscilloscope | draws the two outputs, with a trigger |

The slides follow the path of the signal. They do not know each other: they meet in one place, `ui.shared`.

## How the slides talk to each other

Every script has its own variables, which the other scripts cannot see. `ui.shared` is the exception: a dictionary that all the scripts of the presentation read and write. Each stage puts its function there, and the next one picks it up:

```python
ui.shared.setdefault("generators", {})[1] = signal   # Generator 1 (2 for Generator 2)
ui.shared["signal"] = signal                          # the multiplexer, for the oscilloscope
signal = ui.shared.get("signal")                      # the oscilloscope
```

A function stays available once its slide has been on screen, so you can visit the slides in any order after the first round.

## 1. Generator 1 and Generator 2

![Generator 1](guide-generator.png)

**What you see.** One channel with a wave (sine, square, triangle, sawtooth), a frequency, a voltage, a phase and some noise. The canvas draws three periods.

**Try.** Choose a square wave and raise the noise. Press **Listen**: the generator plays the note. On *Generator 2*, change the frequency: the multiplexer and the oscilloscope follow.

**The script.** The two slides run the same code, with other settings.

- `c` is a dictionary of the settings; the sliders change it directly.
- `shape(wave, turns)` returns a value between -1 and 1 after a number of turns of the wave.
- `signal(t)` gives the voltage at time `t`, in seconds.
- `draw` registers the function: `ui.shared.setdefault("generators", {})[1] = signal`.
- `ui.begin_canvas(...)`, `ui.polyline(...)`, `ui.end_canvas()` draw the curve in its own coordinates, volts and periods, not pixels.
- `ui.beep(frequency, seconds, volume, wave)` plays the sound.

## 2. Multiplexer

![Multiplexer](guide-multiplexer.png)

**What you see.** Two outputs. Each takes a **source**: *Generator 1*, *Generator 2*, their sum, their difference or their product, and a **gain**. The canvas shows the first five milliseconds of each output.

**Try.**

- Choose `1 + 2` for output 1: two notes played together, and a beat.
- Choose `1 x 2` for output 2: the product is an *amplitude modulation*, the way a radio carries a voice.
- Set a gain of -1: the signal is upside down.

**The script.**

- `outputs` holds the source and the gain of each output.
- `value(source, t, a, b)` picks one of the five results from the two voltages `x` and `y`: `(x, y, x + y, x - y, x * y)[source]`.
- `signal(channel, t)` is what the oscilloscope will call. It reads the generators in `ui.shared`, then applies the gain. Without both generators, it answers 0 and the slide says so.
- The scale of the canvas follows the largest voltage, so that a product never leaves the screen.

## 3. Oscilloscope

![Oscilloscope](guide-scope.png)

**What you see.** The two outputs on a screen with ten divisions across and eight high, and a table of measures: peak to peak, RMS and mean.

**Try.**

- Untick **Trigger**: the trace drifts, as on a real instrument without synchronization.
- Choose **ms/div** 0.1 to look at a few periods, 5 to see dozens.
- With the two generators as outputs (440 and 660 Hz), choose **X-Y**: a Lissajous figure (the ratio is 2 to 3).

![X-Y mode](guide-lissajous.png)

**The script.**

- `signal = ui.shared.get("signal")` finds the function of the multiplexer. Without it, the screen says "No signal".
- The **trigger** is `rising_edge(signal, start, length, level)`: it looks for the first moment when channel 1 rises through the **Level**, and starts the sweep there. This is why the wave stands still.
- `sweep` holds 401 samples per channel, computed at each frame from the start found: `signal(k, start + width * i / POINTS)`.
- `glow(ui, points, color)` draws each trace twice, a wide faint line under a thin bright one, for the phosphor look.
- The table is one call: `ui.table("measures", headers, rows)`.

## Ideas to change

- Add a source to the multiplexer: `x * x`, or the larger of the two voltages.
- Add a third generator, and a third number in `ui.shared["generators"]`.
- Add a new wave to `shape`: a pulse, or a wave drawn from a few harmonics.
- Copy a script into your own slides and make it yours.

To write your own, read the **Python scripts tutorial** and the **Python API reference** that come with Evisto (the `docs` folder).
