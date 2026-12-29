"""Look of the mechanisms of rigs.py and of their crates."""

import math

from .finale import cuboid
from .rigs import HOVER, KINDS
from .valley_decor import MASONRY
from .voxels import BRONZE, FRAME, HULL
from .world import COPPER, LIT, PLANK

PULLEY = 11.                 # height of the pulleys of the lift


def crate(vertices, valley, weight=0):
    """Unit box with a frame along its edges, and one stud for each unit of weight."""
    body, edge = (PLANK, COPPER) if valley else (HULL, FRAME)
    cuboid(vertices, (0, 0, 0), (.94, .94, .94), body)
    for a in (-.45, .45):
        for b in (-.45, .45):
            cuboid(vertices, (0, a, b), (1, .1, .1), edge)
            cuboid(vertices, (a, 0, b), (.1, 1, .1), edge)
            cuboid(vertices, (a, b, 0), (.1, .1, 1), edge)
    columns = min(3, weight)
    rows = math.ceil(weight/3)
    for index in range(weight):
        u, v = (index % 3-(columns-1)/2)*.26, ((rows-1)/2-index//3)*.3
        for side in (-.48, .48):
            cuboid(vertices, (u, v, side), (.15, .15, .06), LIT)
            cuboid(vertices, (side, v, u), (.06, .15, .15), LIT)
        cuboid(vertices, (u, .48, v), (.15, .06, .15), LIT)


def moving(vertices, kind, valley):
    """The moving part, around the middle of its box."""
    (width, height, depth), beam = KINDS[kind].size, COPPER if valley else BRONZE
    if kind == "bridge":
        for index in range(12):
            cuboid(vertices, (0, 0, (index-5.5)*depth/12), (width, height*.7, depth/12-.05), PLANK)
        for side in (-.8, .8):
            cuboid(vertices, (side, -.02, 0), (.16, height, depth), beam)
    elif kind == "lift":
        cuboid(vertices, (0, 0, 0), (width, height, depth), PLANK)
        for side in (-.9, .9):
            cuboid(vertices, (side, .02, 0), (.12, height+.06, depth), beam)
            cuboid(vertices, (0, .02, side), (width, height+.06, .12), beam)
    else:
        cuboid(vertices, (0, 0, 0), (width, height, depth), beam)
        for end in (-1, 1) if kind == "balance" else (1,):
            cuboid(vertices, (end*width/2, 0, 0), (.3, height+.16, depth+.12), LIT if kind == "mast" else FRAME)


def fixed(vertices, rig, valley):
    """The parts which stay in place, from the foot of the rig."""
    stand = MASONRY if valley else FRAME
    if rig.kind == "bridge":
        for side in (-1.25, 1.25):
            cuboid(vertices, (side, 2.4, -.1), (.36, 4.8, .36), stand)
    elif rig.kind == "lift":
        for a in (-1, 1):
            for b in (-1, 1):
                cuboid(vertices, (a*1.02, HOVER+.12, b*1.02), (.22, .12, .22), LIT)
        # The tray of the counterweight has its own mark.
        cuboid(vertices, (3.45, 2., 0), (.14, 4., .14), stand)
        cuboid(vertices, (3.4, 6-HOVER, 0), (.3, .12, .3), LIT)
    elif rig.kind == "balance":
        cuboid(vertices, (0, .1, 0), (1.2, .2, 1.2), stand)
        cuboid(vertices, (0, 1.7, .3), (.3, 3.4, .22), stand)
        cuboid(vertices, (0, 3.75, .3), (.1, .5, .1), LIT)
    else:
        cuboid(vertices, (0, .2, .35), (.8, .7, .2), stand)
        cuboid(vertices, (0, .2, -.35), (.8, .7, .2), stand)
        far = min(cell[0]+.5 for cell in rig.plates)-rig.foot[0]
        cuboid(vertices, (far/2, .04, 0), (-far, .08, .3), BRONZE)


def pan(vertices, valley):
    cuboid(vertices, (0, 0, 0), (1.1, .1, 1.1), COPPER if valley else BRONZE)


def ropes(kind, value):
    """Ends of the ropes and places of the hanging parts, from the foot of the rig."""
    if kind == "bridge":
        end = -.16-5.5*math.sin(value), 5.5*math.cos(value)
        return [((side, 4.7, 0), (side*.75, *end)) for side in (-1.25, 1.25)], []
    if kind == "lift":
        low = 6.-value
        return [((0, .3+value, 0), (0, PULLEY, 0)), ((0, PULLEY, 0), (2.7, PULLEY, 0)),
                ((2.7, PULLEY, 0), (2.7, low, 0))], [(2.7, low, 0)]
    if kind == "balance":
        ends = [(side*3.1*math.cos(value), 3.4+side*3.1*math.sin(value)) for side in (-1, 1)]
        return [((x, y, 0), (x, y-1.2, 0)) for x, y in ends], [(x, y-1.2, 0) for x, y in ends]
    return [], []
