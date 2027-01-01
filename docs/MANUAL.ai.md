# Evisto: reference for AI

Presentations, dashboards, simulation and device control in one tool: slides hold text, media, shapes, charts, widgets and Python scripts linked by channels.
Related: PYTHON-API.ai.md (scripts), BRIDGE.ai.md (UI testing), CONNECTORS.en.md, MCP.en.md, FORMAT.en.md, domains/{simulation,audio,instrumentation,edition}.en.md.

## Files, start
- `.evo` = zip with all media (default); **File > Save in a folder** for separate files (`assets/` for linked documents).
- Needs Python 3.12+ for scripts and advanced grammar. Examples with guides: **Help > Examples**.
- `evisto talk.evo#3` opens at slide 3. `--renderer vulkan|opengl` (or `IMGUI_APP_RENDERER`), `--gpus`, `--gpu NAME|N`.
- Portable edition: a `portable` file beside `evisto.exe` keeps everything in `data/` (`tools\portable.ps1`). User material: `fonts`, `templates`, `templates/slides`, `lang`, `data`.
- Edition `-grammar` adds the grammar checker.

## Presentation settings (Edit > Presentation properties)
- Theme: Evisto, Night, Ocean, Forest, Sunset, Black and white, Paper, Light (own colors kept). "Take from a presentation" copies styles.
- Layout: rectangle (default), wheel, S path, line, grid, free, stars (**Centre** slides), spiral, tree or nested (slide **Level**; tree: **Grow to the right**).
- Slide shape: squares, discs, none. Extra links: right-click slide > **Link to another slide**.
- Per slide: **Linked/Free** placement (X/Y, scale, angle, width, height), **Scale**, **Angle**, transition, notes, **Step of the talk**, **Steps without zoom**, **Routes** (comma separated; chosen in View > Route), **Order of steps**.
- Transitions: camera flight, cross-fade, sliding page, turning card, zoom through; **Pace** curve. Highlight: veil, blur, enlargement, shadow, frame, glow (per widget override). **Opening** effect.
- **Start automatically**, **Full-screen script** (single script widget), **Start again at the end**, **After**/**Before** presentation (`next.evo#3`), planned length, language, background image.

## Talk
- Present: F5 (start), Shift+F5 (here), F5 leaves. F11 current widget full screen.
- Next/previous: Right/Left, PageDown/Up; Alt+Right without zoom; Space/Ctrl+Space next/previous slide. Home or C overview, Up/Down zoom level, wheel/+/- zoom (Shift faster), right-drag pans. Alt+click or Enter follows a link; Alt+Left returns. F12 FPS.
- Pen/highlighter/eraser P/H/E (Escape closes tool; **Keep** saves strokes as shapes). Presenter screen Ctrl+P. Rehearsal Ctrl+F5.
- Comments: Ctrl+Alt+M (creation mode only, never exported).
- Recording: Shift+F6 window, F6 play; voice/narration, cut steps, edit durations, Loop. **Export as video**: MP4 up to 3840x2160; 9:16 option with automatic durations, music, safe margins.

## Editing
- New: Ctrl+N (model, layout, shape, theme). Models: Talk, Sections, Timeline, Cards, Pitch, Project, Report, Meeting, Lesson, Quiz, SWOT, Gantt, Kanban, Mind map. Slide library via **Add**; **Save as a model**.
- Import: `.pptx`/`.odp` (File > Import or drop).
- Creation mode Ctrl+E, properties F4. Enter edits text on slide. Shift+rotate: 15° steps; Ctrl+drag ignores guides. Ctrl+A, Ctrl+G/Ctrl+Shift+G group, Ctrl+D duplicate, Ctrl+Shift+D duplicate with new channels (`name_2`), Ctrl+F find/replace (renames channels), Ctrl+K command palette, Ctrl+Z/Y, Ctrl+H history (100 versions), Ctrl+L log, Ctrl+I inspector, Ctrl+, preferences.
- Widget/slide flags: **Visible** (hidden = skipped, not in PDF, still reachable by script), **Locked**; **Layers** by shared name. Copy/Paste style. Multi-selection: **Channels: find/Replace with**.
- **Appearance** effect reveals a widget at its step. **View > Timeline of appearances**.
- Autosave copy every 20 s; **View > Profile** shows costs.

## Widgets (+ Widget library)
- Widget files `.evw` (export selection; name, description, guide per language, author, version, picture). Imported scripts wait for review.
- **Text**: Markdown (tables, images `align`, width), LaTeX `$$...$$` / inline `$...$`, shared **Styles**.
- **Image** (PNG JPEG BMP GIF TGA; crop, mask, opacity, perspective), **PDF page**, **Code** (C, C++, C#, Java, JS, JSON, Python, Rust, shell, SQL), **Video/sound** (MP4 MOV WebM MP3 WAV FLAC), **QR code** (`{{name}}` allowed), **Live vote** (local network web page + QR; hide/clear results), **Clock/countdown/stopwatch**, **Camera** (or another slide as **Source**), **Form** (fields: text, number, choice, checkbox, slider, button, copy button).
- **Shapes**: many presets (arcs, rings, special arrows with sweep/thickness/radius), line heads, **connectors** (snap to side dots/symbol terminals; right-click **Connect**), pen, polygon, curve, edit points, combine/offset, **SVG/DXF** (paste SVG; One colour; Split into shapes), media library + **My elements**.
- **Data** (tables/charts): CSV, paste, or typed; UTF-8/16, Windows-1252; **Follow the file**, **Reload**; **Computed** (`total = price * quantity`), **Filter** (`total > 100`, `Name ~ an`, `!~`); column = `c1` or title with non-alphanumerics as `_`; `row`. Charts: bars, horizontal, line, area, bars+line, pie, donut, treemap, stacked, waterfall, funnel, histogram, box plot, scatter, bubbles, radar, heat map. Export PNG/CSV.
- **Presentation** button / **Thumbnail** linking another `.evo`.

## Channels
- A channel = named value written and read by widgets, forms, controls, blocks, connections, scripts. Same name = connected. Last write wins unless the inspector's arbitration says otherwise (last, priority, min, max, sum). Fixed: `on off true false pi tau e g`. Booleans count 1/0, numeric text as number; 0 false.
- Inspector (Ctrl+I): value, sources, **Force**, **initial**, rename, max rate, threshold, curves (pause, CSV export, scales, trigger, single), pause/step/speed of simulation.
- Text `{{name}}`, `{{x:.2f}}`, `{{x:d}}`, `{{x:.1%}}`, `{{name|fallback}}`. **Shown if**: `quiz`, `!quiz`, `quiz.score >= 3`, `city == Paris`. **Behavior > Enabled** also takes a condition (disabled block writes 0).
- Wires (creation mode): drag output to input; waypoints by double-click; shapes curved/straight/right angle/around widgets; View > Channel wires (Hidden/Permanent/Activity, Ctrl+W).
- CLI: `evisto --set cpu=93 "note=Done"` (live until presentation closes).

## Instruments
Kinds: needle dial, digital, thermometer, bar graph, ring gauge, LED, multimeter, panel meter, tank, recorder, compass, VU meter, seven segments, XY scope (Channel X/Y), traffic light, pipe, pump, valve, alarm log (**Acknowledge**), formatted display (`{} {x} {b} {t}`), position indicator, live table, audio analyzer/oscilloscope/spectrogram (**Sound bus**), timing diagram, key figure (**Target**), array bars.
Settings: Channel, Fixed value, Minimum, Maximum, Decimals, Unit, Label, Multiply by / Then add, Warning from, Alarm from, Lit above, colors.

## Controls
Switch, push button (**Stays pressed**), slider (Min, Max, Step), knob, selector (**Positions**), stepper, button row, emergency stop, toggle lever, joystick (X/Y), range (Low/High channel), logarithmic option, keypad, piano (MIDI numbers), mixing desk (**Strips**). **Value at the start**; auto channel names (`switch1`).

## Blocks (Simulation; computed every frame, not saved; loops lag one frame, order = widget list)
Generator, Relay, Threshold, Logic gate (AND OR XOR NOT NAND NOR XNOR BUF), Truth table widget, Flip-flop RS/D/JK/T, Shift register, Binary counter, Operation, Timer (delay/pulse/blinker), Smoothing, Integrator, Counter, PID (SP, PV), Formula (`a b c t dt out`), Stopwatch, Pendulum, Spring, Saturation, Dead zone, Ramp, Derivative, Moving average, Peak hold, Edge detector, Debounce, Delay, RMS, Sample and hold, Multiplexer, Interpolation (`x:y`), Sliding window, Noise, Array, Array reading, Conversion, Channel quality, Adder, Word comparator, Register, RAM, ROM, ALU (OP 0 add,1 sub,2 AND,3 OR,4 XOR,5 NOT,6 shl,7 shr), Quartz clock, Programmable counter, State machine (`from>to:condition`), Time schedule, Transfer function (`num / den`, order ≤4), ADSR, Encoder, Decoder, Bus merge/split.
- Drawings: Pendulum, Spring and mass, Function plot `y=f(x,a,b)`; mechanisms with **Dimensions** `key=value` (slider-crank, cam, rack, belt, screw, cylinder), each with a matching block.
- **Gear**: teeth, pressure angle, dedendum, spokes, bore, **Speed** or channel, **Meshes with**, **Output** angle.
- **Physics** widget: world (name, gravity, in a plane, precision, reset); bodies (Fixed/Free/Guided/Sensor, copies); joints (fixed, ball, hinge, slider, distance; limits, spring, motor); channels in (force, torque, speed/position, motor target) and out (position, angles, speeds, contact, touches).
- Any text/image/shape etc.: **Behaviour > Physics** None/Fixed/Free (friction, bounce; slide gravity, closed edge; 100 units = 1 m).

## Connections (Inputs / outputs; must be allowed at each opening; values not saved)
- MQTT (topics Receive/Send, wildcards, JSON field, ON/OFF, retain, TLS 8883), HTTP (polled JSON; send `{on}`/`{value}`; POST/PUT body), Modbus TCP/RTU (`hr100`, `ir5`, `co3`, `di2`, suffix `s` signed, `f` float), Serial text or binary (`2:u16`, `AA 55 01 {u8}`), UDP, OSC, WebSocket, HID, Bluetooth LE (Windows), MIDI (`cc7 note60 bend keys`, `/2` channel), Joystick/gamepad, File (`.txt .log .csv .json`; Text/Log/JSON; **Allow writing**).
- Safety: **Read only**, **Silent after** + **Safe value**. Channels `talk.next`/`talk.previous` drive the talk.
- View > Connections: state, log, record/replay virtual device (`seconds,channel,value`), units and range conversion.

## Audio
Player (speed, position %), synth (wavetable), SoundFont, sampler, buzzer, mixer (`name_pan -100..100`, `name_mute`, `name_solo`), amplifier, distortion, echo, delay, reverb, chorus, phaser, EQ, de-esser, convolution (≤4 s), WAV recorder, audio input, speaker, MIDI quantize/learn. Ports: circle control, diamond MIDI, square stereo audio (same types only).

## Algorithms and project
- Algorithm widgets: Start, End, Assignment, Condition, Loop/End loop, For, Repeat until, Break, Continue, List ops, Delay, Wait, Function/Call/Return, Run control; named blocks linked by ports; channels as `$name`. Flowchart category (adds Input/Output). Grafcet: steps, transitions (receptivity expression), actions; `program.step` = 1.
- **Gantt**/**Kanban** share project tasks; channels `<prefix>_progress _remaining _late _work _milestones`; with `"chrome": false`, `"commands": "plan"` they follow `plan_scale/filter/search/group/lanes` and buttons `plan_add_task/add_group/edit/baseline/settings/delete`.

## Applications
**Applications > Configure**: a slide becomes a tab app (widgets only; **Anchors**, **Fixed size**); data saved to `<name>-data.evo`; **Open in application mode**. Translations: `@KEY` texts, `"translations": {"fr-fr": {...}}`; action link `lang:fr-fr[|file.evo]`.

## Links
Widget **Link** (Alt+click): web page, file (confirmed), `.md` (`guide.fr.md` variant), command (confirmed), presentation (`details.evo#3`; slide **Leads to**), **Script action** (`ui.action("name")`).

## Generative widget
fractal, noise, Truchet, particles, reaction-diffusion, L-system, Landscape (2.5D), Shader (`vec4 shade(vec2 uv)`; needs trust), 3D solid (cube, sphere, torus, relief; orbit/isometric/first person; camera path lines `x y z [tx ty tz]`). Parameters A/B, Speed, channels; **Picture name** → `gen:name`; **Output** and **Data** channels.

## Scripts (see PYTHON-API.ai.md)
Double-click to edit (completion, breakpoints, record a frame; Ctrl+K comment). Permissions: menu light red (none run), orange (per presentation, default), green (all run).

## Export
PDF (per step or slide, selectable text), PNG per step/slide + overview (1280–7680 wide, 16:9), `.evw` widgets, MP4, Ctrl+Shift+C copies slide/widget as picture. File > Information: optional metadata.

## Assistant (MCP)
Preferences: **Let an assistant drive Evisto**, **Copy the settings** → `{"mcpServers":{"evisto":{"command":".../evisto.exe","args":["--mcp"]}}}`. Changes are undoable; locked slides and unsaved presentations protected; written scripts need user approval.
