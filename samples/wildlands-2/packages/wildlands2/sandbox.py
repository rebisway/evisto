"""Block worlds outside the story: the tutorial clearing and the free valley."""

import math

from .campaign import AWAKENING, GROUND, HEIGHT, SIZE, Campaign
from .controls import EYE, GRAVITY, JUMP_SPEED, Controls
from .finale import FinaleMeshes
from .hotbar import TOOL_SHADER, Hotbar
from .hud import box, draw_button, draw_help
from .render import TerrainMesh
from .sky import sky_draw
from .surroundings import surroundings
from .motion import Motion
from .valley_decor import LEAVES, MASONRY
from .world import CHUNK, COPPER, FACES, GRASS, LIT, PLANK, STONE, WATER

FREE, TUTORIAL = "free", "tutorial"
FREE_SAVE, TUTORIAL_SAVE = "wildlands2_free", "wildlands2_tutorial"
# Materials of the free mode, with the colour of their icon.
PALETTE = ((GRASS, "Grass", "#66823a"), (STONE, "Stone", "#7d8784"), (PLANK, "Wood", "#8a5a30"),
           (LEAVES, "Leaves", "#47702c"), (MASONRY, "Masonry", "#8d8268"),
           (COPPER, "Copper", "#4f9a72"), (LIT, "Light", "#f2c14e"))
FREE_COMMANDS = (
    ("WASD / ZQSD / Wheel", "Move"), ("Arrows / Mouse", "Look"), ("Shift", "Run"), ("Space", "Jump"),
    ("T", "Fly / land"), ("Space / C", "Up / down in flight"), ("B", "First / third person"),
    ("F / Left click", "Remove a block"), ("G / Right click", "Place a block"), ("1-7", "Material"),
    ("V", "Save"), ("M", "Menu"),
)
TUTORIAL_COMMANDS = (
    ("WASD / ZQSD / Wheel", "Move"), ("Arrows / Mouse", "Look"), ("Shift", "Run"), ("Space", "Jump"),
    ("B", "First / third person"), ("F / E / Left click", "Interact"),
    ("G / Right click", "Place a torch"), ("M", "Menu"),
)
# Tutorial steps: one gesture each.
STEPS = (
    "Look around with the mouse or the arrows",
    "Walk to the ball of light (WASD / ZQSD)",
    "Jump over the wooden ledge (Space)",
    "Aim at the log stack and press F",
    "Aim at the green workbench and press F",
    "Press G to place the torch",
    "The door is open: walk through",
    "Tutorial complete! Press M for the menu",
)
MARKER = (8.5, 1, 7.5)
LOG, BENCH = (5, 1, 15), (11, 1, 17)
DOOR = tuple((x, y, 23) for x in (7, 8, 9) for y in (1, 2, 3))


class Clearing:
    """The tutorial world, with the streaming interface of the campaign map."""

    def __init__(self):
        self.blocks = {(x, 0, z): GRASS for x in range(17) for z in range(30)}
        for y in (1, 2, 3):
            for z in range(30):
                self.blocks[0, y, z] = self.blocks[16, y, z] = STONE
            for x in range(17):
                self.blocks[x, y, 0] = self.blocks[x, y, 29] = STONE
                self.blocks[x, y, 23] = MASONRY
        for x in range(1, 16):
            self.blocks[x, 1, 10] = PLANK
        for x in (4, 5, 6):
            self.blocks[x, 1, 15] = PLANK
        self.blocks[LOG[0], 2, LOG[2]] = PLANK
        self.blocks[BENCH] = COPPER
        self.spawn = (8.5, 1., 2.5)
        self.loaded = {(x, z) for x in range(3) for z in range(4)}
        self.dirty = set(self.loaded)
        self.center = (1, 0)
        self.torches = set()

    def block(self, x, y, z):
        return self.blocks.get((x, y, z))

    def change(self, cell, material):
        if material is None:
            self.blocks.pop(cell, None)
        else:
            self.blocks[cell] = material
        x, _, z = cell
        self.dirty.update(((x+a)//CHUNK, (z+b)//CHUNK)
                          for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)))
        self.dirty &= self.loaded

    def stream(self, position, preview=None):
        return self.loaded, set(), None

    def faces(self, chunk):
        cx, cz = chunk
        for (x, y, z), material in self.blocks.items():
            if (x//CHUNK, z//CHUNK) == (cx, cz):
                for normal, corners in FACES:
                    if (x+normal[0], y+normal[1], z+normal[2]) not in self.blocks:
                        yield tuple((x+i, y+j, z+k) for i, j, k in corners), normal, material


class FreeValley(Campaign):
    """The story valley with the player's own edits on top."""

    def __init__(self, maps, edits):
        self.edits = {}
        super().__init__(maps, {})
        self.edits = {(x, y, z): material for x, y, z, material in edits}
        district = self.districts[AWAKENING]
        self.spawn = tuple(district.position(district.quest.data["spawn"]))

    def block(self, x, y, z):
        if (x, y, z) in self.edits:
            return self.edits[x, y, z]
        return super().block(x, y, z)

    def change(self, cell, material):
        self.edits[cell] = material
        x, _, z = cell
        self.dirty.update(((x+a)//CHUNK, (z+b)//CHUNK)
                          for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)))
        self.dirty &= self.loaded

    def faces(self, chunk):
        yield from super().faces(chunk)
        # Faces around the edits which fall outside the height range of the terrain.
        cx, cz = chunk
        near = {(x+a, y+b, z+c) for x, y, z in self.edits for a, b, c in
                ((0, 0, 0), (1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1))
                if (x+a)//CHUNK == cx and (z+c)//CHUNK == cz}
        for x, y, z in near:
            material = self.block(x, y, z)
            if material is None:
                continue
            for normal, corners in FACES:
                if self.block(x+normal[0], y+normal[1], z+normal[2]) is None:
                    yield tuple((x+i, y+j, z+k) for i, j, k in corners), normal, material


class TorchBelt(Hotbar):
    """Held item of the sandbox modes: the crafted torch of the tutorial only."""

    def stock(self, session):
        return {"torch": ("torches", int(session.has_torch))}


class Sandbox:
    def __init__(self, mode, maps, saved=None):
        saved = saved or {}
        self.mode = mode
        self.world = (FreeValley(maps, saved.get("edits", [])) if mode == FREE else Clearing())
        self.campaign = self.world           # what the camera reads blocks from
        self.position = list(saved.get("position", self.world.spawn))
        self.yaw = float(saved.get("yaw", 0))
        self.controls = Controls(saved.get("pitch", -.06), saved.get("third_person", False))
        self.fly = bool(saved.get("fly", False))
        self.slot = max(0, min(len(PALETTE)-1, int(saved.get("slot", 0))))
        self.speed_up = 0.
        self.mesh, self.finale_meshes = TerrainMesh(), FinaleMeshes()
        self.hotbar = TorchBelt(None)
        self.motion = Motion()
        self.step, self.turned = 0, 0.
        self.has_torch = False
        self.torch = None
        self.show_help = self.pressed = self.overlook = False
        self.since_save = 0.
        self.event = None        # name of the sound of the last action

    def release(self, ui):
        for owner in (self.mesh, self.finale_meshes, self.hotbar):
            owner.release(ui)

    def save(self, ui):
        self.since_save = 0.
        if self.mode != FREE:
            return
        ui.data[FREE_SAVE] = {
            "position": self.position[:], "yaw": self.yaw, "pitch": self.controls.pitch,
            "third_person": self.controls.third_person, "fly": self.fly, "slot": self.slot,
            "edits": [[*cell, material] for cell, material in sorted(self.world.edits.items())]}

    def collides(self, position):
        x, y, z = position
        limit = SIZE-1 if self.mode == FREE else 29
        if not (.3 <= x <= limit and .3 <= z <= limit and y >= 0):
            return True
        return any(self.world.block(a, b, c) not in (None, WATER)
                   for a in range(math.floor(x-.27), math.floor(x+.27)+1)
                   for b in range(math.floor(y+.001), math.floor(y+1.82)+1)
                   for c in range(math.floor(z-.27), math.floor(z+.27)+1))

    def physics(self, dx, dz, jump, rise, dt):
        if self.fly:
            x, y, z = self.position
            self.position = [x+dx*2.6, max(1., min(HEIGHT+16., y+rise*9*dt)), z+dz*2.6]
            self.speed_up = 0.
            return
        grounded = self.collides((self.position[0], self.position[1]-.05, self.position[2]))
        if jump and grounded:
            self.speed_up = JUMP_SPEED
        self.speed_up = max(-10., self.speed_up-GRAVITY*dt)
        for axis, delta in ((0, dx), (2, dz), (1, self.speed_up*dt)):
            candidate = self.position[:]
            candidate[axis] += delta
            if not self.collides(candidate):
                self.position = candidate
            elif axis == 1:
                self.speed_up = 0.

    def trace(self):
        """Return (block aimed at, free cell before it), or (None, None)."""
        x, y, z = self.position
        eyes, forward = (x, y+EYE, z), self.controls.facing(self.yaw)
        previous = None
        for i in range(1, 120):
            cell = tuple(math.floor(a+b*i*.05) for a, b in zip(eyes, forward))
            if self.world.block(*cell) not in (None, WATER):
                return cell, previous
            previous = cell
        return None, None

    def use(self):
        """F or left click."""
        cell, _ = self.trace()
        if cell is None:
            return False
        if self.mode == FREE:
            if cell[1] <= 1:
                return False
            self.world.change(cell, None)
            self.event = "remove"
            return True
        if self.step == 3 and cell[2] == LOG[2] and 4 <= cell[0] <= 6 and cell[1] >= 1:
            self.world.change((LOG[0], 2, LOG[2]), None)
            self.step = 4
            self.event = "chop"
        elif self.step == 4 and cell == BENCH:
            self.has_torch = True
            self.hotbar.selection = "torch"
            self.step = 5
            self.event = "touch"
        else:
            return False
        self.hotbar.swing_item, self.hotbar.swing = "hand", .45
        return True

    def place(self):
        """G or right click."""
        cell, before = self.trace()
        if self.mode == FREE:
            if before is None:
                return False
            material = PALETTE[self.slot][0]
            old = self.world.block(*before)
            self.world.change(before, material)
            if not self.fly and self.collides(self.position):
                self.world.change(before, old)
                return False
            self.event = "place"
            return True
        if self.step != 5:
            return False
        x, y, z = self.position
        self.torch = (x+math.sin(self.yaw)*1.3, math.floor(y+.1)+.34, z+math.cos(self.yaw)*1.3)
        self.has_torch = False
        for block in DOOR:
            self.world.change(block, None)
        self.step = 6
        self.event = "place"
        return True

    def progress(self):
        """Tutorial steps which complete by moving."""
        x, _, z = self.position
        if (self.step == 0 and self.turned > 1.5
                or self.step == 1 and math.hypot(x-MARKER[0], z-MARKER[2]) < 1.2
                or self.step == 2 and z > 11.4
                or self.step == 6 and z > 24.5):
            self.step += 1

    def update(self, ui, dt):
        controls = self.controls
        press = controls.pressed(ui)
        if ui.key("b") or "right_thumb" in press:
            controls.third_person = not controls.third_person
        before = (self.position[:], self.yaw, controls.pitch)
        dx, dz = controls.move(ui, self, dt, self.fly)
        if self.mode == FREE:
            if ui.key("t"):
                self.fly = not self.fly
            for index in range(len(PALETTE)):
                if ui.key(str(index+1)):
                    self.slot = index
        rise = ((ui.key_down("space") or ui.key("space"))
                - (ui.key_down("c") or ui.key_down("e")))
        self.physics(dx, dz, ui.key("space") or "a" in press, rise, dt)
        controls.animate(math.hypot(self.position[0]-before[0][0], self.position[2]-before[0][2]), dt)
        interact = ui.key("f") or "right_trigger" in press or (self.mode == TUTORIAL and ui.key("e"))
        changed = bool(interact and self.use())
        if (ui.key("g") or "left_trigger" in press) and self.place():
            changed = True
        self.since_save += dt
        if changed or ui.key("v") or (self.since_save > 8 and before[0] != self.position):
            self.save(ui)

    def strip(self, ui, active):
        ui.begin_canvas((0,1600), (0,64), height=.04, equal=False, background="#122427", mouse=True)
        pointer = ui.mouse()
        down = pointer is not None and pointer[2]
        click = active and down and not self.pressed and not self.controls.captured
        self.pressed = down
        if self.mode == FREE:
            title, status = "Free mode", "Build what you like"
            hint = "Flying: Space / C  |  T to land" if self.fly else "T Fly  |  H Commands"
            for index, (_, name, color) in enumerate(PALETTE):
                x = 1060+index*64
                box(ui, x, index == self.slot)
                ui.polygon(((x-16,16),(x+16,16),(x+16,48),(x-16,48)), fill=color)
                ui.label(str(index+1), (x-21,48), "#ffffff", .7)
                if pointer is not None and abs(pointer[0]-x) < 30:
                    hint = name
                    if click:
                        self.slot = index
        else:
            title, status = "Tutorial", STEPS[self.step]
            hint = "H Commands  |  M Menu"
        box(ui, 1560, self.show_help)
        draw_button(ui, "help", 1560)
        if click and abs(pointer[0]-1560) < 30:
            self.show_help = not self.show_help
        ui.label(title, (14,44), "#f3d9a1", .95, "right")
        ui.label(status, (220,44), "#d0e7ca", .95, "right")
        ui.label(hint, (14,17), "#f3d9a1", .85, "right")
        if not self.controls.captured:
            ui.label("Click here to capture the mouse", (640,17), "#9bbab6", .75, "right")
        over = pointer is not None and pointer[0] > (1025 if self.mode == FREE else 1525)
        left, right = self.controls.capture(ui, self, active and not self.show_help
                                            and (self.controls.captured or not over))
        ui.end_canvas()
        changed = bool(left and self.use())
        if right and self.place():
            changed = True
        if changed:
            self.save(ui)

    def draw(self, ui):
        """Draw one frame. Return the session, or None to show the menu."""
        active = ui.active()
        if active and ui.key("m"):
            self.save(ui)
            self.release(ui)
            return None
        dt = max(0, min(.05, ui.dt()))
        if active:
            if ui.key("h"):
                self.show_help = not self.show_help
            elif self.show_help and ui.key("escape"):
                self.show_help = False
        if active and not self.show_help:
            yaw = self.yaw
            self.update(ui, dt)
            self.turned += abs(math.remainder(self.yaw-yaw, math.tau))
        if self.mode == TUTORIAL:
            self.progress()
            if self.step == len(STEPS)-1 and not ui.data.get(TUTORIAL_SAVE):
                ui.data[TUTORIAL_SAVE] = True
        eye, focus, shown = self.controls.view(self)
        draws = self.mesh.sync_campaign(ui, self.world, self.position)
        if self.mode == TUTORIAL:
            if self.step == 1:
                draws.append(self.finale_meshes.glow(
                    ui, (MARKER[0], 1.6+math.sin(ui.time()*2.1)*.12, MARKER[2]), .85))
            if self.torch:
                draws.append({"mesh": self.hotbar.mesh(ui, "torches"), "at": self.torch, "scale": .39})
        draws.extend(self.hotbar.scene(ui, self, eye, dt))
        if shown:
            draws.extend(self.controls.avatar(ui, self))
        draws.append(sky_draw(ui, self.finale_meshes, eye))
        draws.extend(self.motion.draws(ui, self))
        if self.mode == FREE:
            spawn = self.world.spawn
            homes = [(spawn[0]+x, spawn[1], spawn[2]+z) for x, z in ((3, 4), (-4, 7), (5, 10), (0, 14))]
            for person in self.motion.crowd(ui, "free", self, homes, 10.).near(self.position, 48):
                draws.extend(self.finale_meshes.person(ui, person.at, person.gait, 0., person.index % 3, person.yaw, person.step))
            draws.extend(surroundings(ui, self.finale_meshes, self.world, self.position))
        if self.show_help:
            draw_help(ui, .502, FREE_COMMANDS if self.mode == FREE else TUTORIAL_COMMANDS)
        else:
            ui.scene3d(draws, eye=eye, target=focus, fov=67, near=.1, far=65, height=810,
                       background="#9ec8cf", shader=TOOL_SHADER)
        self.strip(ui, active)
        return self
