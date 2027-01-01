"""Template of an Evisto script (Python 3.12+), to copy into a Script widget. Full reference: PYTHON-API.ai.md.

Evisto runs this file once, then draw(ui) about 60 times a second while the script is on screen (immediate
mode: each call draws below the previous one, controls return their value). step(io) is optional and runs
on every slide. Globals keep their value (declare them `global` to change them); draw and step do not share
them: they talk through channels. Labels are unique, text after ## is hidden. Colours are "#RRGGBB[AA]".

ui: text, separator, same_line, begin_columns/next_column/end_columns, tabs, message_box, toast, tooltip
    button, checkbox, slider(label, value, low, high), combo, radio, input, number, date, table, progress
    data (saved with the presentation), shared (until closed), save/load
    register(name, "in"|"out"|"inout", kind=...), property(name, default)
    plot, begin_chart/line/scatter/bars/end_chart, pie
    begin_canvas/segment/circle/polygon/label/point/sprite/end_canvas, mouse
    time, dt, key, key_down, action, gamepad, sound, beep, tune
    shader, mesh, mesh_shape, scene3d, physics_*, gpu_*, image, goto, next, previous
io: read, take, write, add, emit, log, dt, save/load, physics_*, gpu_*
"""

# Channels of the script, shown as connectors of the widget
ui.register("level", "in", kind="number", label="Level", low=0, high=100)
ui.register("alarm", "out", kind="switch")

limit = 80
history = []


def step(io):
    # Runs even when another slide is shown
    io.write("alarm", (io.read("level") or 0) > ui_limit(io))


def ui_limit(io):
    # The limit chosen in draw() comes through a channel
    value = io.read("limit")
    return 80 if value is None else value


def draw(ui):
    global limit
    limit = ui.slider("Limit", limit, 0, 100)
    ui.shared["limit"] = limit
    history.append(ui.shared.get("level", 0))
    del history[:-300]
    ui.plot(history)
    ui.text("Alarm" if ui.shared.get("alarm") else "Normal")
