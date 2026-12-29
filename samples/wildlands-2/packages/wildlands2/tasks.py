"""Objectives shared by the expedition campaigns, checked against the state of the world."""

import math

REACH = 2.7
TURNS = ("Turn left", "Turn right")
LEVELS = ("Lower", "Raise")
CHOICES = ("Previous", "Next")


def distance(position, cell):
    return math.hypot(position[0]-cell[0]-.5, position[2]-cell[2]-.5)


def near(position, cell, reach=REACH):
    return distance(position, cell) <= reach and abs(position[1]-cell[1]) < 4


def closest(position, cells):
    return min(cells, key=lambda cell: distance(position, cell))


class Task:
    """One objective. `fields` are the attributes kept in the save."""

    fields = ()
    guided = True            # whether the bottom line gives the way to the target
    advice = None            # bottom line shown near the target, in place of the keys

    def __init__(self, goal, clue, solution=None, gives=None, takes=None, on_done=None):
        self.goal, self.clue, self.solution = goal, clue, solution
        self.gives, self.takes = gives or {}, takes or {}      # items won and used up once done
        self.on_done = on_done

    def save(self):
        return [getattr(self, name) for name in self.fields]

    def load(self, values):
        for name, value in zip(self.fields, values):
            setattr(self, name, value)

    def consoles(self):
        """Cells which hold a control desk."""
        return ()

    def apply(self, story):
        """Put the blocks which result from the state in the world."""

    def done(self, story):
        return True

    def target(self, story, position):
        """Cell to walk to."""
        return None

    def use(self, story, position):
        return False

    def dial(self, story, position):
        """Controls of the machine in reach, as (title, button labels), or None."""
        return None

    def turn(self, story, position, index):
        return False

    def tick(self, story, position, dt):
        """Advance the running machines. Return True when the state must be saved."""
        return False

    def draw(self, story, brush, position, current):
        """Signs and models of the objective; `current` is False once it is complete."""


class Spots(Task):
    """Places to use one by one, in any order or not, then a station if there is one."""

    fields = ("hits", "pressed", "waited")

    def __init__(self, goal, clue, solution=None, cells=(), station=None, item=None, amount=1, per=1,
                 presses=1, cost=None, product=None, count=1, ordered=False, look="take", model=None,
                 results=None, station_results=None, decoys=(), wait=0., gauges=None, desk=False,
                 bare=False, aim=None, **options):
        super().__init__(goal, clue, solution, **options)
        self.where, self.station = cells, station
        self.items = item
        self.amount, self.per, self.presses = amount, per, presses
        self.cost, self.product, self.count = cost or {}, product, count
        self.ordered, self.look, self.model = ordered, look, model
        self.results, self.station_results = results, station_results
        self.decoys, self.wait, self.gauges, self.desk = decoys, wait, gauges, desk
        self.bare, self.aim = bare, aim
        self.hits, self.pressed, self.waited = [], 0, 0.

    def cells(self, story):
        cells = self.where(story) if callable(self.where) else self.where
        self.hits += [0]*(len(cells)-len(self.hits))
        return cells

    def consoles(self):
        desks = [self.station] if self.station and not self.bare else []
        return desks+(list(self.where) if self.desk else [])

    def item(self, index):
        return self.items[index] if isinstance(self.items, (list, tuple)) else self.items

    def left(self, story):
        """Indexes of the places still to use."""
        cells = self.cells(story)
        left = [index for index in range(len(cells)) if self.hits[index] < self.per]
        return left[:1] if self.ordered else left

    def finished(self, story):
        return not self.left(story) and (self.station is None or self.pressed >= self.presses)

    def done(self, story):
        return self.finished(story) and self.waited >= self.wait

    def target(self, story, position):
        cells, left = self.cells(story), self.left(story)
        if left:
            return closest(position, [cells[index] for index in left])
        return self.station or (closest(position, cells) if len(cells) else None)

    def use(self, story, position):
        cells = self.cells(story)
        reach = [index for index in self.left(story) if near(position, cells[index])]
        if reach:
            index = min(reach, key=lambda index: distance(position, cells[index]))
            self.hits[index] += 1
            if self.item(index):
                story.add(self.item(index), self.amount)
            self.apply(story)
            return True
        if (self.station and not self.left(story) and self.pressed < self.presses
                and near(position, self.station)):
            if not story.pay(self.cost):
                return False
            self.pressed += 1
            if self.product:
                story.add(self.product, self.count)
            self.apply(story)
            return True
        if any(near(position, cell) for cell in self.decoys):
            story.message = "Nothing useful here."
        elif self.station and self.left(story) and near(position, self.station):
            story.message = "Some parts are still missing."
        return False

    def apply(self, story):
        if self.results:
            for index, _ in enumerate(self.cells(story)):
                for hit in range(self.hits[index]):
                    for cell, material in self.results(index, hit):
                        story.world.set(cell, material)
        if self.station_results:
            for hit in range(self.pressed):
                for cell, material in self.station_results(hit):
                    story.world.set(cell, material)

    def tick(self, story, position, dt):
        if self.wait and self.waited < self.wait and self.finished(story):
            self.waited += dt
            return self.waited >= self.wait
        return False

    def draw(self, story, brush, position, current):
        cells = self.cells(story)
        for index, cell in enumerate(cells):
            waiting = self.hits[index] < self.per
            if self.look == "take":
                if waiting and current:
                    brush.item(self.item(index) or self.model, cell)
            elif waiting and current and (not self.ordered or index in self.left(story)):
                brush.frame(cell)
            elif not waiting and self.aim:
                if current:
                    brush.ray(cell, self.aim)
            elif not waiting and self.model:
                brush.model(self.model, cell, lift=float(self.desk))
        if current and self.station:
            total, ready = len(cells), len(cells)-sum(hit < self.per for hit in self.hits)
            states = [index < ready for index in range(total)] if total else []
            states += [index < self.pressed for index in range(self.presses)]
            brush.row(self.station, 1.7, states)
        if current and self.gauges:
            cell, values, goal, limit = self.gauges
            step = min(sum(self.hits)+self.pressed, len(values)-1)
            brush.gauge(cell, values[step], goal, limit)


class Dial:
    """A setting: its place, first and wanted values, and how it reads in the world."""

    def __init__(self, cell, start, goal, high, low=0, step=1, style="row", rule="equal", signs=(), name=None,
                 model=None):
        self.cell, self.start, self.goal = cell, start, goal
        self.low, self.high, self.step = low, high, step
        self.style, self.rule, self.signs, self.name = style, rule, signs, name
        self.model = model       # machine which turns with the setting, in place of a desk

    def reached(self, value):
        if self.style == "arrow":
            return (value-self.goal) % self.high == 0
        return value >= self.goal if self.rule == "least" else value == self.goal

    def moved(self, value, way):
        value += way*self.step
        if self.style in ("arrow", "symbol"):
            return self.low+(value-self.low) % (self.high-self.low)
        return max(self.low, min(self.high, value))


class Dials(Task):
    """Settings to match with the golden marks, to hold for a while if asked."""

    fields = ("values", "held", "pressed")

    def __init__(self, goal, clue, solution, dials, hold=0., confirm=None, presses=1, product=None, cost=None,
                 count=1, **options):
        super().__init__(goal, clue, solution, **options)
        self.dials, self.hold, self.confirm, self.presses = dials, hold, confirm, presses
        self.product, self.cost, self.count = product, cost or {}, count
        self.values, self.held, self.pressed = [dial.start for dial in dials], 0., 0

    def consoles(self):
        return [dial.cell for dial in self.dials if not dial.model]+([self.confirm] if self.confirm else [])

    def matched(self):
        return all(dial.reached(value) for dial, value in zip(self.dials, self.values))

    def done(self, story):
        return (self.matched() and self.held >= self.hold
                and (self.confirm is None or self.pressed >= self.presses))

    def target(self, story, position):
        wrong = [dial.cell for dial, value in zip(self.dials, self.values) if not dial.reached(value)]
        return closest(position, wrong) if wrong else self.confirm or self.dials[0].cell

    def index(self, position):
        found = [index for index, dial in enumerate(self.dials) if near(position, dial.cell)]
        return min(found, key=lambda index: distance(position, self.dials[index].cell)) if found else None

    def dial(self, story, position):
        index = self.index(position)
        if index is None:
            return None
        dial = self.dials[index]
        labels = {"arrow": TURNS, "symbol": CHOICES}.get(dial.style, LEVELS)
        return dial.name or "Setting", labels

    def turn(self, story, position, choice):
        index = self.index(position)
        if index is None:
            return False
        value = self.dials[index].moved(self.values[index], 1 if choice else -1)
        if value == self.values[index]:
            return False
        self.values[index], self.held = value, 0.
        return True

    def use(self, story, position):
        if self.confirm is None or not near(position, self.confirm) or self.pressed >= self.presses:
            return False
        if not self.matched():
            story.message = "The settings do not match yet."
            return False
        if not story.pay(self.cost):
            return False
        self.pressed += 1
        if self.product:
            story.add(self.product, self.count)
        return True

    def tick(self, story, position, dt):
        if self.hold and self.held < self.hold and self.matched():
            self.held += dt
            return self.held >= self.hold
        return False

    def draw(self, story, brush, position, current):
        for dial, value in zip(self.dials, self.values):
            if dial.model:
                brush.model(dial.model, dial.cell, yaw=math.tau*value/dial.high)
            if current:
                brush.dial(dial, value)
        if current and self.hold and self.matched():
            brush.row(self.dials[0].cell, 2.6, [self.held*5 > self.hold*index for index in range(5)])
        if current and self.confirm:
            brush.row(self.confirm, 1.7, [index < self.pressed for index in range(self.presses)]
                      if self.presses > 1 else [self.matched()])


class Switches(Task):
    """Breakers on one panel, to set like the golden row."""

    fields = ("states",)

    def __init__(self, goal, clue, solution, cell, wanted, **options):
        super().__init__(goal, clue, solution, **options)
        self.cell, self.wanted = cell, list(wanted)
        self.states = [False]*len(wanted)

    def consoles(self):
        return [self.cell]

    def done(self, story):
        return self.states == self.wanted

    def target(self, story, position):
        return self.cell

    def dial(self, story, position):
        return ("Breakers", ("A", "B", "C", "D")[:len(self.states)]) if near(position, self.cell) else None

    def turn(self, story, position, index):
        if not near(position, self.cell) or index >= len(self.states):
            return False
        self.states[index] = not self.states[index]
        return True

    def draw(self, story, brush, position, current):
        if current:
            brush.row(self.cell, 2.1, self.wanted)
            brush.row(self.cell, 1.6, self.states)


class Order(Task):
    """Signs to touch in the order of the golden board. A wrong one starts again."""

    fields = ("count",)

    def __init__(self, goal, clue, solution, spots, order, board, results=None, item=None, **options):
        super().__init__(goal, clue, solution, **options)
        self.spots, self.order, self.board = spots, order, board
        self.results, self.item = results, item
        self.count = 0

    def consoles(self):
        return [cell for cell, _ in self.spots]+[self.board]

    def done(self, story):
        return self.count >= len(self.order)

    def target(self, story, position):
        return self.board

    def use(self, story, position):
        found = [index for index, (cell, _) in enumerate(self.spots) if near(position, cell)]
        if not found or self.done(story):
            return False
        index = min(found, key=lambda index: distance(position, self.spots[index][0]))
        if index != self.order[self.count]:
            if index in self.order[:self.count]:
                return False
            story.message = "It does not fit there."
            self.undo(story)
            self.count = 0
            return True
        self.count += 1
        if self.done(story) and self.item:
            story.add(self.item)
        self.apply(story)
        return True

    def undo(self, story):
        if self.results:
            for step in range(self.count):
                for cell, _ in self.results(step):
                    story.world.restore(cell)

    def apply(self, story):
        if self.results:
            for step in range(self.count):
                for cell, material in self.results(step):
                    story.world.set(cell, material)

    def draw(self, story, brush, position, current):
        if not current:
            return
        for index, (cell, symbol) in enumerate(self.spots):
            if index not in self.order[:self.count]:
                brush.symbol(cell, 1.7, symbol, gold=False)
        middle = (len(self.order)-1)/2
        for step, index in enumerate(self.order):
            brush.symbol(self.board, 2.1, self.spots[index][1], gold=step >= self.count, side=(step-middle)*.85)


class Choose(Task):
    """Samples to test, then the one which reaches the golden mark to pick."""

    fields = ("tested", "chosen")

    def __init__(self, goal, clue, solution, spots, values, wanted, high, item=None, **options):
        super().__init__(goal, clue, solution, **options)
        self.spots, self.values, self.wanted, self.high, self.item = spots, values, wanted, high, item
        self.tested, self.chosen = [], False

    def consoles(self):
        return self.spots

    def done(self, story):
        return self.chosen

    def target(self, story, position):
        left = [cell for index, cell in enumerate(self.spots) if index not in self.tested]
        return closest(position, left or self.spots)

    def use(self, story, position):
        found = [index for index, cell in enumerate(self.spots) if near(position, cell)]
        if not found or self.chosen:
            return False
        index = min(found, key=lambda index: distance(position, self.spots[index]))
        if index not in self.tested:
            self.tested.append(index)
            return True
        if len(self.tested) < len(self.spots):
            story.message = "Test the others first."
            return False
        if self.values[index] != self.wanted:
            story.message = "It does not reach the golden mark."
            return False
        self.chosen = True
        if self.item:
            story.add(self.item)
        return True

    def draw(self, story, brush, position, current):
        if current:
            for index, cell in enumerate(self.spots):
                brush.gauge(cell, self.values[index] if index in self.tested else 0, self.wanted, self.high)


class Locate(Task):
    """A hidden point where the circles of the measures cross."""

    fields = ("found",)
    guided = False

    def __init__(self, goal, clue, solution, point, measures, **options):
        super().__init__(goal, clue, solution, **options)
        self.point, self.measures = point, measures
        self.found = False

    def done(self, story):
        return self.found

    def target(self, story, position):
        return self.point

    def use(self, story, position):
        if distance(position, self.point) > 1.8:
            story.message = "The circles do not cross here."
            return False
        self.found = True
        return True

    def draw(self, story, brush, position, current):
        if current:
            circles(brush, self.point, self.measures)


def circles(brush, point, measures):
    """One circle for each measure, through the hidden point."""
    for cell in measures:
        brush.circle(cell, math.dist((cell[0], cell[2]), (point[0], point[2])))


class Hold(Task):
    """A machine to start, which must run for a while, then to confirm if asked."""

    fields = ("started", "held", "confirmed")

    def __init__(self, goal, clue, solution, cell, seconds, confirm=False, lamps=5, desk=True, **options):
        super().__init__(goal, clue, solution, **options)
        self.cell, self.seconds, self.confirm, self.lamps, self.desk = cell, seconds, confirm, lamps, desk
        self.started, self.held, self.confirmed = False, 0., False

    def place(self, story):
        return self.cell(story) if callable(self.cell) else self.cell

    def consoles(self):
        return [self.cell] if self.desk and not callable(self.cell) else []

    def done(self, story):
        return self.held >= self.seconds and (self.confirmed or not self.confirm)

    def target(self, story, position):
        return self.place(story)

    def use(self, story, position):
        if not near(position, self.place(story)):
            return False
        if not self.started:
            self.started = True
            return True
        if self.held < self.seconds:
            story.message = "Wait for the steady lamps."
            return False
        if self.confirm and not self.confirmed:
            self.confirmed = True
            return True
        return False

    def tick(self, story, position, dt):
        if self.started and self.held < self.seconds:
            self.held += dt
            return self.held >= self.seconds
        return False

    def draw(self, story, brush, position, current):
        if current:
            lit = self.lamps*self.held/self.seconds if self.started else 0
            brush.row(self.place(story), 1.7, [index+1 <= lit+.001 for index in range(self.lamps)])


class Tend(Task):
    """Supplies which run down: growth goes on while each one stays above its golden mark."""

    fields = ("grown", "levels")
    MARK = 40

    def __init__(self, goal, clue, solution, machines, seconds, plants=(), kind="sprout", **options):
        super().__init__(goal, clue, solution, **options)
        self.machines, self.seconds, self.plants, self.kind = machines, seconds, plants, kind
        self.grown, self.levels = 0., [float(20+10*index) for index in range(len(machines))]

    def consoles(self):
        return [cell for cell, _, _ in self.machines]

    def done(self, story):
        return self.grown >= self.seconds

    def low(self):
        return [index for index, level in enumerate(self.levels) if level < self.MARK]

    def target(self, story, position):
        low = self.low() or [min(range(len(self.levels)), key=lambda index: self.levels[index])]
        return closest(position, [self.machines[index][0] for index in low])

    def use(self, story, position):
        found = [index for index, machine in enumerate(self.machines) if near(position, machine[0])]
        if not found:
            return False
        index = min(found, key=lambda index: distance(position, self.machines[index][0]))
        if self.levels[index] > 95:
            return False
        self.levels[index] = 100.
        return True

    def tick(self, story, position, dt):
        # Nothing runs down while the player is away.
        if self.done(story) or distance(position, self.machines[0][0]) > 40:
            return False
        if not self.low():
            self.grown += dt
        self.levels = [max(0., level-rate*dt) for level, (_, _, rate) in zip(self.levels, self.machines)]
        return self.done(story)

    def draw(self, story, brush, position, current):
        if current:
            for (cell, symbol, _), level in zip(self.machines, self.levels):
                brush.gauge(cell, level, self.MARK, 100)
                brush.symbol(cell, 2.9, symbol, gold=level < self.MARK)
        plants = self.plants(story) if callable(self.plants) else self.plants
        for cell in plants:
            brush.plant(self.kind, cell, min(1., self.grown/self.seconds))


class Route(Task):
    """Beacons to pass, on foot, in the rover or with the drone."""

    fields = ("passed",)

    def __init__(self, goal, clue, solution, points, vehicle=None, start=None, relay=None, dangers=(),
                 reach=3.2, **options):
        super().__init__(goal, clue, solution, **options)
        self.points, self.vehicle, self.start, self.relay = points, vehicle, start, relay
        self.dangers, self.reach = dangers, reach
        self.passed = 0

    def consoles(self):
        return [self.start] if self.start else []

    def done(self, story):
        return self.passed >= len(self.points)

    def target(self, story, position):
        if self.vehicle == "drone" and story.drone is None:
            return self.start
        if self.vehicle == "rover" and not story.driving and story.rover:
            return [math.floor(value) for value in story.rover[:3]]
        return self.points[min(self.passed, len(self.points)-1)]

    def use(self, story, position):
        if self.vehicle == "drone" and story.drone is None and near(position, self.start):
            x, y, z = self.start if not self.passed else self.points[self.passed-1]
            story.drone = [x+.5, y+3., z+.5]
            return True
        if self.relay == self.passed and near(position, self.points[self.relay], self.reach+1):
            story.charge = 100.
            self.passed += 1
            return True
        return False

    def tick(self, story, position, dt):
        if self.done(story):
            return False
        place = position
        if self.vehicle == "drone":
            if story.drone is None:
                return False
            place = story.drone
            for x, y, z, radius in self.dangers:
                if math.hypot(place[0]-x-.5, place[2]-z-.5) < radius:
                    back = self.points[self.passed-1] if self.passed else self.start
                    story.drone = [back[0]+.5, back[1]+3., back[2]+.5]
                    story.message = "Interference! The drone returns to its last beacon."
                    return False
        elif self.vehicle == "rover" and not story.driving:
            return False
        x, y, z = self.points[self.passed]
        if self.relay == self.passed:
            return False
        if math.dist(place, (x+.5, y, z+.5)) < self.reach+(1.2 if self.vehicle else 0):
            self.passed += 1
            if self.done(story):
                story.drone = None
            return True
        return False

    def draw(self, story, brush, position, current):
        if not current:
            return
        for index, cell in enumerate(self.points):
            brush.beacon(cell, index >= self.passed, index == self.passed, self.vehicle == "drone")
        if self.relay is not None and self.passed <= self.relay:
            brush.symbol(self.points[self.relay], 3.2, "bolt", gold=self.passed == self.relay)
        for danger in self.dangers:
            brush.danger(danger)
