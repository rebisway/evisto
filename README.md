# Evisto

*Version française : [README.fr.md](README.fr.md).*

**Dynamic presentations, dashboards, simulation, control.** With Evisto, your slides do more than show text and pictures: they hold live instruments, running simulations and real devices plugged in as you speak. Instead of explaining how a system works, you run it in front of your audience.

![A pumping station, a studio, mechanics, connected devices, curves and alarms](docs/images/showcase.png)

## Dynamic presentations

Slides sit on a wheel, a timeline, a grid, a spiral, a tree, or anywhere on a table. The camera glides from the big picture down to a detail, so the audience always knows where they are.

![From the whole talk to a slide, then to one of its elements](docs/images/navigation.gif)

Evisto is also a complete presentation tool: presenter view, timed rehearsals, freehand annotations. A video or a sound starts on its own when its step comes.

Record your talk once, with your voice if you like, and Evisto replays it by itself: on a stand, on a screen in a hall, or for those who missed it. Narration can be added afterwards, each step's duration can be adjusted, and the whole talk exports to MP4 up to 4K, or to a vertical 9:16 video for social networks.

![A recorded talk playing by itself, then paused](docs/images/playback.gif)

For creating, Evisto provides tools to write Markdown on the slide, draw, link shapes with connectors, import SVG or DXF files, turn a data table into a chart, and insert highlighted code, images, video or sound. The **File > New presentation** window shows templates, layouts and themes as thumbnails.

| Layouts | Presenter view |
| --- | --- |
| ![Layouts](docs/images/layouts.png) | ![Presenter view](docs/images/presenter.png) |

## Dashboards

The library offers some twenty instruments (dials, seven-segment displays, tanks, chart recorders, traffic lights, pumps, valves, an alarm log, an XY oscilloscope, a function plotter…) and a dozen controls to use during the talk: switches, sliders, knobs, a joystick, a keypad, a piano keyboard and a mixing desk.

To link a control to an instrument, drag a wire between them. The dial now follows the slider, and you haven't written a line of code.

| A studio: piano, mixing desk and VU meters | A pumping station and its alarms |
| --- | --- |
| ![Studio](docs/images/studio.png) | ![Plant](docs/images/plant.png) |

## Forms and polls

Quotes, graded quizzes, budgets and surveys are built with the mouse, without code. Answers are saved with the presentation and feed the texts and charts of other slides.

To poll the room, a vote slide shows a QR code: the audience scans it, a web page opens on their phone, and the bars grow as the answers come in. Evisto serves that page itself on the local network, with no account and no Internet connection. Any address can also become a QR code, and it can follow a form answer.

| Forms, quiz and summary | Audience poll through a QR code |
| --- | --- |
| ![Forms](docs/images/forms.png) | ![Poll](docs/images/poll.png) |

## Simulation

Calculation blocks run a process right on the slide: signal generators, thresholds, logic, timers, filters, integrators, counters, a PID controller, a stopwatch and free-form formulas. A pendulum and a mass-spring system are solved in real time too.

Wire the blocks together as you would draw a diagram, then change a setting mid-talk and watch what happens.

| Mechanics: pendulum and spring | Curves and Lissajous figures |
| --- | --- |
| ![Mechanics](docs/images/lab.png) | ![Functions](docs/images/functions.png) |

## Control

Instruments display real measurements and controls drive real equipment, through these connections:

| Connection | Typical uses |
| --- | --- |
| **MQTT** | Zigbee sensors (Zigbee2MQTT), Home Assistant, ESPHome |
| **HTTP** | Shelly and Tasmota plugs, JSON REST APIs |
| **Modbus TCP** | PLCs, energy meters, inverters |
| **Serial port** | Arduino, ESP32 and other boards |
| **MIDI** | keyboards, controllers and synthesizers |
| **Gamepad** | USB or Bluetooth joysticks and controllers |

For safety, a presentation only goes on the network once you have allowed it.

![A Zigbee sensor, a Shelly plug and an Arduino board](docs/images/tutorial-4.png)

## Python and AI assistants

When blocks aren't enough, a few lines of **Python** will do: a geometry figure to reshape, a physics experiment, a quiz whose results appear on another slide, a game. Scripts share the same channels as the instruments.

| Drag the corners | Physics in motion |
| --- | --- |
| ![A triangle and its remarkable lines](docs/images/canvas.gif) | ![A double pendulum and an orbit](docs/images/physics.gif) |

An AI assistant can also create and edit your slides through **MCP** (Model Context Protocol), and even keep a dashboard up to date while you present it: [see how](docs/MCP.en.md).

![A dashboard turns red, then goes back to normal](docs/images/dashboard.gif)

## Graphics card

Shaders and 3D solids in widgets and scripts (`ui.shader`, `ui.mesh`, `ui.read`), under Vulkan or OpenGL, with a choice of card and a speed test. The GPU tutorial and the Bourgade game, in the examples menu, put them to work.

## Sharing

A presentation is a single `.evo` file. It exports to PDF, PNG images or video. The interface comes in three themes and seven languages: English, French, German, Spanish, Italian, Dutch and Brazilian Portuguese.

## Quick start

1. Install Evisto with `Evisto-<version>-setup.exe`, or unzip the portable version and run `evisto.exe`.
2. Open **Help > Examples > tutorials** and follow the [tutorials](docs/TUTORIALS.en.md); each one takes a few minutes.
3. The **arrow keys** move through the talk, **F5** presents full screen and **Ctrl+E** switches to creation mode.

## Examples

All of them are in the **Help > Examples** menu.

**Visualize and simulate**

| Example | Aim |
| --- | --- |
| [`tutorials`](samples/tutorials) | the result of each [tutorial](docs/TUTORIALS.en.md): dashboard, simulation, physics, real devices, gamepad and MIDI |
| [`plant`](samples/plant) | a simulated pumping station (pump, valve, alarms, emergency stop), then the same one hooked up to a Modbus PLC |
| [`lab`](samples/lab) | a pendulum and a spring solved live, a function plot, Lissajous figures |
| [`studio`](samples/studio) | a piano keyboard and a mixing desk wired to the computer's synthesizer, and a real MIDI keyboard shown on screen |
| [`blocks`](samples/blocks) | the signal blocks on curves: limits, ramp, derivative, average, peak, edges, debounce and delay |
| [`instruments`](samples/instruments) | dials, displays, thermometer, LEDs and multimeter, driven by a form, a script, a control panel, a tank regulated by blocks, then a gear train |
| [`signals`](samples/signals) | two function generators, a multiplexer and an oscilloscope with a trigger and an X-Y mode |
| [`heating`](samples/heating) | a heated room simulated block by block, from the thermostat to the recorder |
| [`home`](samples/home) | sensors and a lamp of a home through MQTT (Zigbee2MQTT, Home Assistant) |
| [`dashboard`](samples/dashboard) | a control room whose figures and colours change in real time |

**Interact and program**

| Example | Aim |
| --- | --- |
| [`interactive`](samples/interactive) | geometry, physics, probability, fractals and two games |
| [`forms`](samples/forms) | a quote, a graded quiz, a budget, a survey and a summary that fills itself in |
| [`survey`](samples/survey) | a form built with the mouse, no Python, and the slide that shows its answers |
| [`data`](samples/data) | tables and charts, from CSV files or typed in the presentation |
| [`python-examples`](samples/python-examples) | twelve short scripts to learn from |

**Present and tell**

| Example | Aim |
| --- | --- |
| [`welcome`](samples/welcome) | a guided tour of Evisto |
| [`cybersecurity`](samples/cybersecurity) | a complete one-hour training in English, French, German and Spanish: eight linked chapters, quizzes, votes and simulations |
| [`timeline`](samples/timeline) | a short history of computing, along a line |
| [`network`](samples/network) | four stars joined by their centres |
| [`planets`](samples/planets) | the solar system on a spiral |
| [`orchestra`](samples/orchestra) | the instruments of the orchestra as a tree |
| [`roadmap`](samples/roadmap) | the steps of a product, with a live budget |
| [`project`](samples/project) | a kick-off meeting: Gantt chart, kanban board, clock, risks shown step by step, countdown |
| [`trip`](samples/trip) | a trip planned on a table: map, itinerary, budget, checklist |
| [`shapes`](samples/shapes) | shapes, connectors, freehand drawing, SVG and DXF |
| [`cheatsheet`](samples/cheatsheet) | Python in nine cards |
| [`japanese`](samples/japanese) | the four seasons of Japan, in Japanese, with animated drawings and a reading quiz |

## Documentation

| | |
|---|---|
| [Tutorials](docs/TUTORIALS.en.md) | dashboards, simulations and real devices, without code |
| [User manual](docs/MANUAL.en.md) | every widget, block and connection; present, create, share |
| [Script tutorial](docs/SCRIPT-TUTORIAL.en.md) | bring a slide to life with Python, step by step |
| [Python API](docs/PYTHON-API.en.md) | every function available to scripts |
| [Driving Evisto from outside](docs/MCP.en.md) | connect an assistant or your own program, through MCP |
| [File format](docs/FORMAT.en.md) | the presentation file, widget by widget |
| [Languages](docs/LANGUAGES.md) | translate the interface |

## Build

Evisto is written in C++20 with [Dear ImGui](https://github.com/ocornut/imgui) 1.92, GLFW, and Vulkan..

Clone it with its submodules, then build with Visual Studio (open `evisto.sln`) or with CMake:

```
git clone --recursive https://github.com/rebisway/evisto.git
cd evisto
cmake -S . -B build
cmake --build build --config Release
```

Three libraries come as submodules in `third/`:

| Submodule | Usage |
| --- | --- |
| [imgui-app](https://github.com/rebisway/imgui-app) | Window, main loop, fonts, test bridge, platform layer; it includes Dear ImGui 1.92.1 and GLFW |
| [imgui-widgets](https://github.com/rebisway/imgui-widgets) | Property forms, the Markdown renderer `imgui-md`, the text editor `imgui-prose` |
| [grammar-engine](https://github.com/rebisway/grammar-engine) | The grammar checker, in Python |

To work on one of these libraries and on Evisto at the same time, place it in a folder of the same name beside `evisto` (`../imgui-app`...) and leave the submodule out. Hunspell, ImPlot and the Python headers are in `third/` too.

**Multimedia** uses miniaudio for audio on all platforms. Windows uses Media Foundation for video and Windows.Data.Pdf for PDF rendering. Linux and macOS use GStreamer and Poppler. On macOS, install the development dependencies with `brew install gstreamer poppler pkg-config` before building.

**Python 3.12 or later** powers the script widgets and the full grammar checker. Evisto loads it on demand, and the build copies the `grammar-engine` package beside the executable.

One script makes a release for Windows: the Release build of the solution, the installer ([Inno Setup](https://jrsoftware.org/isinfo.php) 6) and a portable zip, in `dist/`, with the version of `src/common/version.h` (`-SkipBuild` keeps the current build; `-Grammar` makes the edition with the grammar engine, about 64 MB more):

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

The installer alone, after a Release build:

```
iscc installer\evisto.iss
```

On **Linux**, one script installs the packages of the build, compiles Evisto and makes a Debian package in `build-linux` (Ubuntu 24.04, Linux Mint 22 or a derivative; run it on the oldest system you want to support):

```
sh linux/build-deb.sh
sudo apt install ./build-linux/evisto_*.deb
```

The package puts the program and its resources in `/usr/lib/evisto`, with a link in `/usr/bin`, a menu entry and the icons; the `.evo` files open with Evisto. It works with the Python 3.12 or later of the system. Your settings go in `~/.local/share/evisto`.

## Layout of the repository

| Folder | Content |
| --- | --- |
| `src/model` | Presentation, slides, widgets, fields filled in by scripts, JSON |
| `src/view` | Camera, layouts, renderer, fonts, textures, syntax highlighting |
| `src/ui` | Application: navigation, creation mode, presenter screen, history, links, toolbar, log, preferences |
| `src/analysis` | Spelling and grammar |
| `src/script` | Python: script widgets, forms, canvas, charts, keys and sounds, risk analysis |
| `src/media` | Audio routing and scripts (miniaudio), video and export (Media Foundation or GStreamer), PDF (Windows.Data.Pdf or Poppler) |
| `src/export` | PDF export (PNG images: `ui/app_export`) |
| `src/common` | Languages, log, JSON, SHA-256, utilities |
| `lang` | Interface languages |
| `docs` | Manual, script tutorial, Python API, MCP, languages |
| `samples` | Example presentations |
| `templates` | Outlines for a new presentation |
| `installer` | Inno Setup script |
| `third` | Submodules, Hunspell, ImPlot, Python headers |
| `tools` | Release script, generator of the icon |

## License

Evisto is free software under the **GNU Affero General Public License 3.0 or later** (see [LICENSE](LICENSE)). The third party components keep their own licenses: Dear ImGui, ImPlot, GLFW, md4c, stb (MIT, zlib, public domain), imgui-md, imgui-prose and grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), the headers of CPython (PSF license), the lexicon of Grammalecte (MPL 2.0), the fonts DejaVu and Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
