"""Graphics quality and sound volume, kept with the presentation and shared by every scenario."""

from functools import lru_cache

LOW, MEDIUM, HIGH = range(3)
SAVE_KEY = "wildlands2_settings"
ROWS = (("quality", "Graphics", ("Low", "Medium", "High"), 330),
        ("sound", "Sound", ("Muted", "Quiet", "Loud"), 960))
DEFAULT = {"quality": HIGH, "sound": 2}
# Valley maps, by quality: chunks drawn around the player, plants and dark corners.
VALLEY = ((4, False, False), (5, True, True), (6, True, True))
# Expedition worlds: detailed chunks, reach of the structures and of the tree crowns, meshing time, grass.
PLANET = ((2, 4, 110, .005, False), (3, 5, 165, .006, True), (3, 7, 220, .008, True))


def read(ui):
    saved = ui.data.get(SAVE_KEY) or {}
    result = {}
    for name, _, choices, _ in ROWS:
        value = saved.get(name, DEFAULT[name])
        result[name] = value if value in range(len(choices)) else DEFAULT[name]
    return result


@lru_cache(maxsize=None)
def graded(shader, quality):
    """The shader with its constant set to the chosen quality."""
    return shader.replace("const int QUALITY=2;", f"const int QUALITY={quality};", 1)


def apply(session, quality):
    """Set the detail of a session. The meshes are rebuilt little by little."""
    if session is None or getattr(session, "quality", HIGH) == quality:
        return
    session.quality = quality
    world = session.campaign
    if hasattr(world, "NEAR"):
        world.NEAR, world.SITES, session.scenery.reach, world.BUDGET, world.grass = PLANET[quality]
        world.dirty |= {key[:2] for key in session.mesh.handles}
    elif world:
        world.radius, world.grass, session.mesh.corners = VALLEY[quality]
        world.dirty |= world.loaded


def buttons(ui):
    """One button per setting, for a screen which already has a canvas with the mouse."""
    from .i18n import tr     # which imports this module

    current = read(ui)
    for index, (name, title, choices, _) in enumerate(ROWS):
        if index:
            ui.same_line()
        if ui.button(tr("{0}: {1}", title, choices[current[name]])):
            ui.data[SAVE_KEY] = {**current, name: (current[name]+1) % len(choices)}


def draw(ui, y):
    """One line of choices, inside a canvas 1600 wide opened with mouse=True."""
    pointer, current = ui.mouse(), read(ui)
    for name, title, choices, left in ROWS:
        ui.label(title, (left, y), "#9bbab6", .95)
        for index, choice in enumerate(choices):
            x = left+150+index*130
            over = pointer is not None and abs(pointer[0]-x) < 62 and abs(pointer[1]-y) < 24
            chosen = index == current[name]
            ui.label(choice, (x, y), "#f3d9a1" if chosen else "#f3edda" if over else "#7f9c99", .95)
            if over and pointer[2] and not chosen:
                ui.data[SAVE_KEY] = {**current, name: index}
                ui.pressed = True
