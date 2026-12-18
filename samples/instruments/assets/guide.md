# Instruments: the guide

Dials, displays, a thermometer, bars, LEDs and a multimeter, drawn by Evisto and sharp at every zoom. Each one shows a value: a fixed one, the field of a form, or a value written by a script. The example goes from the first to the last.

![Instruments: the guide](guide-title.png)

## Before you start

Leave the creation mode with **Ctrl+E**, so that a click moves the sliders of the form instead of selecting them. Move from slide to slide with **→**. The third slide runs a script: allow the scripts when Evisto asks.

## 1. The seven instruments

**What you see.** A dial with a needle, a ring gauge, a thermometer, a digital display, a bar graph, three LEDs and a multimeter.

**How it is made.** Each one is an **Instrument** widget (**+ Widget > Instrument**), with its **Kind** chosen in its properties. Here they have no channel: each one shows its **Fixed value**.

- **Minimum** and **Maximum** set the scale, **Decimals** and **Unit** the figure, **Label** its name.
- **Warning from** and **Alarm from** colour the scale orange, then red, and the needle or the bar takes that colour once it gets there. On the *Tank* bar the alarm is lower than the warning: the zones then watch a value that falls.
- A LED is lit when its value is above **Lit above**, 0.5 by default.

## 2. Driven by a form

![Driven by a form](guide-form.png)

**What you see.** A form on the left, instruments on the right that follow it.

**Try.** Move the *Speed* slider: the dial and the display in miles move together. Untick *Pump*: the LED goes out. Bring *Tank* under 25, then under 10.

**How it is made.** Not a line of code.

- Each field of the form has a name: `speed`, `temperature`, `tank`, `pump`.
- Each instrument gives one of these names in its **Channel**: it shows that value. Two instruments can read the same channel.
- The display in miles reads `speed` too, with **Multiply by** `0.621371`: the value of a channel can be converted before it is shown.

## 3. Driven by a script

![Driven by a script](guide-script.png)

**What you see.** A simulated engine: its speed, its oil pressure, its coolant, its battery, and an *Overheat* LED.

**How it is made.** The script, at the top of the slide, writes five values in `ui.shared`:

```python
ui.shared["rpm"] = rpm
ui.shared["coolant"] = coolant
ui.shared["overheat"] = coolant > 93
```

The instruments read them by these names, in their **Channel**. A value `True` or `False` counts as 1 or 0: the *Overheat* LED lights up with `overheat`.

## Ideas to change

- Change the colours of an instrument: **Colour** for the texts and the scale, **Needle and bar** for the value.
- Give the dial an alarm for low values: an **Alarm from** lower than the **Warning from**.
- Replace the simulation by real measures: a script that reads a sensor, a file or the network, and writes its values in `ui.shared`.
