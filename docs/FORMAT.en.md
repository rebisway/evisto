# The Evisto file format

*[Version française](FORMAT.fr.md)*

An Evisto presentation is a folder. It is kept either as that folder, or packed into a single `.evo` file, which is an ordinary zip archive (no encryption, no zip64) with the same content: `presentation.json` is at the root of the archive, or in the single folder that contains everything.

```
my-talk.evo
├─ presentation.json      the presentation: layout, slides, widgets
├─ assets/                the files the widgets use: images, videos, sounds, drawings, data
├─ thumbnail.png          the overview, 480 x 300, written at each save
├─ recording.json         the recorded talk, when there is one
└─ narration.m4a          the narration of the recording, when there is one
```

All the files are written in UTF-8. Evisto ignores the members it does not know and takes a default for the ones that are missing, so a file written by hand can be short. A path in the JSON is relative to the folder of the presentation and uses `/`; the files of the presentation are in `assets/`.

**Conventions.** A *colour* is a text `"#RRGGBBAA"`. A *slide unit* is the unit of the plane of a slide: a slide is a square of `slide_diameter` units (1200 by default), its origin is its top left corner, `x` goes right and `y` goes down. An *angle* is in degrees, clockwise. A *duration* is in seconds. Unless a member is said to be required, it may be left out.

## presentation.json

| Member | Meaning |
|---|---|
| `format` | `1` |
| `title`, `language` | name of the presentation; language of the texts for spelling and grammar (`"en_US"`, `"fr"`) |
| `layout` | `wheel` (default), `snake`, `line`, `grid`, `free`, `star`, `spiral`, `tree`, `nested`, `rectangle` (default of a new presentation) |
| `columns`, `spacing` | slides per row (snake, grid; 0 = automatic); distance between slides, in diameters (1.25 by default) |
| `wheel_radius` | radius of the wheel and of the stars; 0 = automatic |
| `tree_across` | tree: grows to the right |
| `slide_shape` | `disc`, `square`, `none` |
| `slide_diameter` | side of the square of a slide, in units |
| `slide_color`, `slide_border`, `slide_border_color` | background of the slides; width and colour of their edge |
| `title_color`, `title_scale` | the title at the centre of the wheel |
| `ring`, `ring_color`, `free_links`, `slide_numbers`, `talk_wires` | the link between slides (width, colour), links in the free layout, numbers at the bottom of the slides, wires drawn during the talk (`false` hidden, `true` permanent, `"activity"` activity) |
| `hidden_layers`, `locked_layers` | names of the layers hidden or locked |
| `highlight_dim`, `highlight_shadow`, `highlight_frame`, `highlight_frame_color`, `highlight_glow`, `highlight_glow_color`, `highlight_zoom`, `highlight_blur` | how a widget stands out during the talk |
| `background_image`, `background_mode`, `background_opacity` | picture behind the talk; `stretch`, `fill`, `tile`, `center` |
| `transition`, `transition_duration`, `transition_curve` | default transition (`fly`, `fade`, `page`, `flip`, `zoom`); `[x1, y1, x2, y2]` as in CSS |
| `opening`, `opening_duration` | `none`, `auto`, `zoom_out`, `grow`, `spin`, `enter`, `appear`, `deal`, `follow`, `unfold`, `drop`, `gather`, `tour` |
| `duration`, `loop`, `after`, `before` | planned length in minutes; the talk starts again; presentations opened after the last step and before the first (`"other.evo#3"`) |
| `theme` | name of the last colour theme applied |
| `meta` | optional information about the document, as texts: `author`, `organization`, `copyright`, `license`, `version`, `keywords`, `description`, `comment`, `sources`. Evisto only fills in `created` and `modified` (`"2026-12-31"`) automatically. Missing dates in older projects are recovered from the `.evo` or `presentation.json` file (the modification date is used if the creation date is unavailable). The former `dates` field is ignored. Any other member is kept |
| `initial_values` | object: starting value of each channel, as text |
| `channel_rules` | object: arbitration of the sources of each channel, `min`, `max`, `sum` or `priority:author,author` |
| `channel_limits` | object: `[changes per second, smallest difference]` by channel, 0 for no limit |
| `script_data` | what the scripts keep (`ui.data`), as JSON text |
| `styles` | text styles: `[{ "name", "font", "size", "color", "align" }]` |
| `languages` | languages of the translations: `[{ "code": "fr-fr", "name": "Français" }]` |
| `translations` | texts by language then by key: `{ "fr-fr": { "TEXT_1": "Bonjour" } }`; a text `@TEXT_1` shows them |
| `apps`, `app_mode` | applications in tabs: `[{ "name", "slide", "at_start", "fixed" }]`; the presentation opens on its tabs alone |
| `projects` | tasks of the Gantt and Kanban; the `color` (`"#RRGGBB"`) of a group is the one of its bar |
| `visible_if: "lang:fr-fr,de-de"` | a widget with this condition shows in these languages only; `@KEY` also works for shapes, titles, notes and tooltips |
| `slides` | the slides, in the order of the talk |

## Slides

| Member | Meaning |
|---|---|
| `title`, `notes` | name of the slide; speaker notes |
| `widgets` | the widgets, in the order of navigation and from back to front |
| `x`, `y` | centre of the slide in the free layout |
| `level` | tree and nested layouts: 1 under the first slide, 2 under the last slide of level 1 before it... |
| `center` | star layout: the slide heads a new star |
| `angle`, `scale` | the slide is turned, or enlarged, with what it holds |
| `visible`, `locked` | `false`: skipped by the talk; `true`: neither it nor its widgets can be changed |
| `routes` | names of the routes which show the slide, separated by commas |
| `step` (widget) | place of the widget in the talk of its slide; absent: after the numbered ones, in the order of the list |
| `appear_delay` (widget) | seconds between the step and the start of the appearance (0 to 30) |
| `transition` | transition to reach the slide |
| `wire_style`, `wire_labels` | wires reaching its widgets: shape (0 curved, 1 straight, 2 right angles) and channel name (0, 1); absent: the preferences |
| `guides_x`, `guides_y` | guides placed by hand: vertical and horizontal positions, in slide units |
| `id`, `links` | a number given when a link reaches the slide; the lines drawn from it: `{ "to": id, "bend", "color", "width", "dash", "head_start", "head_end" }` |
| `still` | `true`: the steps of the slide bring its widgets without zooming on them |
| `opens` | another presentation the slide leads to |
| `comments` | review notes: `{ "x", "y", "done", "messages": [{ "author", "date", "text" }] }` |
| `rehearsed` | seconds spent on the slide at the last rehearsal |

## Widgets

Every widget has `type` and `frame` (`{ "x", "y", "w", "h" }`, in slide units), and may have:

`angle`; `transition`; `highlight` (the `highlight_*` members without the prefix); `link` (`url`, `file`, `command`, `presentation`, `action`) with its `target`; `tooltip`; `wire_modes` (visibility of the wires by input: `true`, `false` or `"activity"`); `focus` (`false`: not a step of the talk); `visible_if` (visibility channel or condition, `on` by default), `enabled_if` (activation channel or condition, `on` by default; the former boolean `visible` is migrated to a channel); `appear` (`fade`, `rise`, `left`, `right`, `zoom`, `pop`) with `appear_duration`; `locked`; `layer` (name of its layer); `mirror_ports` (inputs on the right, outputs on the left); `wire_points` (waypoints of the wires reaching each input: `{"0": [x, y, …]}`, from the centre of the slide, in slide diameters); `id` (name of the widget for connectors); `group` (widgets that move together); `plugin` (the `manifest.json` of the widget file it came from, which keeps its guide at hand).

| `type` | Members |
|---|---|
| `text` | `markdown` (formulas between `$$`, or between `$` inside a sentence), `font`, `size`, `color`, `align` (`left`, `center`, `right`), `style` (name of a style: its values are copied into the widget) |
| `image` | `mask` (0 none, 1 ellipse, 2 rounded corners, 3 hexagon, 4 star, 5 soft edge), `opacity` (0 to 1), `file`, `pdf` and `page` (when the picture is a page of a PDF of the assets), `crop` (`x`, `y`, `w`, `h` as fractions of the picture), `rotation`, `corners` (four offsets `x`, `y`: perspective), `background` |
| `code` | `code`, `language`, `size` |
| `shape` | `shape` (`rectangle`, `ellipse`, `line`, `arrow`, `double_arrow`, `triangle`, `diamond`, `parallelogram`, `trapezoid`, `regular_polygon`, `star`, `cross`, `block_arrow`, `block_double_arrow`, `chevron`, `bubble`, `cloud`, `heart`, `cylinder`, `brace`, `resistor`, `capacitor`, `inductor`, `diode`, `ground`, `source`, `switch`, `valve`, `pump`, `tank`, `freehand`, `connector`), `fill`, `stroke`, `stroke_width`, `dash` (`solid`, `dashed`, `dotted`), `radius`, `sides`, `ratio`, `text`, `text_size`, `text_color`; free shapes: `points` (fractions of the frame), `closed`, `smooth`, `breaks`; lines: `head_start`, `head_end` (`none`, `triangle`, `stealth`, `open`, `circle`, `diamond`, `bar`), `head_size`; connectors: `route` (`straight`, `elbow`, `curve`), `from` and `to` (`{ "id", "side", "x", "y" }`) |
| `script` | `code` (Python), `size` |
| `media` | `file`, `autoplay`, `loop`, `volume` |
| `drawing` | `file` (SVG or DXF), `background`, `tint`, `line_width` |
| `data` | `file` or `data` (the CSV text), `separator`, `decimal`, `header`, `units_row`, `day_first`, `types` (one character per column: `n` number, `d` date, `t` text, `.` detected), `follow` (read again when the file changes), `computed` (computed columns, one `name = formula` per line), `join` (`file.csv on column` or `on column = other`: adds the columns of that file of the presentation), `filter` (formula, or `column ~ text`, `column !~ text`), `columns` (`name`, `unit`), `view` (`table`, `line`, `area`, `bars`, `scatter`, `pie`, `hbars`, `donut`, `combo`, `histogram`, `box`, `radar`, `heatmap`, `bubble`, `waterfall`, `funnel`, `treemap`), `x_column`, `series` (`column`, `color`), `title`, `x_title`, `y_title`, `size`, `color`, `background`, `grid`, `legend`, `markers`, `values`, `stacked`, `range`; `summary` (`by col: sum col, count` or `pivot row, column: sum col`) |
| `form` | `size`, `fields`: `{ "kind" (`text`, `number`, `choice`, `check`, `slider`, `button`, `copy`), "name", "label", "options", "min", "max", "step", "value", "text" }` |
| `qr` | `text`, `level` (`low`, `medium`, `quartile`, `high`), `color`, `background` |
| `camera` | `device`, `mirror`, `circle`, `radius`, `zoom`, `border`, `border_color` |
| `clock` | `kind` (`analog`, `digital`, `countdown`, `stopwatch`), `seconds`, `show_seconds`, `color`, `accent`, `background` |
| `poll` | `question`, `options`, `results`, `show_qr`, `hide_results`, `color`, `accent`, `id` |
| `connection` | `protocol` (`mqtt`; `modbus` with `host`, `port`, `unit`, `period` and in each row `topic` a point: `hr100`, `ir5`, `co3`, `di2`, with `s` for signed or `f` for a float; `http` with `host`, `port`, `path`, `period`, `topic` a JSON path when received, a path with `{value}` or `{on}` when sent; `serial` with `serial_port` and `baud`, and in each row `topic` a name of the lines (`t` in `t=21.5`) or the place of a figure (`0`, `1`...); `midi` with `midi_in` and `midi_out`, the names of the ports, `midi_in_bus` and `midi_out_bus` for event routing, and in each row `topic` a message: `cc7`, `note60`, `bend`, `program`, `pressure`, `keys` for the note held, `/2` for MIDI channel 2 only; or `gamepad` with `device`: 0 for the first joystick or gamepad plugged in, and in each row `topic` the name of an input: `left_x`, `a`, `axis2`...), `host`, `port`, `client_id` (empty: made up), `rows`: list of `topic`, `channel`, `direction` (`receive`, `send`), `field` (JSON path), `words` (send ON/OFF), `retain`; `shown`, `label`. The user name and the password are never in the file; `file`: `file`, `file_mode` (0 text, 1 log, 2 JSON), `trigger`; `topic` is then the JSON key; `database` (`driver`, `file`, `period`) |
| `gear` | `teeth`, `pressure` (degrees), `dedendum` (modules), `shift` and `tip` (modifiers of the pitch and tip diameters), `spokes` (0 = full disc), `hub` (bore, part of the radius), `speed` (turns per minute) or `channel` (speed read there), `mesh` (output of the gear it meshes with), `output` (channel of its angle in degrees), `color`, `edge`, `hole`; the frame is the tip circle |
| `physics` | `world` (name), `gravity` (x, y, z), `plane`, `precision` (1 to 8), `reset` (channel), `bodies` (list of `name`, `shape` (`box`, `sphere`, `capsule`, `cylinder`), `motion` (`static`, `dynamic`, `kinematic`, `sensor`), `size` (box: width, height, depth; else radius, height), `at`, `turn` (degrees), `mass`, `friction`, `bounce`, `fast`, `color`, `count` (copies along x, y, z), `gap`), `joints` (list of `name`, `kind` (`fixed`, `point`, `hinge`, `slider`, `distance`), `a`, `b` (absent: the world), `at`, `to` (distance), `axis`, `limits` (low, high), `spring`, `damping`, `motor` (`off`, `speed`, `place`), `target`, `limit`), `inputs` and `outputs` (lists of `what`, `of` (a body, or a joint for `motor` and `joint`), `with` (other body of a contact; absent: any), `axis` (`x`, `y`, `z`), `channel`); `what` of an input: `force`, `torque`, `velocity`, `place`, `motor`; of an output: `position`, `speed`, `angle`, `spin`, `joint`, `contact`, `touch`; `camera` (`orbit`, `iso`, `fps`), `turn`, `tilt`, `distance`, `target`, `background`, `shader` |
| `block` | `kind` (`generator`, `compare`, `logic`, `math`, `timer`, `smooth`, `integrator`, `counter`, `pid`, `formula`, `stopwatch`, `pendulum` (inputs L, D, R; `amplitude`: start angle), `spring` (inputs K, M, D; `amplitude`: start position), `relay` (Signal, Trigger; `op` 0 normally open, 1 normally closed), `flip_flop` (`op` 0 RS (S,R), 1 D (D,CLK,R), 2 JK (J,K,CLK,R), 3 T (T,CLK,R); `output` Q, `output_not` complementary output, `initial_q` boolean, default false; R is asynchronous and dominant), `shift_register` (inputs D,CLK,R), `binary_counter` (inputs EN,CLK,R), both with `bits` (1–16, default 4), `bit_outputs` (channel names Q0 to Qn, low bit first), `output` (unsigned numeric value)), `rms` (`period`), `sample_hold` (inputs A, T), `multiplexer` (A, B, S), `interpolation` (`points`: text of `x:y` pairs), `window` (`op`: 0 highest, 1 lowest, 2 spread; `period`), `noise` (`op`: 0 uniform, 1 gaussian; `amplitude`), `saturation` (`min`, `max`), `dead_zone` (`threshold`: width), `ramp` (`gain`: units per second), `derivative`, `average`, `debounce`, `delay` (`period`, seconds), `extremum` (inputs A, R; `op` 0 highest, 1 lowest), `edge` (`op` 0 rising, 1 falling, 2 both), `formula` (formula block: an expression of `a`, `b`, `c`, `t`, `dt` and `out`; stopwatch: `op` 0 while A is on, 1 start/stop on each press), `op` (generator: 0 sine, 1 square, 2 triangle, 3 saw, 4 random; logic: 0 AND, 1 OR, 2 XOR, 3 NOT, 4 NAND, 5 NOR, 6 XNOR, 7 BUF; math: 0 +, 1 −, 2 ×, 3 ÷, 4 min, 5 max, 6 abs; timer: 0 delay, 1 pulse, 2 blinker), `inputs` (one item per input: a channel name, or a fixed number; the generator EN port corresponds directly to `enabled_if`), `output` (channel written), `period` (generator, timer duration, smoothing time constant, in seconds), `amplitude`, `offset`, `threshold`, `hysteresis`, `gain`, `kp`, `ki`, `kd`, `min`, `max`, `label`, `accent` (legacy `shown` is migrated to `visible_if`); blocks with `params`, `output` and `bit_outputs`: `circuit`, `motor`, `sensor`, `grafcet`, `cam`, `rack`, `belt`, `tristate`, `bus_resolve`, `totalizer`, `midi_monitor`, `midi_transpose`, `midi_filter`, `midi_scale`, `arpeggiator`, `drum_machine`, `midi_note`, `midi_player`, `midi_recorder`, `midi_clock` (see [Simulation](domains/simulation.en.md) and [Audio](domains/audio.en.md)) |
| `truth_table` | `op` (0 AND, 1 OR, 2 XOR, 3 NOT, 4 NAND, 5 NOR, 6 XNOR, 7 BUF, 8 half adder, 9 full adder, 10 multiplexer, 11 demultiplexer, 12 decoder, 13 custom), `inputs`, `outputs` (arrays of channel names, custom 1–6 inputs and 1–8 outputs), `rows` (custom only, one output bit mask per binary input combination, first input most significant, first output least significant) |
| `algorithm` | `kind` (0 start, 1 end, 2 assignment, 3 condition, 4 loop, 5 end loop, 6 run control, 19 input, 20 output, 21 step (`operation` 1: initial), 22 transition (`left` receptivity, `right` delay), 23 action (`operation` 0 continuous, 1 set, 2 reset)), `program`, `name`, `next`, `otherwise`, `variable`, `left`, `right`, `operation`, `left_channel`, `right_channel`, `output`, `flowchart` (drawn with flowchart shapes) |
| `speaker` | `source` (`file`, `tone`, `midi`, `bus`), `audio_in`, `audio_out` (bus), `device` (output device name, empty for system default), `file` (project asset), `gate` (0/1 trigger channel), `pitch` (Hz or MIDI note channel), `pitch_value` (fixed fallback), `volume_channel`, `volume` (0–100%), `wave` (0 sine, 1 square, 2 triangle, 3 noise), `loop` (file plays while gate is high) |
| `audio` | `kind` (0 player, 1 synth, 2 buzzer, 3 amplifier, 4 distortion, 5 echo, 6 delay, 7 reverb, 8 chorus, 9 equalizer, 10 WAV recorder, 11 audio input), `device` (input device name, empty for system default), `audio_in`, `audio_out`, `midi_in`, `file`, `gate`, `frequency_channel`, `frequency`, `gain_channel`, `gain` (percent for sources, dB for amplifier), `drive_channel`, `drive` (dB), `time_channel`, `delay_ms`, `feedback_channel`, `feedback` (%), `mix_channel`, `mix` (%), `wave`, `loop`, `decay_channel`, `decay` (s), `rate_channel`, `rate` (Hz), `depth_channel`, `depth` (ms), `low_channel`, `mid_channel`, `high_channel`, `low`, `mid`, `high` (dB); player: `speed` (0.25 to 4), `speed_channel`, `position_channel` (position in %); input: `channels` (0 stereo, 1 left, 2 right, 3 mono), as for `speaker`; `kind` 12 filter (`wave`: type), 13 compressor, 14 noise gate, 15 tremolo, 16 flanger, 17 auto-wah, 18 bit crusher, 19 cabinet, 20 saturation, with `threshold`, `ratio`, `q`; synth `wave` (4 sawtooth) and `patch` (words `cutoff=800 fm=2`, see [Audio](domains/audio.en.md)) |
| `control` | `kind` (`switch`, `button`, `slider`, `knob`, `selector`, `stepper`, `radio`, `stop`, `lever`, `joystick`, `keypad`, `piano`, `mixer`, `range` (`channel`: low, `channel_y`: high; `high`: high at start); `log`: logarithmic travel; `channel_y`: the upward value of `joystick`; `piano`: `min` and `max` are its lowest and highest MIDI notes, `midi_in_bus` and `midi_out_bus` are event buses; `mixer`: `options` lists the channels of its strips, `channel` is the master, `audio_inputs` lists the audio buses per strip and `audio_out` is the output bus), `channel` (name under which the value is written in `ui.data`), `value` (at the start), `label`; `min`, `max`, `step`, `decimals`, `unit` (slider, knob); `latch` (button that stays pressed); `options` (names of the positions of a selector, whose value is the index); `color`, `accent`, `background` |
| `instrument` | `kind` (`dial`, `digital`, `thermometer`, `bar`, `ring`, `led`, `meter`, `panel`, `tank`, `trend`, `compass`, `vu`, `segments`, `xy`, `light`, `pipe`, `pump`, `valve`, `alarms`, `plot` (with `formula` of x, a, b, t and `x_min`, `x_max`; a from `channel`, b from `channel_y`), `pendulum`, `spring`, `formatted` (with `format`: `{}`, `{x}`, `{b}`, `{t}`), `positions` (with `options`, lit by rank), `table` (`options`: the channels listed), `analyzer`, `scope`, `spectrogram` (`bus`: the sound bus listened to), , `vector` (array channel as bars), blocks `collect` (`op` 0 history with `period` and `max` values, 1 A, B, C) and `array` (`op`: 0 item B, 1 size, 2 sum, 3 mean, 4 minimum, 5 maximum), `convert` (`op`: 0 °C→°F, 1 °F→°C, 2 °C→K, 3 K→°C, 4 °→rad, 5 rad→°, 6 m/s→km/h, 7 km/h→m/s, 8 bar→psi, 9 psi→bar, 10 ratio→dB, 11 dB→ratio, 12 round to the step `gain`) and `quality` (`op`: 0 quality, old after `period` s; 1 age; 2 timestamp); `channel_y`: the upward value of `xy`, the acknowledge channel of `alarms`), `channel` (name of a value of `ui.shared`, `ui.data` or a form), `value` (shown without a channel), `min`, `max`, `scale` and `offset` (applied to the value of the channel), `unit`, `label`, `decimals`, `warn` and `alarm` (start of the orange and red zones; absent = none), `threshold` (LED), `color`, `accent`, `background`; `alarm_map` (`options`: channels), `horizon` (`channel` pitch, `channel_y` roll), `equation` (`format` as in LaTeX), `calendar` (`options`: “2026-12-31 text”) |

## recording.json

```json
{ "format": 1, "duration": 62.5, "date": "2026-12-31 18:30", "voice": 0, "data": "{}",
  "slides": ["Title of slide 1", "..."],
  "events": [ [0.000, "overview"], [3.2, "step", 0, -1], [3.4, "view", 600, 600, 1200, 0] ] }
```

`slides` lists the titles at the time of the recording: a slide moved since is found again by its title. Each event is an array: its time in seconds, its kind, then its values.

| Kind | Values |
|---|---|
| `overview` | optionally the place in the narration |
| `step` | slide, widget (`-1`: the whole slide), optionally the place in the narration (`-1`: none), then `1` when the widget came without zooming |
| `view` | centre `x`, `y`, size in units along the short side of the view, angle in radians |
| `media` | slide, widget: a video or a sound was played or paused |
| `mouse`, `wheel` | `x`, `y` |
| `button`, `key`, `text` | button and state; key name and state; code point |
| `ink` | operation (tool, begin, point, end, erase, undo, clear), then its values |

`narration.m4a` is AAC, mono, 96 kbit/s.

## A widget file (.evw)

A zip archive that holds:

- `widgets.json`: `{ "format": 1, "widgets": [ ...widgets as above... ] }`;
- `manifest.json` (optional): `name`, `description` and `guide` (Markdown), each an object of texts by language code (`{ "en-us": "...", "fr-fr": "..." }`), then `author` and `version`. The file carries its own translations: Evisto shows the language of the interface, else another variant of it, else English, else the first one;
- `thumbnail.png` (optional): the picture of the library;
- `assets/`: the files the widgets use.

It is made by **Edit > Export the selection as a widget file...** and read by **Edit > Import a widget file...**.
