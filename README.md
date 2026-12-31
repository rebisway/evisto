# Evisto

*Version française : [README.fr.md](README.fr.md).*

**Evisto brings together presentation, supervision, control and simulation:** on your slides, instruments measure, controls act on your equipment and models compute. You no longer describe a system, you show it at work.

![A pumping station, a studio, mechanics, connected devices, curves and alarms](docs/images/showcase.png)

## What it does

### Present

Slides sit on a square or a rectangle, a wheel, a timeline, a grid, a spiral, a tree or anywhere on a table, and the camera glides from the overview down to a detail. Presenter view, timed rehearsals, annotations, named routes. A recorded talk replays by itself and exports to MP4, landscape or vertical.

![From the whole talk to a slide, then to one of its elements](docs/images/navigation.gif)

### Create

Markdown written on the slide, shapes and connectors, freehand drawing, SVG and DXF, images, video, sound, highlighted code, tables and charts, forms, quizzes, polls answered from a phone through a QR code, Gantt and Kanban. A command palette (Ctrl+K), find and replace, grid and guides. PowerPoint and Impress files can be imported.

| Layouts | Presenter view |
| --- | --- |
| ![Layouts](docs/images/layouts.png) | ![Presenter view](docs/images/presenter.png) |

### Simulate and measure

Instruments, controls and calculation blocks are linked by channels: drag a wire and the dial follows the slider. Signals, logic, filters, PID, gears, mechanisms (cam, slider-crank, rack, belt, cylinder), pendulums, visual programs, flowcharts and grafcets that run. The channel inspector shows, records, forces and arbitrates the values.

| Studio | Pumping station |
| --- | --- |
| ![Studio](docs/images/studio.png) | ![Plant](docs/images/plant.png) |

### Let things fall

The Physics widget holds bodies which fall, collide and hold together, with joints, springs and motors, set without code and driven by channels. The texts, pictures and shapes of a slide can fall and bounce too. Scripts add characters, vehicles, cloths and balloons ([manual](docs/MANUAL.en.md#physics)).

| Inverted pendulum, held by a PID | Falling widgets |
| --- | --- |
| ![A pole held upright on its cart](docs/images/physics-pendulum.png) | ![Texts and shapes fall on two tilted planks](docs/images/physics-widgets.png) |

### Control real devices

MQTT, HTTP and HTTPS, WebSocket, UDP and OSC, Modbus TCP and RTU, serial, Bluetooth LE, HID, MIDI, gamepads. A presentation only goes on the network once you have allowed it. Text, log and JSON files are linked the same way, and so are SQLite, PostgreSQL and SQL Server databases, through [modules](https://github.com/rebisway/evisto-modules) installed on request ([connectors](docs/CONNECTORS.en.md)).

![A Zigbee sensor, a Shelly plug and an Arduino board](docs/images/tutorial-4.png)

### A real application environment

Evisto is not only for presentations: it can be used as a true application environment. A slide becomes a program in its own tab, with its buttons, controls, forms, scripts and device links, its data saved apart, its own languages and printing. A presentation can even open directly on its applications. For example, a linked Gantt planning and Kanban board, in **Applications > Models**. The texts of a presentation can be translated into several languages.

![A project planning open in an application tab](docs/images/application-tabs.png)

![The same tasks on the Kanban board](docs/images/application-board.png)

### Script in Python

When blocks are not enough: interactive figures, physics, games, with a debugger. Scripts share the channels of the instruments.

| Drag the corners | Physics in motion |
| --- | --- |
| ![A triangle and its remarkable lines](docs/images/canvas.gif) | ![A double pendulum and an orbit](docs/images/physics.gif) |

### Use the graphics card

Shaders, 3D solids, cameras and computed pictures (fractals, noise, landscapes) in widgets and scripts, under Vulkan or OpenGL. For games and simulations, scripts keep their meshes on the card (`ui.scene3d`) and, under Vulkan, compute on it.

### Work with an assistant

An AI assistant or your own program creates and edits slides through [MCP](docs/MCP.en.md).

![A dashboard turns red, then goes back to normal](docs/images/dashboard.gif)

A presentation is a single `.evo` file, exported to PDF, PNG or video. Three themes, seven languages.

## Quick start

1. Run `Evisto-<version>-setup.exe`, or unzip the portable version and run `evisto.exe` (Windows 10 and 11, 64-bit).
2. Open **Help > Examples** and follow the [tutorials](docs/TUTORIALS.en.md).
3. **Arrow keys** move through the talk, **F5** presents full screen, **Ctrl+E** switches to creation mode.

## Examples

All in **Help > Examples**, by theme; sources in [`samples`](samples).

| Theme | Examples |
| --- | --- |
| Getting started | [`welcome`](samples/welcome), [`tutorials`](samples/tutorials), [`interactive`](samples/interactive), [`shapes`](samples/shapes), [`nested`](samples/nested), [`network`](samples/network) |
| Control and simulation | [`plant`](samples/plant), [`lab`](samples/lab), [`instruments`](samples/instruments), [`signals`](samples/signals), [`blocks`](samples/blocks), [`logic`](samples/logic), [`heating`](samples/heating), [`home`](samples/home), [`dashboard`](samples/dashboard), [`automation`](samples/automation), [`quay`](samples/quay) |
| Data and forms | [`data`](samples/data), [`files`](samples/files), [`forms`](samples/forms), [`survey`](samples/survey), [`generative`](samples/generative) |
| Scripts | [`python-examples`](samples/python-examples), [`algorithms`](samples/algorithms), [`cheatsheet`](samples/cheatsheet) |
| Graphics card | [`gpu-tutorial`](samples/gpu-tutorial), [`physics`](samples/physics), [`shader`](samples/shader), [`bourgade`](samples/bourgade), [`tidewatch-3d`](samples/tidewatch-3d) |
| Audio | [`audio`](samples/audio), [`studio`](samples/studio), [`mixer`](samples/mixer), [`orchestra`](samples/orchestra) |
| Games | [`gamepad`](samples/gamepad), [`falling-blocks`](samples/falling-blocks), [`brick-breaker`](samples/brick-breaker), [`maze-chase`](samples/maze-chase), [`ion-patrol`](samples/ion-patrol), [`glasshouse-leap`](samples/glasshouse-leap), [`canyon-rally`](samples/canyon-rally), [`rivage-grand-prix`](samples/rivage-grand-prix), [`last-parcel`](samples/last-parcel), [`tide-lighthouse`](samples/tide-lighthouse), [`port-of-bad-deals`](samples/port-of-bad-deals), [`wildlands`](samples/wildlands) |
| Work | [`project`](samples/project), [`project-management`](samples/project-management), [`roadmap`](samples/roadmap), [`trip`](samples/trip), [`cybersecurity`](samples/cybersecurity) |
| Culture | [`planets`](samples/planets), [`timeline`](samples/timeline), [`japanese`](samples/japanese) |

### Larger games

Made with Evisto too, in their own repository: [evisto-games](https://github.com/rebisway/evisto-games).

| [Wildlands 2](https://github.com/rebisway/evisto-games#wildlands-2) | [Mendlands](https://github.com/rebisway/evisto-games#mendlands) |
| --- | --- |
| [![A rocket on a planet turning green again](docs/images/game-wildlands-2.jpg)](https://github.com/rebisway/evisto-games#wildlands-2) | [![A quarry where trees and water come back](docs/images/game-mendlands.jpg)](https://github.com/rebisway/evisto-games#mendlands) |
| Six worlds of blocks to explore and repair. **Available** | Bring a ruined land back to life. In progress |

## Documentation

| | |
| --- | --- |
| [Tutorials](docs/TUTORIALS.en.md) | without code |
| [User manual](docs/MANUAL.en.md) | every widget, block and connection |
| [Connectors](docs/CONNECTORS.en.md) | every link, with examples |
| [Script tutorial](docs/SCRIPT-TUTORIAL.en.md) | Python step by step |
| [Python API](docs/PYTHON-API.en.md) | every function of the scripts |
| [MCP](docs/MCP.en.md) | driving Evisto from outside |
| [Bridge](docs/BRIDGE.en.md) | test a presentation from a script, with screenshots |
| [File format](docs/FORMAT.en.md) | the presentation file |
| [Languages](docs/LANGUAGES.md) | translating the interface |

## Build

C++20 with [Dear ImGui](https://github.com/ocornut/imgui), GLFW, Vulkan and OpenGL. Clone with the submodules, then open `evisto.sln` with Visual Studio, or use CMake:

```
git clone --recursive https://github.com/rebisway/evisto.git
cd evisto
cmake -S . -B build
cmake --build build --config Release
```

Audio uses miniaudio; video and PDF use Media Foundation and Windows.Data.Pdf on Windows, GStreamer and Poppler elsewhere (macOS: `brew install gstreamer poppler pkg-config`). Scripts need Python 3.12 or later, loaded on demand.

Tests of the core and of its Python: CMake targets `evisto_core_tests` and `evisto_python_tests`.

Windows release (installer with [Inno Setup](https://jrsoftware.org/isinfo.php) 6, and portable zip, in `dist/`):

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

Debian package on Linux (Ubuntu 24.04, Linux Mint 22 or derivative):

```
sh linux/build-deb.sh
sudo apt install ./build-linux/evisto_*.deb
```

## Layout

| Folder | Content |
| --- | --- |
| `src/model` | Presentation, slides, widgets |
| `src/core` | Channels and simulation, apart from the display |
| `src/view` | Display: camera, layouts, renderer |
| `src/app` | Application: navigation, presenter screen, history |
| `src/editor` | Creation mode and property panels |
| `src/devices` | Network, audio, video |
| `src/script` | Python |
| `src/remote` | MCP |
| `src/generation` | Generation engines |
| `src/import`, `src/export` | Import, export |
| `lang`, `docs`, `samples` | Interface languages, documentation, examples |
| `installer`, `tools` | Installer and tools |

## License

Free software under the **GNU Affero General Public License 3.0 or later** (see [LICENSE](LICENSE)). Third party components keep their own licenses: Dear ImGui, ImPlot, GLFW, md4c, stb, miniaudio, TinySoundFont, imgui-md, imgui-prose, grammar-engine, glslang, Jolt Physics (MIT, BSD, zlib, public domain), Hunspell (MPL/GPL/LGPL), CPython headers (PSF), Grammalecte lexicon (MPL 2.0), DejaVu and Roboto fonts.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
