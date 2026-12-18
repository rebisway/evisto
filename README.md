# Evisto

*Version française : [README.fr.md](README.fr.md).*

**Your whole talk in a single picture.** Evisto arranges your slides on a wheel, a line, a grid or wherever you like, and the camera flies from the big picture down to a single sentence.

![From the whole talk to a slide, then to one of its elements](docs/images/navigation.gif)

The arrow keys take you from one idea to the next. Step back at any moment, and your audience sees where they are in the story.

## Present

- **Choose the shape of your talk**: a wheel, a timeline, a winding path, a grid, stars joined like a network, a spiral, a tree, or papers scattered on a table.
- **Move with ease**: smooth flights, cross-fades or sliding pages, and text that stays sharp however far you zoom.
- **Keep your notes to yourself**: the presenter screen shows the time, the next step and your notes.
- **Draw on the slides** while you talk: pen, highlighter and eraser.
- **Make an entrance**: the wheel spins and slows down, the timeline glides in, the papers are dealt on the table.
- **Let it run by itself**: record your talk once, with your voice, and Evisto gives it again, in a loop if you like.
- **Switch to a live demo**: Alt+click opens a web page or a file, or runs a command.

| Timeline, roadmap, cheat sheet, free layout | Presenter screen |
| --- | --- |
| ![Layouts](docs/images/layouts.png) | ![Presenter screen](docs/images/presenter.png) |

## Create

- **Write directly on the slide**, in Markdown, with lists, tables, images that text flows around, and spelling checked as you type (grammar too, in the grammar edition).
- **Draw**: ready-made shapes, freehand strokes, connectors that follow your boxes, shapes to combine, SVG and DXF drawings to import.
- **Turn figures into a chart**: drop a CSV file on a slide, paste cells from a spreadsheet or type them, pick one of the suggested tables or charts, choose the axes, units and titles.
- **Show** code in colour, images in perspective, videos and sounds.
- **Arrange** everything with guides, groups and alignment. Hide a slide for later, or lock a finished one.
- **Go back** whenever you like: every change has a name, and earlier versions are kept for you.

![Moving a shape on a slide, with the alignment guides](docs/images/editing.gif)

![A CSV file turned into a chart](docs/images/data-import.gif)

| Creation mode | Shapes and connectors |
| --- | --- |
| ![Creation mode](docs/images/editor-medium.png) | ![Shapes](docs/images/shapes.png) |

| Markdown | Code |
| --- | --- |
| ![Markdown](docs/images/markdown.png) | ![Code](docs/images/code.png) |

Twelve templates give you a head start: pitch, project, report, meeting, lesson, quiz, mind map and more. Add slides from a library of models, and save your own.

![Pitch, project, report, meeting, lesson and mind map](docs/images/templates.png)

## Interact

Put a few lines of **Python** in a slide and it comes to life: the audience moves a slider, answers a quiz, drags a triangle or plays a game.

| Drag the corners | Watch physics at work |
| --- | --- |
| ![A triangle and its remarkable lines](docs/images/canvas.gif) | ![A double pendulum and an orbit](docs/images/physics.gif) |

| Answer a quiz, see the result on another slide | Play with the keyboard, and with sound |
| --- | --- |
| ![Quiz and summary](docs/images/quiz.gif) | ![Falling blocks and brick breaker](docs/images/games.gif) |

| Forms: quote, quiz, survey | Charts that follow your data |
| --- | --- |
| ![Forms](docs/images/forms.png) | ![Charts](docs/images/charts.gif) |

Answers are saved with the presentation, and results can fill in the texts of other slides. Evisto shows you the scripts you receive and runs them once you agree.

## Work with an assistant

Ask your AI assistant for slides and watch them appear: Evisto speaks **MCP**, the Model Context Protocol. The assistant creates, corrects and shows your slides, and keeps a dashboard up to date while you present it. You allow it in the preferences, and you can undo everything it does. Your own programs can do the same, without any AI: [see how](docs/MCP.en.md).

![A dashboard turns red, then goes back to normal](docs/images/dashboard.gif)

## Share

Send a single `.evo` file with everything inside, or export a PDF with searchable text, PNG images, or a video of your recorded talk with your voice. The interface comes in three themes and seven languages: English, French, German, Spanish, Italian, Dutch and Brazilian Portuguese.

## Quick start

1. Install Evisto with `Evisto-<version>-setup.exe`, or unzip the portable version and run `evisto.exe`.
2. Open **Help > Examples > welcome** for a guided tour.
3. Press the **arrow keys** to move along the talk, **Home** to see it all, and turn the **mouse wheel** to zoom.
4. Press **F5** to present full screen, **Escape** to come back.
5. Choose **File > New presentation...**, pick a model, a layout and colours, and press **Ctrl+E** to create your own.

## Examples

All of them are in the **Help > Examples** menu.

| Example | What it shows |
| --- | --- |
| [`welcome`](samples/welcome) | a guided tour of Evisto |
| [`timeline`](samples/timeline) | a short history of computing, along a line |
| [`network`](samples/network) | four stars joined by their centres |
| [`planets`](samples/planets) | the solar system on a spiral |
| [`orchestra`](samples/orchestra) | the instruments of the orchestra as a tree |
| [`roadmap`](samples/roadmap) | the steps of a product, with a live budget |
| [`project`](samples/project) | a kick-off meeting: Gantt chart, kanban board, clock, risks shown step by step, countdown |
| [`cheatsheet`](samples/cheatsheet) | Python in nine cards |
| [`trip`](samples/trip) | a trip planned on a table: map, itinerary, budget, checklist |
| [`shapes`](samples/shapes) | shapes, connectors, freehand drawing, SVG and DXF |
| [`data`](samples/data) | tables and charts, from CSV files or typed in the presentation |
| [`dashboard`](samples/dashboard) | a control room whose figures and colours change in real time |
| [`survey`](samples/survey) | a form built with the mouse, no Python, and the slide that shows its answers |
| [`home`](samples/home) | sensors and a lamp of a home through MQTT (Zigbee2MQTT, Home Assistant) |
| [`instruments`](samples/instruments) | dials, displays, thermometer, LEDs and multimeter, driven by a form, a script, a control panel, a tank regulated by blocks, then a gear train |
| [`forms`](samples/forms) | a quote, a graded quiz, a budget, a survey and a summary that fills itself in |
| [`interactive`](samples/interactive) | geometry, physics, probability, fractals and two games |
| [`tutorials`](samples/tutorials) | the result of each [tutorial](docs/TUTORIALS.en.md): dashboard, simulation, physics, real devices, gamepad and MIDI |
| [`signals`](samples/signals) | two function generators, a multiplexer and an oscilloscope with a trigger and an X-Y mode |
| [`heating`](samples/heating) | a heated room simulated block by block, from the thermostat to the recorder |
| [`japanese`](samples/japanese) | the four seasons of Japan, in Japanese, with animated drawings and a reading quiz |
| [`python-examples`](samples/python-examples) | twelve short scripts to learn from |

## Documentation

| | |
|---|---|
| [User manual](docs/MANUAL.en.md) | present, create, share |
| [Tutorials](docs/TUTORIALS.en.md) | dashboards, simulations and real devices, without code |
| [Script tutorial](docs/SCRIPT-TUTORIAL.en.md) | bring a slide to life, step by step |
| [Python API](docs/PYTHON-API.en.md) | every function available to scripts |
| [Driving Evisto from outside](docs/MCP.en.md) | connect an assistant or your own program, through MCP |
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
