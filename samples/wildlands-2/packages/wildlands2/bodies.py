"""Objects moved by the physics of Evisto: debris of the blocks, crates to push and mechanisms.

The player still walks on the grid of blocks: a low cylinder follows it and pushes the bodies.
"""

from array import array
import math

from .finale import cuboid
from .rig_models import crate, fixed, moving, pan, ropes
from .rigs import KINDS
from .secrets import CRATE
from .surroundings import upload
from .valley_decor import CASCADE, FOAM
from .voxels import BRONZE, DOOR, FLUID, FRAME
from .world import COPPER, LIT, STONE, WATER

WORLD = "wildlands2"
FLUIDS = {None, WATER, CASCADE, FOAM, FLUID, DOOR}
TILE, BAND = 8, 4            # columns on the side of a piece of ground, step of its height
BELOW, ABOVE = 3, 9          # levels kept under and over its base
NEAR, FAR = 26., 38.         # distances at which crates appear and go
STRAY = 14.                  # a crate pushed further goes back to its place
CATCH = .45                  # distance at which a plate holds a crate
SUNK = 1.5                   # a crate which falls lower goes back too
PACE = {"hinge": 1.1, "slider": 2.5}      # radians or metres per second
LINK = .3                    # length between two links of a chain
BALL, ROLL = .45, .8         # radius of the ball, and how fast it slows down
DEBRIS, LASTING, FADING = 7, 5., .8
SIDES = (
    ((1, 0, 0), ((1, 0, 0), (1, 1, 0), (1, 1, 1), (1, 0, 1))),
    ((-1, 0, 0), ((0, 0, 1), (0, 1, 1), (0, 1, 0), (0, 0, 0))),
    ((0, 1, 0), ((0, 1, 1), (1, 1, 1), (1, 1, 0), (0, 1, 0))),
    ((0, -1, 0), ((0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1))),
    ((0, 0, 1), ((0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1))),
    ((0, 0, -1), ((1, 0, 0), (0, 0, 0), (0, 1, 0), (1, 1, 0))),
)


def surface(block, tile):
    """Points of the triangles between the solid blocks of a tile and the air."""
    a, b, band = tile
    x0, z0, low, high = a*TILE, b*TILE, band*BAND-BELOW, band*BAND+ABOVE
    solid = {(x, y, z) for x in range(x0-1, x0+TILE+1) for z in range(z0-1, z0+TILE+1)
             for y in range(low, high+1) if block(x, y, z) not in FLUIDS}
    points = array("f")
    for x, y, z in solid:
        if not (x0 <= x < x0+TILE and z0 <= z < z0+TILE):
            continue
        for (i, j, k), corners in SIDES:
            if (x+i, y+j, z+k) in solid or not low <= y+j <= high:
                continue
            for index in (0, 1, 2, 0, 2, 3):
                u, v, w = corners[index]
                points.extend((x+u, y+v, z+w))
    return points


def plate(vertices, valley, lit):
    cuboid(vertices, (0, .03, 0), (1.3, .06, 1.3), STONE if valley else BRONZE)
    cuboid(vertices, (0, .07, 0), (.9, .04, .9), LIT if lit else COPPER if valley else FRAME)


def rest(cell):
    """Middle of a crate which stands in a cell."""
    return cell[0]+.5, cell[1]+CRATE/2+.01, cell[2]+.5


class Bodies:
    def __init__(self):
        self.ready = False
        self.home = None                     # place of the ball, see flags.py
        self.heard = []                      # sounds to play: (name, loudness)
        self.clear()

    def clear(self):
        self.tiles = {}          # (a, b, band) -> whether it holds something
        self.debris = []         # (group, start, material)
        self.serial = 0
        self.player = None
        self.caches = {}         # index of the secret -> number of crates
        self.rig, self.aim = None, 0.        # mechanism in the world, place asked to its motor
        self.value = None                    # place of its joint at the previous frame
        self.moving = self.sliding = 0.      # speed of the mechanism, and of the fastest crate
        self.ball, self.rolling = False, (0., 0., 0.)

    def open(self, ui):
        """The world, made again after a change of session or of script."""
        if not self.ready:
            ui.physics_remove(WORLD)         # left by the previous session
        if ui.physics_world(WORLD, bodies=512) or not self.ready:
            self.clear()
            self.ready = True

    def ground(self, ui, session, x, y, z):
        """Give a body the blocks around it."""
        band = math.floor(y)//BAND
        for a in {math.floor(x-1.5)//TILE, math.floor(x+1.5)//TILE}:
            for b in {math.floor(z-1.5)//TILE, math.floor(z+1.5)//TILE}:
                tile = a, b, band
                if tile not in self.tiles:
                    points = surface(session.campaign.block, tile)
                    self.tiles[tile] = bool(points)
                    if points:
                        ui.physics_spawn(WORLD, f"ground {tile}", ("mesh", points), [(0, 0, 0)],
                                         motion="static", friction=.8)

    def changed(self, ui, cells):
        """Forget the ground where blocks have changed."""
        touched = {((x+i)//TILE, (z+k)//TILE) for x, _, z in cells for i in (-1, 0, 1) for k in (-1, 0, 1)}
        for tile in [tile for tile in self.tiles if tile[:2] in touched]:
            if self.tiles.pop(tile):
                ui.physics_remove(WORLD, f"ground {tile}")

    def burst(self, ui, place, material, clock):
        """Pieces thrown out of a cell."""
        self.open(ui)
        a, b, c = place
        self.serial += 1
        group, places, speeds = f"debris {self.serial}", [], []
        for index in range(DEBRIS):
            angle, speed = index*math.tau/DEBRIS+a+c, 1.3+index*37 % 5*.3
            ways = math.cos(angle), math.sin(angle)
            out = .62/max(map(abs, ways))        # just outside of the cell
            places.append((a+.5+ways[0]*out, b+.6+index % 3*.12, c+.5+ways[1]*out, .13))
            speeds.append((ways[0]*speed, 1.8+index % 3*.7, ways[1]*speed))
        ui.physics_spawn(WORLD, group, ("box", 1, 1, 1), places, mass=.2, friction=.6, bounce=.3)
        for index, speed in enumerate(speeds):
            ui.physics_set(WORLD, group, index, velocity=speed, spin=(speed[2]*4, index, -speed[0]*4))
        self.debris.append((group, clock, material))

    def follow(self, ui, session):
        """Move the cylinder of the player, which pushes the other bodies."""
        x, y, z = session.position
        at = x, y+.42+session.controls.lift, z
        if self.player is None or math.dist(self.player, at) > 2:        # a jump would throw everything away
            ui.physics_remove(WORLD, "player")
            ui.physics_spawn(WORLD, "player", ("cylinder", .36, .76), [at], motion="kinematic", friction=.2)
        elif at != self.player:
            ui.physics_set(WORLD, "player", at=at)
        self.player = at

    @staticmethod
    def places(ui, group):
        """Bodies of a group, 8 numbers each: place, scale and quaternion."""
        return ui.physics_transforms(WORLD, group) or array("f")

    def cache(self, ui, session, index, secret, clock):
        """Crates of a puzzle. Return the plates which are loaded."""
        journey, group = session.journey, f"crates {index}"
        x, y, z = secret.cell
        away = math.hypot(x-session.position[0], z-session.position[2])
        if index not in self.caches:
            if away > NEAR:
                return None
            self.open(ui)
            self.crates(ui, session, group, secret.crates)
            self.caches[index] = len(secret.crates)
        elif away > FAR:
            ui.physics_remove(WORLD, group)
            del self.caches[index]
            return None
        loaded = {secret.plates[plate] for _, plate, _ in self.push(ui, session, group, secret.crates, secret.plates)
                  if plate >= 0}
        if len(loaded) == len(secret.plates) and index not in journey.opened and index not in journey.found:
            journey.opened.add(index)
            session.event = "success"
            session.world.message = "The plates sink under the weight: something appears between them."
        return loaded

    def crates(self, ui, session, group, cells):
        for a, b, c in cells:
            self.ground(ui, session, a+.5, b, c+.5)
        ui.physics_spawn(WORLD, group, ("box", 1, 1, 1), [(*rest(cell), CRATE) for cell in cells], mass=15, friction=.6)

    def push(self, ui, session, group, homes, plates, recalled=()):
        """Guide the crates of a group. Yield (number, plate under it or -1, place) for each one."""
        def still(number, cell):
            ui.physics_set(WORLD, group, number, at=rest(cell), turn=(0, 0, 0, 1), velocity=(0, 0, 0), spin=(0, 0, 0))

        for number, home in enumerate(homes):
            body = ui.physics_body(WORLD, group, number)
            if not body:
                continue
            at = body["at"]
            cell = tuple(math.floor(value) for value in at)
            if (number in recalled or math.dist(at, home) > STRAY or at[1] < home[1]-SUNK
                    or session.campaign.block(*cell) not in FLUIDS):
                still(number, home)
                yield number, -1, rest(home)
                continue
            self.ground(ui, session, *at)
            plate = next((index for index, spot in enumerate(plates) if abs(at[1]-spot[1]) < 1
                          and math.hypot(at[0]-spot[0]-.5, at[2]-spot[2]-.5) < CATCH), -1)
            if plate >= 0:                   # the plate holds it
                still(number, plates[plate])
            elif body["active"]:             # it slides without turning, and stops with the player
                vx, vy, vz = body["velocity"]
                self.sliding = max(self.sliding, math.hypot(vx, vz))
                ui.physics_set(WORLD, group, number, turn=(0, 0, 0, 1), velocity=(vx*.4, vy, vz*.4), spin=(0, 0, 0))
            yield number, plate, at

    def drop(self, ui):
        """Take the mechanism out of the world."""
        for group in ("rig", "rig crates"):
            ui.physics_remove(WORLD, group)
        self.rig = None

    def drive(self, ui, session, rig):
        """Mechanism of the current objective. Return the place of its joint."""
        part, (i, j, k) = KINDS[rig.kind], rig.shift

        def world(cell):
            return cell[0]+i, cell[1]+j, cell[2]+k

        homes, plates = [world(cell) for cell in rig.crates], [world(cell) for cell in rig.plates]
        if self.rig != rig.name:
            self.drop(ui)
            self.open(ui)
            self.rig, self.aim, self.value = rig.name, 0., None
            foot = world(rig.foot)
            ui.physics_spawn(WORLD, "rig", ("box", *part.size), [tuple(map(sum, zip(foot, part.center)))],
                             mass=40, friction=.2)
            ui.physics_joint(WORLD, "rig joint", part.joint, "rig", at=tuple(map(sum, zip(foot, part.at))),
                             axis=part.axis, limits=part.limits)
            self.crates(ui, session, "rig crates",
                        [plates[plate] if plate >= 0 else home for home, plate in zip(homes, rig.loads)])
        for number, plate, at in self.push(ui, session, "rig crates", homes, plates, rig.recalled):
            if plate >= 0 and rig.loads[number] != plate:
                self.heard.append(("load", .8))
            rig.put(number, plate)
            rig.spots[number] = at[0]-i, at[1]-j, at[2]-k
        rig.recalled.clear()
        pose = rig.pose()
        if self.aim != pose:
            step = PACE[part.joint]*min(.1, max(0., ui.dt()))
            self.aim += max(-step, min(step, pose-self.aim))
            ui.physics_motor(WORLD, "rig joint", target=self.aim, limit=200000, spring=1.6, damping=.4)
            ui.physics_push(WORLD, "rig", impulse=(0, .01, 0))       # a motor does not wake its body
        value, dt = ui.physics_joint_value(WORLD, "rig joint") or 0., ui.dt()
        if self.value is not None and dt > 0:
            self.moving = abs(value-self.value)/dt
        self.value = value
        return value

    def play(self, ui, session):
        """The ball at the foot of the first flag: it rolls when pushed, and comes back when lost."""
        away = math.dist(self.home, session.position) if self.home else FAR
        if away > (FAR if self.ball else NEAR):
            if self.ball:
                ui.physics_remove(WORLD, "ball")
                self.ball = False
            return
        self.open(ui)
        if not self.ball:
            self.ground(ui, session, *self.home)
            ui.physics_balloon(WORLD, "ball", BALL, self.home, mass=.6, hardness=3, bounce=.6, detail=3)
            self.ball, self.rolling = True, (0., 0., 0.)
        body = ui.physics_body(WORLD, "ball")
        if not body:
            return
        at, speed = body["at"], body["velocity"]
        if math.dist(at, self.home) > STRAY*2 or at[1] < self.home[1]-6:
            ui.physics_remove(WORLD, "ball")
            self.ball = False
            return
        self.ground(ui, session, *at)
        shock = math.dist(speed, self.rolling)
        if shock > 1.4:
            self.heard.append(("ball", min(.8, shock/7)))
        self.rolling = speed
        if body["active"] and math.hypot(speed[0], speed[2]) > .05:
            slow = math.exp(-ROLL*min(.1, max(0., ui.dt())))
            self.rolling = speed[0]*slow, speed[1], speed[2]*slow
            ui.physics_set(WORLD, "ball", velocity=self.rolling)

    def draws(self, ui, session, clock):
        """Move the bodies with the player and show them."""
        journey, meshes, result = getattr(session, "journey", None), session.finale_meshes, []
        self.moving = self.sliding = 0.
        self.play(ui, session)
        caches = [(index, secret, self.cache(ui, session, index, secret, clock)) for index, secret in
                  enumerate(journey.secrets if journey else ()) if secret.plates]
        rigs = [(rig, current) for rig, current in (session.rigs() if hasattr(session, "rigs") else ())
                if math.hypot(rig.foot[0]+rig.shift[0]-session.position[0],
                              rig.foot[2]+rig.shift[2]-session.position[2]) < FAR]
        if self.rig and self.rig not in [rig.name for rig, current in rigs if current]:
            if any(rig.name == self.rig and rig.locked for rig, _ in rigs):
                self.heard.append(("lock", .9))
            self.drop(ui)
        if not self.debris and not self.caches and not self.ball and not any(current for _, current in rigs):
            if self.ready:
                ui.physics_remove(WORLD)
                self.ready = False
                self.clear()
            if not rigs:
                return result
        else:
            self.open(ui)
            self.follow(ui, session)

        def show(mesh, copies, share=1.):
            """Copies around the player, where the shader measures its distances."""
            x, y, z = session.position
            for start in range(0, len(copies), 8):
                for axis, value in enumerate((x, y, z)):
                    copies[start+axis] -= value
                copies[start+3] *= share
            if copies:
                result.append({"mesh": mesh, "at": (x, y, z), "transforms": copies})

        for index, secret, loaded in caches:
            if loaded is None:
                continue
            show(upload(ui, meshes, "crate", lambda vertices: crate(vertices, journey.valley)),
                 self.places(ui, f"crates {index}"))
            for spot in secret.plates:
                lit = spot in loaded
                mesh = upload(ui, meshes, ("plate", lit), lambda vertices: plate(vertices, journey.valley, lit))
                result.append({"mesh": mesh, "at": (spot[0]+.5, spot[1], spot[2]+.5)})
        for rig, current in rigs:
            self.show_rig(ui, session, rig, current, result, show)
        for entry in self.debris[:]:
            group, start, material = entry
            age = clock-start
            if age > LASTING or age < 0:
                ui.physics_remove(WORLD, group)
                self.debris.remove(entry)
                continue
            places = self.places(ui, group)
            for body in range(0, len(places), 8):
                self.ground(ui, session, *places[body:body+3])
            mesh = upload(ui, meshes, ("block", material),
                          lambda vertices: cuboid(vertices, (0, 0, 0), (1, 1, 1), material))
            show(mesh, places, min(1., (LASTING-age)/FADING))
        return result

    def show_rig(self, ui, session, rig, current, result, show):
        """A mechanism with its crates. Once locked, it only keeps the crates it used."""
        meshes, valley = session.finale_meshes, session.journey.valley
        foot = tuple(map(sum, zip(rig.foot, rig.shift)))
        value = self.drive(ui, session, rig) if current else 0.
        if current:
            show(upload(ui, meshes, ("rig", rig.kind), lambda vertices: moving(vertices, rig.kind, valley)),
                 self.places(ui, "rig"))
        elif rig.kind in ("lift", "balance"):
            result.append({"mesh": upload(ui, meshes, ("rig", rig.kind), lambda vertices: moving(vertices, rig.kind, valley)),
                           "at": tuple(map(sum, zip(foot, KINDS[rig.kind].center)))})
        result.append({"mesh": upload(ui, meshes, ("rig stand", rig.name), lambda vertices: fixed(vertices, rig, valley)),
                       "at": foot})
        chains, pans = ropes(rig.kind, value) if current or rig.kind != "bridge" else ([], [])
        links = array("f")
        for start, end in chains:
            count = max(1, round(math.dist(start, end)/LINK))
            for step in range(count+1):
                links.extend((*(foot[axis]+start[axis]+(end[axis]-start[axis])*step/count for axis in range(3)),
                              .1, 0, 0, 0, 1))
        show(upload(ui, meshes, ("block", COPPER), lambda vertices: cuboid(vertices, (0, 0, 0), (1, 1, 1), COPPER)), links)
        for place in pans:
            result.append({"mesh": upload(ui, meshes, "pan", lambda vertices: pan(vertices, valley)),
                           "at": tuple(map(sum, zip(foot, place)))})
        for number, load in enumerate(rig.loads):
            spot = rig.spots.get(number) if current else rest(rig.plates[load]) if load >= 0 else None
            if spot:
                weight = rig.weights[number] if rig.marked else 0
                result.append({"mesh": upload(ui, meshes, ("rig crate", weight), lambda vertices: crate(vertices, valley, weight)),
                               "at": tuple(map(sum, zip(spot, rig.shift))), "scale": CRATE})
        for index, cell in enumerate(rig.plates):
            lit = index in rig.loads
            result.append({"mesh": upload(ui, meshes, ("plate", lit), lambda vertices: plate(vertices, valley, lit)),
                           "at": (cell[0]+rig.shift[0]+.5, cell[1]+rig.shift[1], cell[2]+rig.shift[2]+.5)})
