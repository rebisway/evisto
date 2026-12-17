# Heating: the guide

This example shows what a few lines of Python can do in a slide. A room is heated and simulated block by block, from the thermostat to the recorder. Everything runs live: change a setting on one slide, and the others follow.

![The heating loop](guide-heating-title.png)

## Before you start

1. Allow the scripts when Evisto asks. They are plain Python, and you can read them in the **Python scripts** window (**Edit** menu).
2. Leave creation mode with **Ctrl+E**, so that a click uses the controls instead of selecting them.
3. Move with the arrow keys, or click a slide. **C** shows the whole talk.

Each slide carries a short note under its controls. This guide goes further: what you see, what to try, and how each script works.

## The map

| Slide | What it is |
|---|---|
| A heated room | the whole loop at a glance |
| Schedule | the temperature asked for, and the clock |
| Controller | decides the command of the heater |
| Heater | turns the command into heat |
| Room | warms up, loses heat, and sends its temperature back |
| Recorder | writes everything down |

The blocks are slides, but they are also **one program**: the heater is warmed by the command of the controller, one slide earlier. They do not know each other. They meet in one place, `ui.shared`.

## How the slides talk to each other

Every script has its own variables, which the other scripts cannot see. `ui.shared` is the exception: a dictionary that all the scripts of the presentation read and write. It is how the five blocks of the loop share their numbers.

Two ideas make the loop work:

- **A shared state.** The slide *Schedule* creates a dictionary `sim` in `ui.shared`. It holds the signals of the loop: time `t`, `target`, `error`, `command`, `heat`, `temp`, `outside`, `energy`. Every block reads and writes it.
- **Blocks that register a step.** Each block defines `step(s, dt)`, which receives the signals `s` and a duration `dt` (one minute), and registers it:

  ```python
  ui.shared.setdefault("blocks", {})["controller"] = step
  ```

  The clock, in *Schedule*, calls the steps in the order *schedule, controller, heater, room, recorder*, once per simulated minute. The call is made from `draw` of every slide, so the simulation goes on whichever slide is on screen.

The numbers on the wires of *A heated room* are **fields**: `{{sim.temp:.1f|–}} °C` in a text shows the value of `sim.temp` with one decimal, or a dash while there is none.

## 1. A heated room

![The loop](guide-loop.png)

**What you see.** The loop of a thermostat: the *Schedule* sets the temperature asked for; the *Controller* compares it with the room (the circle with a minus sign) and decides a command in per cent; the *Heater* turns it into kilowatts; the *Room* warms up and loses heat to the *Outside*; the *Recorder* writes everything down. The room's temperature goes back to the controller: it is a **closed loop**.

This slide has no script. It is shapes and connectors, with text fields in place of fixed numbers. The values change while the simulation runs, wherever you look at it from.

## 2. Schedule

![Schedule](guide-schedule.png)

**What you see.** The temperature asked for during one day: **Day** between the hours **From** and **To**, **Night** the rest of the time. The yellow dot is the clock.

**Try.** Raise **Hours per second** to 4 to watch a day go by in six seconds, or set it to 0 to freeze the world. **Start again** puts the clock and the signals back to their first values.

**The script.**

- It creates `ui.shared["sim"]` from the `START` dictionary, and holds the **clock** of everybody.
- `advance(ui)` is published for the other slides. It adds the real time elapsed (at most 0.1 s, so a pause does not make a jump) multiplied by the speed, then runs as many steps of one minute as are due. All the slides call it at each frame; the first call does the work, the others find nothing left to do.
- `step(s, dt)` of this block advances the time and chooses `s["target"]`.

## 3. Controller

![Controller](guide-controller.png)

**What you see.** A **PID** controller, the most common in industry. It looks at the error, the gap between the temperature asked for and the one measured, and sets the heater from 0 to 100 %.

- **P** reacts to the error now: the command is proportional to it.
- **I** reacts to the past: it adds up the error, and removes what is left once the room is near the target.
- **D** reacts to the trend: it brakes when the temperature rises fast.

The chart shows the error over the last 600 minutes.

**Try.**

- Set **I** to 0: the room never quite reaches the target.
- Raise **P** to 100: the heater reacts more sharply to the same gap.
- Choose **On-off**: an old thermostat. The temperature swings around the target within the **Band**.

![On-off controller](guide-onoff.png)

**The script.**

- `step(s, dt)` computes `e = target - temp`, then either the on-off rule or the PID:
  `command = kp * e + total + ki * e * dt - kd * slope`.
- `total` is the memory of the integral. It stops growing when the command is out of 0 to 100 (*anti-windup*), else the controller would keep a debt it cannot pay.
- `errors` is a `deque(maxlen=600)`: the last 600 minutes, nothing more.
- `ui.radio`, `ui.slider`, `ui.progress` and `ui.begin_chart` / `ui.shade` / `ui.line` build the panel.

## 4. Heater

![Heater](guide-heater.png)

**What you see.** A radiator that turns red as it gives heat, with warm air rising.

**Try.** Lower the **Power** to 2 kW: on a cold morning the command stays at 100 % and the room never catches up. Raise **Warm-up** to 60 minutes: the heater answers slowly, and the room follows late.

**The script.**

- `wanted = power * command / 100` is what the heater is asked for.
- `heat += (wanted - heat) * (1 - exp(-dt * 60 / delay))` is a **first-order** response: after `delay` minutes, it has done 63 % of the way.
- The drawing is made of polygons and segments in a `begin_canvas`; the colour goes from grey to red with `heat / power`, and the rising waves use `ui.time()` to move.

## 5. Room

![Room](guide-room.png)

**What you see.** A house, its temperature, and the one outside, which follows a day: coldest at 4 am, warmest at 4 pm.

**Try.** Tick **Open the window**: the losses are multiplied by four.

![Open window](guide-window.png)

**The script.**

- `outside = mean - 4 * cos(2π (t - 4) / 24)` is the weather.
- `loss = walls * (temp - outside)`: the warmer the room compared with outside, the more it loses.
- `temp += (heat - loss) / mass * dt` is the **integrator**: the room stores the difference between what it receives and what it loses. This one line closes the loop.
- `tint(t)` chooses the colour of the walls between blue and orange.

## 6. Recorder

![Recorder](guide-recorder.png)

**What you see.** Three curves (outside, target, room) and the command, over the last 12 hours, scrolling.

**Try.** Go back to the *Controller*, change a setting, and return here: the recorder never stopped. Compare two settings by the shape of the curve.

**The script.**

- `paper` holds one `deque` per signal, 576 points at most, one every five minutes: 48 hours.
- `step` adds a point when five minutes have passed.
- `ui.shared.pop("restart", False)` empties the paper when **Start again** was pressed in *Schedule*.
- `ui.begin_chart(..., x_range=span, y_range=...)` fixes the axes so that the chart does not jump.

## Ideas to change

- Add a block: write a slide with `step(s, dt)` that adds a **window opening** at a given hour, or a **second room**, and register it in `ui.shared["blocks"]`. Add its name to `ORDER` in *Schedule*.
- Add a signal to `START` and to the recorder's `NAMES`: the energy used, for example.
- Copy a script into your own slides and make it yours.

To write your own, read the **Python scripts tutorial** and the **Python API reference** that come with Evisto (the `docs` folder).
