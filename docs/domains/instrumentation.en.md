# Instrumentation and data

- **Instruments** : [Dial with a needle](#dial-with-a-needle), [Digital display](#digital-display), [Thermometer](#thermometer), [Bar graph](#bar-graph), [Ring gauge](#ring-gauge), [LED](#led), [Multimeter](#multimeter), [Panel meter](#panel-meter), [Tank](#tank), [Recorder](#recorder), [Compass](#compass), [VU meter](#vu-meter), [Seven segments](#seven-segments), [XY oscilloscope](#xy-oscilloscope), [Traffic light](#traffic-light), [Pipe](#pipe), [Pump](#pump), [Valve](#valve), [Alarm log](#alarm-log), [Function plot](#function-plot), [Pendulum](#pendulum), [Spring and mass](#spring-and-mass), [Formatted display](#formatted-display), [Position indicator](#position-indicator), [Live table](#live-table), [Audio analyzer](#audio-analyzer), [Array bars](#array-bars), [Audio oscilloscope](#audio-oscilloscope), [Spectrogram](#spectrogram), [File](#file), [Timing diagram](#timing-diagram), [Key figure](#key-figure), [Alarm map](#alarm-map), [Artificial horizon](#artificial-horizon), [Equation](#equation), [Calendar](#calendar)
- **Controls** : [Switch](#switch), [Push button](#push-button), [Slider](#slider), [Knob](#knob), [Selector](#selector), [Stepper (− +)](#stepper--), [Row of buttons](#row-of-buttons), [Emergency stop](#emergency-stop), [Toggle lever](#toggle-lever), [Joystick](#joystick), [Keypad](#keypad), [Piano keyboard](#piano-keyboard), [Mixing desk](#mixing-desk), [Range](#range)

- Properties common to instruments: label, unit, minimum, maximum, multiply by then add, decimals, fixed value, warning, alarm, colours.
- Examples: `samples/instruments`, `samples/data`.

## Instruments

### Dial with a needle

<img src="../images/domains/en/instrument_dial.png" alt="Dial with a needle" width="184">

Needle on a minimum–maximum scale.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Orange and red zones: warning, alarm

**Example**: 0–220, warning 130, alarm 180: a speedometer.

### Digital display

<img src="../images/domains/en/instrument_digital.png" alt="Digital display" width="184">

Value in figures.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Decimals · Unit

**Example**: Unit “°C”, 1 decimal.

### Thermometer

<img src="../images/domains/en/instrument_thermometer.png" alt="Thermometer" width="184">

Graduated vertical column.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Warning · Alarm

**Example**: −20 to 50 °C.

### Bar graph

<img src="../images/domains/en/instrument_bar.png" alt="Bar graph" width="184">

Horizontal bar.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Zones

**Example**: Battery charge 0–100 %.

### Ring gauge

<img src="../images/domains/en/instrument_ring.png" alt="Ring gauge" width="184">

Filling arc, value in the middle.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Unit

**Example**: Progress of a task.

### LED

<img src="../images/domains/en/instrument_led.png" alt="LED" width="184">

Light on above the threshold.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Lit above: 0.5 · Lit colour

**Example**: Output of a logic gate.

### Multimeter

<img src="../images/domains/en/instrument_meter.png" alt="Multimeter" width="184">

Multimeter display with a bar graph.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Unit · Decimals

**Example**: Voltage V2 of a Circuit block.

### Panel meter

<img src="../images/domains/en/instrument_panel.png" alt="Panel meter" width="184">

Analog panel meter.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Current I of a motor.

### Tank

<img src="../images/domains/en/instrument_tank.png" alt="Tank" width="184">

Tank with an animated level.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum · Warning · Alarm (an alarm below the warning watches low levels)

**Example**: Warning 30, alarm 10.

### Recorder

<img src="../images/domains/en/instrument_trend.png" alt="Recorder" width="184">

Curve of the last 30 seconds.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Response of a transfer function.

### Compass

<img src="../images/domains/en/instrument_compass.png" alt="Compass" width="184">

Compass needle; minimum to maximum = one turn.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum: 0 · Maximum: 360

**Example**: Heading of a vehicle.

### VU meter

<img src="../images/domains/en/instrument_vu.png" alt="VU meter" width="184">

Segments lit in proportion.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Output of an RMS block.

### Seven segments

<img src="../images/domains/en/instrument_segments.png" alt="Seven segments" width="184">

Seven-segment figures.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Decimals

**Example**: Output of a Programmable counter.

### XY oscilloscope

<img src="../images/domains/en/instrument_xy.png" alt="XY oscilloscope" width="184">

Trace of one channel against another.

| Input | Role |
|---|---|
| Channel X, Channel Y | across, up |

**Properties**

- Minimum · Maximum

**Example**: Two sine generators → Lissajous figure.

### Traffic light

<img src="../images/domains/en/instrument_light.png" alt="Traffic light" width="184">

Traffic light: by warning and alarm zones, else 0 green, 1 orange, 2 red.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Warning · Alarm

**Example**: Channel of a State machine.

### Pipe

<img src="../images/domains/en/instrument_pipe.png" alt="Pipe" width="184">

Animated flow; backwards below 0.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Maximum: fastest flow

**Example**: Flow of a valve.

### Pump

<img src="../images/domains/en/instrument_pump.png" alt="Pump" width="184">

Impeller turning with the value.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Maximum

**Example**: Output of a relay.

### Valve

<img src="../images/domains/en/instrument_valve.png" alt="Valve" width="184">

Valve open from minimum to maximum.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Command of a PID.

### Alarm log

<img src="../images/domains/en/instrument_alarms.png" alt="Alarm log" width="184">

Log of entries into warning and alarm zones.

| Input | Role |
|---|---|
| Channel, Acknowledge | value watched; > 0.5 acknowledges |

**Properties**

- Warning · Alarm · Label

**Example**: Acknowledge = push button.

### Function plot

<img src="../images/domains/en/instrument_plot.png" alt="Function plot" width="184">

Curve of a formula y(x).

| Input | Role |
|---|---|
| Channel a, Channel b | parameters of the formula |

**Properties**

- y = formula of x, a, b, t · x from / to · Minimum · Maximum

**Example**: “a * sin(b * x)” with a and b on sliders.

### Pendulum

<img src="../images/domains/en/instrument_pendulum.png" alt="Pendulum" width="184">

Drawing of a pendulum at the angle received.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Colours · Label

**Example**: Output of the Pendulum block.

### Spring and mass

<img src="../images/domains/en/instrument_spring.png" alt="Spring and mass" width="184">

Mass on a spring at the position received.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Minimum · Maximum

**Example**: Output of the Spring block.

### Formatted display

<img src="../images/domains/en/instrument_formatted.png" alt="Formatted display" width="184">

Formatted text around the value.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Format: {} value, {x} hexadecimal, {b} binary, {t} seconds as time

**Example**: “0x{x}” for an ALU; “{t}” for a stopwatch.

### Position indicator

<img src="../images/domains/en/instrument_positions.png" alt="Position indicator" width="184">

Named boxes; the one of the index received is lit.

| Input | Role |
|---|---|
| Channel | value shown |

**Properties**

- Positions: one name per line

**Example**: Stop / Run / Fault on a State machine.

### Live table

<img src="../images/domains/en/instrument_table.png" alt="Live table" width="184">

List of channels with their live values.

| Input | Role |
|---|---|
| Channels | one per line |

**Properties**

- Channels

**Example**: All the outputs of a motor.

### Audio analyzer

<img src="../images/domains/en/instrument_analyzer.png" alt="Audio analyzer" width="184">

Peak and RMS levels of a sound bus, clip light.

| Input | Role |
|---|---|
| Sound bus | OUT of an audio brick |

**Properties**

- Sound bus

**Example**: After a compressor.

### Array bars

<img src="../images/domains/en/instrument_vector.png" alt="Array bars" width="184">

An array as bars.

| Input | Role |
|---|---|
| Channel | array |

**Properties**

- Minimum · Maximum

**Example**: Output of an Array block.

### Audio oscilloscope

<img src="../images/domains/en/instrument_scope.png" alt="Audio oscilloscope" width="184">

Waveform of a sound bus.

| Input | Role |
|---|---|
| Sound bus | OUT of an audio brick |

**Properties**

- Sound bus

**Example**: Compare before and after a saturation.

### Spectrogram

<img src="../images/domains/en/instrument_spectrogram.png" alt="Spectrogram" width="184">

Spectrum of a sound bus over time.

| Input | Role |
|---|---|
| Sound bus | OUT of an audio brick |

**Properties**

- Sound bus

**Example**: Watch a filter sweep.

### File

<img src="../images/domains/en/instrument_file.png" alt="File" width="184">

Reads or writes a file of the presentation folder (.txt, .log, .csv, .json).

| Input | Role |
|---|---|
| Channel, Add a line when | text read or written; log trigger |

**Properties**

- Use: text, log, JSON read, JSON write · File · key=channel · Allow writing

**Example**: Log: one line on each rise of a sensor.

### Timing diagram

<img src="../images/domains/en/instrument_chronogram.png" alt="Timing diagram" width="184">

Stacked traces of several channels over time.

| Input | Role |
|---|---|
| Channels | one per line |

**Properties**

- Channels

**Example**: CLK, Q0, Q1 of a counter.

### Key figure

<img src="../images/domains/en/instrument_kpi.png" alt="Key figure" width="184">

Key figure, gap to the target, recent curve.

| Input | Role |
|---|---|
| Channel, Target channel | value; target |

**Properties**

- Target (without channel) · Unit · Decimals

**Example**: Sales of the day against target.

### Alarm map

<img src="../images/domains/en/instrument_alarm_map.png" alt="Alarm map" width="184">

One tile per channel: green, orange or red by the limits; without limits red if ≠ 0; “?” without value.

| Input | Role |
|---|---|
| Channels | one per line |

**Properties**

- Channels · Warning · Alarm · Label

**Example**: pump1, pump2, tank, alarm 90.

### Artificial horizon

<img src="../images/domains/en/instrument_horizon.png" alt="Artificial horizon" width="184">

Artificial horizon.

| Input | Role |
|---|---|
| Channel, Roll channel | pitch and roll in degrees (±30° pitch at the edge) |

**Properties**

- Label

**Example**: Two sliders −30…30 and −60…60.

### Equation

<img src="../images/domains/en/instrument_equation.png" alt="Equation" width="184">

Formula written as in LaTeX.

**Properties**

- Formula: \frac{a}{b}, \sqrt{x}, x^2, a_n, Greek letters (\alpha \pi \Omega), \sum \int \infty \le \ge \pm \to \cdot \times

**Example**: x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}

### Calendar

<img src="../images/domains/en/instrument_calendar.png" alt="Calendar" width="184">

Current month, today circled, marked days and their text.

**Properties**

- Marked days: “2026-12-31 Text”, one per line · Label

**Example**: 2026-12-31 New Year


## Controls

### Switch

<img src="../images/domains/en/control_switch.png" alt="Switch" width="184">

Switch.

| Output | Role |
|---|---|
| Channel | 0 or 1 |

**Properties**

- Start value

**Example**: EN of a generator.

### Push button

<img src="../images/domains/en/control_button.png" alt="Push button" width="184">

Push button.

| Output | Role |
|---|---|
| Channel | 1 while pressed |

**Properties**

- Stays pressed

**Example**: Manual clock of a counter.

### Slider

<img src="../images/domains/en/control_slider.png" alt="Slider" width="184">

Slider.

| Output | Role |
|---|---|
| Channel | number from minimum to maximum |

**Properties**

- Minimum · Maximum · Step · Logarithmic · Decimals · Unit

**Example**: Setpoint of a PID.

### Knob

<img src="../images/domains/en/control_knob.png" alt="Knob" width="184">

Knob.

| Output | Role |
|---|---|
| Channel | number |

**Properties**

- As the slider

**Example**: Filter frequency, logarithmic.

### Selector

<img src="../images/domains/en/control_selector.png" alt="Selector" width="184">

Rotary selector.

| Output | Role |
|---|---|
| Channel | position index, from 0 |

**Properties**

- Positions: one name per line

**Example**: OP of an ALU.

### Stepper (− +)

<img src="../images/domains/en/control_stepper.png" alt="Stepper (− +)" width="184">

− and + buttons.

| Output | Role |
|---|---|
| Channel | number |

**Properties**

- Minimum · Maximum · Step

**Example**: Preset of a counter.

### Row of buttons

<img src="../images/domains/en/control_radio.png" alt="Row of buttons" width="184">

Row of exclusive buttons.

| Output | Role |
|---|---|
| Channel | index, from 0 |

**Properties**

- Positions

**Example**: Picking a mode.

### Emergency stop

<img src="../images/domains/en/control_stop.png" alt="Emergency stop" width="184">

Latching emergency stop.

| Output | Role |
|---|---|
| Channel | 1 once pressed |

**Properties**

- Start value

**Example**: Trigger of a normally closed relay.

### Toggle lever

<img src="../images/domains/en/control_lever.png" alt="Toggle lever" width="184">

Toggle lever.

| Output | Role |
|---|---|
| Channel | 0 or 1 |

**Properties**

- Start value

**Example**: Machine on / off.

### Joystick

<img src="../images/domains/en/control_joystick.png" alt="Joystick" width="184">

Two axes.

| Output | Role |
|---|---|
| Channel X, Channel Y | position on each axis |

**Properties**

- Minimum · Maximum

**Example**: Drives an XY scope.

### Keypad

<img src="../images/domains/en/control_keypad.png" alt="Keypad" width="184">

Numeric keypad.

| Output | Role |
|---|---|
| Channel | number entered with OK |

**Properties**

- Minimum · Maximum · Decimals

**Example**: Code entry.

### Piano keyboard

<img src="../images/domains/en/control_piano.png" alt="Piano keyboard" width="184">

Piano keyboard.

| Output | Role |
|---|---|
| Channel, MIDI out bus | note number (0 at rest); MIDI notes |

**Properties**

- Lowest note · highest note · MIDI in bus (lights the keys)

**Example**: Out bus “keys” → Synthesizer.

### Mixing desk

<img src="../images/domains/en/control_mixer.png" alt="Mixing desk" width="184">

Mixer: fader, pan, mute and solo per strip, and a master.

| Output | Role |
|---|---|
| Channel, Audio output | master value; mixed sound bus |

**Properties**

- Strips: one channel per line · One audio input per strip

**Example**: Inputs: drums and synth → speaker.

### Range

<img src="../images/domains/en/control_range.png" alt="Range" width="184">

Two-handle slider.

| Output | Role |
|---|---|
| Low channel, High channel | both bounds |

**Properties**

- Minimum · Maximum · Step

**Example**: Bounds of a clamp.


## Data

### Data widget

<img src="../images/domains/en/data.png" alt="Data" width="560">

Reads a CSV (file or typed text) and shows it as a table or a chart. Order of the steps: reading, join, computed columns, filter, summary.

**Properties**

- File or CSV text; separator, decimal mark, title row, unit row, column types (detected by default); “follow” reads a changed file again.
- Join: `file.csv on column`, or `on column = other`: adds the columns of that file, one row per match, empty cells without match.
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
