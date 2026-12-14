# Rondo

*Version française : [README.fr.md](README.fr.md).*

**Rondo is a desktop presentation tool where your talk is one big picture: the slides sit as discs on a wheel, and you zoom from the whole talk down to a single sentence.**

There is no "next slide" in the usual sense. The camera flies: the arrow keys glide from a slide to its first element, to the next one, then on to the next disc of the wheel. Zoom out at any moment and the audience sees where they are in the story.

![The wheel of a talk](docs/images/overview.png)

## What it does

- **A wheel instead of a deck**, or an S path, a line, a grid, or slides placed by hand; discs, squares, or bare elements laid on a table.
- **Camera moves** from step to step: flight, cross-fade or sliding page; the focused element stands out with a veil, a shadow, a frame or a glow.
- **Text sharp at any zoom** (Markdown, floating images), **code** with its colours, **images** cropped and put in perspective, **shapes** and freehand **drawing**.
- **Live Python**: script widgets draw controls and plots in the slide, under control (risk review, trust by hash, step-by-step test).
- **Presenter screen**, **PDF export**, **history** of changes and versions, **copy and paste** between windows, spelling and grammar checks, links that open a page, a file or a demo.
- **Three themes** (dark, medium, light) and an interface in several languages.

| Markdown, floating images | Code |
| --- | --- |
| ![Markdown](docs/images/markdown.png) | ![Code](docs/images/code.png) |

| Creation mode, light theme | Presenter screen |
| --- | --- |
| ![Creation mode](docs/images/editor-light.png) | ![Presenter screen](docs/images/presenter.png) |

## Quick start

1. Run `rondo.exe`, or install it with `Rondo-<version>-setup.exe`.
2. **File > Open** and pick the folder [`samples/welcome`](samples/welcome): it is a tour of Rondo, made with Rondo, with an example of each feature.
3. Press **Home** for the overview and the **arrow keys** to move along the talk. Use the **mouse wheel** to zoom and **drag** to move around.
4. **Ctrl+E** switches the creation mode: a panel lists the slides and their widgets, and a window holds the properties of the selected widget. **Drag** a widget to move it, or the edges of the selected one to resize it.
5. **Ctrl+P** opens the presenter screen, on the second monitor when there is one.

A presentation is a folder: `presentation.json` and an `assets` folder for the images. All paths are relative, so you can move, copy or zip the folder.

## Documentation

| | |
|---|---|
| [User manual](docs/MANUAL.en.md) | every function, the preferences and the keys |
| [Script tutorial](docs/SCRIPT-TUTORIAL.en.md) | your first live Python scripts, step by step |
| [Python API](docs/PYTHON-API.en.md) | reference of the functions of the scripts |
| [Languages](docs/LANGUAGES.md) | the languages of the interface, and how to add one |

Example presentations: [`samples/welcome`](samples/welcome) (a tour of Rondo) and [`samples/python-examples`](samples/python-examples) (ten live scripts).

## Build

Rondo is written in C++20 with [Dear ImGui](https://github.com/ocornut/imgui) 1.92 (its dynamic font atlas keeps the text sharp at any size), GLFW and OpenGL 3. It is developed on Windows; the code is portable to Linux and macOS, which are not tested yet.

Clone it with its submodules, then build with Visual Studio (open `rondo.sln`) or with CMake:

```
git clone --recursive https://github.com/rebisway/rondo.git
cd rondo
cmake -S . -B build
cmake --build build --config Release
```

Three libraries come as submodules in `third/`:

| Submodule | What Rondo takes from it |
| --- | --- |
| [imgui-app](https://github.com/rebisway/imgui-app) | Window, main loop, fonts, test bridge, platform layer; it includes Dear ImGui 1.92.1 and GLFW |
| [imgui-widgets](https://github.com/rebisway/imgui-widgets) | Property forms, the Markdown renderer `imgui-md`, the text editor `imgui-prose` |
| [grammar-engine](https://github.com/rebisway/grammar-engine) | The grammar checker, in Python |

When a submodule is missing, the build takes the folder of the same name beside `rondo` (`../imgui-app`...), which is handy to work on a library and on Rondo at the same time. Hunspell and the Python headers are in `third/` too.

**Python 3.12 or later is optional.** It is loaded the first time the grammar checker needs it; without it, a smaller set of rules written in C++ is used. The build copies the `grammar-engine` package beside the executable.

One script makes a release for Windows: the Release build of the solution, the installer ([Inno Setup](https://jrsoftware.org/isinfo.php) 6) and a portable zip, in `dist/`, with the version of `src/common/version.h` (`-SkipBuild` keeps the current build):

```
powershell -ExecutionPolicy Bypass -File tools\release.ps1
```

The installer alone, after a Release build:

```
iscc installer\rondo.iss
```

## Layout of the repository

| Folder | Content |
| --- | --- |
| `src/model` | Presentation, slides, widgets, JSON |
| `src/view` | Camera, layouts, renderer, fonts, textures, syntax highlighting |
| `src/ui` | Application: navigation, creation mode, presenter screen, links, toolbar, log, preferences |
| `src/analysis` | Spelling and grammar |
| `lang` | Interface languages |
| `docs` | Manual, script tutorial, Python API, languages |
| `samples` | Example presentations |
| `installer` | Inno Setup script |
| `third` | Submodules, Hunspell, Python headers |
| `tools` | Release script, generator of the icon |

## License

Rondo is free software under the **GNU Affero General Public License 3.0 or later** (see [LICENSE](LICENSE)). The third party components keep their own licenses: Dear ImGui, GLFW, md4c, stb (MIT, zlib, public domain), imgui-md, imgui-prose and grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), the headers of CPython (PSF license), the lexicon of Grammalecte (MPL 2.0), the fonts DejaVu and Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
