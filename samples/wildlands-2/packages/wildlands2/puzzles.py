"""Puzzles of light, sound and machinery, shared by the campaigns."""

import math

from .tasks import TURNS, Dials, Task, closest, distance, near
from .voxels import BRONZE, FRAME, HULL, PIPE
from .world import LIT, STONE

# Directions by quarter turn, in the order of the headings of the scene.
WAYS = ((0, 1), (1, 0), (0, -1), (-1, 0))
BEAM_HEIGHT = 1.3
GOLD, GREY = LIT, STONE
RANGE = 30


def trace(source, way, mirrors, solid):
    """Follow a beam from cell to cell on the ground plan.

    `mirrors` gives the direction in which each cell sends the light. Return the straight parts
    of the beam, as (start, end) cells, and every cell crossed in order.
    """
    parts, crossed, seen = [], [], set()
    start = cell = tuple(source)
    for _ in range(12*RANGE):
        following = cell[0]+way[0], cell[1]+way[1]
        if solid(*following) or max(abs(following[0]-start[0]), abs(following[1]-start[1])) > RANGE:
            break
        cell = following
        crossed.append(cell)
        if cell in mirrors:
            parts.append((start, cell))
            start, way = cell, mirrors[cell]
            if (cell, way) in seen:
                return parts, crossed
            seen.add((cell, way))
    if cell != start:
        parts.append((start, cell))
    return parts, crossed


class Tune:
    """A melody to hear then to play again. The lamps join in from the second listening."""

    STEP = .6

    def __init__(self, count):
        self.lit = [0.]*count
        self.queue, self.entered, self.notes = [], [], []     # `notes` waits for sounds.py
        self.wait, self.listened = 0., 0
        self.muted = False

    @property
    def playing(self):
        return bool(self.queue)

    def reset(self):
        self.listened, self.entered = 0, []

    def play(self, sequence, wait=.3):
        self.queue, self.entered, self.wait = list(sequence), [], wait
        self.listened += 1

    def strike(self, sequence, note):
        """Play one note. Return True at the end of the melody, False after a mistake, None between."""
        self.notes.append(note)
        self.lit[note] = .35
        self.entered.append(note)
        if self.entered[-1] != sequence[len(self.entered)-1]:
            self.entered = []
            return False
        return True if len(self.entered) == len(sequence) else None

    def tick(self, dt):
        self.lit = [max(0., value-dt) for value in self.lit]
        if self.queue:
            self.wait -= dt
            if self.wait <= 0:
                note = self.queue.pop(0)
                self.notes.append(note)
                if self.listened > 1 or self.muted:
                    self.lit[note] = self.STEP*.7
                self.wait = self.STEP


class Melody(Task):
    """Bells to ring in the order played by a post, a little longer at each round."""

    fields = ("round",)

    def __init__(self, goal, clue, solution, board, bells, rounds, **options):
        super().__init__(goal, clue, solution, **options)
        self.board, self.bells, self.rounds = board, bells, rounds
        self.round, self.melody = 0, Tune(len(bells))

    def consoles(self):
        return [self.board]

    def done(self, story):
        return self.round >= len(self.rounds)

    def target(self, story, position):
        return self.board

    def use(self, story, position):
        if self.done(story) or self.melody.playing:
            return False
        sequence = self.rounds[self.round]
        if near(position, self.board):
            self.melody.play(sequence)
            return True
        found = [index for index, cell in enumerate(self.bells) if near(position, cell)]
        if not found:
            return False
        if not self.melody.listened:
            story.message = "Listen to the post first."
            return False
        result = self.melody.strike(sequence, min(found, key=lambda index: distance(position, self.bells[index])))
        if result is False:
            story.message = "Wrong note. Listen to the post again."
        elif result:
            self.round += 1
            self.melody.reset()
            if not self.done(story):
                story.message = "The post answers with a longer melody."
                self.melody.play(self.rounds[self.round], 1.4)
            return True
        return False

    def tick(self, story, position, dt):
        self.melody.tick(dt)
        return False

    def draw(self, story, brush, position, current):
        for index, cell in enumerate(self.bells):
            brush.bell(cell, 1-.17*index, current and self.melody.lit[index] > 0)
        if current:
            brush.row(self.board, 2.1, [step < self.round for step in range(len(self.rounds))])
            if not self.done(story):
                total = len(self.rounds[self.round])
                brush.row(self.board, 1.6, [step < len(self.melody.entered) for step in range(total)])


class Beam(Task):
    """Mirrors to turn until one beam crosses every receiver."""

    fields = ("turns",)

    def __init__(self, goal, clue, solution, source, way, mirrors, receivers, **options):
        """`mirrors` holds (cell, first quarter turn), `way` is the quarter turn of the source."""
        super().__init__(goal, clue, solution, **options)
        self.source, self.way, self.receivers = source, way, receivers
        self.mirrors = [cell for cell, _ in mirrors]
        self.turns = [turn for _, turn in mirrors]
        self.parts, self.crossed = [], []

    def load(self, values):
        turns = values[0] if values else ()
        # Older saves hold another objective at this place.
        if isinstance(turns, list) and len(turns) == len(self.mirrors) and all(turn in range(4) for turn in turns):
            self.turns = list(turns)

    def consoles(self):
        return [self.source, *self.mirrors]

    def follow(self, story):
        height = self.source[1]+1
        mirrors = {(x, z): WAYS[turn] for (x, _, z), turn in zip(self.mirrors, self.turns)}
        self.parts, self.crossed = trace((self.source[0], self.source[2]), WAYS[self.way], mirrors,
                                         lambda x, z: story.world.solid(x, height, z))

    def lit(self):
        crossed = set(self.crossed)
        return [(x, z) in crossed for x, _, z in self.receivers]

    def apply(self, story):
        self.follow(story)

    def done(self, story):
        self.follow(story)
        return all(self.lit())

    def target(self, story, position):
        """The last mirror reached by the light."""
        cells = {(cell[0], cell[2]): cell for cell in self.mirrors}
        reached = [cells[cell] for cell in self.crossed if cell in cells]
        return reached[-1] if reached else closest(position, self.mirrors)

    def index(self, position):
        found = [index for index, cell in enumerate(self.mirrors) if near(position, cell)]
        return min(found, key=lambda index: distance(position, self.mirrors[index])) if found else None

    def dial(self, story, position):
        return None if self.index(position) is None else ("Mirror", TURNS)

    def turn(self, story, position, choice):
        index = self.index(position)
        if index is None:
            return False
        self.turns[index] = (self.turns[index]+(1 if choice else -1)) % 4
        self.follow(story)
        return True

    def draw(self, story, brush, position, current):
        if not current:
            return
        for cell, turn in zip(self.mirrors, self.turns):
            brush.arrow(cell, BEAM_HEIGHT, turn/4, False)
        height = self.source[1]+BEAM_HEIGHT
        for start, end in self.parts:
            brush.beam(start, end, height)
        for cell, on in zip(self.receivers, self.lit()):
            brush.model("post", cell)
            brush.symbol(cell, 2.1, "sun", gold=on)


class Gears(Task):
    """A machine in three steps: line up chained wheels, wind a weight, then pull the lever in time."""

    fields = ("values", "wound", "pulled")
    FULL, NEEDED, FALL = 5, 2., .2         # turns of the crank, weight left for the lever, loss per second

    def __init__(self, goal, clue, solution, wheels, links, crank, lever, model="belt", **options):
        """`wheels` holds (cell, first quarter turn, wanted one), `links` the wheels moved by each one."""
        super().__init__(goal, clue, solution, **options)
        self.cells = [cell for cell, _, _ in wheels]
        self.wanted = [goal for _, _, goal in wheels]
        self.links, self.crank, self.lever, self.model = links, crank, lever, model
        self.values, self.wound, self.pulled = [value for _, value, _ in wheels], 0., 0
        self.told = False
        # Driving wheels first: once right, a wheel is not moved by the following ones.
        self.order, left = [], list(range(len(wheels)))
        while left:
            free = next(index for index in left if not any(index in links[other] for other in left if other != index))
            self.order.append(free)
            left.remove(free)

    def consoles(self):
        return [self.crank, self.lever]

    def aligned(self):
        return self.values == self.wanted

    def done(self, story):
        return self.aligned() and bool(self.pulled)

    def target(self, story, position):
        if self.aligned():
            return self.lever if self.wound >= self.NEEDED else self.crank
        return self.cells[next(index for index in self.order if self.values[index] != self.wanted[index])]

    def index(self, position):
        found = [index for index, cell in enumerate(self.cells) if near(position, cell)]
        return min(found, key=lambda index: distance(position, self.cells[index])) if found else None

    def dial(self, story, position):
        return None if self.aligned() or self.index(position) is None else ("Roller", TURNS)

    def turn(self, story, position, choice):
        index = self.index(position)
        if index is None or self.aligned():
            return False
        for wheel in self.links[index]:
            self.values[wheel] = (self.values[wheel]+(1 if choice else -1)) % 4
        return True

    def use(self, story, position):
        if near(position, self.crank):
            if not self.aligned():
                story.message = "The crank is stuck: the rollers are not in line."
                return False
            self.wound = min(float(self.FULL), self.wound+1)
            return True
        if near(position, self.lever):
            if self.wound < self.NEEDED:
                story.message = "The weight is down. Wind it up with the crank."
                return False
            self.pulled = 1
            return True
        return False

    def tick(self, story, position, dt):
        self.wound = max(0., self.wound-self.FALL*dt)
        if self.aligned() and not self.told:
            self.told = True
            story.message = "The rollers are in line: wind the weight up, then run to the lever."
            return True
        return False

    def draw(self, story, brush, position, current):
        for cell, value in zip(self.cells, self.values):
            brush.model(self.model, cell, yaw=math.tau*value/4)
        if not current:
            return
        nearby = None if self.aligned() else self.index(position)
        for index, (cell, value, wanted) in enumerate(zip(self.cells, self.values, self.wanted)):
            brush.arrow(cell, 1.3, wanted/4, True)
            brush.arrow(cell, 1.8, value/4, False)
            if nearby is not None and index in self.links[nearby]:
                brush.frame(cell)
        if self.aligned():
            brush.row(self.crank, 1.7, [step < self.wound for step in range(self.FULL)])
            brush.row(self.lever, 1.7, [self.wound >= self.NEEDED])


class Pipes(Task):
    """Pieces to turn until what flows from the source reaches every outlet. Sides are quarter turns."""

    fields = ("turns",)
    LOOK = {"water": (.3, HULL, PIPE), "power": (.14, FRAME, GOLD)}     # thickness, empty, full

    def __init__(self, goal, clue, solution, cells, links, source, outlets, start, kind="water", **options):
        """`cells` maps places of a grid to cells of the world, `links` joins places of the solution.

        `source` and `outlets` are (place, side); `start` holds the first turn of each piece.
        """
        super().__init__(goal, clue, solution, **options)
        self.cells, self.source, self.outlets, self.kind = cells, source, outlets, kind
        openings = {place: set() for place in cells}
        for place, side in (source, *outlets):
            openings[place].add(side)
        for a, b in links:
            side = WAYS.index((b[0]-a[0], b[1]-a[1]))
            openings[a].add(side)
            openings[b].add((side+2) % 4)
        self.openings = openings
        self.turns = list(start)

    def load(self, values):
        turns = values[0] if values else ()
        # Older saves hold another objective at this place.
        if isinstance(turns, list) and len(turns) == len(self.cells) and all(turn in range(4) for turn in turns):
            self.turns = list(turns)

    def sides(self, index, turn):
        return {(side+turn) % 4 for side in self.openings[list(self.cells)[index]]}

    def flow(self):
        """Places reached from the source."""
        pieces = {place: self.sides(index, turn) for index, (place, turn) in enumerate(zip(self.cells, self.turns))}
        place, side = self.source
        if side not in pieces[place]:
            return set()
        reached, waiting = {place}, [place]
        while waiting:
            a, b = waiting.pop()
            for side in pieces[a, b]:
                following = a+WAYS[side][0], b+WAYS[side][1]
                if following in pieces and following not in reached and (side+2) % 4 in pieces[following]:
                    reached.add(following)
                    waiting.append(following)
        return reached

    def served(self):
        reached, places = self.flow(), list(self.cells)
        return [place in reached and side in self.sides(places.index(place), self.turns[places.index(place)])
                for place, side in self.outlets]

    def done(self, story):
        return all(self.served())

    def target(self, story, position):
        wrong = [cell for index, cell in enumerate(self.cells.values())
                 if self.sides(index, self.turns[index]) != self.sides(index, 0)]
        return closest(position, wrong or list(self.cells.values()))

    def index(self, position):
        cells = list(self.cells.values())
        found = [index for index, cell in enumerate(cells) if near(position, cell)]
        return min(found, key=lambda index: distance(position, cells[index])) if found else None

    def dial(self, story, position):
        return None if self.index(position) is None else ("Pipe" if self.kind == "water" else "Cable", TURNS)

    def turn(self, story, position, choice):
        index = self.index(position)
        if index is None:
            return False
        self.turns[index] = (self.turns[index]+(1 if choice else -1)) % 4
        return True

    def draw(self, story, brush, position, current):
        thick, empty, full = self.LOOK[self.kind]
        reached, nearby = self.flow() if current else set(self.cells), self.index(position) if current else None

        def ends(place, side):
            """Fixed half pipe outside the grid."""
            (x, y, z), way = self.cells[place], WAYS[side]
            return x+.5+3*way[0], y, z+.5+3*way[1]

        def arm(sides, material):
            yield (0, .3, 0), (thick*1.5, thick*1.5, thick*1.5), material
            for side in sides:
                a, b = WAYS[side]
                yield (a*.75, .3, b*.75), (thick+abs(a)*(1.46-thick), thick, thick+abs(b)*(1.46-thick)), material

        for index, (place, cell) in enumerate(self.cells.items()):
            sides = tuple(sorted(self.sides(index, self.turns[index] if current else 0)))
            material = full if place in reached else empty
            brush.shapes(("pipe piece", sides, self.kind, material), lambda: arm(sides, material),
                         (cell[0]+.5, cell[1], cell[2]+.5))
            if index == nearby:
                brush.frame(cell)
        served = self.served() if current else [True]*len(self.outlets)
        for (place, side), on in zip((self.source, *self.outlets), (True, *served)):
            material, back = full if on else empty, ((side+2) % 4,)
            brush.shapes(("pipe piece", back, self.kind, material), lambda: arm(back, material), ends(place, side))
        if current:
            for (place, side), on in zip(self.outlets, served):
                x, y, z = ends(place, side)
                brush.shapes(("outlet", on), lambda: (((0, .5, 0), (.12, 1., .12), FRAME),
                                                      ((0, 1.15, 0), (.34, .34, .34), GOLD if on else GREY)), (x, y, z))


class Web(Dials):
    """Living populations: releasing one also moves the ones it feeds or eats."""

    def __init__(self, goal, clue, solution, dials, effects, **options):
        """`effects[i][j]` is what one step of station `i` adds to population `j`."""
        super().__init__(goal, clue, solution, dials, **options)
        self.effects = effects

    def load(self, values):
        # Older saves hold another objective at this place.
        if values and isinstance(values[0], list) and len(values[0]) == len(self.dials):
            super().load(values)

    def turn(self, story, position, choice):
        index = self.index(position)
        if index is None:
            return False
        way = 1 if choice else -1
        values = [value+way*effect for value, effect in zip(self.values, self.effects[index])]
        if any(not dial.low <= value <= dial.high for dial, value in zip(self.dials, values)):
            story.message = "One population would vanish or overrun the others."
            return False
        self.values, self.held = values, 0.
        return True

    def draw(self, story, brush, position, current):
        super().draw(story, brush, position, current)
        index = self.index(position) if current else None
        if index is not None:
            for dial, effect in zip(self.dials, self.effects[index]):
                if effect:
                    brush.symbol(dial.cell, 2.6, "up" if effect > 0 else "down", gold=effect > 0)


def bell_boxes(size, lit):
    """A bell under its frame: the larger it is, the lower it rings."""
    width, metal = .5*size, LIT if lit else BRONZE
    for x in (-.62, .62):
        yield (x, .95, 0), (.12, 1.9, .16), FRAME
    yield (0, 1.9, 0), (1.4, .12, .2), FRAME
    yield (0, 1.8, 0), (.08, .2, .08), STONE
    for index, share in enumerate((.55, .8, 1., 1.25)):
        yield (0, 1.68-.2*size*(index+.5), 0), (width*share*1.4, .2*size, width*share*1.4), metal
    yield (0, 1.62-.86*size, 0), (.13, .16, .13), STONE
