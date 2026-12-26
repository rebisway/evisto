// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "remote/tools.h"

namespace remote
{
	const char* instructions()
	{
		return R"(Evisto is a presentation program: slides laid out on a plane (wheel, S path, line, grid, free), over which a camera flies. These tools act on the window the user has open, and the user sees each change; each one can be undone.
Before creating slides, call get_guide (topic "format"). Before writing a Python script, topic "scripts". To keep a dashboard up to date, topic "live".
Slides and widgets are numbered from 1. Look at what you made with screenshot and correct it: texts that overflow, overlaps, poor contrast.
Python scripts you write only run once the user has reviewed and allowed them in Evisto: tell them so.)";
	}

	const char* tools()
	{
		return R"JSON([
{"name":"get_guide","description":"How to write slides for Evisto. Topics: format (layouts, widgets and their JSON, design advice), scripts (Python in slides), live (dashboards updated in real time), panels (controls, instruments, blocks and connections joined by channels: dashboards and simulations without code).","inputSchema":{"type":"object","properties":{"topic":{"type":"string","enum":["format","scripts","live","panels"]}}},"annotations":{"readOnlyHint":true}},
{"name":"get_presentation","description":"The open presentation: file, settings, what is on screen, and the list of its slides with their widgets. Call it first: the user may have changed things.","inputSchema":{"type":"object","properties":{}},"annotations":{"readOnlyHint":true}},
{"name":"get_slide","description":"The whole JSON of a slide, with its widgets.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1}},"required":["slide"]},"annotations":{"readOnlyHint":true}},
{"name":"new_presentation","description":"Starts a new presentation, optionally with all its slides at once. Refused while the open one has unsaved changes. Give `path` to save it at once, which is needed before add_file.","inputSchema":{"type":"object","properties":{"title":{"type":"string"},"path":{"type":"string","description":"Absolute path of the .evo file to create"},"template":{"type":"string","description":"Name of a template to start from: grid, ideas, lesson, meeting, pitch, project, quiz, report, sections, swot, talk, timeline"},"settings":{"type":"object","description":"Settings of the presentation, see get_guide"},"slides":{"type":"array","items":{"type":"object"},"description":"Slides, see get_guide; they replace those of the template"}}}},
{"name":"open_presentation","description":"Opens a .evo file or a folder, at its first slide or at `slide`. Refused while the open presentation has unsaved changes.","inputSchema":{"type":"object","properties":{"path":{"type":"string","description":"Absolute path"},"slide":{"type":"integer","minimum":1}},"required":["path"]}},
{"name":"save_presentation","description":"Saves the open presentation, in its file or in a new one. An existing file is never replaced by another presentation.","inputSchema":{"type":"object","properties":{"path":{"type":"string","description":"Absolute path of a .evo file; needed when the presentation was never saved"}}}},
{"name":"set_presentation","description":"Changes settings of the presentation: title, layout, colours, transition, opening... Only the ones given change.","inputSchema":{"type":"object","properties":{"settings":{"type":"object","description":"See get_guide"}},"required":["settings"]}},
{"name":"add_slides","description":"Adds slides, at the end or at a position.","inputSchema":{"type":"object","properties":{"slides":{"type":"array","items":{"type":"object"},"description":"Slides with their title, notes and widgets, see get_guide"},"position":{"type":"integer","minimum":1,"description":"Number the first one takes"}},"required":["slides"]}},
{"name":"update_slide","description":"Changes a slide: only the members given change (title, notes, transition, visible...). When `widgets` is given, it replaces all the widgets.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1},"changes":{"type":"object"}},"required":["slide","changes"]}},
{"name":"delete_slide","description":"Deletes a slide.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1}},"required":["slide"]},"annotations":{"destructiveHint":true}},
{"name":"move_slide","description":"Moves a slide to another place in the order.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1},"position":{"type":"integer","minimum":1}},"required":["slide","position"]}},
{"name":"add_widgets","description":"Adds widgets to a slide, on top of the others or at a position in the order of the talk.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1},"widgets":{"type":"array","items":{"type":"object"},"description":"See get_guide"},"position":{"type":"integer","minimum":1}},"required":["slide","widgets"]}},
{"name":"update_widget","description":"Changes a widget: only the members given change. null removes an optional member.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1},"widget":{"type":"integer","minimum":1},"changes":{"type":"object"}},"required":["slide","widget","changes"]}},
{"name":"delete_widget","description":"Deletes a widget.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1},"widget":{"type":"integer","minimum":1}},"required":["slide","widget"]},"annotations":{"destructiveHint":true}},
{"name":"add_file","description":"Puts a file into the presentation, for the widgets image, drawing, media and data: a copy of a file of the computer (`path`), or a text you write (`name` and `text`: .csv, .tsv, .svg). Returns the value of `file` for the widget. With `replace`, a file written before changes in place and the charts that show it follow. The presentation must have been saved once.","inputSchema":{"type":"object","properties":{"path":{"type":"string","description":"Absolute path"},"name":{"type":"string","description":"Such as sales.csv"},"text":{"type":"string"},"replace":{"type":"boolean"}}}},
{"name":"set_data","description":"Gives values to the presentation in real time: the {{name}} of the texts, the conditions visible_if and enabled_if and the scripts follow at once, without changing the slides. Values are numbers, texts, booleans, lists or objects; null removes one. By default they last until the presentation is closed; with `saved`, they are saved with it.","inputSchema":{"type":"object","properties":{"values":{"type":"object"},"saved":{"type":"boolean"}},"required":["values"]}},
{"name":"get_data","description":"The values known by the presentation: those set by set_data, what the user typed in its forms, and in `channels` the value now of every channel written by controls, blocks and connections.","inputSchema":{"type":"object","properties":{}},"annotations":{"readOnlyHint":true}},
{"name":"show","description":"Moves the view of the window: to a slide, to a widget of it, to the whole talk, or to the next or previous step.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":1},"widget":{"type":"integer","minimum":1},"to":{"type":"string","enum":["overview","next","previous"]}}}},
{"name":"present","description":"start: the presentation full screen from the beginning; with `slide`, the opening plays, then the view flies to that slide. stop: back to the window. play: the talk recorded by the user plays by itself.","inputSchema":{"type":"object","properties":{"action":{"type":"string","enum":["start","stop","play"]},"slide":{"type":"integer","minimum":1}},"required":["action"]}},
{"name":"export","description":"Writes the talk as a PDF, one page per step, or as PNG images in a folder. With `slides_only`, one page per slide.","inputSchema":{"type":"object","properties":{"format":{"type":"string","enum":["pdf","png"]},"path":{"type":"string","description":"Absolute path of the .pdf file, or of the folder of the images"},"slides_only":{"type":"boolean"},"width":{"type":"integer","minimum":0,"description":"PNG: width of the images in pixels; 0 = the default"}},"required":["format","path"]}},
{"name":"slide_models","description":"The ready-made slides of the library, in the language of the user. Without `name`, lists them. With `name`, adds that slide after slide `after` (0 = first; by default at the end), with the look of the presentation.","inputSchema":{"type":"object","properties":{"name":{"type":"string"},"after":{"type":"integer","minimum":0}}}},
{"name":"screenshot","description":"An image. With `slide`, that slide alone as in the talk (the controls drawn by Python scripts are left out). Without it, the window as the user sees it, scripts included.","inputSchema":{"type":"object","properties":{"slide":{"type":"integer","minimum":0,"description":"0 = the whole talk"},"widget":{"type":"integer","minimum":1}}},"annotations":{"readOnlyHint":true}},
{"name":"undo","description":"Undoes the last change, whoever made it.","inputSchema":{"type":"object","properties":{}}},
{"name":"redo","description":"Redoes the last change undone.","inputSchema":{"type":"object","properties":{}}}
])JSON";
	}

	static const char* const format_guide = R"(# Slides for Evisto

A presentation has settings and slides. A slide is a square of 1200 x 1200 units (setting slide_diameter), origin at the top left corner, y down. Widgets are placed in it by their frame. Colours are "#RRGGBB" or "#RRGGBBAA".

## Settings (all optional)
- title: shown over the whole talk. language: of the texts, "en_US", "fr"...
- layout: wheel (default), snake (an S path), line (timeline), grid, free (each slide has x, y: its centre in the plane), star (slides gather around a centre slide, like a network: the first slide is a centre, any other with "center": true heads a new star with the slides that follow it; the centres are linked together; wheel_radius sets the radius), spiral (the first slide in the middle, the next ones around it), tree (the order of an outline: the first slide is the root, "level" of the others says under which one they go: 1 under the root, 2 under the last slide of level 1 before it...; "tree_across": true grows it to the right), nested (the outline of the tree, but each slide is drawn inside the one it hangs from, so going down the outline zooms into it). columns: slides per row of snake and grid, 0 = automatic. spacing: distance between slides, 1.25 = a quarter of a slide between them.
- slide_shape: disc (default), square, none. A disc hides its corners: keep what matters within 600 of the centre. Use square for dense slides, charts and dashboards.
- slide_color, title_color, slide_border (width), slide_border_color, ring (width of the link between slides, 0 = none), ring_color.
- transition: fly, fade, page, flip, zoom. transition_duration: seconds. transition_curve: [x1, y1, x2, y2], pace of the transitions as a CSS cubic-bezier. opening: none, auto, zoom_out, grow, spin, enter, appear, deal, follow, unfold, drop, gather, tour. opening_duration: seconds. theme: evisto, night, ocean, forest, sunset, mono, paper or light: a whole palette at once (slides, texts, accents; the colours close to the former theme follow, the others stay). duration: planned length of the talk, minutes (0 = none). loop: true to start again at the first slide after the last step. after, before: presentations opened after the last step and when going back before the first slide, as the target of a presentation link ("other.evo#3"); the loop comes first.
- highlight of the current widget during the talk: highlight_dim, highlight_blur, highlight_shadow, highlight_glow (0 to 1), highlight_zoom (0.1 = a tenth larger), highlight_frame (width), highlight_frame_color, highlight_glow_color.
- meta: information about the document, all texts: {"description", "comment", "keywords", "copyright", "license", "version", "sources", "organization", "author"}. Give author, organization and copyright only when the user states them. Evisto keeps "created" and "modified" itself.
- styles: [{"name","size","color","align","font"}], used by texts through "style".

## Slide
{"title": "...", "notes": "what to say, shown to the speaker only", "widgets": [...]}
Optional: transition, visible (false = kept in reserve), still (true: the steps bring the widgets one after another without zooming on them, best with appear), comments (review notes seen in creation mode only: [{"x", "y" (slide units), "done", "messages": [{"author", "date", "text"}]}]; read them, answer by adding a message), rehearsed (seconds of the last rehearsal), x and y (layout free), opens (another presentation the slide leads to, like the target of a presentation link), id (a number) and links, lines to any other slides by their id: [{"to": 2, "bend": 0.15 (height of the curve over the distance, -1 to 1, 0 = straight), "color", "width": 16, "dash", "head_start", "head_end" (as for connectors)}], center (layout star), level (layout tree), scale (2 = twice as large, with what it holds) and angle (degrees) of the slide in any layout: the view turns and zooms to show it upright, and the frames of its widgets do not change. The title is NOT drawn on the slide: add a text widget for it. In the talk, each widget is a step in the order of the list; put "focus": false on titles and decorations so that the arrows skip them.

## Widgets
Common: "type", "frame": {"x","y","w","h"}. Optional: angle (degrees), transition, appear (none, fade, rise, left, right, zoom, pop: hidden until the talk reaches the widget, then comes into view; a widget that is not a step appears with the next step, or with its slide when none follows) with appear_duration and appear_delay (seconds), highlight (its own: {"dim","blur","zoom","shadow","frame","frame_color","glow","glow_color"}), focus, visible_if (visibility channel or condition, default on), enabled_if (activation channel or condition, default on), tooltip, id (a number, for connectors), link ("url", "file", "command", "presentation" or "action": a name the scripts read with ui.action(name)) with target; the target of a presentation is its file, beside this one, "other.evo" or "other.evo#3" for its slide 3.
- text: markdown, size (48 = body, 88 = title, 34 = note), color, align (left, center, right), style. Markdown has headings (#), **bold**, *italic*, lists, tables, quotes, rules. A text is cut at the bottom of its frame: allow about size * 1.4 per line, and size * 0.55 per character in width.
- shape: shape (rectangle, ellipse, line, arrow, double_arrow, triangle, diamond, parallelogram, trapezoid, regular_polygon, star, cross, block_arrow, block_double_arrow, chevron, bubble, cloud, heart, cylinder, brace, connector), fill, stroke, stroke_width, radius (rounded corners), dash (solid, dashed, dotted), text, text_size, text_color, sides, ratio.
  connector: "from": {"id": 1}, "to": {"id": 2} join the widgets with these ids; route (straight, elbow, curve), head_start and head_end (none, triangle, stealth, open, circle, diamond, bar).
- code: code, language (python, cpp, javascript, sql...), size.
- image: file. drawing: file (SVG or DXF), tint, background. media: file (video or sound), autoplay, loop, volume.
- data: file (CSV), or data (the CSV text itself, which wins over the file: handy for a few figures), view (table, line, area, bars, hbars, scatter, bubble, pie, donut, combo, histogram, box, radar, heatmap, waterfall, funnel, treemap; combo draws its last series as a line, bubble takes the height then the size, the sizes of pie, donut, histogram, waterfall, funnel and treemap are the first series), x_column (from 0), series [{"column": 1, "color": "#5AA0FF"}], title, x_title, y_title, size (of the texts), legend, grid, values, stacked, markers, color (of the texts), background, range [min, max].
- script: code (Python), size. See the topic "scripts".
- form: fields, size (of the text). No Python and no review needed: the answers go to the values read by {{name}}, visible_if and scripts. A field is {"kind": "text|number|choice|check|slider|button|copy", "name": "city", "label": "Your city", "text": first value (text, choice), "value": first value (number, slider, check 0 or 1), "min", "max", "step", "options": ["A", "B"] (choice)}. A button adds 1 to its name each time it is pressed; copy is a button that puts the answers in the clipboard.
- poll: question, options (list of answers), results (answers received for each, set to zeros to clear them), show_qr (the code of the page of the vote beside the bars), hide_results (only the number of answers), color, accent (bars). During the talk, the phones of the audience scan the code, open a page on the local network and answer the question of the slide being presented, once each.
- connection: joins MQTT topics to channels; or protocol modbus with host, port (502), unit, period and rows whose topic is a point (hr100 holding, ir5 input register, co3 coil, di2 discrete input; suffix s signed, f float32), sent rows write hr or co; protocol modbus_rtu is the same on a serial line, with serial_port, baud, even_parity in place of host and port; protocol serial_binary has serial_port, baud, frame_header ("AA 55"), frame_length, frame_check (0 none, 1 sum, 2 xor, 3 CRC-16), received rows topic = offset:type (2:u16, 4:i16be, f32), sent rows a message (AA 01 {u8}); protocol hid has hid_device (vendor:product, 2341:8036), rows as serial_binary on the reports (byte 0 is the report ID), connections allowed; protocol ble has ble_device (address of a paired device, Windows), period, received rows topic = characteristic UUID, optionally /position:type (2a37/1:u8), sent rows "UUID bytes" (ff01 01 {u8}), connections allowed; or protocol http with host, port (80), path (JSON page polled every period), received rows topic = JSON path (apower, temperature.tC), sent rows topic = path asked for with {value} or {on} (/relay/0?turn={on}), or "POST /path body" (PUT too); both need the connections allowed; or protocol serial with serial_port (COM3, /dev/ttyUSB0) and baud, rows whose topic is a name in the received lines (t=21.5, t:21.5, JSON) or a figure index (0, 1 for 21.5,40); sent rows write name=value lines; or protocol udp or osc with listen (port received on, 0 none), host and port (target of the sent rows), rows as for serial (udp) or with an OSC address as topic (/1/fader1, :2 for the second argument); both need the connections allowed; or protocol websocket with host, port, path (ws://, text messages), received rows topic = name or JSON path, sent rows topic = name (sent as {"name":value}) or a message with {value} or {on}; or protocol midi with midi_in/midi_out port names and rows whose topic is cc7, note60, bend, program or pressure (optional /N for MIDI channel N; cc and notes 0-127, bend -1..1, keys = note held or 0); or protocol gamepad with device (0 = first joystick/gamepad plugged in) and rows whose topic names an input (left_x, left_y, right_x, right_y, left_trigger, right_trigger, a, b, x, y, start..., or axisN, buttonN, hatN). protocol (mqtt), host, port (1883), client_id, rows (list of objects: topic, channel, direction receive|send, field (JSON path of the value, or the key of the JSON object sent), words (send ON/OFF), retain), shown, label. read_only (nothing is sent), silence (seconds without a message before the device counts as silent); a row may have safe (number: written to its channel when the device is silent, or sent to the device when the connection closes). Channels talk.next and talk.previous move the talk when they rise above 0. Credentials are never in the presentation: the user types them in the properties. Nothing connects before the user allows the connections of the presentation.
- gear: an involute spur gear filling its frame (the frame is the tip circle). teeth, pressure (degrees, 20 standard), dedendum (modules), shift, tip (diameter modifiers), spokes (0 = full disc), hub (bore radius as part of the radius), speed (turns per minute) or channel (speed read there), mesh (output channel of the gear it meshes with: it then turns the other way at the ratio of teeth; place it at the distance of the pitch radii, module = frame / (teeth + 2)), output (channel receiving its angle in degrees), color, edge, hole.
- block: a calculation without code, run at each frame. kind (generator, compare, logic, math, timer, smooth, integrator, counter, pid, formula, stopwatch, pendulum (inputs L m, damping, release; amplitude = start angle, writes degrees), spring (inputs K N/m, M kg, damping; amplitude = start position)), op (generator 0 sine 1 square 2 triangle 3 saw 4 random; logic 0 AND 1 OR 2 XOR 3 NOT; math 0 + 1 - 2 * 3 / 4 min 5 max 6 abs; timer 0 on-delay 1 pulse 2 blinker; stopwatch 0 while A on, 1 start/stop on each rise of A), formula (formula block: expression of a, b, c, t, dt, out with + - * / % ^, comparisons, && || !, ?:, sin cos sqrt abs min max pow clamp...), inputs (list: a channel name or a fixed number for each input; compare, timer, smooth read A; logic, math read A and B; integrator and counter read A and a reset; pid reads setpoint then measure), output (channel written, in ui.shared too), period (generator period, timer duration, smoothing time constant, seconds), amplitude, offset, threshold, hysteresis, gain, kp, ki, kd, min, max (limits of integrator and pid), shown (drawn during the talk), label, accent.
- control: kind (switch, button, slider, knob, selector, stepper (minus and plus keys, by step), radio (a row of buttons over options), stop (emergency stop, latching), lever (toggle lever), joystick (channel across, channel_y up, back to the middle when let go), keypad (figures typed, written on OK), piano (keys from min to max as MIDI notes; writes the note held, 0 when none), mixer (a fader per channel listed in options, master in channel)), channel (name under which the value is written in ui.data, at each use with the mouse during the talk), value (at the start), label; min, max, step, decimals, unit (slider, knob); latch (a button that stays pressed until the next click); options (names of the positions of a selector; its value is the index). color, accent, background. Give the same channel to an instrument to show the value.
- instrument: kind (dial, digital, thermometer, bar, ring, led, meter, panel (analog panel meter), tank, trend (last 30 s as a curve), compass (min to max = one turn), vu (lit segments), segments (seven-segment figures), xy (XY oscilloscope: channel across, channel_y up), light (traffic light by zones, else 0/1/2), pipe (animated flow, backwards below 0), pump, valve (open from min to max), alarms (log of zone entries, acknowledged when channel_y > 0.5), plot (curve of formula in x, a = channel, b = channel_y, t; x_min, x_max; y from min to max), pendulum (angle in degrees), spring (mass on a spring, position), channel (name of a value of ui.shared, ui.data or of a form field, read at every frame), value (shown while the channel has none), min, max, scale and offset (value shown = channel * scale + offset), unit, label, decimals, warn and alarm (start of the orange and red zones; an alarm below the warning watches falling values; leave them out for none), threshold (a LED is lit above it), color, accent (needle, bar, lit LED), background.
- generative: kind (fractal, noise, tiling, particles, reaction, plant, shader (GLSL in "shader" defining vec4 shade(vec2 uv); param[0] = time, width, height, seed; param[1] = a, b, detail; param[2..4] = color, accent, background; "image": an asset read as sampler2D image0; "output": name of this pass, "input": pass read as image1, its own name for its previous picture), solid (3D: "solid" cube/sphere/torus/relief, a turn, b tilt, distance of the camera 1 to 30 (channel_distance), "camera" orbit/iso/fps, "path" camera places "x y z [tx ty tz]" one per line with path_at 0 to 1 (channel_path_at) and smooth seconds, speed turns it, color to accent, background; "image": texture; "shader": GLSL defining vec4 shade(vec3 position, vec3 normal, vec2 uv), param[0] = light direction, time; param[1], param[2] = color, accent), terrain: a relief, b water, shape mountains/valley/canyon, altitude, fog 0 to 1, heading in degrees, color low ground, accent high ground, background sky, speed = flight, with channel_altitude, channel_heading, channel_fog), channel_data (array output: heights ahead, or middle row), a and b (0 to 1), channel_a, channel_b (channels that give a and b, divided by range), detail (1 to 10), speed (0 = still), seed, color, accent (tips of the plant), background; channel_detail, channel_speed, channel_seed, channel_color, channel_accent, channel_background take over a setting (a colour is "#RRGGBB" or a hue from 0 to 1); channel_out receives a measure of the picture from 0 to 1.
- camera: slide (title of a slide shown in place of a camera; during the talk a click on a switch seen there toggles it).
- clock: kind (analog, digital, countdown, stopwatch, frame_rate: frames per second, written to `channel` when given), seconds (duration of the countdown), show_seconds, color, accent (hand of the seconds, ring and end of the countdown), background. The countdown and the stopwatch start when the talk reaches the slide.
- qr: text (an address most of the time, {{name}} allowed), level (low, medium, quartile, high: how much of it can be hidden), color, background. Drawn as a square. Keep it dark on light and at least 250 units wide.
- camera: the live picture of a camera of the computer, started by a click of the speaker. mirror, circle, radius, zoom (from 1), border, border_color, device (name; empty = the usual one).
Files come from add_file and look like "assets/sales.csv".

## Values in texts
{{name}} in a text or in the text of a shape shows a value given by set_data or by a script: {{total:.2f}}, {{rate:.1%}}, {{quote.total}}, {{name|shown when missing or empty}}. The fields of a form give their first value until the user changes it. "visible_if": "cpu >= 90", "name", "!name" or "city == Paris" shows a widget only then.

## Advice
- One idea per slide, few words, large texts (40 or more), and margins of 80 units. Speak through the notes.
- The default slides are dark (#2A2E38): light texts, one or two accent colours.
- Send several slides at once, then look at each one with screenshot, and at the whole with slide 0.

## Example
{"title": "Results", "notes": "Thank the sales team.", "widgets": [
 {"type": "text", "frame": {"x": 80, "y": 70, "w": 1040, "h": 130}, "markdown": "**Sales are up 18%**", "size": 80, "align": "center", "focus": false},
 {"type": "data", "frame": {"x": 80, "y": 240, "w": 1040, "h": 640}, "file": "assets/sales.csv", "view": "bars", "x_column": 0, "series": [{"column": 1, "color": "#5AA0FF"}], "size": 34},
 {"type": "shape", "frame": {"x": 250, "y": 940, "w": 700, "h": 150}, "shape": "rectangle", "radius": 30, "fill": "#FFC84A", "stroke_width": 0, "text": "Best quarter ever", "text_size": 54, "text_color": "#23262E"}
]}
)";

	static const char* const scripts_guide = R"(# Python scripts in slides

Use a script only for what the widgets cannot do: controls, simulations, games, forms. The user must review and allow it before it runs. A widget {"type": "script", "frame": {...}, "size": 36, "code": "..."} defines draw(ui), called about 60 times a second while the slide is on screen:

import math
speed = 1.0                      # kept from one frame to the next

def draw(ui):
    global speed
    speed = ui.slider("Speed", speed, 0.1, 3.0)
    if ui.button("Reset"):
        speed = 1.0
    ui.text(f"Angle {math.sin(ui.time() * speed):.2f}", color="#FFC84A")

Nothing is created in advance: each function draws at once, below the previous item, and returns the new value. Labels are unique in a script ("##name" shows nothing). Keep draw light. Only the standard library is certain to be there.

- Layout: text(text, color=None), copy(text) to the clipboard, image("assets/photo.png", width=1 (part of the room left), opacity=1, button=False) which returns True when clicked, same_line(), separator(), spacing(), begin_columns([2, 1]), next_column(), end_columns()
- Controls: button(label), checkbox(label, value), slider(label, value, low, high), combo(label, index, items), radio(label, index, items, inline=False), input(label, text), progress(fraction, text=None), number(label, value, low=None, high=None, step=None, format="%.2f"), date(label, "2026-01-15"), text_area(label, text, lines=4), table(label, columns, rows, edit=False, new_row=None, widths=None)
- Data: ui.data is a dictionary saved with the presentation, ui.shared one that lasts until it is closed. Both are common to all the scripts and fill the {{name}} of the texts. set_data writes to ui.shared, or to ui.data with saved. Read them with .get(name, default).
- Charts: plot(ys, xs=None, color=None, height=0.5); or if begin_chart(title=None, height=0.5, x_label=None, y_label=None, legend=True, x_range=None, y_range=None): then line(label, ys, xs=None, color=None, width=2, markers=False), scatter(label, ys, xs=None), bars(label, values, positions=None), shade(label, ys, xs=None), and end_chart() inside the if; pie(labels, values, title=None, height=0.5)
- Canvas: begin_canvas((x0, x1), (y0, y1), height=None, grid=False, axes=False, background=None, mouse=False) ... end_canvas(), with points (x, y), y up: segment(a, b, color, width), arrow(a, b, color), polyline(points, color, width, closed=False), polygon(points, fill, color), circle(center, radius, color, width, fill=None), arc(center, radius, start, end, color), dot(p, color, size, label), label(text, p, color, size), sprite("assets/bird.png", center, width=1, height=None, angle=0 (radians), flip=False, part=(column, row, columns, rows) of a sheet, opacity=1), point(label, p) which the user drags and which returns its new place, mouse() which returns (x, y, pressed) or None
- Time, keys, moves: time() and dt() in seconds, key("space"), key_down("left"), goto(slide), next(), previous(), overview()
- Sounds: beep(frequency, duration), tune("C4 E4:0.5 G4:2"), sound("assets/bell.wav")
)";

	static const char* const live_guide = R"(# Dashboards updated in real time

1. Build the slide once: square shape, texts and shapes with {{name}}, coloured by conditions. For a light that turns red, put two shapes at the same place, one with "visible_if": "cpu < 90", the other with "visible_if": "cpu >= 90". Give each {{name}} a text for when it is missing: {{cpu|--}}.
2. Update the values with set_data: {"values": {"cpu": 93, "state": "Disk almost full"}}. The slide does not change, nothing enters the undo history, and an object works too: {{server.cpu}}.
3. For a chart, write a CSV with add_file (name, text, replace: true): the data widget that shows it follows.
4. Draw attention with show (the slide of the alert), then go back with show to "overview".
5. Check with screenshot without `slide`.

You only act when you are called. For measures that change every few seconds, propose a small program of the user's that runs, as often as needed:
  evisto --set cpu=93 "state=Disk almost full"
It gives the values to the open window exactly as set_data does. Then read them with get_data to comment, summarise or reorganise the dashboard.
)";

	static const char* const panels_guide = R"guide(# Panels: controls, instruments, blocks, connections

Everything meets in channels: plain names such as "speed". A control, a block or a received row of a connection writes a
channel; an instrument, a block input or a sent row reads it. Giving two widgets the same channel name joins them, and the
creation mode draws that link as a wire. No code is needed.

- control: kind switch, button, slider, knob, selector, stepper, radio, stop, lever, joystick (channel and channel_y), range (two grips: channel low, channel_y high; value, high; slider, knob and range take log),
  keypad, piano (min/max are MIDI notes, writes the note held or 0), mixer (options = one channel per strip, channel =
  master). Set min, max, value (start), unit, decimals, label.
- instrument: kind dial, digital, thermometer, bar, ring, led, meter, panel, tank, trend, compass, vu, segments, xy
  (channel_y up), light, pipe, pump, valve, alarms (channel_y acknowledges), plot (formula of x with a = channel,
  b = channel_y, x_min, x_max), pendulum (angle in degrees), spring, formatted (format: {} value, {x}, {b}, {t}), positions (options, lit by index), table (options: the channels listed), analyzer (bus: the sound listened to), vector (an array channel as bars). Zones: warn, alarm with use_warn, use_alarm.
- block: kind generator (op 0 sine 1 square 2 triangle 3 saw 4 random, period, amplitude, offset), compare (threshold,
  hysteresis), logic (op 0 and 1 or 2 xor 3 not), math (op 0 + 1 - 2 * 3 / 4 min 5 max 6 abs), timer, smooth (period =
  time constant), integrator (gain, min, max), counter, pid (kp, ki, kd, min, max), formula (formula of a, b, c, t, dt,
  out), stopwatch, pendulum (inputs L, D, R; amplitude = start angle), spring (inputs K, M, D). `inputs` lists up to three
  entries, each a channel name or a fixed number; `output` names the channel written. shown: false hides it in the talk.
- connection: protocol mqtt (host, port, tls, qos 0 or 1, rows with topic and optional field), http (host, port, tls for HTTPS, path, period; rows: a JSON
  path received, or a path with {value} or {on} sent), modbus (host, port, unit, period; rows hr100, ir5, co3, di2),
  serial (serial_port, baud; rows name=value), midi (midi_in, midi_out; rows cc7, note60, keys, bend, with /2 for MIDI
  channel 2), gamepad (device; rows left_x, a...). Each row: {"topic": ..., "channel": ..., "direction": "receive" or
  "send"}. The user allows the network once per opening; you cannot.

A small simulation, a tank filled by a slider and emptied at a steady rate:
 {"type": "control", "frame": {"x": 60, "y": 200, "w": 360, "h": 150}, "kind": "slider", "channel": "inflow", "min": 0, "max": 10, "value": 5, "label": "Inflow"},
 {"type": "block", "frame": {"x": 60, "y": 400, "w": 230, "h": 140}, "kind": "formula", "inputs": ["inflow", 4, 0], "output": "level", "formula": "clamp(out + (a - b) * dt, 0, 100)", "label": "Tank", "shown": true},
 {"type": "instrument", "frame": {"x": 460, "y": 200, "w": 240, "h": 420}, "kind": "tank", "channel": "level", "min": 0, "max": 100, "unit": "%", "warn": 80, "alarm": 95, "use_warn": true, "use_alarm": true, "label": "Level"},
 {"type": "instrument", "frame": {"x": 740, "y": 200, "w": 400, "h": 300}, "kind": "trend", "channel": "level", "min": 0, "max": 100, "label": "Level"}

Watch it run with get_data: `channels` holds the value of every channel now. set_data writes a channel as a control would.
Set "talk_wires": true on the presentation to keep the wires visible while presenting, "activity" to show changing channels, or false to hide them.
)guide";

	std::string guide(const std::string& topic)
	{
		return topic == "format" ? format_guide : topic == "scripts" ? scripts_guide : topic == "live" ? live_guide : topic == "panels" ? panels_guide : "";
	}
}
