# Evisto

*Version française : [README.fr.md](README.fr.md).*

**Show how things work, live.** Evisto is a visualization tool for explaining and demonstrating: instruments that move, simulations that run, real devices that answer, all on slides that the camera flies through. Teachers, engineers, makers and trainers show a system working instead of describing it.

![A pumping station, a studio, mechanics, connected devices, curves and alarms](docs/images/showcase.png)

## Make it move

Put **instruments** on a slide (dials, seven segments, tanks, recorders, traffic lights, pumps, valves, pipes, alarm logs, an XY oscilloscope, a function plot) and **controls** the audience can touch (switches, sliders, knobs, a joystick, a keypad, a piano keyboard, a mixing desk). Drag a wire from one to the other: the dial follows the slider. No code.

| A studio: piano, mixing desk and VU meters | A pumping station and its alarms |
| --- | --- |
| ![Studio](docs/images/studio.png) | ![Plant](docs/images/plant.png) |

## Simulate without code

**Blocks** compute at every frame: generators, thresholds, logic gates, timers, smoothing, integrators, counters, a PID regulator, a stopwatch, any formula, and two physical systems solved live, a pendulum and a mass on a spring. Wire them together and a process runs on the slide, ready for "what if?".

| Mechanics: pendulum and spring | Curves and Lissajous figures |
| --- | --- |
| ![Mechanics](docs/images/lab.png) | ![Functions](docs/images/functions.png) |

## Connect the real world

The same wires carry values from real devices, and back to them:

| Link | For |
| --- | --- |
| **MQTT** | Zigbee sensors through Zigbee2MQTT, Home Assistant, ESPHome, any broker |
| **HTTP** | Shelly and Tasmota plugs, REST APIs answering in JSON |
| **Modbus TCP** | PLCs, energy meters, inverters |
| **Serial port** | Arduino, ESP32 and other boards printing their values |
| **MIDI** | keyboards, controllers, synthesizers, in and out |
| **Gamepad** | joysticks and game controllers over USB or Bluetooth |

A presentation only reaches the network once you allow it.

![A Zigbee sensor, a Shelly plug and an Arduino board](docs/images/tutorial-4.png)

## Tell the story

Your slides sit on a wheel, a line, a grid, a spiral, a tree or scattered on a table, and the camera flies from the whole talk down to one detail. The audience always sees where they are.

![From the whole talk to a slide, then to one of its elements](docs/images/navigation.gif)

- **Present** with a presenter screen, timed rehearsals, drawing on the slides, a talk that plays by itself with your voice.
- **Create** with Markdown on the slide, shapes and connectors, SVG and DXF drawings, charts from CSV files or a spreadsheet, code in colour, images, videos and sounds.
- **Start fast**: **File > New presentation** shows each model, layout, slide shape and colour theme in pictures.

| Layouts | Presenter screen |
| --- | --- |
| ![Layouts](docs/images/layouts.png) | ![Presenter screen](docs/images/presenter.png) |

## Go further with Python and AI

A few lines of **Python** in a slide make anything else: a geometry figure to drag, a physics experiment, a quiz whose results fill another slide, a game. Scripts read and write the same channels as the instruments.

| Drag the corners | Watch physics at work |
| --- | --- |
| ![A triangle and its remarkable lines](docs/images/canvas.gif) | ![A double pendulum and an orbit](docs/images/physics.gif) |

Your AI assistant can build and update slides through **MCP**, the Model Context Protocol, for example a dashboard kept live while you present it: [see how](docs/MCP.en.md).

![A dashboard turns red, then goes back to normal](docs/images/dashboard.gif)

## Share

A single `.evo` file holds everything; PDF, PNG and video exports are a click away. Three themes, seven languages: English, French, German, Spanish, Italian, Dutch and Brazilian Portuguese.

## Quick start

1. Install Evisto with `Evisto-<version>-setup.exe`, or unzip the portable version and run `evisto.exe`.
2. Open **Help > Examples > tutorials**, then follow the [tutorials](docs/TUTORIALS.en.md): a dashboard, a simulation, physics, real devices, in a few minutes each.
3. Press the **arrow keys** to move along, **F5** to present, **Ctrl+E** to create.

## Examples

All of them are in the **Help > Examples** menu.

**Visualize and simulate**

| Example | What it shows |
| --- | --- |
| [`tutorials`](samples/tutorials) | the result of each [tutorial](docs/TUTORIALS.en.md): dashboard, simulation, physics, real devices, gamepad and MIDI |
| [`plant`](samples/plant) | a pumping station run by blocks: pump, valve, pipes, alarms, emergency stop, then the same with a Modbus PLC |
| [`lab`](samples/lab) | a pendulum and a spring solved live, a function plot, Lissajous figures |
| [`studio`](samples/studio) | a piano keyboard and a mixing desk playing the synthesizer of the computer, then a real MIDI keyboard on screen |
| [`instruments`](samples/instruments) | dials, displays, thermometer, LEDs and multimeter, driven by a form, a script, a control panel, a tank regulated by blocks, then a gear train |
| [`signals`](samples/signals) | two function generators, a multiplexer and an oscilloscope with a trigger and an X-Y mode |
| [`heating`](samples/heating) | a heated room simulated block by block, from the thermostat to the recorder |
| [`home`](samples/home) | sensors and a lamp of a home through MQTT (Zigbee2MQTT, Home Assistant) |
| [`dashboard`](samples/dashboard) | a control room whose figures and colours change in real time |

**Interact and program**

| Example | What it shows |
| --- | --- |
| [`interactive`](samples/interactive) | geometry, physics, probability, fractals and two games |
| [`forms`](samples/forms) | a quote, a graded quiz, a budget, a survey and a summary that fills itself in |
| [`survey`](samples/survey) | a form built with the mouse, no Python, and the slide that shows its answers |
| [`data`](samples/data) | tables and charts, from CSV files or typed in the presentation |
| [`python-examples`](samples/python-examples) | twelve short scripts to learn from |

**Present and tell**

| Example | What it shows |
| --- | --- |
| [`welcome`](samples/welcome) | a guided tour of Evisto |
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

Evisto is written in C++20 with [Dear ImGui](https://github.com/ocornut/imgui) 1.92 (its dynamic font atlas keeps the text sharp at any size), GLFW, and Vulkan or OpenGL 3 for the drawing (Vulkan when the system has it, else OpenGL; `--renderer opengl|vulkan` or the variable `IMGUI_APP_RENDERER` forces one). It is developed on Windows.

Clone it with its submodules, then build with Visual Studio (open `evisto.sln`) or with CMake:

```
git clone --recursive https://github.com/rebisway/evisto.git
cd evisto
cmake -S . -B build
cmake --build build --config Release
```

Three libraries come as submodules in `third/`:

| Submodule | What Evisto takes from it |
| --- | --- |
| [imgui-app](https://github.com/rebisway/imgui-app) | Window, main loop, fonts, test bridge, platform layer; it includes Dear ImGui 1.92.1 and GLFW |
| [imgui-widgets](https://github.com/rebisway/imgui-widgets) | Property forms, the Markdown renderer `imgui-md`, the text editor `imgui-prose` |
| [grammar-engine](https://github.com/rebisway/grammar-engine) | The grammar checker, in Python |

To work on one of these libraries and on Evisto at the same time, place it in a folder of the same name beside `evisto` (`../imgui-app`...) and leave the submodule out. Hunspell, ImPlot and the Python headers are in `third/` too.

**Video and sound** use Media Foundation and XAudio2, both part of Windows.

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
| `src/media` | Video and its export (Media Foundation) and the sounds of scripts (XAudio2) |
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
