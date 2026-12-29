"""People who stroll around their homes, on the ground the player can walk on."""

import math
import random

PACE = 1.15                  # blocks per second
AWAKE = 60.                  # they stand still further away from the player


class Walker:
    def __init__(self, index, home):
        self.index, self.home = index, home
        self.at = self.floor = home
        self.random = random.Random(index*7+1)
        self.heading = self.goal = self.random.uniform(0, math.tau)
        self.wait, self.gait, self.step = self.random.uniform(0, 3), 0., 0.
        self.walked = 0.

    @property
    def yaw(self):
        return self.heading+math.pi              # the model faces the other way

    def update(self, campaign, radius, dt):
        self.heading += max(-4*dt, min(4*dt, math.remainder(self.goal-self.heading, math.tau)))
        self.wait -= dt
        self.gait = self.step = 0.
        if self.wait > 0:
            return
        x, y, z = self.floor
        a, b = x+math.sin(self.heading)*PACE*dt, z+math.cos(self.heading)*PACE*dt
        height = campaign.walk(a, y, b)
        back = math.atan2(self.home[0]-x, self.home[2]-z)
        outside = math.hypot(a-self.home[0], b-self.home[2]) > radius
        if height is None or outside and abs(math.remainder(self.heading-back, math.tau)) > 1.6:
            # Turn round, after a short stop now and then.
            self.goal = back+self.random.uniform(-1.2, 1.2) if outside else self.heading+self.random.uniform(1.6, 4.6)
            self.wait = .8+(self.random.uniform(1, 4) if self.random.random() < .4 else 0)
            return
        self.floor = a, height, b
        # The steps of the ground are climbed smoothly.
        rise = height-self.at[1]
        self.at = a, self.at[1]+max(-5*dt, min(5*dt, rise)), b
        self.walked += dt
        self.gait = math.sin(self.walked*7.5)*.075
        self.step = math.cos(self.walked*7.5)*.7


class Walkers:
    def __init__(self, campaign, homes, radius):
        self.campaign, self.radius, self.clock = campaign, radius, None
        self.people = []
        for index, home in enumerate(homes):
            place = self.ground(home)
            if place:
                self.people.append(Walker(index, place))

    def ground(self, home):
        """Nearest place to stand on."""
        x, y, z = (math.floor(value) for value in home)
        for a, b in sorted(((a, b) for a in range(-6, 7) for b in range(-6, 7)), key=lambda step: math.hypot(*step)):
            height = self.campaign.walk(x+a+.5, y, z+b+.5)
            if height is not None:
                return x+a+.5, float(height), z+b+.5
        return None

    def near(self, center, reach):
        return [person for person in self.people
                if math.hypot(person.at[0]-center[0], person.at[2]-center[2]) < reach]

    def update(self, clock, position):
        dt = min(.05, max(0., clock-self.clock)) if self.clock is not None else 0.
        self.clock = clock
        for person in self.near(position, AWAKE):
            person.update(self.campaign, self.radius, dt)
