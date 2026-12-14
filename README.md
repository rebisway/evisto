# Rondo

*Version française : [README.fr.md](README.fr.md).*

**Rondo is a desktop presentation tool where your talk is one big picture: the slides sit as discs on a wheel, and you zoom from the whole talk down to a single sentence.**

There is no "next slide" in the usual sense. The camera flies: the arrow keys glide from a slide to its first element, to the next one, then on to the next disc of the wheel. Zoom out at any moment and the audience sees where they are in the story.

![The wheel of a talk](docs/images/overview.png)

## What it does

- **A wheel instead of a deck.** Slide 1 sits at the top and the others follow clockwise around the title of the talk. A circle links them. Click a small slide to frame it whole; click again on an element to focus on it.
- **Text that stays sharp at any zoom.** Text widgets are Markdown: headings, bold and italic, lists, quotes, tables, links, inline code. Images float on the left or the right, and the text flows around them. A paragraph wraps at the same words whether you look at it from afar or from very close, so tiny details can hide in a slide and appear when you zoom in.
- **Code with its colours.** Code widgets highlight C, C++, C#, Java, JavaScript, JSON, Python, Rust, shell and SQL.
- **Images you can shape.** You can crop them, rotate them and put them in perspective by moving their corners.
- **A presenter screen.** On a second monitor you get the timer, the clock, the current step, the next one and your notes in large type. The audience only sees the wheel.
- **Writing help.** Spelling (Hunspell) and grammar ([grammar-engine](https://github.com/rebisway/binote/tree/main/grammar-engine)) are checked as you type, with suggestions on right click.
- **Live demos.** Alt+click on a widget can open a web page or a file, or run a command, such as starting the demo you are talking about. A widget can also show a tooltip. Files and commands ask for confirmation first, since a presentation may come from someone else.
- **Light or dark.** The interface and the slides switch together. Colours you chose yourself are kept.

| Markdown, floating images | Code |
| --- | --- |
| ![Markdown](docs/images/markdown.png) | ![Code](docs/images/code.png) |

| Creation mode, light theme | Presenter screen |
| --- | --- |
| ![Creation mode](docs/images/editor-light.png) | ![Presenter screen](docs/images/presenter.png) |

## Quick start

1. Run `rondo.exe`, or install it with `Rondo-<version>-setup.exe`.
2. **File > Open** and pick the folder [`samples/welcome`](samples/welcome): it is a short tour of Rondo, made with Rondo.
3. Press **Home** for the overview and the **arrow keys** to move along the talk. Use the **mouse wheel** to zoom and **drag** to move around.
4. **Ctrl+E** switches the creation mode: a panel lists the slides and their widgets, and a window holds the properties of the selected widget. **Drag** a widget to move it, or the edges of the selected one to resize it.
5. **Ctrl+P** opens the presenter screen, on the second monitor when there is one.

A presentation is a folder: `presentation.json` and an `assets` folder for the images. All paths are relative, so you can move, copy or zip the folder.

## Keys

| Key | Action |
| --- | --- |
| → / Space / Page Down | Next step (slide, then each of its widgets) |
| ← / Page Up | Previous step |
| Home | Overview of the whole wheel |
| Mouse wheel, + / - | Zoom |
| Click | Frame a slide, or a widget when the slide is already large |
| Alt+click | Follow the link of a widget |
| Ctrl+E | Creation mode |
| Drag in creation mode (Ctrl+Shift+drag otherwise) | Move or resize a widget |
| Ctrl+P | Presenter screen |
| Ctrl+L | Log |
| Ctrl+Z / Ctrl+Y | Undo / redo |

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

The Windows installer is made with [Inno Setup](https://jrsoftware.org/isinfo.php) after a Release build of the solution:

```
iscc installer\rondo.iss
```

## Layout of the repository

| Folder | Content |
| --- | --- |
| `src/model` | Presentation, slides, widgets, JSON |
| `src/view` | Camera, wheel, renderer, fonts, textures, syntax highlighting |
| `src/ui` | Application: navigation, creation mode, presenter screen, links, toolbar, log, preferences |
| `src/analysis` | Spelling and grammar |
| `lang` | Interface languages (English, French) |
| `samples` | Sample presentation |
| `installer` | Inno Setup script |
| `third` | Submodules, Hunspell, Python headers |
| `tools` | Generator of the icon |

## License

Rondo is free software under the **GNU Affero General Public License 3.0 or later** (see [LICENSE](LICENSE)). The third party components keep their own licenses: Dear ImGui, GLFW, md4c, stb (MIT, zlib, public domain), imgui-md, imgui-prose and grammar-engine (MIT), Hunspell (MPL/GPL/LGPL), the headers of CPython (PSF license), the lexicon of Grammalecte (MPL 2.0), the fonts DejaVu and Roboto.

© 2026 Thomas Gourgnier - [www.rebisway.com](https://www.rebisway.com)
