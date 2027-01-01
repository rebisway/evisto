# Evisto Python scripts: reference for AI

Ready-to-copy script: [script_template.py](script_template.py).

## Model
- Python 3.12+. Required: `draw(ui)`. Module code runs once, `draw` ~60 Hz while on screen. Immediate mode: items stack downwards, controls return their current value (store it).
- State: globals (per script, declare `global`). Keep `draw` light; precompute outside.
- Labels are unique per script; text after `##` is hidden.
- Colors `"#RRGGBB"`; `"#RRGGBBAA"` in charts and canvas.
- `step(io)` (optional, defined at line start): ~60 Hz, all slides, once scripts are allowed. Own globals, talks to `draw` through channels. Over 0.5 s: `TimeoutError`, not called again until code changes.
- `packages/` next to the presentation is on `sys.path` (`python -m pip install --target packages <name>`, same Python version).
- Log: `print`, `ui.log`, `io.log`.

## Layout, dialogs
- `text(text, color=None)`, `separator()`, `spacing()`, `same_line()`, `copy(text)`
- `begin_columns(n | [3,1])`, `next_column()`, `end_columns()`
- `begin_overlay(name, width=0.27, edge=2.5, opened=False, pinned=False) -> (visible, expanded, hovered)`, `end_overlay()` (always call). Right-edge panel over the preceding item (outside columns; after `end_canvas`/`end_chart`). width: fraction of item; edge: in font sizes. Draw only if visible; pass last `expanded` as `opened`; if hovered, ignore the item's pointer result.
- `message_box(title, text, buttons=("OK",), size=1, fixed=False) -> button | None`: non-blocking, call every frame until answered. Enter = first, Escape = last. Presentation/reading mode only.
- `input_box(title, question, value="", buttons=("OK","Cancel"), size=1, fixed=False) -> (accepted, text) | None`
- `size` 0.25–4; `fixed=True`: ignores slide zoom.
- `toast(text, seconds=3)` (call once), `tooltip(text)`, `tabs(label, index, names) -> index`
- `image(file, width=1, opacity=1, button=False)`: PNG/JPEG/BMP/GIF/TGA stored in the presentation (e.g. `"assets/x.png"`), `"gen:name"` (Generative widget), `"@pass"`, `"saved:name"`. width 0–1 of the line; `button=True` returns clicked.

## Controls
- `button(label) -> bool`, `checkbox(label, value)`, `slider(label, value, low, high)` (int or float follows value)
- `combo(label, index, items) -> index`, `radio(label, index, items, inline=False)` (-1 = none)
- `input(label, text)`, `text_area(label, text, lines=4)`, `progress(fraction, text=None)`
- `number(label, value, low=None, high=None, step=None, format="%.2f")`
- `date(label, value, days=None)`: `"YYYY-MM-DD"`; days: 7 short names from Monday
- `table(label, columns, rows, edit=False, new_row=None, widths=None, format="%.2f") -> changed`: mutates `rows` (list of lists). edit: True or column indexes; new_row adds +/x buttons.

## Data, channels
- `ui.data`: JSON values, saved with presentation. `ui.shared`: until closed. Lists/dicts are stored as copies: mutate through the value read back from `ui.data`/`ui.shared`, not the assigned object.
- Arrays (Array block) are lists of numbers.
- Slide text shows `{{name}}`, `{{a.0}}`, `{{a.key}}`, `{{x:.2f}}`, `{{x:d}}`, `{{x:.1%}}`, `{{name|fallback}}`. Same names in **Shown if**: `quiz`, `!quiz`, `quiz.score >= 3`, `city == Paris`. Latest write wins.
- Fixed constants: `on off true false pi tau e g`.
- `register(name, direction="inout"|"in"|"out", kind=None|"switch"|"number"|"index"|"note", label=None, low=None, high=None) -> name`: declares a connector; literal arguments show before run; no clamping.
- `property(name, default="", kind=None, options=None)`: setting in the widget properties. kind: text, number, check, color, file, choice, list (deduced from default/options; color and file must be explicit). Readable in `step` if declared at top level.
- Instrument widgets show `shared`/`data[channel]`. Control widgets write `data[channel]` (script may write too). Blocks and Connections (MQTT) use `shared`.
- `io`: `read(ch)`, `take(ch)` (next event; True if no value; None if none; received from first take; consumed once), `write(ch, value)` (no value: empties), `add(ch, value)`, `emit(ch, value)`, `dt`. Types: bool, float, str, list[float], `"Z"`/`"X"` (undriven/unknown), None. MIDI: `emit("midi:<bus>", [0x90,60,100])`.

## Saves (`ui` and `io`)
Separate from `data`, versioned, tied to the presentation file path (must be saved once). JSON values (tuples become lists, keys become str).
- `save(name, value, version=None, label="", keep=0) -> version`
- `load(name, version=None, default=None)`, `saves(name) -> [{version,label,time}]`, `saves() -> names`, `delete_save(name, version=None)`

## Misc
- `print_slide(slide=None)` (0 = all), `print_widget(element, slide=None)`, `print_setup()`: Windows, from a button, 5 s apart.
- `lang`: read/write in `draw` (`"fr-fr"`, `"en-us"`, `""` = interface).
- `goto(slide number|title, element=None)` (also hidden slides), `next()`, `previous()`, `overview()`, `quit(always=False)`

## Charts
- `plot(ys, xs=None, color=None, height=0.5)`; height = fraction of width
- `if begin_chart(title=None, height=0.5, x_label=None, y_label=None, legend=True, equal=False, x_range=None, y_range=None): ...series...; end_chart()` (distinct titles)
- `line(label, ys, xs=None, color=None, width=2, markers=False)`, `scatter(label, ys, xs=None, color=None, size=4)`, `bars(label, values, positions=None, color=None, width=0.67, horizontal=False)`, `shade(label, ys, xs=None, color=None, base=0, alpha=0.35)`
- `pie(labels, values, title=None, height=0.5, format="%.0f")`

## Canvas (x right, y up; points `(x,y)`; sizes in slide units)
- `begin_canvas(x_range=(-10,10), y_range=None, height=None, grid=False, axes=False, background=None, equal=True, mouse=False, over=False)` … `end_canvas()`. over: draws on top of preceding item. `view() -> (x0,x1,y0,y1)`
- `segment|straight(a, b, color=None, width=2, dashed=False)`, `arrow(a, b, color=None, width=2)`
- `polyline(points, color=None, width=2, closed=False, dashed=False)`, `polygon(points, fill=None, color=None, width=2)`
- `circle(center, radius, color=None, width=2, fill=None, dashed=False)`, `arc(center, radius, start, end, color=None, width=2)` (radians), `angle(a, vertex, b, color=None, size=1, text=None)`
- `dot(p, color=None, size=4, label=None)`, `label(text, p, color=None, size=1, align="center")`
- `cells(values, columns, palette, low=None, high=None)`: palette indexes row by row from top, -1 empty; `bytes` fastest.
- `sprite(file, center, width=1, height=None, angle=0, flip=False, part=None, opacity=1)`: angle CCW radians; `part=(col,row,cols,rows)` of a sprite sheet, wraps.
- `point(label, p, color=None, size=7) -> p` (draggable); `mouse() -> (x,y,pressed) | None` (needs `mouse=True`)

## Time, input, sound
- `time()`, `dt()` (seconds; frozen when paused)
- `key(name, repeat=False)`, `key_down(name)`, `active()`, `action(name)` (True once after click on a widget with Link "Script action")
- Keys: letters, digits, `+ - left right up down space enter tab backspace delete shift ctrl alt`.
- `wheel()` (notches; call each frame to block zoom)
- `capture_keys(enabled=True, keys=None)`: call each frame; adds `escape home end pageup pagedown f1`–`f12`; F5/F6 reserved.
- `capture_mouse(enabled=True, button="left") -> (dx,dy,left,right) | None`: call each frame; starts by click on a `mouse=True` canvas, or without canvas on the preceding `scene3d(hover=True)` (moves in view widths). Escape/focus loss release.
- `gamepad(name, device=0) -> value | None`: `left_x left_y right_x right_y` (-1..1, right/up +), `left_trigger right_trigger` (0..1), `a b x y start back guide left_bumper right_bumper left_thumb right_thumb up right down left` (0/1), raw `axisN buttonN hatN` (bits 1 up, 2 right, 4 down, 8 left).
- `sound(file, volume=1, loop=False, pan=0, pitch=1)` (pan -1..1, pitch 0.25–4; re-call a loop to update), `beep(frequency=440, duration=0.15, volume=0.3, wave="sine")`, `tune(notes, tempo=120, volume=0.3, wave="square", loop=False)`, `stop_sound(file=None)`, `sounding()`
- Tune: `"C4 E4:0.5 -:1 G#4:2"` (`-` rest, `#`/`b`, `|` optional, `:beats`). Waves: sine square triangle noise.
- Silent in creation mode; loops stop on leaving the slide.

## Shaders
`shader(code, width=1, height=None, params=(), images=(), name="", repeat=False)`
- GLSL `vec4 shade(vec2 uv)`, uv (0,0) top left. `param[0].xyz` = time,width,height; `params` fill from `param[0].w` to `param[7].w`. Compile error: `ValueError`.
- `images`: ≤4, `image0`–`image3`. `name` makes a pass (16-bit float), read as `"@name"`, including by itself (feedback).
- `repeat=True` tiles image files (not passes).

## 3D
### mesh
`mesh(shape="cube", width=1, height=None, turn=0, tilt=0.5, ...) -> (copy,x,y,z) on click | None` (`hover=True`: `(copy,x,y,z,pressed)` while over; left button goes to script, right moves camera)
- shape: `"cube" "sphere" "torus" "relief"` or triangle list of `(x,y,z[,u,v])` (≤60000 points, about ±1.3)
- `turn` (1 = full), `tilt` (0.5 level, 1 top), `color` (bottom), `accent` (top), `background`, `detail` 1–10, `seed`, `image`
- `instances=[(x,y,z[,scale,turn])]` ≤20000
- `distance=4, target, fov, eye, smooth` (s), `path` (places or (place,target) pairs), `at` 0–1
- `camera`: `"orbit"`, `"iso"`, `"fps"` (active after click unless `eye`)
- `shader`: `vec4 shade(vec3 position, vec3 normal, vec2 uv)`; `param[0]` = light dir + time, `param[1]` color, `param[2]` accent, `param[3]` = `params` (4 numbers); `images`, `name` as above
- `samples` 1|2|4|8

### Kept meshes and scene
- `mesh_shape(shape, *size) -> handle`: `("box",w,h,d)`, `("sphere",r)`, `("capsule",r,h)` (h includes caps), `("cylinder",r,h)`; centered, vertical axis
- `mesh_upload(vertices, indices=None)`, `mesh_update(handle, vertices, indices=None)`, `mesh_release(handle)`: float32 buffer, 8/vertex (pos, normal, uv); indices uint16/32. ≤8192 meshes, freed on code change.
- `copies_upload(transforms)`, `copies_update(handle, transforms)`, `copies_release(handle)`
- Create handles once and keep them.
- `scene3d(draws, eye=..., target=..., fov=45, near=0.1, far=500, width, height, background, light=(x,y,z), shadow=(x,y,z,radius[,pixels 64–8192, default 2048]), shader, vertex, params, images, name, shown=True, repeat=False, samples=1, resolution=1, hover=False)`
- draw = handle or dict: `mesh`, `at`, `turn` (turns: yaw or (yaw,pitch,roll)), `scale`, `color`, `params` (4), `transforms` (float32 8/copy: x,y,z,scale,qx,qy,qz,qw; or kept handle; ≤1e6), `bodies` `"world/group"`, `soft` `"world/name"` (replaces mesh), `buffer` (one copy per computed element), `blend` (alpha; drawn last, copies unsorted; shader alpha in `param[1].a`), `shadow=False` (casts none), `shown=False` (shadow only), `pick=False`
- `name` + `shown=False`: off-screen pass only; width/height = picture size.
- `vertex`: `vec3 move(vec3 position, vec3 normal, vec2 uv, vec3 at)`; picking and normals ignore it.
- Shadows Vulkan only: `float sunlight()` in shader (else 1).
- `hover=True -> (draw_index, copy, x,y,z, left, right) | None`; `buffer` copies not pickable.
- `over=True` canvas draws HUD on top.

### Passes
- `"@name"` works in `images`, `image`, `sprite`.
- `save_picture(name, pass) -> bool` (show as `"saved:name"`; same name as a save = thumbnail)
- `read(pass, [(u,v)]) -> [(r,g,b,a)] | None` (≤10000; blocks on GPU)
- `gpu_time(name=None)`: ms, Vulkan only (else 0)

## Physics (`ui` and `io`)
Units m, s, kg, N; Y up. World/group names are global. Results read at next step. World follows simulation clock, dies with its script's code change or reset; stalls if its script is disabled (or, if made by `draw`, not drawn).
- `physics_world(name, gravity=(0,-9.81,0), bodies=4096, plane=False, manual=False, precision=1) -> True if just made` (fill it then)
- `physics_spawn(world, group, shape, places, motion="dynamic"|"static"|"kinematic"|"sensor", mass=1, friction=0.5, bounce=0, fast=False)`
  - shape: as `mesh_shape`, plus `("hull",points)`, static only: `("mesh",points,indices)`, `("relief",w,h,d,columns,heights)`
  - places: `(x,y,z[,scale[,qx,qy,qz,qw]])` list or float32 8/body
- `physics_remove(world, group=None)`, `physics_body(world, group, index=0) -> {at,turn,velocity,spin,active} | None`, `physics_set(world, group, index=0, at=None, turn=None, velocity=None, spin=None)`
- `physics_push(world, group, force=None, torque=None, impulse=None, index=None, forces=None)`: no index = whole group; force lasts one step; forces: float32 8/body (fx,fy,fz,0,tx,ty,tz,0) or GPU buffer name
- `physics_joint(world, name, kind, a, b=None, at=(0,0,0), to=None, axis=(0,0,1), limits=None, spring=0, damping=0, collide=False, over=None, ratio=1)`: kind `fixed point hinge slider distance pulley`; body = `"group"` or `("group",i)`; b None = world; `over`: two points for pulley
- `physics_unjoin(world, name)`, `physics_motor(world, joint, speed=None, target=None, limit=0, spring=2, damping=1)`, `physics_reel(world, joint, length)` (distance/pulley max length, each step), `physics_joint_value(world, joint)`
- `physics_ray(world, origin, direction, distance=1000) -> {body,distance,at,normal} | None` (list of origins -> list)
- `physics_around(world, center, radius) -> [(group,i)]`, `physics_contacts(world, group=None, state=None) -> [{a,b,at,normal,state,sensor}]` (state began|stays|ended)
- `physics_transforms(world, group)`, `physics_step(world, dt)`, `physics_stats(world) -> {bodies,active,contacts,ms,full}`
- Quaternion and `turn` rotate the same way (positive = clockwise about an axis pointing at you).
- Scripts can drive a Physics widget's world by its world/body names.

### Character (a one-body group, drawn with `bodies="world/name"`)
- `physics_character(world, name, at, radius=0.3, height=1.8, mass=70, strength=100, step=0.4, slope=50)` (at = center; strength N, step m, slope deg)
- `physics_walk(world, name, velocity=(0,0,0), jump=0) -> grounded` (jump = height in m; velocity holds until next call)
- `physics_set` teleports (`at`) or throws (`velocity`); kinematic bodies carry it.

### Vehicle (dynamic body, forward = +z; wheels drawn as `"world/name"` with a cylinder mesh)
- `physics_vehicle(world, name, body, wheels, radius=0.35, width=0.2, drive="all"|"front"|"rear", steer=35, torque=0, travel=0.3, suspension=1.5, grip=1)`: wheels = ≥3 centers relative to body; torque 0 = auto
- `physics_drive(world, name, gas=0, turn=0, brake=0, handbrake=0) -> {speed (m/s), rpm, gear (-1 reverse), ground}`: gas/turn -1..1, others 0..1

### Soft bodies (drawn with `{"soft": "world/name"}`)
- `physics_cloth(world, name, width, height, at, pins=None, turn=(0,0,0,1), mass=1, grid=(25,25), stretch=0, stiffness=0.1, friction=0.5, thickness=0.02)`: pins `top bottom left right corners` or point numbers (row-major from top left); flat: `turn=(0.7071,0,0,0.7071)`
- `physics_balloon(world, name, radius, at, mass=1, hardness=1, bounce=0.3, friction=0.5, detail=3)`
- `physics_wind(world, velocity)`, `physics_pin(world, name, point, at=None)`, `physics_unpin(world, name, point=None)`, `physics_points(world, name) -> array("f")`
- Body functions work as for a one-body group.

## GPU compute (Vulkan; `ui` and `io`)
- `gpu_buffer(name, count, vectors=2, data=None) -> True if just made` (cheap to call every time; zeros or float32 data)
- `gpu_compute(code, buffers, count, params=())`: ≤4 buffers by name; `"world/group"` gives body transforms (2 vec4/body)
- `gpu_read(name) -> values | None` (1–2 frames late)
- GLSL `void compute(uint i)`; `buffer0`–`buffer3` = vec4 arrays; `param[0].x` time, `.y` count; params from `param[0].w`.
- Drawn with `buffer`: 2 vec4/element (x,y,z,scale; quaternion); scale 0 hides.

## Security
The user must allow scripts before they run (again after any change, unless re-trusted). Flagged red: files, system, network, `exec`/`eval`; orange: unknown modules, `getattr`/`globals`. Prefer `math random statistics time datetime itertools functools collections fractions decimal colorsys string re json dataclasses`.

## Example
```python
ui.register("pressure", "in", kind="number", label="Pressure (bar)", low=0, high=10)
ui.register("alarm", "out", kind="switch")
history = []

def draw(ui):
    p = ui.shared.get("pressure", 0)
    ui.shared["alarm"] = p > 8
    history.append(p)
    del history[:-300]
    ui.plot(history)
```
