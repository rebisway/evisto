"""Orma: relief, roads, plants and structures of the second campaign."""

from array import array
from functools import lru_cache
import math

from .voxels import (BLUE, BRONZE, CROWN, DARK, FRAME, GLASS, GREEN, GROUND, HULL, ORE, RELIC, ROAD, ROCK, SAND,
                     SILICA, SOLAR, TUFTS, VIOLET, VoxelWorld)

SIZE = 704
FLOOR = GROUND+1
# Centre and flat radius of each site. The places keep the layout of the planet map, brought closer.
CRASH, SOLAR_RIDGE, CANYON, GREENHOUSE = (112,142), (172,244), (262,202), (316,262)
CAMP, RELICS, MINE, STATION = (452,250), (556,180), (484,340), (382,446)
RESERVE, LAUNCH, PLAIN = (304,520), (520,562), (382,334)
SITES = {CRASH: 24, SOLAR_RIDGE: 23, CANYON: 22, GREENHOUSE: 24, CAMP: 22, RELICS: 20, MINE: 24,
         STATION: 14, RESERVE: 28, LAUNCH: 26, PLAIN: 40}
# Summits of the atmosphere towers: a smooth hill which can be climbed from any side.
SUMMITS = ((336,452), (382,490), (428,452))
HILL, SLOPE = 12, 26
ROADS = ((CRASH, SOLAR_RIDGE), (SOLAR_RIDGE, CANYON), (CANYON, GREENHOUSE), (GREENHOUSE, PLAIN),
         (PLAIN, CAMP), (CAMP, RELICS), (CAMP, MINE), (MINE, PLAIN), (PLAIN, STATION), (STATION, RESERVE),
         (RESERVE, LAUNCH), (LAUNCH, MINE))
ROAD_HALF = 4.


def smooth(low, high, value):
    t = max(0., min(1., (value-low)/(high-low)))
    return t*t*(3-2*t)


@lru_cache(maxsize=None)
def lattice(x, z):
    seed = (x*374761393+z*668265263) & 0xffffffff
    seed = ((seed ^ (seed >> 13))*1274126177) & 0xffffffff
    return ((seed ^ (seed >> 16)) & 0xffff)/65535


def noise(x, z):
    a, b = math.floor(x), math.floor(z)
    u, v = x-a, z-b
    u, v = u*u*(3-2*u), v*v*(3-2*v)
    low = lattice(a, b)*(1-u)+lattice(a+1, b)*u
    high = lattice(a, b+1)*(1-u)+lattice(a+1, b+1)*u
    return low*(1-v)+high*v


@lru_cache(maxsize=200000)
def road_distance(x, z):
    best = 1e9
    for (ax, az), (bx, bz) in ROADS:
        dx, dz = bx-ax, bz-az
        t = max(0., min(1., ((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz)))
        best = min(best, (x-ax-t*dx)**2+(z-az-t*dz)**2)
    return math.sqrt(best)


def openness(x, z):
    """Distance to the closest flat ground, zero on sites and roads."""
    d = road_distance(x, z)-ROAD_HALF
    for (sx, sz), radius in SITES.items():
        d = min(d, math.hypot(x-sx, z-sz)-radius)
    for sx, sz in SUMMITS:
        d = min(d, math.hypot(x-sx, z-sz)-36)
    return max(0., d)


@lru_cache(maxsize=200000)
def elevation(x, z):
    for sx, sz in SUMMITS:
        away = math.hypot(x-sx, z-sz)
        if away < 8+SLOPE:
            return GROUND+round(HILL*max(0., min(1., (8+SLOPE-away)/SLOPE)))
    d = openness(x, z)
    if d <= 0:
        return GROUND
    dunes = 1.6*math.sin(x*.11+z*.05)+1.5*math.sin(z*.13-x*.04)+1.4
    shape = .7*noise(x/52., z/52.)+.3*noise(x/19.+40, z/19.)
    ledges = 13*smooth(.44, .49, shape)+15*smooth(.55, .60, shape)+17*smooth(.67, .72, shape)
    canyon = 17*smooth(3, 7, d)*(1-smooth(50, 72, math.hypot(x-CANYON[0], z-CANYON[1])))
    border = max(0., 1-min(x, z, SIZE-1-x, SIZE-1-z)/64)
    rise = min(1., d/18)*dunes+smooth(5, 22, d)*ledges+canyon+75*border*border*(.6+.8*shape)
    return min(190, GROUND+round(max(-2., rise)))


@lru_cache(maxsize=60000)
def plant(gx, gz):
    """Wild plant of a 6 x 6 cell: (x, z, kind, climate it needs), or None."""
    seed = (gx*73856093 ^ gz*19349663) & 0x7fffffff
    if seed % 9 == 0:
        return None
    x, z = gx*6+1+seed % 4, gz*6+1+(seed//11) % 4
    if not (4 < x < SIZE-4 and 4 < z < SIZE-4) or openness(x, z) < 1.5:
        return None
    if any(math.hypot(x-sx, z-sz) < 13 for sx, sz in SUMMITS):
        return None
    top = elevation(x, z)
    if top > 108 or any(abs(elevation(x+a, z+b)-top) > 1 for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
        return None
    closeness = min(1., math.hypot(x-RESERVE[0], z-RESERVE[1])/260)
    need = .44+.20*closeness+.12*((seed//97) % 100)/100
    kind = ("fern", "fern", "palm", "bulb", "fern", "palm")[(seed//7) % 6]
    return x, z, kind, need


class Orma(VoxelWorld):
    size = SIZE

    def __init__(self):
        super().__init__()
        self.climate = 0.
        self.grown = 0.          # climate for which the trunks are solid
        self.groves = {}
        self.grouped = {}
        for cells in structures():
            self.structure(cells)

    def height(self, x, z):
        return elevation(x, z)

    def ground(self, x, y, z, top):
        if y < top:
            return SAND if y == top-1 and top-GROUND < 4 else ROCK
        if top > 104:
            return DARK if noise(x/9., z/9.) > .45 else ROCK
        if top == GROUND and road_distance(x, z) < 2.3:
            return ROAD
        return SAND

    def trunk(self, x, y, z):
        if self.grown < .4:
            return False
        found = plant(x//6, z//6)
        if found is None or found[0] != x or found[1] != z or self.grown < found[3]+.1:
            return False
        return 0 < y-elevation(x, z) <= 2

    def faces(self, chunk):
        vertices = super().faces(chunk)
        if self.grass and self.grown > .3 and len(chunk) == 2:
            self.tufts(vertices, chunk)
        return vertices

    def trees(self, chunk):
        """Wild plants of a chunk: (place, kind, scale, turn, climate they need)."""
        if chunk not in self.groves:
            size, found = self.CHUNK, []
            x0, z0 = chunk[0]*size, chunk[1]*size
            for gx in range(x0//6, (x0+size)//6+1):
                for gz in range(z0//6, (z0+size)//6+1):
                    tree = plant(gx, gz)
                    if tree and x0 <= tree[0] < x0+size and z0 <= tree[1] < z0+size:
                        x, z, kind, need = tree
                        found.append(((x+.5, elevation(x, z)+1, z+.5), kind, 1.+.35*lattice(x, z), lattice(z, x), need))
            self.groves[chunk] = found
        return self.groves[chunk]

    def copies(self, chunk, climate):
        """Plants of a chunk grown in a climate: kind -> 8 numbers each, from the corner of the chunk."""
        climate = round(climate, 3)
        former = self.grouped.get(chunk)
        if former is None or former[0] != climate:
            x0, z0, found = chunk[0]*self.CHUNK, chunk[1]*self.CHUNK, {}
            for (x, y, z), kind, scale, turn, need in self.trees(chunk):
                if climate > need:
                    found.setdefault(kind, array("f")).extend((
                        x-x0, y-GROUND, z-z0, scale*min(1., (climate-need)*9), 0., math.sin(math.pi*turn), 0.,
                        math.cos(math.pi*turn)))
            former = self.grouped[chunk] = climate, found
        return former[1]

    def tufts(self, vertices, chunk):
        """Grass revealed by the shader as the climate improves."""
        size = self.CHUNK
        x0, z0 = chunk[0]*size, chunk[1]*size
        for x in range(x0, x0+size):
            for z in range(z0, z0+size):
                seed = (x*73856093 ^ z*19349663) & 0x7fffffff
                if seed % 7 or (x, FLOOR, z) in self.base or (x, GROUND, z) in self.changes:
                    continue
                top = elevation(x, z)
                if top > 100 or top == GROUND and road_distance(x, z) < 3 or (x, top, z) in self.base:
                    continue
                y, need = top+1, math.floor(33+50*lattice(z, x))+.01
                for (a, b), (c, d) in (((.1, .15), (.9, .85)), ((.15, .9), (.85, .1))):
                    corners = tuple((*corner, 0, 1, 0, TUFTS, need) for corner in
                                    ((x+a, y, z+b), (x+c, y, z+d), (x+c, y+.6, z+d), (x+a, y+.6, z+b)))
                    for index in (0, 1, 2, 0, 2, 3, 2, 1, 0, 3, 2, 0):
                        vertices.extend(corners[index])


TILE = 88


class Forest:
    """Wild plants: full models near the player, simple crowns in the distance."""

    def __init__(self):
        self.tiles = {}
        self.reach = 220     # distance of the crowns

    def release(self, ui):
        for handle in self.tiles.values():
            if handle is not None:
                ui.mesh_release(handle)
        self.tiles.clear()

    def crowns(self, ui, tile):
        vertices = array("f")
        for gx in range(tile[0]*TILE//6, (tile[0]+1)*TILE//6+1):
            for gz in range(tile[1]*TILE//6, (tile[1]+1)*TILE//6+1):
                tree = plant(gx, gz)
                if not tree or (tree[0]//TILE, tree[1]//TILE) != tile or tree[2] == "bulb":
                    continue
                x, z, kind, need = tree
                x, z, y, need = x+.5, z+.5, elevation(x, z)+3., math.floor(need*100)
                tip = (x, y+2.7, z)
                ring = ((x-2., y, z-2.), (x+2., y, z-2.), (x+2., y, z+2.), (x-2., y, z+2.))
                for index, normal in enumerate(((0, .5, -.86), (.86, .5, 0), (0, .5, .86), (-.86, .5, 0))):
                    for corner, height in ((ring[index], .3), (tip, .9), (ring[(index+1) % 4], .3)):
                        vertices.extend((*corner, *normal, CROWN, need+height))
                for a, b in ((.3, 0), (0, .3), (-.3, 0), (0, -.3)):
                    for corner in ((x-a, y-2., z-b), (x+a, y-2., z+b), (x, y+.4, z)):
                        vertices.extend((*corner, 0, -1, 0, CROWN, need+.05))
        return ui.mesh_upload(vertices) if vertices else None

    def draws(self, ui, world, models, position, params):
        climate = world.climate
        if climate < .4:
            return []
        result = []
        x, z = position[0], position[2]
        limit, reach = SIZE//TILE, self.reach
        missing = 1
        for a in range(max(0, int(x-reach)//TILE), min(limit, int(x+reach)//TILE+1)):
            for b in range(max(0, int(z-reach)//TILE), min(limit, int(z+reach)//TILE+1)):
                if (a, b) not in self.tiles:
                    if not missing:
                        continue
                    missing -= 1
                    self.tiles[a, b] = self.crowns(ui, (a, b))
                if self.tiles[a, b] is not None:
                    result.append({"mesh": self.tiles[a, b], "params": params})
        cx, cz = world.chunk(math.floor(x), math.floor(z))
        for a in range(cx-world.NEAR, cx+world.NEAR+1):
            for b in range(cz-world.NEAR, cz+world.NEAR+1):
                for kind, copies in world.copies((a, b), climate).items():
                    result.append({"mesh": models.mesh(ui, kind), "at": (a*world.CHUNK, GROUND, b*world.CHUNK),
                                   "transforms": copies, "params": params})
        return result


class Blueprint:
    """Blocks placed from the centre of a site; level 1 is the first block above the ground."""

    def __init__(self, site):
        self.x, self.z = site
        self.cells = {}

    def put(self, x, y, z, material):
        self.cells[self.x+x, GROUND+y, self.z+z] = material

    def fill(self, x0, x1, y0, y1, z0, z1, material):
        for x in range(x0, x1+1):
            for y in range(y0, y1+1):
                for z in range(z0, z1+1):
                    self.put(x, y, z, material)

    def clear(self, x0, x1, y0, y1, z0, z1):
        for x in range(x0, x1+1):
            for y in range(y0, y1+1):
                for z in range(z0, z1+1):
                    self.cells.pop((self.x+x, GROUND+y, self.z+z), None)

    def tank(self, x, z, radius, height, material, cap=None):
        """Round tower, closed by a cap."""
        for a in range(-radius, radius+1):
            for b in range(-radius, radius+1):
                if math.hypot(a, b) <= radius+.3:
                    for y in range(1, height+1):
                        self.put(x+a, y, z+b, material)
                    self.put(x+a, height+1, z+b, cap or material)

    def dome(self, x, z, radius, material=GLASS):
        """Low dome on a metal ring."""
        for a in range(-radius, radius+1):
            for b in range(-radius, radius+1):
                away = math.hypot(a, b)
                if away <= radius+.3:
                    self.put(x+a, 1, z+b, FRAME if away > radius-.7 else HULL)
                    lift = round(math.sqrt(max(0, radius*radius-away*away))*.8)
                    for y in range(2, 2+lift):
                        if y == 1+lift or away > radius-1.2:
                            self.put(x+a, y, z+b, material)

    def crystals(self, x, z):
        for a, b, height in ((0, 0, 5), (1, 0, 3), (0, 1, 4), (-1, 0, 2)):
            for y in range(1, height+1):
                self.put(x+a, y, z+b, VIOLET)


def wreck():
    b = Blueprint(CRASH)
    # Broken hull lying west to east, open on the south side.
    for x in range(-16, 7):
        gap = x in (-13, -12, -5, -4, 3, 4)
        for z, height in ((-12, 3), (-11, 4), (-5, 4), (-4, 3)):
            if z in (-5, -4) and (gap or x > 4):
                continue
            for y in range(height if z in (-11, -5) else 1, height+1):
                b.put(x, y, z, HULL if (x+16) % 6 else FRAME)
        for z in range(-10, -5):
            if (x*7+z*3) % 11 and x < 4:
                b.put(x, 5, z, HULL if (x+16) % 6 else FRAME)
        for y in range(1, 4):
            b.put(x, y, -12, BLUE if y == 2 else HULL)
            if not gap and x <= 4:
                b.put(x, y, -4, BLUE if y == 2 and x % 6 in (1, 2) else HULL)
    for y in range(1, 5):
        for z in range(-11, -4):
            b.put(-16, y, z, HULL)
            if z not in (-8, -7):
                b.put(-9, y, z, FRAME)
                b.put(0, y, z, FRAME)
    b.clear(-9, -9, 1, 3, -8, -7)
    b.clear(0, 0, 1, 3, -8, -7)
    # Torn nose and wing, further along the furrow.
    b.fill(12, 16, 1, 3, -13, -9, HULL)
    b.fill(17, 18, 1, 2, -12, -10, FRAME)
    b.clear(13, 15, 2, 3, -9, -9)
    b.fill(-6, -4, 1, 1, -17, -13, FRAME)
    for x, z in ((8, -9), (9, -12), (10, -6), (-19, -3), (20, -8), (7, -14)):
        b.put(x, 1, z, FRAME)
    # Rescue module with three breaches, on the east side.
    for x in range(13, 20):
        for z in range(3, 9):
            edge = x in (13, 19) or z in (3, 8)
            for y in range(1, 4):
                if edge and not (x in (15, 16) and z == 3 and y < 3):
                    b.put(x, y, z, HULL)
            b.put(x, 4, z, HULL)
    for x, y, z in BREACHES:
        b.cells.pop((b.x+x, GROUND+y, b.z+z), None)
    for x, z in ((-20, 12), (20, 17), (-9, 19)):
        b.crystals(x, z)
    return b.cells


BREACHES = ((13, 2, 6), (17, 2, 8), (19, 2, 5))


def ridge():
    b = Blueprint(SOLAR_RIDGE)
    b.fill(-6, 6, 1, 1, -19, -17, FRAME)
    b.fill(-6, 6, 2, 3, -20, -20, SOLAR)
    # Auxiliary reactor saved from the wreck.
    b.tank(-14, 6, 2, 3, HULL, FRAME)
    b.put(-14, 5, 6, GREEN)
    b.fill(13, 17, 1, 2, 9, 12, HULL)
    b.fill(13, 17, 3, 3, 9, 12, FRAME)
    b.crystals(18, -12)
    return b.cells


def canyon():
    b = Blueprint(CANYON)
    b.fill(12, 16, 1, 2, -13, -10, HULL)
    b.fill(12, 16, 3, 3, -13, -10, BRONZE)
    b.crystals(-16, 10)
    b.crystals(-17, -9)
    for x, z in ((-18, 0), (17, 9), (5, -18), (-6, 18)):
        b.fill(x, x+1, 1, 2, z, z+1, ROCK)
    return b.cells


def garden():
    b = Blueprint(GREENHOUSE)
    b.dome(17, -13, 3)
    b.dome(10, -17, 3)
    b.dome(18, -4, 2)
    b.fill(-19, -15, 1, 2, -9, -6, HULL)
    b.fill(-19, -15, 3, 3, -9, -6, FRAME)
    b.crystals(-14, 15)
    return b.cells


def camp():
    b = Blueprint(CAMP)
    # Garage of the rover, open to the south.
    b.fill(7, 15, 4, 4, -15, -8, HULL)
    b.fill(7, 15, 1, 3, -16, -16, HULL)
    for x in (7, 15):
        b.fill(x, x, 1, 3, -15, -8, HULL)
    b.fill(8, 14, 5, 5, -13, -11, SOLAR)
    b.crystals(-17, 7)
    return b.cells


def relics():
    b = Blueprint(RELICS)
    # The three-branched column, seen from far away.
    b.fill(-1, 1, 1, 14, -9, -7, RELIC)
    for a, c in ((1, 0), (-1, 0), (0, -1)):
        for step in range(1, 6):
            b.put(a*(1+step), 11+step, -8+c*(1+step), RELIC)
            b.put(a*(1+step), 12+step, -8+c*(1+step), RELIC)
    for x, z, height in ((-12, -10, 6), (12, -10, 8), (-14, 4, 4), (14, 5, 5)):
        b.fill(x, x+1, 1, height, z, z+1, RELIC)
    b.fill(-10, -4, 1, 1, 12, 13, DARK)
    b.crystals(16, -3)
    b.crystals(-9, -15)
    return b.cells


def mine():
    b = Blueprint(MINE)
    for x, z, material in ((-18, -8, ORE), (-18, 0, SILICA), (-17, 9, ROCK)):
        for a in range(-2, 3):
            for c in range(-2, 3):
                height = 3-max(abs(a), abs(c))+(a*c % 2)
                for y in range(1, height+1):
                    b.put(x+a, y, z+c, material if (a+c+y) % 3 else ROCK)
    b.fill(8, 14, 1, 4, -17, -12, HULL)
    b.fill(8, 14, 5, 5, -17, -12, FRAME)
    for x in (9, 13):
        b.fill(x, x, 6, 9, -15, -15, FRAME)
    b.fill(17, 20, 1, 2, 2, 6, FRAME)
    b.fill(17, 20, 3, 3, 2, 6, BRONZE)
    return b.cells


def weather_station():
    b = Blueprint(STATION)
    b.tank(-9, -8, 2, 3, HULL, GLASS)
    b.fill(7, 10, 1, 2, -10, -7, HULL)
    b.fill(7, 10, 3, 3, -10, -7, SOLAR)
    return b.cells


def reserve():
    b = Blueprint(RESERVE)
    b.dome(-21, -10, 4)
    b.dome(-21, 0, 3)
    b.crystals(23, -12)
    b.crystals(-13, 23)
    return b.cells


def launch():
    b = Blueprint(LAUNCH)
    b.fill(-22, -17, 1, 3, -8, 0, HULL)
    b.fill(-22, -17, 4, 4, -8, 0, FRAME)
    for y in range(1, 13):
        b.put(18, y, -14, FRAME)
        b.put(20, y, -14, FRAME)
        if y % 3 == 0:
            b.put(19, y, -14, BRONZE)
    for x, z in ((13, 18), (17, 14), (21, 9)):
        b.fill(x, x+1, 1, 2, z, z+1, DARK)
    return b.cells


def plain():
    b = Blueprint(PLAIN)
    # Colony deck seen from the finale: workshop, water tower and depot.
    b.fill(-34, -28, 1, 2, -14, -8, HULL)
    b.fill(-34, -28, 3, 3, -14, -8, BRONZE)
    b.tank(-31, -2, 2, 6, HULL, BLUE)
    b.dome(-30, 8, 3)
    b.crystals(33, -16)
    b.crystals(-20, 32)
    return b.cells


def structures():
    return [build() for build in (wreck, ridge, canyon, garden, camp, relics, mine, weather_station,
                                  reserve, launch, plain)]
