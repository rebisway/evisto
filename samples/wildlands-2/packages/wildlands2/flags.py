"""Flags raised on the sites whose mission is complete, and the ball of the first one.

They are soft bodies of the physics: the wind lifts the cloth, the player pushes the ball.
"""

import math

from .bodies import FLUIDS
from .bodies import WORLD as BODIES
from .finale import cuboid
from .progress import VALLEY, finished
from .surroundings import upload
from .voxels import FRAME
from .world import COPPER, LIT

WORLD = "wildlands2 flags"
POLE, WIDTH, DROP = 5.4, 2., 1.25
NEAR, FAR, MOST = 45., 60., 3        # distances at which a cloth hangs and goes, and how many at once
COLORS = ("#c8443c", "#2f7fa8", "#d9932b", "#4f8f4a", "#8a5bb0", "#2f9a8c", "#c2607c", "#b8a13a", "#4a62b8", "#a85a30")
BALL = "#e2563d"
# Fourth shader parameter of a cloth and of a ball, see hotbar.tool_shader; one more on Orma.
CLOTH, SKIN = -1., -3.


def pole(vertices, valley):
    cuboid(vertices, (0, POLE/2, 0), (.11, POLE, .11), COPPER if valley else FRAME)
    cuboid(vertices, (0, .1, 0), (.5, .2, .5), COPPER if valley else FRAME)
    cuboid(vertices, (0, POLE+.08, 0), (.22, .22, .22), LIT)


def clear(campaign, x, y, z):
    """Whether a flag can stand on a cell: level ground, open sky, and room around."""
    if campaign.block(x, y-1, z) in FLUIDS or any(campaign.block(x, level, z) not in FLUIDS for level in range(y, y+18)):
        return False
    return all(campaign.block(x+i, level, z+k) in FLUIDS for i in range(-2, 5) for k in range(-2, 5) for level in (y, y+2, y+4))


def stand(campaign, x, y, z, least):
    """Closest free place around a cell, at a distance of `least` cells or more."""
    ring = sorted((math.hypot(i, k), i, k) for i in range(-24, 25, 2) for k in range(-24, 25, 2))
    for away, i, k in ring:
        if away >= least:
            for level in (y, y+1, y-1):
                if clear(campaign, x+i, level, z+k):
                    return x+i, level, z+k
    return None


class Flags:
    def __init__(self):
        self.places = {}             # number of the site -> cell of the pole, or None
        self.hung = set()            # sites whose cloth is in the world
        self.ready = False

    def release(self, ui):
        if self.ready:
            ui.physics_remove(WORLD)
        self.hung.clear()
        self.ready = False

    @staticmethod
    def sites(session):
        """Sites already completed: number and cell to stand near."""
        campaign = session.campaign
        if hasattr(campaign, "districts"):
            for index, (name, _, _) in enumerate(VALLEY):
                district = campaign.districts[name]
                if finished(name, district.quest):
                    x, y, z = district.position((district.width//2, 1, -3))
                    yield index, (x, y, z), 4
        else:
            story = session.world
            for index, mission in enumerate(story.missions[:story.index]):
                yield index, (mission.site[0], campaign.height(*mission.site)+1, mission.site[1]), 12

    def cells(self, session):
        found = {}
        for index, cell, least in self.sites(session):
            place = self.places.get(index)
            if index not in self.places or place and session.campaign.block(*place) not in FLUIDS:
                place = self.places[index] = stand(session.campaign, *cell, least)
            if place:
                found[index] = place
        return found

    def draws(self, ui, session, center):
        """Poles, cloths and ball around a point."""
        valley, cells = hasattr(session.campaign, "districts"), self.cells(session)
        meshes, bodies, result = session.finale_meshes, session.motion.bodies, []

        def away(index):
            x, _, z = cells[index]
            return math.hypot(x-center[0], z-center[2])

        # The first flag has a ball at its foot.
        first = min(cells, default=None)
        bodies.home = None if first is None else tuple(a+b for a, b in zip(cells[first], (2.5, .6, 1.5)))
        near = sorted((index for index in cells if away(index) < FAR), key=away)
        wanted = {index for index in near[:MOST] if away(index) < NEAR or index in self.hung}
        if wanted and not self.ready:
            ui.physics_remove(WORLD)         # left by the previous session
        elif not wanted and self.ready:
            self.release(ui)
        if wanted:
            if ui.physics_world(WORLD, bodies=16):
                self.hung.clear()
            self.ready = True
            for index in self.hung-wanted:
                ui.physics_remove(WORLD, f"flag {index}")
            for index in wanted-self.hung:
                x, y, z = cells[index]
                ui.physics_cloth(WORLD, f"flag {index}", WIDTH, DROP, (x+.56+WIDTH/2, y+POLE-.1-DROP/2, z+.5),
                                 pins="left", mass=.3, grid=(17, 11))
            self.hung = set(wanted)
            clock = ui.time()
            gust = 5+1.6*math.sin(clock*1.9)+1.1*math.sin(clock*4.7)
            ui.physics_wind(WORLD, (gust, .4*math.sin(clock*2.3), 1.6*math.sin(clock*.8)))
        for index in near:
            x, y, z = cells[index]
            at = x+.5, y, z+.5
            light = session.light(at) if hasattr(session, "light") else (0, 0, 0, 1.)
            result.append({"mesh": upload(ui, meshes, ("flag pole",), lambda vertices: pole(vertices, valley)), "at": at,
                           "params": (*(a-b for a, b in zip(center, at)), light[3])})
        kind = 0 if valley else -1
        for index in self.hung:
            result.append({"soft": f"{WORLD}/flag {index}", "color": COLORS[index % len(COLORS)],
                           "params": (*center, CLOTH+kind)})
        if bodies.ball:
            result.append({"soft": f"{BODIES}/ball", "color": BALL, "params": (*center, SKIN+kind)})
        return result

    def loudness(self, session):
        """Of the closest cloth, from 0 to 1."""
        places = [self.places[index] for index in self.hung if self.places.get(index)]
        return max((1-math.dist(place, session.position)/16 for place in places), default=0.)
