"""Free construction with modules: pieces, airtight rooms and the rules of each site."""

from collections import Counter
import math

from .tasks import Task, distance
from .voxels import (CONSOLE, DOOR, FLUID, GLASS, GREEN, GROUND, HULL, HUMUS, PAD, PIPE, SOIL, BRONZE,
                     BLUE)

FLOOR = GROUND+1
WALL = 3                     # height of a wall module
SPAN = 16                    # longest roof strip
AROUND = ((1, 0), (-1, 0), (0, 1), (0, -1))
# Pieces standing on the ground: material of their block, or None when only a model shows them.
OBJECTS = {"recycler": PIPE, "battery": GREEN, "bed": BLUE, "service": CONSOLE, "beacon": BRONZE,
           "hive": BRONZE, "fern": None, "palm": None, "bulb": None, "reed": None, "flower": None,
           "lamp": None}
COLUMNS = {"wall": HULL, "glass": GLASS}
ROOFS = {"roof": HULL, "skylight": GLASS}
# Pieces which replace the ground: material and length of a strip.
STRIPS = {"tray": (SOIL, 4), "soil": (HUMUS, 4), "slab": (PAD, 9), "track": (PAD, 15)}
LABELS = {"recycler": "Air recycler", "battery": "Battery", "bed": "Bed", "service": "Service post",
          "beacon": "Beacon", "hive": "Pollinator shelter", "fern": "Fern tree", "palm": "Palm tree",
          "bulb": "Bulb tree", "reed": "Reeds", "flower": "Flowers", "lamp": "Lamp", "wall": "Wall",
          "glass": "Glass wall", "roof": "Roof", "skylight": "Glass roof", "door": "Airlock",
          "tray": "Crop bed", "soil": "Rich soil", "slab": "Slabs", "track": "Slabs", "basin": "Basin"}


class Room:
    def __init__(self, floor, doors, contents, glazed):
        self.floor, self.doors, self.contents, self.glazed = floor, doors, contents, glazed


def largest_square(cells):
    """Side of the largest full square, and its corner."""
    sides, best = {}, (0, None)
    for x, z in sorted(cells):
        side = 1+min(sides.get((x-1, z), 0), sides.get((x, z-1), 0), sides.get((x-1, z-1), 0))
        sides[x, z] = side
        if side > best[0]:
            best = side, (x-side+1, z-side+1)
    return best


class Build(Task):
    """A site where the player builds freely until the rules of the objective are met."""

    fields = ("pieces", "cleared", "complete")

    def __init__(self, goal, clue, solution, area, kit, rules, plan, rocks=(), batch=1, **options):
        super().__init__(goal, clue, solution, **options)
        self.area, self.kit, self.rules, self.plan_of = area, kit, rules, plan
        self.rocks, self.batch = [tuple(rock) for rock in rocks], batch
        self.pieces, self.cleared, self.complete = [], [], False
        self.piece = kit[0]
        self.version, self.cached = 0, None
        self.owner = {}

    def save(self):
        pieces = [[kind, [list(cell) for cell in cells]] for kind, cells in self.pieces]
        return [pieces, self.cleared, self.complete]

    def load(self, values):
        super().load(values)
        self.pieces = [[kind, [tuple(cell) for cell in cells]] for kind, cells in self.pieces]
        self.reindex()

    def reindex(self):
        self.owner = {cell: piece for piece in self.pieces for cell in piece[1]}
        self.version += 1

    def center(self):
        x0, z0, x1, z1 = self.area
        return [(x0+x1)//2, FLOOR, (z0+z1)//2]

    def done(self, story):
        return self.complete

    def target(self, story, position):
        return self.center()

    def inside(self, x, z):
        x0, z0, x1, z1 = self.area
        return x0 <= x <= x1 and z0 <= z <= z1

    # Pieces and blocks.
    def blocks(self, piece):
        kind, cells = piece
        for index, cell in enumerate(cells):
            if kind == "door":
                yield cell, DOOR if index < 2 else HULL
            elif kind == "basin":
                yield cell, FLUID
            elif kind in COLUMNS:
                yield cell, COLUMNS[kind]
            elif kind in ROOFS:
                yield cell, ROOFS[kind]
            elif kind in STRIPS:
                yield cell, STRIPS[kind][0]
            elif OBJECTS[kind] is not None:
                yield cell, OBJECTS[kind]

    def apply(self, story):
        for rock in self.rocks:
            if list(rock) in self.cleared:
                story.world.set(rock, None)
        for piece in self.pieces:
            for cell, material in self.blocks(piece):
                story.world.set(cell, material)

    def shape(self, world, kind, hit, before, yaw):
        """Cells of a piece aimed at a block, or None."""
        ways = sorted(AROUND, key=lambda way: -way[0]*math.sin(yaw)-way[1]*math.cos(yaw))
        if kind in ROOFS:
            for dx, dz in ways:
                cells = self.strip(world, hit[0], hit[2], dx, dz)
                if cells:
                    return cells
            return None
        if kind in STRIPS:
            (dx, dz), length = ways[0], STRIPS[kind][1]
            cells = [(hit[0]+dx*index, GROUND, hit[2]+dz*index) for index in range(length)]
            return [cell for cell in cells if self.inside(cell[0], cell[2])
                    and cell not in self.owner and not world.solid(cell[0], FLOOR, cell[2])] or None
        if kind == "basin":
            dx = 1 if math.sin(yaw) >= 0 else -1
            dz = 1 if math.cos(yaw) >= 0 else -1
            return [(hit[0]+a, GROUND-depth, hit[2]+b) for a in (0, dx) for b in (0, dz) for depth in (0, 1)
                    if (hit[0]+a, GROUND, hit[2]+b) not in self.owner] or None
        if before is None:
            return None
        x, z = before[0], before[2]
        if kind in OBJECTS:
            return [(x, FLOOR, z)]
        return [(x, FLOOR+level, z) for level in range(WALL)]

    def strip(self, world, x, z, dx, dz):
        """Free cells of a roof strip from the wall at (x, z) to the wall across the room."""
        def wall(a, b):
            piece = self.owner.get((a, FLOOR+WALL-1, b))
            return piece is not None and (piece[0] in COLUMNS or piece[0] == "door")

        if not wall(x, z):
            return None
        cells, crossed = [], False
        for index in range(SPAN):
            a, b = x+dx*index, z+dz*index
            cells.append((a, FLOOR+WALL, b))
            if wall(a, b):
                if crossed:
                    cells = [cell for cell in cells if cell not in self.owner]
                    return cells or None
            else:
                crossed = True
        return None

    def preview(self, session):
        """Cells of the piece at hand where the player aims."""
        hit, before, _ = session.controls.trace(session)
        cells = hit and self.shape(session.campaign, self.piece, hit, before, session.yaw) or ()
        return [cell for cell in cells if self.inside(cell[0], cell[2]) and cell not in self.owner]

    def fits(self, story, kind, cells, player):
        """Whether a piece can be placed. Explain with a message otherwise."""
        world = story.world
        for x, y, z in cells:
            if not self.inside(x, z):
                story.message = "Build inside the marked site."
                return False
            if (x, y, z) in self.owner:
                return False
            if y >= FLOOR and world.solid(x, y, z):
                return False
            if y in (FLOOR, FLOOR+1) or kind == "basin":
                if abs(player[0]-x-.5) < .8 and abs(player[2]-z-.5) < .8 and player[1] < FLOOR+2:
                    story.message = "Step back to place this piece."
                    return False
        if kind in OBJECTS and self.owner.get((cells[0][0], GROUND, cells[0][2]), ("",))[0] == "basin":
            return False
        return True

    def add_piece(self, story, kind, cells):
        piece = [kind, [tuple(cell) for cell in cells]]
        self.pieces.append(piece)
        for cell, material in self.blocks(piece):
            story.world.set(cell, material)
        self.reindex()
        self.finish(story)

    def place(self, story, hit, before, yaw, player):
        if hit is None:
            return False
        cells = self.shape(story.world, self.piece, hit, before, yaw)
        if not cells:
            if self.piece in ROOFS:
                story.message = "Aim at a wall which faces another one."
            return False
        if not self.fits(story, self.piece, cells, player):
            return False
        self.add_piece(story, self.piece, cells)
        return True

    def remove(self, story, hit):
        if hit in self.rocks and list(hit) not in self.cleared:
            self.cleared.append(list(hit))
            story.world.set(hit, None)
            self.finish(story)
            return True
        # Plants have no block: they are taken by aiming at the ground under them.
        piece = self.owner.get((hit[0], hit[1]+1, hit[2]))
        if piece is None or OBJECTS.get(piece[0], HULL) is not None:
            piece = self.owner.get(hit)
        if piece is None:
            return False
        self.pieces.remove(piece)
        for cell in piece[1]:
            story.world.restore(cell)
        self.reindex()
        return True

    def follow_plan(self, story, player):
        """Place the next pieces of the suggested plan."""
        if distance(player, self.center()) > 22:
            story.message = "Come closer to the building site."
            return False
        count = 0
        for rock in self.rocks:
            if list(rock) not in self.cleared and count < self.batch:
                count += self.remove(story, rock)
        for kind, cells in self.plan_of(self):
            if count >= self.batch or self.complete:
                break
            cells = [tuple(cell) for cell in cells]
            cells = [cell for cell in cells if cell not in self.owner] if kind in STRIPS or kind in ROOFS else cells
            if cells and not any(cell in self.owner for cell in cells) and self.fits(story, kind, cells, player):
                self.add_piece(story, kind, cells)
                count += 1
        if count:
            story.message = ""
        return count > 0

    # Rules.
    def counts(self):
        return Counter(kind for kind, _ in self.pieces)

    def tiles(self, *kinds):
        """Columns covered by pieces of these kinds."""
        return {(x, z) for kind, cells in self.pieces if kind in kinds for x, _, z in cells}

    def rooms(self):
        """Airtight rooms, by filling the outside air."""
        if self.cached and self.cached[0] == self.version:
            return self.cached[1]
        x0, z0, x1, z1 = self.area
        shut = {cell for kind, cells in self.pieces if kind in COLUMNS or kind in ROOFS or kind == "door"
                for cell in cells}
        top = FLOOR+WALL+1

        def fill(start):
            found, queue = {start}, [start]
            while queue:
                x, y, z = queue.pop()
                for cell in ((x+1, y, z), (x-1, y, z), (x, y+1, z), (x, y-1, z), (x, y, z+1), (x, y, z-1)):
                    if (cell not in found and cell not in shut and x0-1 <= cell[0] <= x1+1
                            and FLOOR <= cell[1] <= top and z0-1 <= cell[2] <= z1+1):
                        found.add(cell)
                        queue.append(cell)
            return found

        outside = fill((x0-1, top, z0-1))
        doors = [cells[0] for kind, cells in self.pieces if kind == "door"]
        things = {cells[0]: kind for kind, cells in self.pieces if kind in OBJECTS or kind in STRIPS}
        trays = self.tiles("tray")
        glass = self.tiles("skylight")
        rooms, seen = [], set(outside)
        for x in range(x0, x1+1):
            for z in range(z0, z1+1):
                start = (x, FLOOR, z)
                if start in seen or start in shut:
                    continue
                air = fill(start)
                seen |= air
                floor = {(a, c) for a, b, c in air if b == FLOOR}
                contents = Counter(things[cell] for cell in air if things.get(cell) in OBJECTS)
                contents["tray"] = len(trays & floor)
                ways = [door for door in doors
                        if any((door[0]+a, FLOOR, door[2]+b) in air for a, b in AROUND)
                        and any((door[0]+a, FLOOR, door[2]+b) in outside for a, b in AROUND)]
                rooms.append(Room(floor, ways, contents, len(glass & floor)))
        self.cached = self.version, rooms
        return rooms

    def report(self):
        """Rules as (label, current, wanted)."""
        return self.rules(self) if self.rules else ()

    def finish(self, story):
        if self.rules and not self.complete and all(value >= wanted for _, value, wanted in self.report()):
            self.complete = True

    def draw(self, story, brush, position, current):
        for kind, cells in self.pieces:
            brush.piece(kind, cells, position)
        if current:
            x0, z0, x1, z1 = self.area
            for x in (x0, x1+1):
                for z in (z0, z1+1):
                    brush.post((x, FLOOR, z))


# Rules of the sites.
def best_room(build, *wanted):
    """The room which meets the most needs, given as (kind, number)."""
    rooms = build.rooms()
    if not rooms:
        return None
    return max(rooms, key=lambda room: (sum(min(room.contents[kind], number) for kind, number in wanted)
                                        + bool(room.doors), len(room.floor)))


def shelter_rules(build):
    room = best_room(build, ("recycler", 1), ("battery", 1))
    side = largest_square(room.floor)[0] if room else 0
    return (("Airtight floor", min(4, side)**2, 16), ("Airlock", min(1, len(room.doors)) if room else 0, 1),
            ("Air recycler", min(1, room.contents["recycler"]) if room else 0, 1),
            ("Battery", min(1, room.contents["battery"]) if room else 0, 1))


def greenhouse_rules(build):
    room = best_room(build, ("tray", 16))
    return (("Airtight crop beds", min(16, room.contents["tray"]) if room else 0, 16),
            ("Glass roof", min(16, room.glazed) if room else 0, 16),
            ("Airlock", min(1, len(room.doors)) if room else 0, 1))


def housing_rules(build):
    homes = [room for room in build.rooms() if room.doors and room.contents["bed"]]
    return ("Homes", min(4, len(homes)), 4), ("Beds", min(12, sum(room.contents["bed"] for room in homes)), 12)


def hall_rules(build):
    rooms = [room for room in build.rooms() if room.doors]
    return (("Airtight floor", min(24, max((len(room.floor) for room in rooms), default=0)), 24),
            ("Airlock", min(1, len(rooms)), 1))


def pad_rules(side, corners, posts=0):
    """A clear paved square, beacons at its corners and service posts along its edges."""
    def rules(build):
        blocked = {(x, z) for x, _, z in build.rocks if [x, FLOOR, z] not in build.cleared}
        blocked |= {(x, z) for kind, cells in build.pieces for x, y, z in cells if y >= FLOOR and kind != "beacon"}
        paved = build.tiles("slab", "track")-blocked
        size, corner = largest_square(paved)
        size = min(size, side)
        result = [("Clear square", size*size, side*side)]
        beacons, services = build.tiles("beacon"), build.tiles("service")
        if corners:
            ends = [(corner[0]+a, corner[1]+b) for a in (0, side-1) for b in (0, side-1)] if size == side else []
            result.append(("Corner beacons", sum(end in beacons for end in ends), 4))
        if posts:
            count = 0
            if size == side:
                x, z = corner
                count = sum(x-2 <= a <= x+side+1 and z-2 <= b <= z+side+1 for a, b in services)
            result.append(("Service posts", min(posts, count), posts))
        return tuple(result)
    return rules


def pad_center(build, side):
    """Middle of the paved square."""
    _, corner = largest_square(build.tiles("slab", "track"))
    x, z = corner if corner else (build.area[0], build.area[1])
    return [x+side//2, FLOOR, z+side//2]


def soil_rules(build):
    return (("Rich soil", min(32, len(build.tiles("soil"))), 32),)


def wetland_rules(build):
    water = build.tiles("basin")
    side = min(4, largest_square(water)[0])
    shore = {(x+a, z+b) for x, z in water for a, b in AROUND}
    return ("Basin", side*side, 16), ("Planted shore", min(8, len(build.tiles("reed") & shore)), 8)


def forest_rules(build):
    trees = {kind: build.tiles(kind) for kind in ("fern", "palm", "bulb")}
    every = [tree for places in trees.values() for tree in places]
    spaced = [tree for tree in every
              if all(other == tree or math.dist(tree, other) >= 2 for other in every)]
    kinds = sum(sum(tree in places for tree in spaced) >= 3 for places in trees.values())
    return ("Spaced trees", min(10, len(spaced)), 10), ("Species, three trees each", kinds, 3)


def hive_rules(build):
    flowers = build.tiles("flower")
    hives = [hive for hive in build.tiles("hive")
             if sum(math.dist(hive, flower) <= 4 for flower in flowers) >= 2]
    return ("Shelters close to flowers", min(3, len(hives)), 3), ("Flowers", min(6, len(flowers)), 6)


# Suggested plans.
def column(x, z):
    return [(x, FLOOR+level, z) for level in range(WALL)]


def house(x, z, width, depth, inside=(), door=None, wall="wall", roof="roof"):
    """Walls around a floor of width by depth, a door on the first side, then a roof."""
    door = width//2 if door is None else door
    for a in range(width):
        yield "door" if a == door else wall, column(x+a, z-1)
        yield wall, column(x+a, z+depth)
    for b in range(depth):
        yield wall, column(x-1, z+b)
        yield wall, column(x+width, z+b)
    for a in range(width):
        yield roof, [(x+a, FLOOR+WALL, z+b) for b in range(-1, depth+1)]
    for kind, a, b in inside:
        yield kind, [(x+a, FLOOR, z+b)]
