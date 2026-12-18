# Driving Evisto from outside

Evisto can be driven by another program: an AI assistant, but just as well a script, a scheduled task, a measuring instrument or your own application. No AI is involved unless you bring one.

The conversation follows **MCP**, the Model Context Protocol: short JSON messages, exchanged through the standard input and output of a program. Any language that can start a program and read JSON will do.

| You want to... | Use |
|---|---|
| change a few values on a slide | [the `--set` command](#the-short-way-one-command) |
| create slides, move the view, read answers, take pictures | [your own client](#your-own-client) |
| ask for slides in plain words | [an AI assistant](#an-ai-assistant) |

## Contents

1. [Allowing it](#allowing-it)
2. [The short way: one command](#the-short-way-one-command)
3. [Your own client](#your-own-client)
4. [Three examples](#three-examples)
5. [The tools](#the-tools)
6. [Describing slides](#describing-slides)
7. [The protocol in detail](#the-protocol-in-detail)
8. [An AI assistant](#an-ai-assistant)
9. [What stays in your hands](#what-stays-in-your-hands)

## Allowing it

In the preferences (**Ctrl+,**), tick **Let an assistant drive Evisto**. This one box is for every program, assistant or not. Evisto then listens to the programs of your own session, on this computer: no port is opened on the network.

## The short way: one command

To show figures that change, you only need a presentation with names between double braces, such as `{{cpu}}`, and this command:

```
evisto --set cpu=93 memory=61 "note=Backup finished"
```

The slide follows at once, even full screen. A value is a number, `true`, `false`, or a list or an object in JSON; anything else is a text. The names also serve in the **Shown if** condition of a widget: `cpu >= 90` makes an alert appear.

The command returns `0` when the values have arrived, `1` when Evisto is closed or does not accept them, and `2` when a pair is badly written.

## Your own client

Here is a complete client in Python, with nothing to install. Save it as `evisto_client.py` and change the path of the program.

```python
"""A small client for Evisto."""
import base64
import json
import subprocess


class Evisto:
    def __init__(self, program="C:/Evisto/evisto.exe"):
        # --mcp opens no window: it carries the messages to the window of Evisto
        self.process = subprocess.Popen([program, "--mcp"], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, encoding="utf-8")
        self.count = 0
        self.request("initialize", protocolVersion="2025-06-18", capabilities={},
                     clientInfo={"name": "my-program", "version": "1.0"})
        self.send(method="notifications/initialized")

    def send(self, **message):
        """Writes one message, on one line."""
        self.process.stdin.write(json.dumps({"jsonrpc": "2.0", **message}) + "\n")
        self.process.stdin.flush()

    def request(self, method, **params):
        """Sends a request and waits for its answer."""
        self.count += 1
        self.send(id=self.count, method=method, params=params)
        answer = json.loads(self.process.stdout.readline())
        if "error" in answer:
            raise RuntimeError(answer["error"]["message"])
        return answer["result"]

    def call(self, tool, **arguments):
        """Calls a tool. Returns its text, or the bytes of the PNG for a screenshot."""
        result = self.request("tools/call", name=tool, arguments=arguments)
        texts = [c["text"] for c in result["content"] if c["type"] == "text"]
        if result["isError"]:
            raise RuntimeError("\n".join(texts))
        for content in result["content"]:
            if content["type"] == "image":
                return base64.b64decode(content["data"])
        return "\n".join(texts)

    def close(self):
        """Ends the connection. The window of Evisto stays open."""
        self.process.stdin.close()
        self.process.wait()
```

If Evisto is closed, the first call opens its window.

## Three examples

### A report made every morning

This program writes a presentation from your figures, saves it under the date of the day, and keeps a picture of the chart.

```python
import datetime
from evisto_client import Evisto

sales = {"North": 120, "South": 95, "East": 143, "West": 88}
file = f"C:/Reports/sales-{datetime.date.today()}"

evisto = Evisto()

# A presentation with its title slide, saved at once: files can then be added to it
evisto.call("new_presentation", title="Sales of the day", path=file + ".evo",
            settings={"layout": "line", "slide_shape": "square"},
            slides=[{
                "title": "Cover",
                "notes": "Thank the teams.",
                "widgets": [{
                    "type": "text",
                    "frame": {"x": 80, "y": 420, "w": 1040, "h": 300},
                    "markdown": f"# {sum(sales.values())} orders today",
                    "size": 60,
                    "align": "center"
                }]
            }])

# The figures go into a CSV file inside the presentation, which a chart shows
table = "Region,Orders\n" + "\n".join(f"{name},{count}" for name, count in sales.items())
evisto.call("add_file", name="sales.csv", text=table)
evisto.call("add_slides", slides=[{
    "title": "By region",
    "widgets": [{
        "type": "data",
        "frame": {"x": 80, "y": 120, "w": 1040, "h": 900},
        "file": "assets/sales.csv",
        "view": "bars",
        "x_column": 0,
        "series": [{"column": 1, "color": "#5AA0FF"}],
        "size": 34
    }]
}])

# A picture of the second slide, to send or to archive
with open(file + ".png", "wb") as picture:
    picture.write(evisto.call("screenshot", slide=2))

evisto.call("save_presentation")
evisto.close()
```

### A screen that watches something

The values change every five seconds, and the view goes to the slide of the alert when there is one. Open the presentation first: the `dashboard` example of the **Help** menu is a good start.

```python
import shutil
import time
from evisto_client import Evisto

evisto = Evisto()
alert = False
while True:
    disk = shutil.disk_usage("C:/")
    used = round(100 * disk.used / disk.total)
    # {{disk}} in a text shows it, and "disk >= 90" in "Shown if" reveals a widget
    evisto.call("set_data", values={"disk": used, "time": time.strftime("%H:%M:%S")})

    # The view moves only when the situation changes, so the presenter keeps control
    if (used >= 90) != alert:
        alert = used >= 90
        if alert:
            evisto.call("show", slide=1)
        else:
            evisto.call("show", to="overview")
    time.sleep(5)
```

### Reading the answers of a form

What visitors type in a form comes back as JSON, in `saved`. The values given by `set_data` or `--set` are in `until_closed`.

```python
import json
from evisto_client import Evisto

evisto = Evisto()
values = json.loads(evisto.call("get_data"))
for name, answer in values["saved"].items():
    print(name, ":", answer)
evisto.close()
```

## The tools

Slides and widgets are numbered from 1, in the order of the talk. An argument in *italics* is optional.

### Reading

| Tool | Arguments | What it does |
|---|---|---|
| `get_presentation` | | the open presentation: file, settings, what is on screen, list of the slides and their widgets |
| `get_slide` | `slide` | everything about one slide, in JSON |
| `get_data` | | the values known by the presentation, including the answers of the forms, and in `channels` the value now of every channel: controls, blocks, connections |
| `screenshot` | *`slide`*, *`widget`* | a PNG picture: of a slide, of the whole layout with `slide` 0, or of the window as it is without argument |
| `get_guide` | *`topic`* | the description of the slides (`format`), of the Python scripts (`scripts`), of the dashboards (`live`) or of the panels of controls, instruments, blocks and connections (`panels`) |

### Presentation and files

| Tool | Arguments | What it does |
|---|---|---|
| `new_presentation` | *`title`*, *`path`*, *`template`*, *`settings`*, *`slides`* | a new presentation, saved at once with `path` |
| `open_presentation` | `path` | opens a `.evo` file or a folder |
| `save_presentation` | *`path`* | saves, under a new name with `path` |
| `set_presentation` | `settings` | changes the title, the layout, the colours, the transition... |
| `add_file` | `path`, or `name` and `text`; *`replace`* | copies a file into the presentation, or writes a `.csv`, `.tsv` or `.svg`; returns its name for a widget. With `replace`, the charts that show the file follow |

### Slides and widgets

| Tool | Arguments | What it does |
|---|---|---|
| `add_slides` | `slides`, *`position`* | adds slides |
| `update_slide` | `slide`, `changes` | changes the members given, keeps the others |
| `move_slide` | `slide`, `position` | changes the order |
| `delete_slide` | `slide` | removes a slide |
| `add_widgets` | `slide`, `widgets`, *`position`* | adds widgets |
| `update_widget` | `slide`, `widget`, `changes` | changes the members given; `null` removes one |
| `delete_widget` | `slide`, `widget` | removes a widget |
| `undo` | | undoes the last change |

### During the talk

| Tool | Arguments | What it does |
|---|---|---|
| `set_data` | `values`, *`saved`* | gives values to the slides at once; `null` removes one. They last until the presentation is closed, or stay in it with `saved` |
| `show` | *`slide`*, *`widget`*, or *`to`* | moves the view: to a slide, to a widget, or `overview`, `next`, `previous` |
| `present` | `action` | `start`: full screen, `stop`: back to the window, `play`: plays the recorded talk |

## Describing slides

A slide is a square of 1200 × 1200 units, with its origin at the top left. Each widget has a `type` and a `frame`:

```json
{
  "title": "Results",
  "notes": "What the presenter wants to remember",
  "widgets": [
    {
      "type": "text",
      "frame": {"x": 80, "y": 70, "w": 1040, "h": 130},
      "markdown": "**Sales are up {{growth|--}} %**",
      "size": 80,
      "align": "center"
    },
    {
      "type": "shape",
      "frame": {"x": 250, "y": 940, "w": 700, "h": 150},
      "shape": "rectangle",
      "radius": 30,
      "fill": "#FFC84A",
      "text": "Best quarter ever",
      "text_size": 54,
      "text_color": "#23262E",
      "visible_if": "growth >= 10"
    }
  ]
}
```

The types are `text`, `shape`, `image`, `drawing`, `media`, `data`, `code`, `form`, `qr`, `camera` and `script`. Evisto describes them all, with their members and their values, always up to date with your version:

```python
from evisto_client import Evisto

evisto = Evisto()
print(evisto.call("get_guide", topic="format"))
evisto.close()
```

Another good way to learn: draw a slide with the mouse, then read it with `get_slide`.

## The protocol in detail

For another language than Python, here is everything that goes through the pipe. Start `evisto --mcp`, then write one JSON message per line, in UTF-8. The answers come on the standard output, one per line too, with the `id` of their request.

**1. Introduce yourself.** Evisto answers with its version and with the version of the protocol.

```json
{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "my-program", "version": "1.0"}}}
{"jsonrpc": "2.0", "method": "notifications/initialized"}
```

**2. Ask for the tools**, if you want their full description as JSON schemas.

```json
{"jsonrpc": "2.0", "id": 2, "method": "tools/list"}
```

**3. Call them.**

```json
{"jsonrpc": "2.0", "id": 3, "method": "tools/call", "params": {"name": "set_data", "arguments": {"values": {"cpu": 93}}}}
```

The answer holds a list of contents: texts, or an image in base64.

```json
{"jsonrpc": "2.0", "id": 3, "result": {"content": [{"type": "text", "text": "..."}], "isError": false}}
```

When a tool refuses, `isError` is `true` and the text says why. A message Evisto does not understand gets an `error` with a `code` and a `message` instead of a `result`.

**4. Leave** by closing the standard input. The window stays open.

The protocol is public and has ready-made libraries for many languages: see [modelcontextprotocol.io](https://modelcontextprotocol.io).

## An AI assistant

An assistant that speaks MCP uses the same tools. Click **Copy the settings** in the preferences, paste them into its MCP settings, and ask for your slides in plain words. The [manual](MANUAL.en.md#15-working-with-an-assistant) shows how.

## What stays in your hands

- Every change of the slides can be undone with **Ctrl+Z**.
- A locked slide or widget stays as it is.
- A presentation with unsaved changes is never replaced, nor is an existing file by another presentation.
- A Python script received from outside waits until you have read and allowed it.
- Untick the box in the preferences, and Evisto stops listening.
