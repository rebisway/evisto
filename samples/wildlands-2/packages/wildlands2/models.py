"""Small models and signs of the expedition campaigns, drawn above the terrain."""

from array import array
import math

from .creatures import BEE_POSES, BIRD_POSES, CREATURES
from .finale import FinaleMeshes, cuboid
from .render import quad
from .voxels import (BELT, BLUE, BRONZE, BULB, CANOPY, CLOTHING, CROP, FLUID, FRAME, GLASS, GREEN, HULL, PIPE,
                     RED, SOLAR, TRUNK, VIOLET)
from .world import LIT, STONE

GOLD, GREY = LIT, STONE

# Pixel drawings of the signs, top row first.
SYMBOLS = {
    "circle": (".###.", "#...#", "#...#", "#...#", ".###."),
    "triangle": ("..#..", "..#..", ".#.#.", ".#.#.", "#####"),
    "square": ("#####", "#...#", "#...#", "#...#", "#####"),
    "cross": ("..#..", "..#..", "#####", "..#..", "..#.."),
    "bolt": ("..##.", ".##..", "####.", "..##.", ".##.."),
    "drop": ("..#..", "..#..", ".###.", "#####", ".###."),
    "sun": ("#.#.#", ".###.", "#####", ".###.", "#.#.#"),
    "leaf": ("...##", ".####", ".###.", "###..", "#...."),
    "heat": (".#.#.", "#.#..", ".#.#.", "#.#..", "#####"),
    "coarse": ("##.##", "##.##", ".....", "##.##", "##.##"),
    "medium": ("#.#.#", ".....", "#.#.#", ".....", "#.#.#"),
    "sheet": (".....", "#####", ".....", "#####", "....."),
    "ore": (".....", "..#..", ".###.", "#####", "....."),
    "waste": ("#...#", ".#.#.", "..#..", ".#.#.", "#...#"),
    "stock": ("#...#", "#...#", "#.#.#", "#####", "....."),
    "motor": (".#.#.", "#####", ".#.#.", "#####", ".#.#."),
    "lamp": (".###.", "#####", ".###.", ".....", ".###."),
    "down": ("..#..", "..#..", "#.#.#", ".###.", "..#.."),
    "up": ("..#..", ".###.", "#.#.#", "..#..", "..#.."),
    "one": (".....", ".....", "..#..", ".....", "....."),
    "two": (".....", ".....", ".#.#.", ".....", "....."),
    "three": ("..#..", ".....", ".....", ".#.#.", "....."),
    "engine": (".###.", ".###.", "#####", "#.#.#", "#.#.#"),
    "tank": (".###.", "#...#", "#...#", "#####", "#####"),
    "body": (".###.", ".#.#.", ".###.", ".#.#.", ".###."),
    "nose": ("..#..", "..#..", ".###.", ".###.", "#####"),
    "link": ("##...", "#.##.", ".#.#.", ".##.#", "...##"),
    "key": (".##..", ".##..", ".#...", ".##..", ".##.."),
    "check": ("....#", "...#.", "#..#.", ".##..", ".#..."),
    "eye": (".....", ".###.", "#.#.#", ".###.", "....."),
    "fleet": ("..#..", ".###.", ".....", "#...#", "##.##"),
    "away": ("..###", "...##", "..#.#", ".#...", "#...."),
}


def dome(vertices, center, radius, height, material, rings=4, slices=12):
    def point(ring, piece):
        up, angle = math.pi/2*ring/rings, math.tau*piece/slices
        return (math.cos(up)*math.sin(angle), math.sin(up), math.cos(up)*math.cos(angle))

    for ring in range(rings):
        for piece in range(slices):
            normals = (point(ring, piece), point(ring, piece+1), point(ring+1, piece+1), point(ring+1, piece))
            corners = tuple(tuple(c+v*r for c, v, r in zip(center, normal, (radius, height, radius)))
                            for normal in normals)
            middle = tuple(sum(values)/4 for values in zip(*normals))
            quad(vertices, corners, middle, material)


def tube(vertices, center, radius, height, material, tip=1., slices=10):
    """Vertical cylinder, or a cone frustum when tip differs from one."""
    x, y, z = center
    for piece in range(slices):
        a, b = math.tau*piece/slices, math.tau*(piece+1)/slices
        low, high = radius, radius*tip
        corners = ((x+low*math.sin(a), y, z+low*math.cos(a)), (x+low*math.sin(b), y, z+low*math.cos(b)),
                   (x+high*math.sin(b), y+height, z+high*math.cos(b)),
                   (x+high*math.sin(a), y+height, z+high*math.cos(a)))
        middle = (a+b)/2
        quad(vertices, corners, (math.sin(middle), 0, math.cos(middle)), material)
        top = ((x+high*math.sin(a), y+height, z+high*math.cos(a)), (x+high*math.sin(b), y+height, z+high*math.cos(b)),
               (x, y+height, z), (x, y+height, z))
        quad(vertices, top, (0, 1, 0), material)


def boxes(*parts):
    def build(vertices):
        for center, extent, material in parts:
            cuboid(vertices, center, extent, material)
    return build


def chassis(vertices):
    """Rover without its wheels, around the middle of its body."""
    for (x, y, z), extent, material in (((0, .72, 0), (1.5, .3, 2.7), HULL), ((0, .98, -.75), (1.3, .3, .9), SOLAR),
                                        ((0, 1.15, .45), (.8, .12, .9), FRAME), ((0, 1.45, .0), (.8, .7, .14), FRAME),
                                        ((0, .78, 1.42), (1.1, .16, .1), GOLD), ((.6, 1.5, -1.1), (.06, 1.1, .06), FRAME),
                                        ((0, .5, .95), (1.4, .1, .12), FRAME), ((0, .5, -.95), (1.4, .1, .12), FRAME)):
        cuboid(vertices, (x, y-.9, z), extent, material)


def tyre(vertices):
    """Wheel of the rover, its axle along y."""
    tube(vertices, (0, -.16, 0), .38, .32, FRAME, 1., 14)
    for piece in range(14):          # the other side
        a, b = math.tau*piece/14, math.tau*(piece+1)/14
        quad(vertices, ((math.sin(b)*.38, -.16, math.cos(b)*.38), (math.sin(a)*.38, -.16, math.cos(a)*.38),
                        (0, -.16, 0), (0, -.16, 0)), (0, -1, 0), FRAME)
    for piece in range(4):
        x, z = math.sin(math.tau*piece/4), math.cos(math.tau*piece/4)
        cuboid(vertices, (x*.37, 0, z*.37), (.12 if x*x > .5 else .2, .34, .12 if z*z > .5 else .2), FRAME)
        cuboid(vertices, (x*.14, 0, z*.14), (.2 if x*x > .5 else .08, .36, .2 if z*z > .5 else .08), BRONZE)


def drone(vertices):
    cuboid(vertices, (0, 0, 0), (.7, .25, .9), HULL)
    cuboid(vertices, (0, -.05, .48), (.4, .16, .08), GREEN)
    for x in (-.7, .7):
        for z in (-.6, .6):
            cuboid(vertices, (x*.6, .05, z*.6), (.5, .07, .1), FRAME)
            cuboid(vertices, (x, .16, z), (.75, .04, .75), BRONZE)


def tower(vertices):
    tube(vertices, (0, 0, 0), .8, 1.2, FRAME, .7, 8)
    tube(vertices, (0, 1.2, 0), .35, 4., HULL, .8, 8)
    dome(vertices, (0, 5.2, 0), .9, .7, BRONZE)
    cuboid(vertices, (0, 5.1, 0), (2.2, .12, .3), GREEN)


def dish(vertices):
    tube(vertices, (0, 0, 0), .35, 1.4, FRAME, .6, 8)
    for ring, (radius, z) in enumerate(((.35, 0), (.75, .16), (1.1, .4))):
        for index in range(12):
            angle = math.tau*index/12
            cuboid(vertices, (math.cos(angle)*radius, 2.1+math.sin(angle)*radius, z), (.36, .36, .12), HULL)
    cuboid(vertices, (0, 2.1, .6), (.08, .08, 1.1), BRONZE)
    cuboid(vertices, (0, 2.1, 1.15), (.2, .2, .2), GOLD)


def panel(vertices):
    cuboid(vertices, (0, .5, 0), (.14, 1., .14), FRAME)
    for step in range(4):
        cuboid(vertices, (0, .75+step*.26, .5-step*.34), (2.1, .1, .36), SOLAR)
        cuboid(vertices, (0, .69+step*.26, .5-step*.34), (2.2, .06, .4), HULL)


def rocket(parts):
    def build(vertices):
        if parts > 0:
            tube(vertices, (0, .1, 0), .75, .9, BRONZE, .7)
            for x, z in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                cuboid(vertices, (x*.95, .8, z*.95), (.5 if x else .12, 1.5, .5 if z else .12), RED)
        if parts > 1:
            tube(vertices, (0, 1., 0), .8, 2.4, HULL)
            cuboid(vertices, (0, 2., 0), (1.64, .18, 1.64), FRAME)
        if parts > 2:
            tube(vertices, (0, 3.4, 0), .8, 2., HULL)
            cuboid(vertices, (0, 4.4, 0), (1.2, .5, 1.2), BLUE)
        if parts > 3:
            tube(vertices, (0, 5.4, 0), .8, 1.7, RED, .08)
    return build


def ship(vertices):
    """Colony lander."""
    tube(vertices, (0, 1.2, 0), 3.4, 1.5, HULL, .85, 14)
    tube(vertices, (0, 2.7, 0), 2.9, 1.9, HULL, .55, 14)
    dome(vertices, (0, 4.6, 0), 1.55, 1.1, GLASS, 4, 14)
    tube(vertices, (0, .8, 0), 2., .5, BRONZE, 1.4, 14)
    cuboid(vertices, (0, 2.1, 3.1), (1.6, 1.7, .5), FRAME)
    for x in (-2.4, 2.4):
        for z in (-2.2, 2.2):
            cuboid(vertices, (x, .7, z), (.3, 1.4, .3), FRAME)
            cuboid(vertices, (x, .08, z), (.9, .16, .9), FRAME)
    for index in range(8):
        angle = math.tau*index/8
        cuboid(vertices, (math.cos(angle)*3.2, 2.05, math.sin(angle)*3.2), (.3, .24, .3), GOLD)


def fern(vertices):
    """Tall tree with drooping fronds and lights."""
    tube(vertices, (0, 0, 0), .2, 4.6, TRUNK, .7, 6)
    for level, (height, reach) in enumerate(((3., 1.9), (3.9, 1.6), (4.7, 1.1))):
        for index in range(6):
            angle = math.tau*(index+level*.5)/6
            for step in range(3):
                away = reach*(.3+step*.32)
                cuboid(vertices, (math.cos(angle)*away, height-.16*step*step, math.sin(angle)*away),
                       (.62, .2, .62), CANOPY)
    cuboid(vertices, (0, 5., 0), (.6, .4, .6), CANOPY)


def palm(vertices):
    tube(vertices, (0, 0, 0), .24, 3.4, TRUNK, .8, 6)
    for height, extent in ((3.3, 3.2), (3.8, 2.4), (4.2, 1.3)):
        cuboid(vertices, (0, height, 0), (extent, .42, extent*.62), CANOPY)
        cuboid(vertices, (0, height+.05, 0), (extent*.62, .42, extent), CANOPY)


def bulb(vertices):
    tube(vertices, (0, 0, 0), .12, 2.3, TRUNK, .8, 6)
    for x, y, z, size in ((0, 2.6, 0, .55), (.5, 2.1, .2, .38), (-.35, 1.9, -.3, .34)):
        dome(vertices, (x, y, z), size, size, BULB, 3, 8)
        dome(vertices, (x, y, z), size, -size, BULB, 3, 8)


def sprout(vertices):
    for index in range(5):
        angle = math.tau*index/5
        cuboid(vertices, (math.cos(angle)*.14, .42, math.sin(angle)*.14), (.09, .84, .09), CROP)
        cuboid(vertices, (math.cos(angle)*.3, .62, math.sin(angle)*.3), (.24, .07, .24), CROP)
    cuboid(vertices, (0, .95, 0), (.24, .24, .24), BULB)


def crystal(vertices):
    for x, z, height, width in ((0, 0, 2.6, .5), (.5, .25, 1.6, .36), (-.42, .3, 1.9, .34), (.1, -.5, 1.2, .3)):
        tube(vertices, (x, 0, z), width, height*.75, VIOLET, .85, 5)
        tube(vertices, (x, height*.75, z), width*.85, height*.25, VIOLET, .05, 5)


def visor(vertices):
    dome(vertices, (0, 1.72, 0), .36, .36, GLASS, 4, 10)
    cuboid(vertices, (0, 1.6, 0), (.6, .1, .6), HULL)


def helmet(vertices):
    visor(vertices)
    cuboid(vertices, (0, 1.25, .3), (.5, .65, .22), HULL)


CATALOG = {
    "drone": drone, "tower": tower, "dish": dish, "solar": panel, "ship": ship,
    "fern": fern, "palm": palm, "bulb": bulb, "sprout": sprout, "crystals": crystal, "helmet": helmet, "visor": visor,
    "leaf": boxes(((0, 1., 0), (.5, 2., .14), HULL), ((.17, 1., 0), (.05, 1.7, .17), GREEN)),
    "arch": boxes(((-.52, 1.5, 0), (.08, 3., 1.04), FRAME), ((.52, 1.5, 0), (.08, 3., 1.04), FRAME)),
    "post": boxes(((0, .45, 0), (.12, .9, .12), FRAME), ((0, .95, 0), (.18, .16, .18), GOLD)),
    "beacon": boxes(((0, .8, 0), (.2, 1.6, .2), FRAME), ((0, 1.75, 0), (.36, .3, .36), GREEN)),
    "goal": boxes(((0, .8, 0), (.2, 1.6, .2), FRAME), ((0, 1.75, 0), (.36, .3, .36), GOLD)),
    "bed": boxes(((0, 1.03, .1), (.94, .1, .7), CLOTHING), ((0, 1.1, -.36), (.8, .16, .24), HULL)),
    "reed": boxes(*(((x, h/2, z), (.07, h, .07), CROP) for x, z, h in
                    ((.2, .1, 1.1), (-.2, .2, .9), (0, -.2, 1.3), (.3, -.25, .8), (-.3, -.2, 1.)))),
    "flower": boxes(*(((x, h/2, z), (.06, h, .06), CROP) for x, z, h in ((.2, .1, .6), (-.2, .2, .5), (0, -.2, .7))),
                    ((.2, .65, .1), (.24, .12, .24), VIOLET), ((-.2, .55, .2), (.24, .12, .24), BULB),
                    ((0, .75, -.2), (.24, .12, .24), GOLD)),
    "lamp": boxes(((0, .3, 0), (.12, .6, .12), FRAME), ((0, .7, 0), (.3, .26, .3), GOLD)),
    "cable": boxes(((0, .06, 0), (.16, .12, 3.1), FRAME), ((0, .1, 0), (.24, .1, .3), GOLD)),
    "pipe": boxes(((0, .3, 0), (.34, .34, 3.1), PIPE), ((0, .3, 1.3), (.46, .46, .2), HULL),
                  ((0, .1, 0), (.2, .2, .3), FRAME)),
    "belt": boxes(((0, .3, 0), (.9, .1, 3.1), BELT), ((.5, .35, 0), (.1, .24, 3.1), HULL),
                  ((-.5, .35, 0), (.1, .24, 3.1), HULL)),
    "cells": boxes(((0, .5, 0), (.8, 1., .8), HULL), ((0, .7, .41), (.4, .4, .04), GREEN)),
    "probe": boxes(((0, 1., 0), (.1, 2., .1), FRAME), ((0, 2.1, 0), (.4, .4, .4), HULL),
                   ((0, 2.45, 0), (.9, .06, .1), BRONZE)),
    "plume": boxes(((0, 0, 0), (.16, .5, .16), CLOTHING)),
    "ingot": boxes(((0, 0, 0), (.5, .2, .26), BRONZE)),
    "flame": boxes(((0, -.8, 0), (.7, 1.6, .7), GOLD), ((0, -1.9, 0), (.4, 1.4, .4), BULB)),
    "water": boxes(((0, 0, 0), (1., 1., 1.), FLUID)),
    **{f"rocket{parts}": rocket(parts) for parts in range(1, 5)},
    **CREATURES,
}


class Models(FinaleMeshes):
    """Meshes built once, by name. Falls back on the actors of the first campaign."""

    def __init__(self):
        super().__init__()
        self.heard = set()   # names drawn since the last frame, read by the sounds

    def mesh(self, ui, name, extent=None):
        build = CATALOG.get(name) if isinstance(name, str) else name[-1]
        if build is None:
            return super().mesh(ui, name, extent)
        key = name if isinstance(name, str) else name[:-1]
        if key not in self.handles:
            vertices = array("f")
            build(vertices)
            self.handles[key] = ui.mesh_upload(vertices)
        return self.handles[key]


def fall(vertices, name, count, box):
    """Cloud of drops or dust, the same at each run."""
    center, extent, material = {"drop": ((0, 0, 0), (.025, .7, .025), FLUID),
                                "dust": ((0, 0, 0), (.05, .05, .05), CLOTHING)}[name]
    for index in range(count):
        place = tuple(((index*step) % 1.-.5)*side for step, side in
                      zip((.7548776662, .5698402909, .3819660113), box))
        cuboid(vertices, place, extent, material)


def row_boxes(states):
    middle = (len(states)-1)/2
    for index, on in enumerate(states):
        yield ((index-middle)*.3, 0, 0), (.22, .22, .16), GOLD if on else GREY


class Brush:
    """Turns the signs of an objective into scene draws, facing the player."""

    def __init__(self, ui, models, hotbar, position, params, clock):
        self.ui, self.models, self.hotbar = ui, models, hotbar
        self.position, self.params, self.clock = position, params, clock
        self.draws = []

    def add(self, name, at, scale=1., turn=(0, 0, 0), color=None, params=None):
        if math.hypot(at[0]-self.position[0], at[2]-self.position[2]) > 150:
            return
        self.models.heard.add(name if isinstance(name, str) else name[0])
        draw = {"mesh": self.models.mesh(self.ui, name), "at": at, "scale": scale, "turn": turn,
                "params": params or self.params}
        if color:
            draw["color"] = color
        self.draws.append(draw)

    def shapes(self, key, parts, at, scale=1., turn=0.):
        """Mesh of (centre, extent, material) boxes made on first use."""
        def build(vertices):
            for center, extent, material in parts():
                cuboid(vertices, center, extent, material)
        self.add((*key, build), at, scale, (turn, 0, 0))

    def bee(self, at, turn, index=0):
        x, y, z = self.position
        if math.dist(at, (x, y+1.6, z)) > 1.6:       # never against the camera
            self.add(f"bee{int(self.clock*14+index) % BEE_POSES}", at, 1.1, (turn, 0, 0))

    def bird(self, at, turn, index=0):
        """Beats its wings for a while, then glides."""
        phase = self.clock*1.7+index*.37
        pose = int(phase*BIRD_POSES) % BIRD_POSES if (phase*.21) % 1. < .7 else 0
        self.add(f"bird{pose}", (at[0], at[1]+.12*math.sin(phase), at[2]), 1.2, (turn, 0, 0))

    def model(self, name, cell, scale=1., yaw=0., lift=0.):
        if name == "swarm":
            for index in range(5):
                angle = self.clock*(1.1+index*.17)+index*1.3
                self.bee((cell[0]+.5+math.cos(angle)*(1.+index*.35), cell[1]+1.3+.4*math.sin(angle*1.7),
                                 cell[2]+.5+math.sin(angle)*(1.+index*.35)), -angle/math.tau, index)
            return
        self.add(name, (cell[0]+.5, cell[1]+lift, cell[2]+.5), scale, (yaw/math.tau, 0, 0))

    def item(self, name, cell):
        height = cell[1]+.55+math.sin(self.clock*2.4+cell[0])*.08
        if math.hypot(cell[0]-self.position[0], cell[2]-self.position[2]) < 60:
            self.draws.append({"mesh": self.hotbar.mesh(self.ui, name), "at": (cell[0]+.5, height, cell[2]+.5),
                               "scale": .42, "turn": ((self.clock*.1) % 1., 0, .04), "params": self.params})

    def frame(self, cell):
        def parts():
            for axis in range(3):
                for a in (-.46, .46):
                    for b in (-.46, .46):
                        center, extent = [a, b], [.05, .05]
                        center.insert(axis, 0.)
                        extent.insert(axis, .97)
                        yield tuple(center), tuple(extent), GOLD
        self.shapes(("frame",), parts, (cell[0]+.5, cell[1]+.5, cell[2]+.5))

    def side(self, cell, height, forward=.75, side=0.):
        """A place in front of a machine, on the side of the player, and the angle of a sign there."""
        x, z = cell[0]+.5, cell[2]+.5
        dx, dz = self.position[0]-x, self.position[2]-z
        away = max(math.hypot(dx, dz), .01)
        dx, dz = dx/away, dz/away
        return (x+dx*forward-dz*side, cell[1]+height, z+dz*forward+dx*side), math.atan2(-dx, -dz)/math.tau

    def row(self, cell, height, states):
        states = tuple(bool(state) for state in states)
        if states:
            at, turn = self.side(cell, height)
            self.shapes(("row", states), lambda: row_boxes(states), at, min(1., 8/len(states)), turn)

    def gauge(self, cell, value, goal, limit):
        """Grey column of the present value beside the golden mark to reach."""
        value, goal = max(0, min(20, round(20*value/limit))), round(20*goal/limit)

        def parts():
            yield (0, .8, .06), (.46, 1.7, .06), FRAME
            if value:
                yield (0, value*.04, 0), (.2, value*.08, .12), GREY if value != goal else GOLD
            for x in (-.3, .3):
                yield (x, goal*.08, -.02), (.26, .09, .16), GOLD
        at, turn = self.side(cell, 1.15)
        self.shapes(("gauge", value, goal), parts, at, 1., turn)

    def symbol(self, cell, height, name, gold=True, side=0.):
        def parts():
            for row, line in enumerate(SYMBOLS[name]):
                for column, mark in enumerate(line):
                    if mark == "#":
                        yield ((column-2)*.14, (2-row)*.14, 0), (.14, .14, .12), GOLD if gold else GREY
        at, turn = self.side(cell, height, .2, side)
        self.shapes(("symbol", name, gold), parts, at, 1., turn)

    def arrow(self, cell, height, share, gold):
        def parts():
            material = GOLD if gold else GREY
            yield (0, 0, .25), (.2, .15, .9), material
            for width, z in ((.6, .75), (.4, .9), (.2, 1.05)):
                yield (0, 0, z), (width, .15, .15), material
                yield (0, 0, z), (.15, width, .15), material
        self.shapes(("arrow", gold), parts, (cell[0]+.5, cell[1]+height, cell[2]+.5), 1., share)

    def dial(self, dial, value):
        cell = dial.cell
        if dial.style == "arrow":
            self.arrow(cell, 1.3, dial.goal/dial.high, True)
            self.arrow(cell, 1.8, value/dial.high, False)
        elif dial.style == "symbol":
            self.symbol(cell, 2.5, dial.signs[dial.goal])
            self.symbol(cell, 1.6, dial.signs[value], gold=value == dial.goal)
        elif dial.style == "gauge":
            self.gauge(cell, value, dial.goal, dial.high)
        else:
            self.row(cell, 2.1, [True]*dial.goal)
            self.row(cell, 1.6, [False]*value)

    def circle(self, cell, radius):
        count = max(12, round(radius*3))

        def build(vertices):
            for index in range(count):
                angle = math.tau*index/count
                cuboid(vertices, (math.cos(angle)*radius, 0, math.sin(angle)*radius), (.16, .1, .16), GOLD)
        self.add(("circle", round(radius, 2), build), (cell[0]+.5, cell[1]+.06, cell[2]+.5))

    def ray(self, start, end, length=9.):
        """Dotted line on the ground from a cell towards another one."""
        dx, dz = end[0]-start[0], end[2]-start[2]
        away = math.hypot(dx, dz)

        def build(vertices):
            for index in range(int(length*2)):
                cuboid(vertices, (0, 0, .8+index*.5), (.1, .1, .28), GOLD)
        self.add(("ray", length, build), (start[0]+.5, start[1]+.08, start[2]+.5), 1.,
                 (math.atan2(dx, dz)/math.tau if away else 0, 0, 0))

    def beam(self, start, end, height):
        """Ray of light between two cells of the ground plan, with sparks which show its way."""
        dx, dz = end[0]-start[0], end[1]-start[1]
        length = max(abs(dx), abs(dz))
        yaw = math.atan2(dx, dz)/math.tau
        middle = (start[0]+end[0]+1)/2, height, (start[1]+end[1]+1)/2
        self.shapes(("beam", length), lambda: (((0, 0, 0), (.07, .07, length), GOLD),), middle, 1., yaw)
        for index in range(0, length, 3):
            share = ((self.clock*5+index) % length)/length
            self.shapes(("spark",), lambda: (((0, 0, 0), (.17, .17, .17), GOLD),),
                        (start[0]+.5+dx*share, height, start[1]+.5+dz*share))

    def bell(self, cell, size, lit):
        from .puzzles import bell_boxes      # which needs the signs of this module

        self.shapes(("bell", round(size, 2), lit), lambda: bell_boxes(size, lit),
                    (cell[0]+.5, cell[1], cell[2]+.5))

    def beacon(self, cell, waiting, current, high):
        lift = 0
        if high:
            self.add("goal" if waiting else "beacon", (cell[0]+.5, cell[1]-.8, cell[2]+.5))
        else:
            self.model("goal" if waiting else "beacon", cell, 1.4, 0, lift)
        if current:
            self.shapes(("pillar",), lambda: (((0, 0, 0), (.14, 14, .14), GOLD),), (cell[0]+.5, cell[1]+9, cell[2]+.5))

    def danger(self, danger):
        x, y, z, radius = danger
        def parts():
            for index in range(16):
                angle = math.tau*index/16
                yield (math.cos(angle)*radius, 0, math.sin(angle)*radius), (.09, .9, .09), RED
        for level in range(6):
            self.shapes(("danger", radius), parts, (x+.5, y-4+level*1.6, z+.5), 1., (self.clock*.03+level*.03) % 1.)

    def post(self, corner):
        self.add("post", corner)

    def plant(self, kind, cell, grown):
        self.model(kind, cell, .15+.85*grown)

    def piece(self, kind, cells, player):
        x, y, z = cells[0]
        if kind == "door":
            near = math.hypot(player[0]-x-.5, player[2]-z-.5)
            opening = max(0., min(1., 2.6-near))*.42
            solid = self.solid
            across = solid(x-1, y, z) or solid(x+1, y, z)
            for way in (-1, 1):
                shift = way*(.25+opening)
                at = (x+.5+(shift if across else 0), y, z+.5+(0 if across else shift))
                self.add("leaf", at, 1., ((0 if across else .25)+(0 if way < 0 else .5), 0, 0))
        elif kind in ("reed", "flower", "lamp"):
            self.model(kind, cells[0])
        elif kind in ("fern", "palm", "bulb"):
            self.model(kind, cells[0], .8)
        elif kind == "bed":
            self.model(kind, cells[0])

    def solid(self, x, y, z):
        return False

    def person(self, base, gait=0., yaw=0., variation=0, scale=1., helmet=False, raised=0., step=0.,
               seated=False):
        """`step`: pace of the legs, from -1 to 1, which bends the knees."""
        for piece in self.models.person(self.ui, base, gait, raised, variation, yaw, step, seated):
            piece["params"] = self.params
            if scale != 1.:
                piece["at"] = tuple(b+(a-b)*scale for a, b in zip(piece["at"], base))
                piece["scale"] = scale
            self.draws.append(piece)
        if helmet:
            self.add("helmet", base, 1., (yaw/math.tau, 0, 0))

    def weather(self, name, count, speed, drift=0.):
        """Rain or dust which stays around the player."""
        box = (34., 18., 34.)

        def build(vertices):
            fall(vertices, name, count, box)
        x, y, z = self.position
        phase = (self.clock*speed) % 1.
        for step in (0, 1):
            height = (step-phase)*box[1]
            self.add((name, count, build), (x+math.sin(self.clock*.3)*drift, y+4+height, z+math.cos(self.clock*.2)*drift))

