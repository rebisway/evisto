# Instrumentation and data

- **Instruments** : [Dial with a needle](#dial-with-a-needle), [Digital display](#digital-display), [Thermometer](#thermometer), [Bar graph](#bar-graph), [Ring gauge](#ring-gauge), [LED](#led), [Multimeter](#multimeter), [Panel meter](#panel-meter), [Tank](#tank), [Recorder](#recorder), [Compass](#compass), [VU meter](#vu-meter), [Seven segments](#seven-segments), [XY oscilloscope](#xy-oscilloscope), [Traffic light](#traffic-light), [Pipe](#pipe), [Pump](#pump), [Valve](#valve), [Alarm log](#alarm-log), [Function plot](#function-plot), [Pendulum](#pendulum), [Spring and mass](#spring-and-mass), [Formatted display](#formatted-display), [Position indicator](#position-indicator), [Live table](#live-table), [Audio analyzer](#audio-analyzer), [Array bars](#array-bars), [Audio oscilloscope](#audio-oscilloscope), [Spectrogram](#spectrogram), [File](#file), [Timing diagram](#timing-diagram), [Key figure](#key-figure), [Alarm map](#alarm-map), [Artificial horizon](#artificial-horizon), [Equation](#equation), [Calendar](#calendar)
- **Controls** : [Switch](#switch), [Push button](#push-button), [Slider](#slider), [Knob](#knob), [Selector](#selector), [Stepper (− +)](#stepper--), [Row of buttons](#row-of-buttons), [Emergency stop](#emergency-stop), [Toggle lever](#toggle-lever), [Joystick](#joystick), [Keypad](#keypad), [Piano keyboard](#piano-keyboard), [Mixing desk](#mixing-desk), [Range](#range)

- Properties common to instruments: label, unit, minimum, maximum, multiply by then add, decimals, fixed value, warning, alarm, colours.
- Examples: `samples/instruments`, `samples/data`.

## Instruments

### Dial with a needle

![Dial with a needle](../images/domains/en/instrument_dial.png)

Needle on a minimum–maximum scale.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Orange and red zones: warning, alarm

**Example**: 0–220, warning 130, alarm 180: a speedometer.

### Digital display

![Digital display](../images/domains/en/instrument_digital.png)

Value in figures.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Decimals · Unit

**Example**: Unit “°C”, 1 decimal.

### Thermometer

![Thermometer](../images/domains/en/instrument_thermometer.png)

Graduated vertical column.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Warning · Alarm

**Example**: −20 to 50 °C.

### Bar graph

![Bar graph](../images/domains/en/instrument_bar.png)

Horizontal bar.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Zones

**Example**: Battery charge 0–100 %.

### Ring gauge

![Ring gauge](../images/domains/en/instrument_ring.png)

Filling arc, value in the middle.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Unit

**Example**: Progress of a task.

### LED

![LED](../images/domains/en/instrument_led.png)

Light on above the threshold.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Lit above: 0.5 · Lit colour

**Example**: Output of a logic gate.

### Multimeter

![Multimeter](../images/domains/en/instrument_meter.png)

Multimeter display with a bar graph.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Unit · Decimals

**Example**: Voltage V2 of a Circuit block.

### Panel meter

![Panel meter](../images/domains/en/instrument_panel.png)

Analog panel meter.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Current I of a motor.

### Tank

![Tank](../images/domains/en/instrument_tank.png)

Tank with an animated level.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Warning · Alarm (an alarm below the warning watches low levels)

**Example**: Warning 30, alarm 10.

### Recorder

![Recorder](../images/domains/en/instrument_trend.png)

Curve of the last 30 seconds.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Response of a transfer function.

### Compass

![Compass](../images/domains/en/instrument_compass.png)

Compass needle; minimum to maximum = one turn.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum: 0 · Maximum: 360

**Example**: Heading of a vehicle.

### VU meter

![VU meter](../images/domains/en/instrument_vu.png)

Segments lit in proportion.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Output of an RMS block.

### Seven segments

![Seven segments](../images/domains/en/instrument_segments.png)

Seven-segment figures.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Decimals

**Example**: Output of a Programmable counter.

### XY oscilloscope

![XY oscilloscope](../images/domains/en/instrument_xy.png)

Trace of one channel against another.

| Input | Role |
|---|---|
| Channel X, Channel Y | across, up |

**Properties**

- Minimum · Maximum

**Example**: Two sine generators → Lissajous figure.

### Traffic light

![Traffic light](../images/domains/en/instrument_light.png)

Traffic light: by warning and alarm zones, else 0 green, 1 orange, 2 red.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Warning · Alarm

**Example**: Channel of a State machine.

### Pipe

![Pipe](../images/domains/en/instrument_pipe.png)

Animated flow; backwards below 0.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Maximum: fastest flow

**Example**: Flow of a valve.

### Pump

![Pump](../images/domains/en/instrument_pump.png)

Impeller turning with the value.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Maximum

**Example**: Output of a relay.

### Valve

![Valve](../images/domains/en/instrument_valve.png)

Valve open from minimum to maximum.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Command of a PID.

### Alarm log

![Alarm log](../images/domains/en/instrument_alarms.png)

Log of entries into warning and alarm zones.

| Input | Role |
|---|---|
| Channel, Acknowledge | value watched; > 0.5 acknowledges |

**Properties**

- Warning · Alarm · Label

**Example**: Acknowledge = push button.

### Function plot

![Function plot](../images/domains/en/instrument_plot.png)

Curve of a formula y(x).

| Input | Role |
|---|---|
| Channel a, Channel b | parameters of the formula |

**Properties**

- y = formula of x, a, b, t · x from / to · Minimum · Maximum

**Example**: “a * sin(b * x)” with a and b on sliders.

### Pendulum

![Pendulum](../images/domains/en/instrument_pendulum.png)

Drawing of a pendulum at the angle received.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Colours · Label

**Example**: Output of the Pendulum block.

### Spring and mass

![Spring and mass](../images/domains/en/instrument_spring.png)

Mass on a spring at the position received.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Output of the Spring block.

### Formatted display

![Formatted display](../images/domains/en/instrument_formatted.png)

Formatted text around the value.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Format: {} value, {x} hexadecimal, {b} binary, {t} seconds as time

**Example**: “0x{x}” for an ALU; “{t}” for a stopwatch.

### Position indicator

![Position indicator](../images/domains/en/instrument_positions.png)

Named boxes; the one of the index received is lit.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Positions: one name per line

**Example**: Stop / Run / Fault on a State machine.

### Live table

![Live table](../images/domains/en/instrument_table.png)

List of channels with their live values.

| Input | Role |
|---|---|
| Channels | one per line |

**Properties**

- Channels

**Example**: All the outputs of a motor.

### Audio analyzer

![Audio analyzer](../images/domains/en/instrument_analyzer.png)

Peak and RMS levels of a sound bus, clip light.

| Input | Role |
|---|---|
| Sound bus | OUT of an audio brick |

**Properties**

- Sound bus

**Example**: After a compressor.

### Array bars

![Array bars](../images/domains/en/instrument_vector.png)

An array as bars.

| Input | Role |
|---|---|
| Channel | array |

**Properties**

- Minimum · Maximum

**Example**: Output of an Array block.

### Audio oscilloscope

![Audio oscilloscope](../images/domains/en/instrument_scope.png)

Waveform of a sound bus.

| Input | Role |
|---|---|
| Sound bus | OUT of an audio brick |

**Properties**

- Sound bus

**Example**: Compare before and after a saturation.

### Spectrogram

![Spectrogram](../images/domains/en/instrument_spectrogram.png)

Spectrum of a sound bus over time.

| Input | Role |
|---|---|
| Sound bus | OUT of an audio brick |

**Properties**

- Sound bus

**Example**: Watch a filter sweep.

### File

![File](../images/domains/en/instrument_file.png)

Reads or writes a file of the presentation folder (.txt, .log, .csv, .json).

| Input | Role |
|---|---|
| Channel, Add a line when | text read or written; log trigger |

**Properties**

- Use: text, log, JSON read, JSON write · File · key=channel · Allow writing

**Example**: Log: one line on each rise of a sensor.

### Timing diagram

![Timing diagram](../images/domains/en/instrument_chronogram.png)

Stacked traces of several channels over time.

| Input | Role |
|---|---|
| Channels | one per line |

**Properties**

- Channels

**Example**: CLK, Q0, Q1 of a counter.

### Key figure

![Key figure](../images/domains/en/instrument_kpi.png)

Key figure, gap to the target, recent curve.

| Input | Role |
|---|---|
| Channel, Target channel | value; target |

**Properties**

- Target (without channel) · Unit · Decimals

**Example**: Sales of the day against target.

### Alarm map

![Alarm map](../images/domains/en/instrument_alarm_map.png)

One tile per channel: green, orange or red by the limits; without limits red if ≠ 0; “?” without value.

| Input | Role |
|---|---|
| Channels | one per line |

**Properties**

- Channels · Warning · Alarm · Label

**Example**: pump1, pump2, tank, alarm 90.

### Artificial horizon

![Artificial horizon](../images/domains/en/instrument_horizon.png)

Artificial horizon.

| Input | Role |
|---|---|
| Channel, Roll channel | pitch and roll in degrees (±30° pitch at the edge) |

**Properties**

- Label

**Example**: Two sliders −30…30 and −60…60.

### Equation

![Equation](../images/domains/en/instrument_equation.png)

Formula written as in LaTeX.

**Properties**

- Formula: \frac{a}{b}, \sqrt{x}, x^2, a_n, Greek letters (\alpha \pi \Omega), \sum \int \infty \le \ge \pm \to \cdot \times

**Example**: x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}

### Calendar

![Calendar](../images/domains/en/instrument_calendar.png)

Current month, today circled, marked days and their text.

**Properties**

- Marked days: “2026-12-31 Text”, one per line · Label

**Example**: 2026-12-31 New Year


## Controls

### Switch

![Switch](../images/domains/en/control_switch.png)

Switch.

| Output | Role |
|---|---|
| Channel | 0 or 1 |

**Properties**

- Start value

**Example**: EN of a generator.

### Push button

![Push button](../images/domains/en/control_button.png)

Push button.

| Output | Role |
|---|---|
| Channel | 1 while pressed |

**Properties**

- Stays pressed

**Example**: Manual clock of a counter.

### Slider

![Slider](../images/domains/en/control_slider.png)

Slider.

| Output | Role |
|---|---|
| Channel | number from minimum to maximum |

**Properties**

- Minimum · Maximum · Step · Logarithmic · Decimals · Unit

**Example**: Setpoint of a PID.

### Knob

![Knob](../images/domains/en/control_knob.png)

Knob.

| Output | Role |
|---|---|
| Channel | number |

**Properties**

- As the slider

**Example**: Filter frequency, logarithmic.

### Selector

![Selector](../images/domains/en/control_selector.png)

Rotary selector.

| Output | Role |
|---|---|
| Channel | position index, from 0 |

**Properties**

- Positions: one name per line

**Example**: OP of an ALU.

### Stepper (− +)

![Stepper (− +)](../images/domains/en/control_stepper.png)

− and + buttons.

| Output | Role |
|---|---|
| Channel | number |

**Properties**

- Minimum · Maximum · Step

**Example**: Preset of a counter.

### Row of buttons

![Row of buttons](../images/domains/en/control_radio.png)

Row of exclusive buttons.

| Output | Role |
|---|---|
| Channel | index, from 0 |

**Properties**

- Positions

**Example**: Picking a mode.

### Emergency stop

![Emergency stop](../images/domains/en/control_stop.png)

Latching emergency stop.

| Output | Role |
|---|---|
| Channel | 1 once pressed |

**Properties**

- Start value

**Example**: Trigger of a normally closed relay.

### Toggle lever

![Toggle lever](../images/domains/en/control_lever.png)

Toggle lever.

| Output | Role |
|---|---|
| Channel | 0 or 1 |

**Properties**

- Start value

**Example**: Machine on / off.

### Joystick

![Joystick](../images/domains/en/control_joystick.png)

Two axes.

| Output | Role |
|---|---|
| Channel X, Channel Y | position on each axis |

**Properties**

- Minimum · Maximum

**Example**: Drives an XY scope.

### Keypad

![Keypad](../images/domains/en/control_keypad.png)

Numeric keypad.

| Output | Role |
|---|---|
| Channel | number entered with OK |

**Properties**

- Minimum · Maximum · Decimals

**Example**: Code entry.

### Piano keyboard

![Piano keyboard](../images/domains/en/control_piano.png)

Piano keyboard.

| Output | Role |
|---|---|
| Channel, MIDI out bus | note number (0 at rest); MIDI notes |

**Properties**

- Lowest note · highest note · MIDI in bus (lights the keys)

**Example**: Out bus “keys” → Synthesizer.

### Mixing desk

![Mixing desk](../images/domains/en/control_mixer.png)

Mixer: fader, pan, mute and solo per strip, and a master.

| Output | Role |
|---|---|
| Channel, Audio output | master value; mixed sound bus |

**Properties**

- Strips: one channel per line · One audio input per strip

**Example**: Inputs: drums and synth → speaker.

### Range

![Range](../images/domains/en/control_range.png)

Two-handle slider.

| Output | Role |
|---|---|
| Low channel, High channel | both bounds |

**Properties**

- Minimum · Maximum · Step

**Example**: Bounds of a clamp.


## Data

### Data widget

![Data](../images/domains/en/data.png)

Reads a CSV (file or typed text) and shows it as a table or a chart. Order of the steps: reading, computed columns, filter, summary.

**Properties**

- File or CSV text; separator, decimal mark, title row, unit row, column types (detected by default); “follow” reads a changed file again.
- Computed columns: one `name = formula` per line; columns are named c1, c2… or by their title.
- Filter: a formula (`price * quantity > 100`), `column ~ text` (contains) or `column !~ text`.
- Summary: see below.
- View, abscissa column, series and colours, axis titles, range, grid, legend, values, stacked, markers.

| View | Columns expected |
|---|---|
| Table | all, or the chosen series |
| Line, area, bars, horizontal bars, scatter | abscissas + one or more series |
| Combo | last series as a line, the others as bars |
| Pie, donut, histogram, waterfall, funnel, treemap | the first series |
| Bubble | height then size |
| Box, radar, heatmap | several number series |

**Summary**

| Input | Result |
|---|---|
| `by region: sum sales, mean sales, count` | one row per region; operations `sum`, `mean`, `min`, `max`, `count` |
| `pivot region, year: sum sales` | one row per region, one column per year |

**Example**: text `region;year;sales` then the rows, summary `pivot year, region: sum sales`, bar view: one bar per region and per year.
