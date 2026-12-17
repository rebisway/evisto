# Signals: the guide

This example shows what a few lines of Python can do in a slide. A function generator feeds an oscilloscope: design two signals, then look at them as you would on a bench. Everything runs live: move a slider, and the other slide follows.

![The signals](guide-signals-title.png)

## Before you start

1. Allow the scripts when Evisto asks. They are plain Python, and you can read them in the **Python scripts** window (**Edit** menu).
2. Leave creation mode with **Ctrl+E**, so that a click uses the controls instead of selecting them.
3. Move with the arrow keys, or click a slide. **C** shows the whole talk.

Each slide carries a short note under its controls. This guide goes further: what you see, what to try, and how each script works.

## How the two slides talk to each other

Every script has its own variables, which the other scripts cannot see. `ui.shared` is the exception: a dictionary that all the scripts of the presentation read and write. The generator puts its function there, and the oscilloscope picks it up:

```python
ui.shared["signal"] = signal            # in the generator
signal = ui.shared.get("signal")        # in the oscilloscope
```

Both slides can be on screen in turn, in any order: the function stays available once the generator has run.

## 1. Function generator

![Function generator](guide-generator.png)

**What you see.** Two channels. Each has a wave (sine, square, triangle, sawtooth), a frequency, a voltage, a phase and some noise. The canvas draws two periods of each.

**Try.** Choose a square wave and raise the noise. Press **Listen**: the generator plays the note.

**The script.**

- `channels` is a list of two dictionaries, one per channel; the sliders change them directly.
- `shape(wave, turns)` returns a value between -1 and 1 after a number of turns of the wave.
- `signal(channel, t)` gives the voltage of a channel at time `t`, in seconds.
- `draw` ends by publishing the function: `ui.shared["signal"] = signal`. The oscilloscope will call it.
- `ui.begin_canvas(...)`, `ui.polyline(...)`, `ui.end_canvas()` draw the curves in their own coordinates, in volts and in periods, not in pixels.
- `ui.beep(frequency, seconds, volume, wave)` plays the sound.

## 2. Oscilloscope

![Oscilloscope](guide-scope.png)

**What you see.** The two channels on a screen with ten divisions across and eight high, and a table of measures: peak to peak, RMS and mean.

**Try.**

- Untick **Trigger**: the trace drifts, as on a real instrument without synchronization.
- Choose **ms/div** 0.1 to look at a few periods, 5 to see dozens.
- Choose **X-Y** with 440 and 660 Hz: a Lissajous figure (the ratio is 2 to 3).

![X-Y mode](guide-lissajous.png)

**The script.**

- `signal = ui.shared.get("signal")` finds the function of the generator. Without it, the screen says "No signal".
- The **trigger** is `rising_edge(signal, start, length, level)`: it looks for the first moment when channel 1 rises through the **Level**, and starts the sweep there. This is why the wave stands still.
- `sweep` holds 401 samples per channel, computed at each frame from the start found: `signal(k, start + width * i / POINTS)`.
- `glow(ui, points, color)` draws each trace twice, a wide faint line under a thin bright one, for the phosphor look.
- The table is one call: `ui.table("measures", headers, rows)`.

## Ideas to change

- Make the generator add its two channels, or multiply them, and publish a third channel for the oscilloscope.
- Add a new wave to `shape`: a pulse, or a wave drawn from a few harmonics.
- Add a third channel to the oscilloscope, with its own colour.
- Copy a script into your own slides and make it yours.

To write your own, read the **Python scripts tutorial** and the **Python API reference** that come with Evisto (the `docs` folder).
