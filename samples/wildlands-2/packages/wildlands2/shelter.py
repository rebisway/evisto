"""Free-form shelter of the opening valley: placed pieces and the rules they must meet."""

from .world import PLANK

PLANK_RESERVE = 6            # planks kept for the campfire and the torches
SIDE = 4                     # the roof covers at least a square of this size
AREA = (2, 31, 2, 28)        # buildable columns of the valley: x and z bounds, inclusive
LOW_ROOF, HIGH_ROOF = 3, 7
SIX = ((1,0,0), (-1,0,0), (0,1,0), (0,-1,0), (0,0,1), (0,0,-1))
FOUR = ((1,0), (-1,0), (0,1), (0,-1))


class Shelter:
    def __init__(self, world, saved):
        self.world = world
        self.cells = {(x, y, z): kind for x, y, z, kind in saved}
        self.piece = "plank"
        for cell in self.cells:
            world.set_block(cell, PLANK)

    def save(self):
        return [[*cell, kind] for cell, kind in sorted(self.cells.items())]

    @property
    def bed(self):
        return next((cell for cell, kind in self.cells.items() if kind == "bed"), None)

    def place(self, cell, kind, solid, player):
        """Add a piece. Return False with a message when it does not fit."""
        world = self.world
        world.message = ""
        x, y, z = cell
        x0, x1, z0, z1 = AREA
        if not (x0 <= x <= x1 and z0 <= z <= z1 and 1 <= y <= HIGH_ROOF) or solid(x, y, z):
            return False
        px, _, pz = player
        if y <= 2 and abs(px-x-.5) < .8 and abs(pz-z-.5) < .8:
            world.message = "Step back to place this piece."
            return False
        if kind == "bed" and (self.bed or y != 1):
            world.message = "One bed is enough. Place it on the ground."
            return False
        if world.inventory.get("planks", 0) <= PLANK_RESERVE:
            world.message = "Out of planks. Cut fallen logs or take pieces back."
            return False
        world.pay(planks=1)
        self.cells[cell] = kind
        world.set_block(cell, PLANK)
        self.finish(solid, player)
        return True

    def remove(self, cell, solid, player):
        if cell not in self.cells:
            return False
        del self.cells[cell]
        self.world.remove_block(cell)
        self.world.add("planks")
        self.world.message = ""
        self.finish(solid, player)
        return True

    def plan(self):
        """The founders' shelter: four posts, a roof and a bed."""
        x, z = self.world.site
        corners = [(x+a, z+b) for a in (0, 3) for b in (0, 3)]
        yield from (((a, y, b), "plank") for a, b in corners for y in (1, 2))
        # From one corner outwards, so that each roof piece touches the previous ones.
        yield from (((x+a, 3, z+b), "plank") for a in range(SIDE) for b in range(SIDE))
        yield (x+1, 1, z+2), "bed"

    def follow_plan(self, solid, player):
        """Place the next missing piece of the founders' shelter."""
        x, z = self.world.site
        if (player[0]-x-2)**2+(player[2]-z-2)**2 > 81:
            self.world.message = "Come closer to the founders' marks."
            return False
        for cell, kind in self.plan():
            if cell not in self.cells and not solid(*cell) and not (kind == "bed" and self.bed):
                return self.place(cell, kind, solid, player)
        return False

    def anchored(self):
        """Pieces joined to the ground through other pieces."""
        found = {cell for cell in self.cells if cell[1] == 1}
        queue = list(found)
        while queue:
            x, y, z = queue.pop()
            for a, b, c in SIX:
                cell = (x+a, y+b, z+c)
                if cell in self.cells and cell not in found:
                    found.add(cell)
                    queue.append(cell)
        return found

    def check(self, solid):
        """State of the rules: (covered columns, square roof, entrance, sheltered bed)."""
        roof = {(x, z) for x, y, z in self.anchored() if LOW_ROOF <= y <= HIGH_ROOF}
        bed = self.bed
        start = (bed[0], bed[2]) if bed and (bed[0], bed[2]) in roof else next(iter(sorted(roof)), None)
        region = set()
        queue = [start] if start else []
        while queue:
            x, z = queue.pop()
            if (x, z) in region:
                continue
            region.add((x, z))
            queue.extend((x+a, z+b) for a, b in FOUR if (x+a, z+b) in roof)
        square = any(all((x+a, z+b) in region for a in range(SIDE) for b in range(SIDE)) for x, z in region)

        def free(x, z):
            return solid(x, 0, z) and not solid(x, 1, z) and not solid(x, 2, z)

        entrance = any(free(x, z) and free(x+a, z+b) for x, z in region for a, b in FOUR
                       if (x+a, z+b) not in roof)
        return len(region), square, entrance, bool(bed) and (bed[0], bed[2]) in region

    def reachable(self, solid, player):
        """Columns the player can walk to."""
        x0, x1, z0, z1 = AREA
        found, queue = set(), [(int(player[0]), int(player[2]))]
        while queue:
            x, z = queue.pop()
            if (x, z) in found or not (x0 <= x <= x1 and z0 <= z <= z1):
                continue
            if solid(x, 1, z) or solid(x, 2, z) or not solid(x, 0, z):
                continue
            found.add((x, z))
            queue.extend((x+a, z+b) for a, b in FOUR)
        return found

    def blocks_path(self, solid, player):
        """Whether the pieces cut the way to a later objective."""
        def natural(*cell):
            return cell not in self.cells and solid(*cell)

        world = self.world
        goals = [step["cell"] for step in world.steps[4:]] + world.markers
        goals += [supply["cell"] for index, supply in enumerate(world.supplies)
                  if supply["item"] == "coal" and index not in world.collected]
        now, before = self.reachable(solid, player), self.reachable(natural, player)

        def near(columns, goal):
            return any(abs(x-goal[0]) <= 1 and abs(z-goal[2]) <= 1 for x, z in columns)

        return any(near(before, goal) and not near(now, goal) for goal in goals)

    def finish(self, solid, player):
        if not all(self.check(solid)[1:]):
            return
        if self.blocks_path(solid, player):
            self.world.message = "Leave a way out towards the campfire."
            return
        self.world.complete_shelter()
