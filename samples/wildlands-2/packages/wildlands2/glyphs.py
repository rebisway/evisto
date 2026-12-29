"""Carved signs of the campaign puzzles, shown in the world instead of written clues."""

from array import array
import math

from .awakening import MARKS
from .archives import ORDER, SIGNAL, Archives
from .campaign import (ARCHIVES, AWAKENING, DEPTHS, FORGE, GRID, ISLANDS, OBSERVATORY, SANCTUARY,
                       TEMPLE, VILLAGE)
from .depths import ROUTE, Depths
from .finale import CLOAK, CLOTH, cuboid
from .forge import ALLOY, GEAR_TEETH, AncientForge
from .islands import RING_TARGETS, SkyIslands
from .observatory import BIRD, FAINT, LAMP, MIRRORS, Observatory
from .power_grid import CIRCUIT, FREQUENCIES, PowerGrid
from .sanctuary import ANGLES, Sanctuary
from .secrets import shrine
from .temple import TARGET_LEVELS, WaterTemple
from .village import HEADINGS, ForgottenVillage
from .world import COPPER, IRON, LIT, PLANK, STONE, WATER

# Each symbol is a small pixel drawing, top row first.
SHAPES = (
    (("...#.", "..###", ".###.", "###..", "#...."), COPPER),     # leaf
    ((".....", ".#..#", "#.##.", ".#..#", "#.##."), WATER),      # river
    (("#.#.#", ".###.", "#####", ".###.", "#.#.#"), LIT),        # dawn
    (("..#..", ".#...", "#####", ".#...", "..#.."), LIT),        # way to the left
    (("..#..", "...#.", "#####", "...#.", "..#.."), LIT),        # way to the right
    (("..#..", ".###.", "#.#.#", "..#..", "..#.."), LIT),        # way ahead
    ((".###.", "#.#.#", "..#..", "..#..", "..#.."), IRON),       # mine
    (("..#..", ".###.", "#####", "#.#.#", "#.#.#"), PLANK),      # city
    ((".###.", "#...#", "#.#.#", "#.#.#", "#.#.#"), LIT),        # departure
    ((".....", ".###.", "#.#.#", ".###.", "....."), WATER),      # eye
    (("..#..", ".###.", "..#..", "..#..", ".#.#."), LIT),        # traveller
)
WAYS = 3
CAPSULE_SIGNS = (1,2,6,7,8)
MODE_SIGNS = (9,10)
QUARTERS = ((1,0),(0,1),(-1,0),(0,-1))
DISK_SPACING, DISK_SCALE = .4, .4


def mesh(ui, meshes, symbol, pips):
    """A symbol above its number of notches."""
    key = ("glyph", symbol, pips)
    if key not in meshes.handles:
        rows, material = SHAPES[symbol]
        vertices = array("f")
        for row, line in enumerate(rows):
            for column, mark in enumerate(line):
                if mark == "#":
                    cuboid(vertices, ((column-2)*.14, (2-row)*.14, 0), (.14, .14, .14), material)
        for index in range(pips):
            cuboid(vertices, ((index-(pips-1)/2)*.18, -.52, 0), (.11, .11, .11), LIT)
        meshes.handles[key] = ui.mesh_upload(vertices)
    return meshes.handles[key]


def facing(session, x, z):
    """Heading from the player to a point of the valley."""
    px, _, pz = session.local_position()
    return math.atan2(x-px, z-pz)


def disk_places(session):
    """Disks above the altar, side by side as seen by the player."""
    cell = session.campaign.districts[AWAKENING].quest.steps[7]["cell"]
    x, z = cell[0]+.5, cell[2]+.5
    yaw = facing(session, x, z)
    return yaw, [(x+math.cos(yaw)*step, z-math.sin(yaw)*step)
                 for step in (-DISK_SPACING, 0., DISK_SPACING)]


def aimed_disk(session):
    """Index of the altar disk closest to the direction of view."""
    places = disk_places(session)[1]
    return min(range(3), key=lambda index: abs(math.remainder(
        facing(session, *places[index])-session.yaw, math.tau)))


def frame():
    """Edges of a block, to show where a piece goes."""
    for axis in range(3):
        for a in (-.5, .5):
            for b in (-.5, .5):
                center = [a, b]
                center.insert(axis, 0.)
                extent = [.04, .04]
                extent.insert(axis, 1.)
                yield tuple(center), tuple(extent), LIT


def bed():
    """Blanket and pillow over a plank block."""
    yield (0, .06, .12), (1.04, .92, .78), CLOAK
    yield (0, .16, -.36), (.9, .78, .3), CLOTH


def draws(ui, session):
    district = session.campaign.districts[AWAKENING]
    world = district.quest
    result = []

    def show(x, height, z, yaw, symbol, pips, scale):
        result.append({"mesh": mesh(ui, session.finale_meshes, symbol, pips),
                       "at": district.position((x, height, z)), "scale": scale,
                       "turn": (yaw/math.tau, 0, 0)})

    if world.shelter.bed:
        x, y, z = world.shelter.bed
        result.append({"mesh": upload(ui, session.finale_meshes, "bed", bed),
                       "at": district.position((x+.5, y+.5, z+.5))})
    if world.step == 3:
        cell = session.shelter_cell()
        if cell:
            x, y, z = cell
            result.append({"mesh": upload(ui, session.finale_meshes, "frame", frame),
                           "at": district.position((x+.5, y+.5, z+.5))})
    if world.step >= 6:
        for (cx, cy, cz), (symbol, pips) in zip(world.markers, MARKS):
            top = cy
            while session.campaign.block(*map(int, district.position((cx, top+1, cz)))) is not None:
                top += 1
            show(cx+.5, top+1.8, cz+.5, facing(session, cx+.5, cz+.5), symbol, pips, 1.)
    if world.step == 7:
        yaw, places = disk_places(session)
        for index, (symbol, (x, z)) in enumerate(zip(world.disks, places)):
            show(x, 2.55, z, yaw, symbol, index+1, DISK_SCALE)
    return result


def pattern(ui, meshes, states):
    """A row of cubes, lit or dark: a count, or the positions of switches."""
    key = ("row", states)
    if key not in meshes.handles:
        vertices = array("f")
        for index, on in enumerate(states):
            cuboid(vertices, ((index-(len(states)-1)/2)*.3, 0, 0), (.2, .2, .2), LIT if on else STONE)
        meshes.handles[key] = ui.mesh_upload(vertices)
    return meshes.handles[key]


def arrow(ui, meshes, material):
    """A flat arrow pointing along +z."""
    key = ("arrow", material)
    if key not in meshes.handles:
        vertices = array("f")
        cuboid(vertices, (0, 0, .25), (.2, .15, .9), material)
        for width, z in ((.6, .75), (.4, .9), (.2, 1.05)):
            # Two crossed heads: the direction stays readable at eye level.
            cuboid(vertices, (0, 0, z), (width, .15, .15), material)
            cuboid(vertices, (0, 0, z), (.15, width, .15), material)
        meshes.handles[key] = ui.mesh_upload(vertices)
    return meshes.handles[key]


def upload(ui, meshes, key, boxes):
    """Mesh of (centre, extent, material) boxes, built once."""
    if key not in meshes.handles:
        vertices = array("f")
        for center, extent, material in boxes():
            cuboid(vertices, center, extent, material)
        meshes.handles[key] = ui.mesh_upload(vertices)
    return meshes.handles[key]


# Map fragments, each with one river: a spring, then two bends. The bridges between the
# fragments are fixed on the table, so that a single orientation continues the river.
RIVERS = ({(2,2),(3,2),(4,2)}, {(0,2),(1,2),(2,2),(2,3),(2,4)}, {(2,0),(2,1),(2,2),(3,2),(4,2)})
FRAGMENTS = ((-.45,.42), (.45,.42), (.45,-.48))
BRIDGES = ((0,.42), (.45,-.03), (.9,-.48))


def village_map(parts, turn):
    for x, y in FRAGMENTS[parts+1:]:
        yield (x, y, 0), (.66, .66, .06), STONE
    for index in range(min(parts+1, 3)):
        river = RIVERS[index]
        if index == parts:
            for _ in range(turn):
                river = {(4-row, column) for column, row in river}
        x, y = FRAGMENTS[index]
        yield (x, y, 0), (.66, .66, .06), PLANK if index < parts else COPPER
        for column, row in river:
            yield (x+(column-2)*.13, y+(2-row)*.13, 0), (.13, .13, .14), WATER
    for x, y in BRIDGES:
        yield (x, y, 0), (.14, .14, .14), WATER


def alloy(items):
    """Copper as cubes, iron as tall bars."""
    for index, item in enumerate(items):
        yield ((index-1)*.36, 0, 0), ((.26, .26, .2) if item == "copper" else (.12, .42, .2)), (
            COPPER if item == "copper" else IRON)


def gear(teeth, material):
    radius = teeth*.045
    yield (0, 0, 0), (radius*1.5, radius*1.5, .1), material
    for index in range(teeth):
        angle = math.tau*index/teeth
        yield (math.cos(angle)*radius, math.sin(angle)*radius, 0), (.12, .12, .12), material


def lenses(order):
    """Three square holders of growing size, each with the lens it carries."""
    sizes = (.3, .5, .7)
    for x, size, lens in zip((-.75, -.1, .75), sizes, order):
        for side in (-1, 1):
            yield (x+side*size/2, 0, 0), (.06, size+.06, .1), LIT
            yield (x, side*size/2, 0), (size+.06, .06, .1), LIT
        yield (x, 0, .08), (sizes[lens]*.8, sizes[lens]*.8, .05), WATER


def stars(bright, faint, step, large, small):
    for cells, size, material in ((bright, large, LIT), (faint, small, STONE)):
        for x, y in cells:
            yield ((x-1.5)*step, (1.5-y)*step, 0), (size,)*3, material


def aircraft(parts):
    groups = (
        (((0, 0, 0), (.3, .2, 2.4), PLANK), ((0, .1, .3), (2., .1, .2), PLANK)),
        (((0, .5, .3), (3., .06, .9), IRON),),
        (((-.6, .15, .3), (.25,)*3, LIT), ((.6, .15, .3), (.25,)*3, LIT)),
        (((0, .4, -1.1), (.08, .7, .4), COPPER),),
    )
    for group in groups[:parts]:
        yield from group


def journey_draws(ui, session):
    """Secrets in sight and markers placed on the map."""
    meshes, position = session.finale_meshes, session.position
    result = []
    for x, y, z in session.journey.visible(position):
        result.append({"mesh": upload(ui, meshes, "secret", lambda: shrine(True)), "at": (x+.5, y+.5, z+.5),
                       "turn": (ui.time()*.12 % 1., 0, 0)})
        result.append(meshes.glow(ui, (x+.5, y+.6, z+.5), .5))
    for x, z in session.journey.marks:
        if 3 < math.hypot(x-position[0], z-position[2]) < 60:
            ground = session.campaign.top(x, z) if not session.campaign.district_at(x, z) else position[1]-1
            result.append(meshes.instance(ui, "water", (x+.5, ground+9, z+.5), (.14, 16., .14)))
    return result


def mission_draws(ui, session):
    """Targets of the later puzzles: the carved answer beside the current setting."""
    world, meshes = session.world, session.finale_meshes
    result = []

    def show(region, cell, height, handle, turn=0., scale=1.):
        x, y, z = cell
        at = session.campaign.districts[region].position((x+.5, y+height, z+.5))
        result.append({"mesh": handle, "at": at, "turn": (turn, 0, 0), "scale": scale})

    def board(region, cell, height, handle, side=0.):
        """A sign turned to the player, moved sideways as the player sees it."""
        yaw = facing(session, cell[0]+.5, cell[2]+.5)
        x, y, z = cell
        show(region, (x+math.cos(yaw)*side, y, z-math.sin(yaw)*side), height, handle, yaw/math.tau)

    def heading(direction):
        return math.atan2(*direction)/math.tau

    def plate(cell, height, handle, region=GRID):
        """A row on the side of a pylon which faces the player."""
        x, y, z = cell
        px, _, pz = session.local_position()
        dx, dz = px-x-.5, pz-z-.5
        away = max(math.hypot(dx, dz), .01)
        show(region, (x+dx/away*.9, y, z+dz/away*.9), height, handle,
             math.atan2(-dx, -dz)/math.tau)

    if isinstance(world, PowerGrid) and world.generator and not world.online:
        relays = world.layout["relays"]
        for index, target in enumerate(FREQUENCIES):
            # Upper row: the carved plate. Lower row: the present frequency.
            plate(relays[index], 1.9, pattern(ui, meshes, (True,)*target))
            if world.frequencies[index]:
                plate(relays[index], 1.4, pattern(ui, meshes, (False,)*world.frequencies[index]))
        plate(relays[4], 1.9, pattern(ui, meshes, tuple(CIRCUIT)))
        plate(relays[4], 1.4, pattern(ui, meshes, tuple(world.switches)))
    elif isinstance(world, SkyIslands) and world.stage == 6:
        parts = world.aircraft
        if parts:
            show(ISLANDS, world.layout["launcher"], 1.3,
                 upload(ui, meshes, ("aircraft", parts), lambda: aircraft(parts)))
    elif isinstance(world, SkyIslands) and world.stage < 10:
        for cell, angle, target in zip(world.layout["rings"], world.rings, RING_TARGETS):
            show(ISLANDS, cell, 1.15, arrow(ui, meshes, LIT), heading(QUARTERS[target//90]))
            show(ISLANDS, cell, 1.7, arrow(ui, meshes, STONE), heading(QUARTERS[angle//90]))
    elif isinstance(world, Sanctuary) and world.stage < 10:
        # Same directions as the lit block which shows the present angle of a ring.
        for cell, angle, target in zip(world.layout["rings"], world.rings, ANGLES):
            show(SANCTUARY, cell, 1.15, arrow(ui, meshes, LIT), heading(QUARTERS[target//90]))
            show(SANCTUARY, cell, 1.7, arrow(ui, meshes, STONE), heading(QUARTERS[angle//90]))
    elif isinstance(world, ForgottenVillage) and world.stage == 6:
        parts, turn = world.map_parts, world.map_turn
        board(VILLAGE, world.objects["map_table"], 1.9,
              upload(ui, meshes, ("map", parts, turn), lambda: village_map(parts, turn)))
    elif isinstance(world, ForgottenVillage) and world.stage == 7:
        # The golden shadow on the ground, below the arm to turn.
        cell = world.objects["statue"]
        show(VILLAGE, cell, .15, arrow(ui, meshes, LIT), heading(HEADINGS[world.arms]), 1.8)
        show(VILLAGE, cell, .85, arrow(ui, meshes, STONE), heading(HEADINGS[world.arm_heading]), 1.8)
    elif isinstance(world, AncientForge) and world.stage == 5:
        for items, height in ((ALLOY, 2.2), (tuple(world.crucible), 1.5)):
            if items:
                board(FORGE, world.stations["kiln"], height,
                      upload(ui, meshes, ("alloy", items), lambda: alloy(items)))
    elif isinstance(world, AncientForge) and world.stage == 7:
        for teeth, material, side in ((GEAR_TEETH, LIT, -.75), (world.teeth, STONE, .75)):
            board(FORGE, world.stations["anvil"], 1.9,
                  upload(ui, meshes, ("gear", teeth, material), lambda: gear(teeth, material)), side)
    elif isinstance(world, WaterTemple) and world.stage == 8:
        for cell, target, level in zip(world.layout["basins"], TARGET_LEVELS, world.levels):
            plate(cell, 1.9, pattern(ui, meshes, (True,)*target), TEMPLE)
            if level:
                plate(cell, 1.4, pattern(ui, meshes, (False,)*level), TEMPLE)
        lamps = tuple(level == target for level, target in zip(world.levels, TARGET_LEVELS))
        plate(world.layout["valve"], 1.9, pattern(ui, meshes, lamps), TEMPLE)
    elif isinstance(world, Observatory):
        places = world.layout["stations"]
        if world.stage == 4:
            order = tuple(world.holders)
            board(OBSERVATORY, places["mounts"], 1.9,
                  upload(ui, meshes, ("lenses", order), lambda: lenses(order)))
        elif world.stage in (5, 6):
            # The constellation stands in the sky; the chart shows the stars plotted so far.
            show(OBSERVATORY, (15.5, 15, 38), 0, upload(ui, meshes, "bird", lambda: stars(BIRD, FAINT, 1.5, .5, .2)))
            if world.stage == 6:
                plotted = tuple(sorted(world.stars))
                rest = [(x, y) for x in range(4) for y in range(4) if (x, y) not in world.stars]
                board(OBSERVATORY, places["chart"], 1.9, upload(
                    ui, meshes, ("chart", plotted), lambda: stars(plotted, rest, .28, .18, .07)))
        elif world.stage == 7:
            for name, angle in zip(MIRRORS, world.mirrors):
                show(OBSERVATORY, places[name], 1.3, arrow(ui, meshes, STONE), heading(QUARTERS[angle//90]))
            for (a, b), (c, d) in world.beam()[0]:
                length = abs(c-a)+abs(d-b)
                size = (length if c != a else .07, .07, length if d != b else .07)
                show(OBSERVATORY, ((a+c)/2, LAMP[1], (b+d)/2), 1.3, meshes.mesh(ui, "pulse", size))
                for index in range(0, length, 3):
                    share = ((ui.time()*5+index) % length)/length
                    show(OBSERVATORY, (a+(c-a)*share, LAMP[1], b+(d-b)*share), 1.3, meshes.mesh(ui, "pulse", (.17,)*3))
    elif isinstance(world, Depths) and 5 <= world.stage <= 7:
        for index, cell in enumerate(world.layout["plaques"]):
            board(DEPTHS, cell, 1.8, mesh(ui, meshes, WAYS+ROUTE[index], index+1))
        if world.stage == 7:
            for index in range(world.junction, 3):
                board(DEPTHS, world.crossing(index), 2.9, pattern(ui, meshes, (True,)*(index+1)))
    elif isinstance(world, Archives):
        if 1 <= world.stage <= 3:
            for index, cell in enumerate(world.layout["capsules"]):
                board(ARCHIVES, cell, 2.1, mesh(ui, meshes, CAPSULE_SIGNS[index], ORDER.index(index)+1))
        if world.stage == 3:
            for place, index in enumerate(world.order):
                board(ARCHIVES, world.layout["projector"], 1.9,
                      mesh(ui, meshes, CAPSULE_SIGNS[index], 0), (place-2)*.8)
        elif world.stage == 7:
            cell = world.layout["calibration"]
            entered = len(world.melody.entered)
            plate(cell, 1.9, pattern(ui, meshes, tuple(step < entered for step in range(len(SIGNAL)))), ARCHIVES)
            plate(cell, 1.4, pattern(ui, meshes, tuple(value > 0 for value in world.melody.lit)), ARCHIVES)
        elif world.stage == 8:
            board(ARCHIVES, world.layout["return_mode"], 1.9, mesh(ui, meshes, MODE_SIGNS[world.mode], 0))
    return result
