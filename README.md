# Evisto

*Version française : [README.fr.md](README.fr.md).*

**Evisto is a desktop presentation tool where your talk is one big picture: the slides sit on a wheel, a line, a grid or a table, and the camera flies and zooms from the whole talk down to a single sentence.**

There is no "next slide" in the usual sense. The arrow keys glide from a slide to each of its elements, then on to the next slide. Zoom out at any moment and the audience sees where they are in the story.

![The camera flies from the whole talk to a slide, then to one of its elements](docs/images/navigation.gif)

## What it does

**Present**
- **A layout for each talk**: a wheel, a timeline, an S path, a grid, or slides placed by hand. Slides are discs, squares, or nothing at all: then the elements lie like papers on a table, turned at any angle.
- **Camera moves**: a flight, a cross-fade or a sliding page, for the whole talk, a slide or one element. The focused element stands out with a veil, a shadow, a frame or a glow.
- **Steps you choose**: any element can be left out of the steps (a title, a decoration); the arrows skip it. Slide numbers can be hidden.
- **Presenter screen** on a second monitor: timer, clock, current and next step, notes.
- **Live demos**: Alt+click on an element opens a page or a file, or runs a command.

**Create**
- **Text sharp at any zoom**: Markdown with headings, lists, tables, quotes, links, floating images. Small details can hide in a corner and appear when you zoom in.
- **Code** with its colours (10 languages), **images** cropped and put in perspective, **shapes** freehand **drawing**, and **SVG** and **DXF** drawings imported with their colours.
- **Video and sound** in the slides (Windows), played when their step comes.
- **Templates** to start a talk, and **text styles** changed in one place for every text.
- **Creation mode**: drag, resize and turn elements on the slides; undo, named history of changes, versions kept on disk, copy and paste between windows.
- **Spelling and grammar** checked as you type.

**Live Python**
- Script elements draw buttons, sliders, lists, text fields, curves and charts (lines, bars, points, areas, pies) in the slide, at every frame: quizzes, simulations, polls, plots driven by the audience.
- Under control: scripts of a presentation you open stay disabled until you review them; trust by SHA-256; pause and step-by-step test with the values of the variables.

**Everywhere**
- **PDF export** (one page per step or per slide), **three themes** (dark, medium, light), interface in **7 languages** (English, French, German, Spanish, Italian, Dutch, Brazilian Portuguese).

| Timeline, roadmap, cheat sheet, table | Live Python |
| --- | --- |
| ![Layouts](docs/images/layouts.png) | ![Live Python](docs/images/python.png) |

| Markdown, floating images | Code |
| --- | --- |
| ![Markdown](docs/images/markdown.png) | ![Code](docs/images/code.png) |

| Creation mode, medium theme, testing a script | Presenter screen |
| --- | --- |
| ![Creation mode](docs/images/editor-medium.png) | ![Presenter screen](docs/images/presenter.png) |

| Charts in a script | A new talk from a template |
| --- | --- |
| ![Charts](docs/images/charts.gif) | ![Template](docs/images/template.png) |

## Quick start

1. Run `evisto.exe`, or install it with `Evisto-<version>-setup.exe`. The first start asks for the language and tells whether Python was found.
2. **Help > Examples > welcome**: a tour of Evisto, made with Evisto. The examples are installed in `samples` beside `evisto.exe`.
3. **Home** shows the whole talk, the **arrow keys** move along it, the **mouse wheel** zooms and a **right-button drag** moves the view.
4. **F5** presents full screen, **Escape** comes back. **Ctrl+E** switches the creation mode, **Ctrl+P** opens the presenter screen.
5. **File > New from a template** starts your own talk from an outline: talk, timeline, cards or sections.

A presentation is one `.evo` file, easy to share, or a folder. Both hold `presentation.json` and an `assets` folder for the images, videos and sounds; the file is an ordinary zip. All paths are relative, so you can move or copy the presentation.

## Examples

| Folder | Layout | Content |
| --- | --- | --- |
| [`welcome`](samples/welcome) | wheel | a tour of every function |
| [`timeline`](samples/timeline) | line, square slides | a short history of computing |
| [`roadmap`](samples/roadmap) | S path | the steps of a product, with a live budget |
| [`cheatsheet`](samples/cheatsheet) | grid | Python in nine cards of code |
| [`trip`](samples/trip) | free, no slide shape | a trip planner laid on a table: map, itinerary, budget, checklist |
| [`shapes`](samples/shapes) | grid | the shapes, the strokes, the free shapes, SVG and DXF drawings |
| [`python-examples`](samples/python-examples) | wheel | eleven live scripts: quiz, charts, timer, plots, physics, poll... |

## Documentation

| | |
|---|---|
| [User manual](docs/MANUAL.en.md) | every function, the preferences and the keys |
| [Script tutorial](docs/SCRIPT-TUTORIAL.en.md) | your first live Python scripts, step by step |
| [Python API](docs/PYTHON-API.en.md) | reference of the functions of the scripts |
| [Languages](docs/LANGUAGES.md) | the languages of the interface, and how to add one |

## Build

Evisto is written in C++20 with [Dear ImGui](https://github.com/ocornut/imgui) 1.92 (its dynamic font atlas keeps the text sharp at any size), GLFW and OpenGL 3. It is developed on Windows; the code is portable to Linux and macOS, which are not tested yet.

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

When a submodule is missing, the build takes the folder of the same name beside `evisto` (`../imgui-app`...), which is handy to work on a library and on Evisto at the same time. Hunspell, ImPlot and the Python headers are in `third/` too.

**Video and sound** use Media Foundation, part of Windows: nothing to install. On Linux and macOS, media elements show a card instead, until a player based on FFmpeg is added.

**Python 3.12 or later is optional.** It is loaded the first time the grammar checker needs it; without it, a smaller set of rules written in C++ is used. The build copies the `grammar-engine` package beside the executable.

One script makes a release for Windows: the Release build of the solution, the installer ([Inno Setup](https://jrsoftware.org/isinfo.php) 6) and a portable zip, in `dist/`, with the version of `src/common/version.h` (`-SkipBuild` keeps the current build):

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

The installer alone, after a Release build:

```
iscc installer\evisto.iss
```

## Layout of the repository

| Folder | Content |
| --- | --- |
| `src/model` | Presentation, slides, widgets, JSON |
| `src/view` | Camera, layouts, renderer, fonts, textures, syntax highlighting |
| `src/ui` | Application: navigation, creation mode, presenter screen, history, links, toolbar, log, preferences |
| `src/analysis` | Spelling and grammar |
| `src/script` | Python: script widgets, charts, risk analysis |
| `src/media` | Playback of video and sound (Media Foundation on Windows) |
| `src/export` | PDF export |
| `src/common` | Languages, log, JSON, SHA-256, utilities |
| `lang` | Interface languages |
| `docs` | Manual, script tutorial, Python API, languages |
| `samples` | Example presentations |
| `templates` | Outlines for a new presentation |
| `installer` | Inno Setup script |
| `third` | Submodules, Hunspell, ImPlot, Python headers |
| `tools` | Release script, generator of the icon |

## License

Evisto is free software under the **GNU Affero General Public License 3.0 or later** (see [LICENSE](LICENSE)). The third party components keep their own licenses: Dear ImGui, ImPlot, GLFW, md4c, stb (MIT, zlib, public domain), imgui-md, imgui-prose and grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), the headers of CPython (PSF license), the lexicon of Grammalecte (MPL 2.0), the fonts DejaVu and Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
