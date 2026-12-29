"""Animations found by comparing the world with that of the previous frame."""

import math

from .awakening import Awakening
from .campaign import DEPTHS, FORGE, GRID, ARCHIVES, OBSERVATORY, SANCTUARY, VILLAGE
from .finale import cuboid, ease
from .glyphs import gear
from .surroundings import upload
from .valley_decor import CASCADE, FOAM
from .voxels import DOOR, FLUID
from .walkers import Walkers
from .workshop import inventory
from .world import ACTIVE, COPPER, FACES, IRON, LIT, PLANK, WATER

FLUIDS = {None, WATER, CASCADE, FOAM, FLUID, DOOR}
GATHER, SINK, BURST = .5, 1.6, .7       # seconds of each effect
MOST = 14                               # blocks of one change which are animated
REACH = 6.
INHABITANTS = ((VILLAGE, (16, 1, 12)), (VILLAGE, (14, 1, 20)), (VILLAGE, (20, 1, 17)), (FORGE, (16, 1, 9)),
               (FORGE, (14, 1, 16)))


def groups(cells):
    """Cells which touch each other, put together."""
    left = set(cells)
    while left:
        found, front = [], [left.pop()]
        while front:
            cell = front.pop()
            found.append(cell)
            for step, _ in FACES:
                other = tuple(a+b for a, b in zip(cell, step))
                if other in left:
                    left.remove(other)
                    front.append(other)
        yield found


class Motion:
    def __init__(self):
        self.owner = self.blocks = self.items = self.task = None
        self.effects = []        # (kind, start, data)
        self.last = None
        self.crowds = {}

    def look(self, session):
        """Owner of the blocks, the blocks which can change, and the place of their origin."""
        world, campaign = session.world, session.campaign
        if world is campaign:                    # tutorial and free mode
            return world, world.edits if hasattr(world, "edits") else world.blocks, (0, 0, 0)
        if not hasattr(campaign, "districts"):   # expeditions
            return world, campaign.changes, (0, 0, 0)
        district = next((entry for entry in campaign.districts.values() if entry.quest is world), None)
        blocks = world.blocks
        if isinstance(world, Awakening) and world.shelter.cells:
            blocks = {**blocks, **dict.fromkeys(world.shelter.cells, PLANK)}
        return world, blocks, tuple(district.position((0, 0, 0)))

    def compare(self, session, clock):
        owner, blocks, origin = self.look(session)
        items = {} if owner is session.campaign else inventory(owner)
        former, stock = self.blocks, self.items
        if owner is not self.owner:
            self.owner, former = owner, None
        if former is None or former != blocks:
            self.blocks = dict(blocks)
        self.items = items
        task, self.task = self.task, getattr(owner, "current", None)
        if former is None:
            return
        taken = former is not self.blocks and self.changed(session, former, origin, clock)
        gains = [] if taken else [name for name, count in items.items() if count > stock.get(name, 0)]
        for index, name in enumerate(gains[:3]):
            self.effects.append(("item", clock+index*.14, (name, self.source(session, task))))

    @staticmethod
    def source(session, task):
        """Where an item comes from: the place just used, else in front of the player."""
        x, y, z = session.position
        cells = []
        if hasattr(task, "hits"):
            cells = [*task.cells(session.world), *([task.station] if task.station else [])]
        near = min(cells, key=lambda cell: math.dist(cell, (x-.5, y, z-.5)), default=None)
        if near and math.dist(near, (x-.5, y, z-.5)) < REACH:
            return near[0]+.5, near[1]+.6, near[2]+.5
        return x+math.sin(session.yaw)*1.5, y+.5, z+math.cos(session.yaw)*1.5

    def changed(self, session, former, origin, clock):
        """Start the effects of the blocks which differ. Return whether some went to the player."""
        now, removed, burst, taken = self.blocks, {}, [], False
        gate = tuple(self.owner.steps[-1]["cell"]) if isinstance(self.owner, Awakening) else None
        for cell in {cell for cell, _ in former.items() ^ now.items()}:
            old, new = former.get(cell), now.get(cell)
            if cell not in former and new is None and session.world is session.campaign:
                old = super(type(self.owner), self.owner).block(*cell)     # terrain dug in free mode
            place = tuple(a+b for a, b in zip(cell, origin))
            if new is None:
                if old not in FLUIDS and cell != gate:
                    removed[place] = old
            elif new not in FLUIDS and (old is None or new == LIT or old == ACTIVE):
                burst.append((place, LIT if old is not None else new))
        x, y, z = session.position

        def away(cell):
            return math.dist(cell, (x-.5, y, z-.5))

        for cells in groups(removed):
            if len(cells) > 1:
                cells = sorted(cells, key=away)[:MOST*2]
                self.effects.append(("sink", clock, [(cell, removed[cell]) for cell in cells]))
            elif away(cells[0]) < REACH:
                self.effects.append(("block", clock, (removed[cells[0]], tuple(value+.5 for value in cells[0]))))
                taken = True
        for place, material in sorted(burst, key=lambda entry: away(entry[0]))[:MOST]:
            self.effects.append(("burst", clock, (place, material)))
        return taken

    def draws(self, ui, session, params=None):
        """Draws of the running effects. `params` gives the shader parameters of a place."""
        clock, meshes = ui.time(), session.finale_meshes
        self.compare(session, clock)
        result = []
        x, y, z = session.position
        chest = x+math.sin(session.yaw)*.35, y+.95, z+math.cos(session.yaw)*.35

        def block(material):
            return upload(ui, meshes, ("block", material),
                          lambda vertices: cuboid(vertices, (0, 0, 0), (1, 1, 1), material))

        def show(mesh, at, scale, turn=(0, 0, 0)):
            result.append({"mesh": mesh, "at": tuple(at), "scale": scale, "turn": turn})

        for effect in self.effects[:]:
            kind, start, data = effect
            age = clock-start
            if age < 0:
                continue
            if age > {"sink": SINK, "burst": BURST}.get(kind, GATHER):
                self.effects.remove(effect)
            elif kind in ("block", "item"):
                share = (age/GATHER)**1.6
                at = [a+(b-a)*share for a, b in zip(data[1], chest)]
                at[1] += .6*math.sin(math.pi*share)
                mesh = block(data[0]) if kind == "block" else session.hotbar.mesh(ui, data[0])
                show(mesh, at, (.5 if kind == "block" else .42)*(1-.8*share), (share*.8, share*.3, 0))
            elif kind == "sink":
                heights = [cell[1] for cell, _ in data]
                down = ease(age/SINK)*(max(heights)-min(heights)+1.05)
                for (a, b, c), material in data:
                    # A little smaller than the cell: no flicker against the frame of the door.
                    show(block(material), (a+.5, b+.5-down, c+.5), .998)
            else:
                (a, b, c), material = data
                for index in range(7):
                    angle, speed = index*math.tau/7+a+c, 1.1+index*37 % 5*.22
                    show(block(material), (a+.5+math.cos(angle)*(.5+speed*age),
                                           b+.75+(1.5+index % 3*.5)*age-4.6*age*age,
                                           c+.5+math.sin(angle)*(.5+speed*age)),
                         .13*(1-age/BURST)+.01, (age+index*.1, age*.7, 0))
        if params:
            for draw in result:
                draw["params"] = params(draw["at"])
        return result

    def crowd(self, ui, key, session, homes, radius=8.):
        """People who stroll around their homes."""
        if key not in self.crowds:
            self.crowds[key] = Walkers(session.campaign, homes, radius)
        crowd = self.crowds[key]
        crowd.update(ui.time(), session.position)
        return crowd


def valley_motion(ui, session, center, light, underground=False):
    """Effects, machines and inhabitants of the valley around a point."""
    meshes = session.finale_meshes

    def params(at):
        return (*(a-b for a, b in zip(center, at)), light)

    draws = session.motion.draws(ui, session, params=params)
    machines(ui, session, center, draws, underground)
    if session.campaign.districts[SANCTUARY].quest.stage >= 10 and not underground:
        homes = [session.campaign.districts[name].position(cell) for name, cell in INHABITANTS]
        gate = session.campaign.districts[SANCTUARY].position(
            session.campaign.districts[SANCTUARY].quest.layout["portal"])
        homes += [(gate[0]+x, gate[1], gate[2]-4) for x in (-3, -1, 1, 3)]
        for person in session.motion.crowd(ui, "valley", session, homes).near(center, 48):
            draws.extend(meshes.person(ui, person.at, person.gait, 0., person.index % 3, person.yaw))
    for draw in draws:
        if not draw.get("glow"):
            draw.setdefault("params", params(draw["at"]))
    return draws


def machines(ui, session, center, draws, underground):
    """Moving parts of the machines the player has started."""
    clock, meshes = ui.time(), session.finale_meshes

    def close(name):
        district = session.campaign.districts[name]
        x, _, z = district.position((district.width/2, 0, district.depth/2))
        return district if math.hypot(x-center[0], z-center[2]) < 60 else None

    def show(name, at, scale=1., turn=(0, 0, 0)):
        draws.append(meshes.instance(ui, name, at, scale, turn))

    forge = close(FORGE)
    if forge and forge.quest.stage >= 5:
        x, y, z = forge.quest.stations["kiln"]
        for index in range(7):                   # embers
            rise = (clock*.45+index*.143) % 1.
            at = (x+.5+math.sin(index*2.4+rise*5)*.35, y+1.+rise*2.6, z+.5+math.cos(index*1.7+rise*4)*.35)
            show("crystal", forge.position(at), .09*(1-rise)+.01, (rise, rise*2, 0))
    if forge and forge.quest.stage >= 9:
        x, y, z = forge.quest.stations["console"]
        for side, material, teeth in ((-.6, COPPER, 12), (.6, IRON, 12)):
            mesh = upload(ui, meshes, ("machine gear", teeth, material), lambda vertices: [
                cuboid(vertices, *part) for part in gear(teeth, material)])
            draws.append({"mesh": mesh, "at": forge.position((x+.5+side, y+1.75, z+.5)), "scale": 1.05,
                          "turn": (0, 0, (clock*.09*(1 if side > 0 else -1)+(0 if side > 0 else .5/teeth)) % 1.)})
    grid = close(GRID)
    if grid and grid.quest.online:
        for index, (x, y, z) in enumerate(grid.quest.layout["relays"]):
            show("ring", grid.position((x+.5, y+7.+math.sin(clock*1.3+index)*.12, z+.5)), .42,
                 ((clock*.2+index*.2) % 1., 0, 0))
    observatory = close(OBSERVATORY)
    if observatory and observatory.quest.stage >= 10:
        show("ring", observatory.position((16.5, 13.4, 20.5)), 2.1, ((clock*.03) % 1., .25, 0))
    depths = close(DEPTHS)
    if depths and underground and depths.quest.stage >= 9:
        x, y, z = depths.quest.layout["generator"]
        show("crystal", depths.position((x+.5, y+1.7+math.sin(clock*1.7)*.12, z+.5)), .42, ((clock*.35) % 1., .12, .12))
    archives = close(ARCHIVES)
    if archives and archives.quest.stage >= 4:
        x, y, z = archives.quest.layout["projector"]
        show("crystal", archives.position((x+.5, y+1.7+math.sin(clock*1.7)*.12, z+.5)), .34, ((clock*.3) % 1., .12, .12))
    sanctuary = close(SANCTUARY)
    if sanctuary and sanctuary.quest.stage >= 10:
        for index, (x, _, z) in enumerate(sanctuary.quest.layout["rings"]):
            show("ring", sanctuary.position((x+.5, 32.6, z+.5)), 1.12, ((clock*.05+index*.33) % 1., 0, 0))
