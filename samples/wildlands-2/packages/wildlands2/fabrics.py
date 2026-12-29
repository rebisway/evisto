"""Cloths of the puzzles: a sail to keep in the wind and a tarp which leads water to its lowest corner.

The tasks decide everything by themselves; the physics only gives the look of the cloth.
"""

import math

from .tasks import LEVELS, TURNS, Task, distance, near
from .voxels import BRONZE, FLUID, FRAME, HULL

WORLD = "wildlands2 puzzles"
CLOTH = -2.                  # fourth shader parameter, see flags.py
NEAR = 45.


class Sail(Task):
    """A sail to turn with the wind, which shifts each time a third of the energy is stored."""

    fields = ("turn_", "stored")
    TIME, SIZE = 5., (3., 2.4)

    def __init__(self, goal, clue, solution, cell, winds, start=0, **options):
        """`winds` holds the successive directions of the wind, in eighths of a turn."""
        super().__init__(goal, clue, solution, **options)
        self.cell, self.winds, self.turn_, self.stored = cell, winds, start, 0.

    def load(self, values):
        # Older saves hold another objective at this place.
        if len(values) == 2 and values[0] in range(8) and isinstance(values[1], (int, float)):
            self.turn_, self.stored = values

    def consoles(self):
        return [self.cell]

    def done(self, story):
        return self.stored >= len(self.winds)

    def wind(self):
        return self.winds[min(int(self.stored), len(self.winds)-1)]

    def caught(self):
        return self.turn_ == self.wind()

    def target(self, story, position):
        return self.cell

    def dial(self, story, position):
        return ("Sail", TURNS) if near(position, self.cell) else None

    def turn(self, story, position, choice):
        if not near(position, self.cell):
            return False
        self.turn_ = (self.turn_+(1 if choice else -1)) % 8
        return True

    def tick(self, story, position, dt):
        if self.done(story) or not self.caught():
            return False
        before = int(self.stored)
        self.stored = min(float(len(self.winds)), self.stored+dt/self.TIME)
        if int(self.stored) > before:
            story.message = "" if self.done(story) else "The wind has turned: follow it."
            return True
        return False

    def mast(self):
        """Foot of the mast, behind the desk."""
        x, y, z = self.cell
        return x+.5, y, z+3.5

    def cloths(self):
        (x, y, z), (width, height) = self.mast(), self.SIZE
        angle = math.tau*self.turn_/8
        x0, z0, across, down = x+.3*math.sin(angle), z+.3*math.cos(angle), 17, 13
        # The lower corners are held a little high, so that the wind fills the cloth.
        sheets = {(down-1)*across+(across-1 if side > 0 else 0):
                  (x0+side*width/2*math.cos(angle), y+5.25-height, z0-side*width/2*math.sin(angle)) for side in (-1, 1)}
        return [{"name": "sail", "size": (width, height), "at": (x0, y+4.9-height/2, z0),
                 "turn": (0., math.sin(angle/2), 0., math.cos(angle/2)), "pins": (*range(across), *sheets),
                 "points": sheets, "grid": (across, down), "color": "#d9932b"},
                {"name": "pennant", "size": (1.5, .5), "at": (x+.8, y+6.2, z), "turn": (0., 0., 0., 1.),
                 "pins": "left", "color": "#c8443c"}]

    def air(self, clock):
        angle, force = math.tau*self.wind()/8, 6.5+1.2*math.sin(clock*2.1)
        return force*math.sin(angle), .3*math.sin(clock*1.7), force*math.cos(angle)

    def draw(self, story, brush, position, current):
        x, y, z = self.mast()
        brush.shapes(("sail mast",), lambda: (((0, 3.25, 0), (.14, 6.5, .14), FRAME), ((0, .15, 0), (.8, .3, .8), HULL)),
                     (x, y, z))
        brush.shapes(("sail yard",), lambda: (((0, 4.95, .3), (3.2, .12, .12), BRONZE), ((0, 4.95, .15), (.12, .12, .3), BRONZE)),
                     (x, y, z), 1., self.turn_/8)
        if not current:
            return
        brush.row(self.cell, 2.1, [step < self.stored for step in range(len(self.winds))])
        brush.row(self.cell, 1.7, [self.caught()])
        # Streaks of dust carried by the wind.
        angle = math.tau*self.wind()/8
        ahead, aside = (math.sin(angle), math.cos(angle)), (math.cos(angle), -math.sin(angle))
        for index in range(22):
            along = (brush.clock*6.5+index*3.7) % 20-10
            across, lift = (index*5.3) % 15-7.5, .7+(index*.83) % 3.6
            brush.shapes(("gust",), lambda: (((0, 0, 0), (.04, .04, .9), HULL),),
                         (x+ahead[0]*along+aside[0]*across, y+lift, z+ahead[1]*along+aside[1]*across), 1., self.wind()/8)


class Tarp(Task):
    """Water poured on a tarp runs to its lowest corner. Each winch moves its corner and the next one."""

    fields = ("heights", "levels")
    TOP, TIME, LOW, RISE = 3, 3.5, 1.7, .4

    def __init__(self, goal, clue, solution, corners, wanted, start, **options):
        """`corners` go round the square, `wanted` holds the corners whose tank must be filled."""
        super().__init__(goal, clue, solution, **options)
        self.corners, self.wanted = corners, wanted
        self.heights, self.levels = list(start), [0.]*4
        self.shown = [float(value) for value in start]

    def load(self, values):
        if (len(values) == 2 and all(isinstance(value, list) and len(value) == 4 for value in values)
                and all(height in range(self.TOP+1) for height in values[0])):
            self.heights, self.levels = list(values[0]), list(values[1])
            self.shown = [float(value) for value in self.heights]

    def consoles(self):
        return self.corners

    def lowest(self):
        """Corner which receives the water, or None when two are level."""
        low = min(self.heights)
        return self.heights.index(low) if self.heights.count(low) == 1 else None

    def done(self, story):
        return all(self.levels[corner] >= 1 for corner in self.wanted)

    def target(self, story, position):
        empty = [corner for corner in self.wanted if self.levels[corner] < 1]
        return self.corners[empty[0]] if empty else self.corners[0]

    def index(self, position):
        found = [index for index, cell in enumerate(self.corners) if near(position, cell)]
        return min(found, key=lambda index: distance(position, self.corners[index])) if found else None

    def dial(self, story, position):
        return None if self.index(position) is None else ("Winch", LEVELS)

    def turn(self, story, position, choice):
        index = self.index(position)
        if index is None:
            return False
        way, pair = 1 if choice else -1, (index, (index+1) % 4)
        if any(not 0 <= self.heights[corner]+way <= self.TOP for corner in pair):
            story.message = "The rope is at its end."
            return False
        for corner in pair:
            self.heights[corner] += way
        return True

    def tick(self, story, position, dt):
        corner = self.lowest()
        if corner not in self.wanted or self.levels[corner] >= 1:
            return False
        self.levels[corner] = min(1., self.levels[corner]+dt/self.TIME)
        return self.levels[corner] >= 1

    def hook(self, corner):
        """Point which holds a corner of the tarp."""
        x, y, z = self.corners[corner]
        a, _, c = self.corners[(corner+2) % 4]
        return (x+.5+math.copysign(.7, a-x), y+self.LOW+self.RISE*self.shown[corner], z+.5+math.copysign(.7, c-z))

    def cloths(self):
        hooks = [self.hook(corner) for corner in range(4)]
        xs, zs = [hook[0] for hook in hooks], [hook[2] for hook in hooks]
        width, depth, across, down = max(xs)-min(xs), max(zs)-min(zs), 17, 17
        # A cloth laid flat has its first row towards +z.
        points = {(0 if x == min(xs) else across-1)+(0 if z == max(zs) else (down-1)*across): (x, y, z) for x, y, z in hooks}
        middle = (min(xs)+max(xs))/2, sum(hook[1] for hook in hooks)/4, (min(zs)+max(zs))/2
        return [{"name": "tarp", "size": (width, depth), "at": middle, "turn": (math.sqrt(.5), 0., 0., math.sqrt(.5)),
                 "pins": "corners", "color": "#2f9a8c", "points": points, "grid": (across, down)}]

    def air(self, clock):
        return 0., 0., 0.

    def draw(self, story, brush, position, current):
        ease = min(1., 4*brush.ui.dt())
        self.shown = [a+(b-a)*ease for a, b in zip(self.shown, self.heights)]
        for corner, cell in enumerate(self.corners):
            brush.shapes(("tarp post",), lambda: (((0, 1.6, 0), (.14, 3.2, .14), FRAME), ((0, 3.2, 0), (.24, .14, .24), BRONZE)),
                         (cell[0]+.5, cell[1], cell[2]+.5))
            if corner in self.wanted:
                x, _, z = self.hook(corner)
                place = x, cell[1], z
                brush.shapes(("tarp tank",), lambda: (*(((side*.45, .35, 0), (.08, .7, .98), HULL) for side in (-1, 1)),
                                                      *(((0, .35, side*.45), (.98, .7, .08), HULL) for side in (-1, 1))), place)
                if self.levels[corner] > .02:
                    brush.shapes(("tarp water",), lambda: (((0, 0, 0), (.8, .06, .8), FLUID),),
                                 (x, cell[1]+.06+.56*self.levels[corner], z))
        if not current:
            return
        nearby = self.index(position)
        if nearby is not None:
            for corner in (nearby, (nearby+1) % 4):
                brush.frame(self.corners[corner])
        for corner in self.wanted:
            brush.row(self.corners[corner], 2.4, [self.levels[corner]*4 > step for step in range(4)])
        # Drops which pour on the middle, then run down.
        hooks = [self.hook(corner) for corner in range(4)]
        middle = tuple(sum(hook[axis] for hook in hooks)/4 for axis in range(3))
        drop = lambda: (((0, 0, 0), (.13, .13, .13), FLUID),)
        for index in range(4):
            brush.shapes(("runlet",), drop, (middle[0], middle[1]+2.2*((index/4-brush.clock) % 1.), middle[2]))
        corner = self.lowest()
        if corner is None:
            return
        for index in range(9):
            share = (brush.clock*.5+index/9) % 1.
            if share < .8:
                at = tuple(a+(b-a)*share/.8 for a, b in zip(middle, hooks[corner]))
                at = at[0], at[1]+.1-.5*math.sin(math.pi*share/.8), at[2]
            else:
                x, y, z = hooks[corner]
                at = x, y-(y-self.corners[corner][1]-.3)*((share-.8)/.2)**2, z
            brush.shapes(("runlet",), drop, at)


class Fabrics:
    """Keeps the cloths of the current objective in their world."""

    def __init__(self):
        self.made = {}               # name -> what the cloth was made from
        self.ready = False

    def release(self, ui):
        if self.ready:
            ui.physics_remove(WORLD)
        self.made.clear()
        self.ready = False

    def draws(self, ui, story, center):
        wanted, breeze = [], None
        for task in story.past():
            if isinstance(task, (Sail, Tarp)):
                cloths = task.cloths()
                if math.hypot(cloths[0]["at"][0]-center[0], cloths[0]["at"][2]-center[2]) < NEAR:
                    wanted, breeze = cloths, task.air(ui.time())
        return self.hang(ui, wanted, breeze, center)

    def hang(self, ui, wanted, breeze, center, kind=CLOTH):
        """Show these cloths and drop the others."""
        result = []
        if not wanted:
            self.release(ui)
            return result
        if not self.ready:
            ui.physics_remove(WORLD)         # left by the previous session
        if ui.physics_world(WORLD, bodies=16):
            self.made.clear()
        self.ready = True
        for name in set(self.made)-{cloth["name"] for cloth in wanted}:
            ui.physics_remove(WORLD, name)
            del self.made[name]
        for cloth in wanted:
            name, points = cloth["name"], cloth.get("points")
            made = cloth["size"], cloth["turn"], None if points else cloth["at"]
            if self.made.get(name) != made:
                if name in self.made:
                    ui.physics_remove(WORLD, name)
                ui.physics_cloth(WORLD, name, *cloth["size"], cloth["at"], pins=cloth["pins"], turn=cloth["turn"],
                                 mass=.4, grid=cloth.get("grid", (17, 13)))
                self.made[name] = made
            for point, at in (points or {}).items():
                ui.physics_pin(WORLD, name, point, at)
            result.append({"soft": f"{WORLD}/{name}", "color": cloth["color"], "params": (*center, kind)})
        ui.physics_wind(WORLD, breeze)
        return result
