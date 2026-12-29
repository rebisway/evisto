"""Mechanisms driven by crates of different weights: drawbridge, lift, balance and mast.

A rig holds the state kept in the save. bodies.py moves the crates and the mechanism with the physics,
rig_models.py gives their look.
"""

import math

from .tasks import Task, closest, distance

HOLD = 2.5                   # seconds in place before the mechanism locks
REACH = 1.9                  # distance at which a crate is sent back
RAISED, UPRIGHT = 1.15, math.pi/2      # angles of the closed deck and of the mast, in radians
HOVER, TOP = 3., 5.5         # heights of the lift platform: balanced, and pulled too hard
SENT_BACK = "Press E / Y near a crate to send it back to its place."


class Mechanism:
    """Moving part: its box, its joint, and the place of the joint for a load. Lengths from the foot of the rig."""

    def __init__(self, size, center, joint, at, axis, limits):
        self.size, self.center = size, center
        self.joint, self.at, self.axis, self.limits = joint, at, axis, limits


KINDS = {
    "bridge": Mechanism((1.96, .3, 5.66), (0, -.16, 3.), "hinge", (0, -.16, 0), (1, 0, 0), (-1.3, 0)),
    "lift": Mechanism((1.9, .2, 1.9), (0, .12, 0), "slider", (0, .12, 0), (0, 1, 0), (0, TOP+.3)),
    "balance": Mechanism((6.4, .22, .3), (0, 3.4, 0), "hinge", (0, 3.4, 0), (0, 0, 1), (-.5, .5)),
    "mast": Mechanism((6.8, .34, .34), (3.6, .34, 0), "hinge", (0, .34, 0), (0, 0, 1), (0, UPRIGHT+.1)),
}


class Rig:
    """Crates to bring on plates. A plate multiplies the weight it bears by its arm."""

    def __init__(self, name, kind, foot, crates, plates, goal, count=1, marked=True):
        """`crates` holds (cell, weight) and `plates` (cell, arm); `count` crates at least must be loaded."""
        self.name, self.kind, self.foot = name, kind, foot
        self.crates, self.weights = [cell for cell, _ in crates], [weight for _, weight in crates]
        self.plates, self.arms = [cell for cell, _ in plates], [arm for _, arm in plates]
        self.goal, self.count, self.marked = goal, count, marked
        self.shift = 0, 0, 0             # from these cells to the ones of the world
        self.loads = [-1]*len(crates)    # plate under each crate
        self.held = 0.
        self.changed = False
        self.spots = {}                  # crate -> its present place, given by the physics
        self.recalled = set()            # crates to send back

    def save(self):
        return self.loads[:]

    def load(self, loads):
        """Read a save, unless it comes from an older objective."""
        if (isinstance(loads, list) and len(loads) == len(self.loads)
                and all(isinstance(plate, int) and -1 <= plate < len(self.plates) for plate in loads)):
            self.loads = loads[:]

    def total(self):
        return sum(weight*self.arms[plate] for weight, plate in zip(self.weights, self.loads) if plate >= 0)

    def matched(self):
        return self.total() == self.goal and sum(plate >= 0 for plate in self.loads) >= self.count

    @property
    def locked(self):
        return self.held >= HOLD

    def pose(self):
        """Place of the joint asked by the load."""
        total = self.total()
        if self.kind == "bridge":
            return -RAISED*(1-min(1., total/self.goal))
        if self.kind == "lift":
            return min(TOP, HOVER*total/self.goal)
        if self.kind == "balance":
            return -max(-.35, min(.35, total*.07))
        return .1+(UPRIGHT-.1)*min(1., total/self.goal)**3

    def put(self, crate, plate):
        """A crate reaches a plate, or leaves it with -1."""
        if self.loads[crate] != plate:
            self.loads[crate], self.held, self.changed = plate, 0., True

    def take(self, position):
        """Send the closest crate back to its place."""
        away = [(distance(position, (at[0]-.5, at[1], at[2]-.5)), crate) for crate, at in self.spots.items()
                if abs(at[1]-position[1]) < 2.5
                and (self.loads[crate] >= 0 or distance(at, self.crates[crate]) > .6)]
        if not away or min(away)[0] > REACH:
            return False
        crate = min(away)[1]
        self.recalled.add(crate)
        self.put(crate, -1)
        return True

    def target(self, position):
        free = [cell for index, cell in enumerate(self.plates) if index not in self.loads]
        return closest(position, free or self.plates)

    def tick(self, dt):
        """Return True when the state must be saved."""
        changed, self.changed = self.changed, False
        if self.matched() and not self.locked:
            self.held += dt
            changed = changed or self.locked
        return changed


class Loads(Task):
    """A mechanism to set with crates of different weights."""

    advice = "Push the crates onto the plates"

    def __init__(self, goal, clue, solution, rig, results=None, **options):
        super().__init__(goal, clue, solution, **options)
        self.rig, self.results = rig, results

    def save(self):
        return [self.rig.save()]

    def load(self, values):
        self.rig.load(values[0] if values else None)

    def done(self, story):
        return self.rig.locked

    def target(self, story, position):
        return self.rig.target(position)

    def use(self, story, position):
        return self.rig.take(position)

    def apply(self, story):
        if self.results and (self.rig.locked or story.current is not self):
            for cell, material in self.results():
                story.world.set(cell, material)

    def tick(self, story, position, dt):
        loaded = max(self.rig.loads) >= 0
        changed = self.rig.tick(dt)
        if changed:
            story.message = SENT_BACK if loaded and not self.rig.matched() else ""
            self.apply(story)
        return changed
