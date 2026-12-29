"""Rover and drone moved by the physics of Evisto.

The rover rolls on a smooth copy of the terrain: a step of one block becomes a slope, a higher one a wall.
Without the physics, `rover` and `drone` return False and the caller moves the vehicles on the grid.
"""

from array import array
import math

from .bodies import BAND, TILE, surface
from .models import chassis, tyre
from .surroundings import upload

WORLD = "wildlands2 vehicles"
RIDE = .9                    # height of the middle of the chassis over the ground
RADIUS, WIDTH = .42, .32
WHEELS = tuple((x, RADIUS-RIDE, z) for z in (.95, -.95) for x in (-.88, .88))
CHASSIS = (2.2, .5, 3.)      # wider than the wheels, without friction: it slides along the walls
SPEED, FAST, WEAK, BACK = 11., 15., 3.4, 4.      # metres per second: usual, Shift, flat battery, reverse
PARAPET = 3.
JUMP = 2.                    # further than this, the story has moved the vehicle
OVER = 1.5                   # seconds on its side before it is set upright
STUCK, MOVED = 2.5, .5       # seconds spent pushing without moving that far, before it goes back on its tracks
STEEP, RIGHTING = .84, 45.    # beyond 33 degrees, it is set straight: radians per second, per second
PIVOT = 1.4                  # radians per second: at low speed it turns on the spot
DRONE = (1.5, .35, 1.4)
DRONE_MASS, GRAVITY = 3., 9.81
THRUST = 16.                 # greatest acceleration of the drone
LOWEST, HIGHEST = 2., 42.    # flight over the terrain


def turned(turn, point):
    """Turn a point by a quaternion."""
    x, y, z, w = turn
    a, b, c = point
    i, j, k = 2*(y*c-z*b), 2*(z*a-x*c), 2*(x*b-y*a)
    return a+w*i+y*k-z*j, b+w*j+z*i-x*k, c+w*k+x*j-y*i


def combine(one, other):
    """Quaternion which turns by `other`, then by `one`."""
    x, y, z, w = one
    a, b, c, d = other
    return w*a+x*d+y*c-z*b, w*b-x*c+y*d+z*a, w*c+x*b-y*a+z*d, w*d-x*a-y*b-z*c


def heading(turn):
    x, _, z = turned(turn, (0, 0, 1))
    return math.atan2(x, z)


def upright(yaw):
    return 0., math.sin(yaw/2), 0., math.cos(yaw/2)


def level(campaign, x, y, z):
    """Height of the ground of a column which is the closest to y, or None."""
    if not (2 <= x < campaign.size-2 and 2 <= z < campaign.size-2):
        return None
    y = math.floor(y+.5)
    for step in range(25):
        at = y+(step+1)//2*(1 if step % 2 else -1)
        if campaign.solid(x, at-1, z) and not campaign.solid(x, at, z) and not campaign.solid(x, at+1, z):
            return at
    return campaign.height(x, z)+1 if abs(campaign.height(x, z)-y) > 12 else None


def slopes(campaign, a, b, y):
    """Triangles of a tile: ground whose steps are smoothed, walls where the step is higher than a block."""
    x0, z0 = a*TILE, b*TILE
    levels = {(x, z): level(campaign, x, y, z) for x in range(x0-1, x0+TILE+1) for z in range(z0-1, z0+TILE+1)}

    def joined(one, other):
        return one is not None and other is not None and abs(one-other) <= 1

    def corner(x, z, i, j):
        """Height at a corner of a cell: mean of the cells around it which can be reached."""
        cells = [(x, z)]
        for u, v in cells:
            for cell in ((x+i, v), (u, z+j), (x, v), (u, z)):
                if cell not in cells and joined(levels[u, v], levels[cell]):
                    cells.append(cell)
        return sum(levels[cell] for cell in cells)/len(cells)

    points = array("f")

    def quad(*corners):
        for index in (0, 1, 2, 0, 2, 3):
            points.extend(corners[index])

    for x in range(x0, x0+TILE):
        for z in range(z0, z0+TILE):
            here = levels[x, z]
            if here is None:
                continue
            heights = {(i, j): corner(x, z, i, j) for i in (-1, 1) for j in (-1, 1)}
            quad(*((x+(i > 0), heights[i, j], z+(j > 0)) for i, j in ((-1, 1), (1, 1), (1, -1), (-1, -1))))
            for i, j, start, end in ((1, 0, (1, 1), (1, 0)), (-1, 0, (0, 0), (0, 1)),
                                     (0, 1, (0, 1), (1, 1)), (0, -1, (1, 0), (0, 0))):
                other = levels[x+i, z+j]
                if joined(here, other):
                    continue
                high = max(here, here if other is None else other)+PARAPET
                (u, v), (s, t) = start, end          # the wall faces the cell
                quad((x+u, here-1, z+v), (x+u, high, z+v), (x+s, high, z+t), (x+s, here-1, z+t))
    return points


class Vehicles:
    def __init__(self):
        self.kind = None             # vehicle in the world
        self.tiles = {}
        self.last = None             # place given to the story at the previous frame
        self.pose = array("f")       # chassis then wheels of the rover, 8 numbers each
        self.lean = [0., 0.]         # of the drone: ahead and to the right
        self.turn = 0., 0., 0., 1.
        self.speed = self.over = self.pushed = 0.
        self.anchor = 0., 0.         # where it started to push
        self.tracks = []             # last good places of the rover, with its angle
        self.ground = 0              # wheels which touch the ground
        self.rev = self.gas = 0.     # of the engine, from 0 to 1
        self.held = False            # the handbrake
        self.quiet = 0.              # seconds before the next shock is heard
        self.heard = []              # sounds to play: (name, loudness)

    def stop(self, ui):
        if self.kind:
            ui.physics_remove(WORLD)
        self.kind = self.last = None
        self.tiles.clear()
        self.speed, self.ground = 0., 0

    def start(self, ui, kind):
        """A world for the vehicle, stepped by the game: the pause stops it too."""
        self.stop(ui)
        ui.physics_remove(WORLD)             # left by the previous session
        ui.physics_world(WORLD, bodies=128, manual=True)
        self.kind = kind

    def changed(self, ui, cells):
        """Forget the ground where blocks have changed."""
        touched = {((x+i)//TILE, (z+k)//TILE) for x, _, z in cells for i in (-1, 0, 1) for k in (-1, 0, 1)}
        for tile in [tile for tile in self.tiles if tile[:2] in touched]:
            if self.tiles.pop(tile):
                ui.physics_remove(WORLD, f"ground {tile}")

    def lay(self, ui, tile, build):
        if tile not in self.tiles:
            points = build()
            self.tiles[tile] = bool(points)
            if points:
                ui.physics_spawn(WORLD, f"ground {tile}", ("mesh", points), [(0, 0, 0)], motion="static", friction=.9)

    def forget(self, ui, x, z):
        for tile in [tile for tile in self.tiles if max(abs(tile[0]-x//TILE), abs(tile[1]-z//TILE)) > 3]:
            if self.tiles.pop(tile):
                ui.physics_remove(WORLD, f"ground {tile}")

    # Rover.
    def rover(self, ui, session, side, forward, dt):
        """Drive during a frame. Return False without the physics."""
        if dt <= 0:
            return self.kind == "rover"
        campaign, story = session.campaign, session.world
        if self.kind != "rover" or self.last is None or math.dist(self.last, session.position) > JUMP:
            self.start(ui, "rover")
            x, y, z = session.position
            self.road(ui, campaign, x, y, z, 9)
            ui.physics_spawn(WORLD, "rover", ("box", *CHASSIS), [(x, y+RIDE+.15, z, 1, *upright(story.rover[3]))],
                             mass=900, friction=0)
            ui.physics_vehicle(WORLD, "wheels", "rover", WHEELS, radius=RADIUS, width=WIDTH, suspension=1.7, steer=38)
            self.last, self.over, self.pushed, self.anchor = list(session.position), 0., 0., (x, z)
        limit = (WEAK if story.charge <= 0 else FAST if ui.key_down("shift") else SPEED) if forward >= 0 else BACK
        gas = max(-1., min(1., forward))*max(0., min(1., (limit-abs(self.speed))/1.5))
        idle, hold = abs(forward) < .05, bool(ui.key_down("space"))
        state = ui.physics_drive(WORLD, "wheels", gas, max(-1., min(1., side)),
                                 (1. if abs(self.speed) < 1 else .25) if idle else 0., float(hold))
        if not state:
            self.kind = None
            return False
        before = ui.physics_body(WORLD, "rover")
        a, b, c = before["spin"]
        up = turned(before["turn"], (0, 1, 0))
        if abs(self.speed) < 3 and abs(side) > .05 and not idle and self.ground:
            share = abs(self.speed)/3
            b = b*share+(side if forward > 0 else -side)*PIVOT*(1-share)
        if up[1] < STEEP:                # it keeps its balance
            a, c = (a-up[2]*RIGHTING*dt)*(1-4*dt), (c+up[0]*RIGHTING*dt)*(1-4*dt)
        if (a, b, c) != tuple(before["spin"]):
            ui.physics_set(WORLD, "rover", spin=(a, b, c))
        ui.physics_step(WORLD, dt)
        body = ui.physics_body(WORLD, "rover")
        (x, y, z), turn = body["at"], body["turn"]
        self.speed, self.ground = state["speed"], state["ground"]
        self.rev += (max(0., min(1., (state["rpm"]-1000)/3000))-self.rev)*min(1., 6*dt)
        self.gas = abs(gas)
        if hold and not self.held and abs(self.speed) > 3:
            self.heard.append(("brake", min(.8, abs(self.speed)/14)))
        self.held = hold
        self.shock(before["velocity"], body["velocity"], dt)
        self.over = self.over+dt if turned(turn, (0, 1, 0))[1] < .35 else 0.
        height = campaign.walk(x, self.last[1], z)
        if height is None:
            height = level(campaign, math.floor(x), y-RIDE, math.floor(z))
        if idle or math.dist(self.anchor, (x, z)) > MOVED:
            self.pushed, self.anchor = 0., (x, z)
        self.pushed += dt
        if self.over > OVER or self.pushed > STUCK or height is None or y < height-3:
            self.recover(session)
            return True
        if self.ground == len(WHEELS) and (not self.tracks or math.dist(self.tracks[-1][0], session.position) > 1):
            self.tracks = [*self.tracks[-7:], (list(session.position), session.world.rover[3])]
        self.road(ui, campaign, x, y-RIDE, z, 1)
        # The camera turns with the rover, then comes back behind it.
        yaw = heading(turn)
        session.yaw += math.remainder(yaw-heading(before["turn"]), math.tau)
        if abs(self.speed) > 2:
            session.yaw += math.remainder(yaw-session.yaw, math.tau)*min(1., 1.5*dt)
        session.yaw %= math.tau
        session.position = [x, float(height), z]
        session.controls.lift = y-RIDE-height
        self.last = list(session.position)
        story.rover = [*session.position, yaw % math.tau]
        self.pose = array("f", (x, y, z, 1, *turn))+(ui.physics_transforms(WORLD, "wheels") or array("f"))
        return True

    def shock(self, before, after, dt):
        """Sound of a blow, from the change of speed during a frame."""
        self.quiet -= dt
        force = math.dist(before, after)-25*dt       # what the engine and the weight can do
        if force > 1.1 and self.quiet <= 0:
            self.quiet = .35
            self.heard.append(("bump", min(1., force/6)))

    def recover(self, session):
        """Set the rover upright, a few metres back on its tracks."""
        x, _, z = session.position
        place, yaw = list(session.position), session.world.rover[3]
        while self.tracks:
            place, yaw = self.tracks.pop()
            if math.hypot(place[0]-x, place[2]-z) > 3:
                break
        session.position = session.campaign.settle(place)
        session.world.rover = [*session.position, yaw]
        session.controls.lift = 0.
        self.last = None

    def road(self, ui, campaign, x, y, z, most):
        """Ground around the rover, a few tiles at a time, the closest first."""
        a, b = math.floor(x)//TILE, math.floor(z)//TILE
        around = sorted(((a+i, b+j) for i in (-1, 0, 1) for j in (-1, 0, 1) if (a+i, b+j) not in self.tiles),
                        key=lambda tile: math.hypot((tile[0]+.5)*TILE-x, (tile[1]+.5)*TILE-z))
        for tile in around[:most]:
            self.lay(ui, tile, lambda: slopes(campaign, *tile, y))
        self.forget(ui, math.floor(x), math.floor(z))

    def seat(self):
        """Feet of the driver."""
        return tuple(a+b for a, b in zip(self.pose[:3], turned(self.pose[4:8], (0, .55-RIDE, -.1))))

    def rear(self):
        """Ground behind the rear wheels."""
        return tuple(a+b for a, b in zip(self.pose[:3], turned(self.pose[4:8], (0, .08-RIDE, -1.2))))

    def show_rover(self, ui, session, params, driven):
        """Chassis and wheels. Return their draws."""
        x, y, z, yaw = session.world.rover
        if len(self.pose) != 40 or not driven and math.dist(self.pose[:3], (x, y+RIDE, z)) > 1.5 or driven and not self.kind:
            turn = upright(yaw)
            self.pose = array("f", (x, y+RIDE, z, 1, *turn))
            axle = combine(turn, (0, 0, -math.sqrt(.5), math.sqrt(.5)))      # the axle is the y of the mesh
            for wheel in WHEELS:
                place = turned(turn, wheel)
                self.pose.extend((x+place[0], y+RIDE+place[1], z+place[2], 1, *axle))
        meshes, result = session.finale_meshes, []
        for name, build, copies in (("chassis", chassis, self.pose[:8]), ("tyre", tyre, self.pose[8:])):
            copies = array("f", copies)
            for start in range(0, len(copies), 8):
                for axis, value in enumerate((x, y, z)):
                    copies[start+axis] -= value
            result.append({"mesh": upload(ui, meshes, name, build), "at": (x, y, z), "transforms": copies,
                           "params": params})
        return result

    def show_drone(self, ui, session, mesh, params):
        at = session.world.drone
        turn = self.turn if self.kind == "drone" else upright(session.yaw)
        return {"mesh": mesh, "at": tuple(at), "transforms": array("f", (0, 0, 0, 1, *turn)), "params": params}

    # Drone.
    def drone(self, ui, session, dx, rise, dz, dt):
        """Fly during a frame, towards a speed. Return False without the physics."""
        if dt <= 0:
            return self.kind == "drone"
        campaign, story = session.campaign, session.world
        if self.kind != "drone" or self.last is None or math.dist(self.last, story.drone) > .01:
            self.start(ui, "drone")
            ui.physics_spawn(WORLD, "drone", ("box", *DRONE), [tuple(story.drone)], mass=DRONE_MASS, friction=.1, bounce=.35)
            self.lean = [0., 0.]
        body = ui.physics_body(WORLD, "drone")
        if not body:
            self.kind = None
            return False
        (x, y, z), speed = body["at"], body["velocity"]
        edge = campaign.size-4
        ground = max(campaign.height(math.floor(max(3., min(edge, x+speed[0]*ahead))),
                                     math.floor(max(3., min(edge, z+speed[2]*ahead)))) for ahead in (0., .35, .7))
        if y < ground+LOWEST+.5:
            rise = max(rise, min(8., (ground+LOWEST+.5-y)*4))
        elif y > ground+HIGHEST:
            rise = min(rise, max(-8., (ground+HIGHEST-y)*2))
        wanted = [dx, rise, dz]
        for axis, value in ((0, x), (2, z)):
            if value < 4 and wanted[axis] < 0 or value > edge and wanted[axis] > 0:
                wanted[axis] = 0.
        push = [(a-b)*3. for a, b in zip(wanted, speed)]
        strength = max(1., math.hypot(*push)/THRUST)
        push = [value/strength for value in push]
        # It leans towards its acceleration.
        sn, cs = math.sin(session.yaw), math.cos(session.yaw)
        for index, value in enumerate((push[0]*sn+push[2]*cs+(speed[0]*sn+speed[2]*cs)*.25,
                                       push[0]*cs-push[2]*sn+(speed[0]*cs-speed[2]*sn)*.25)):
            self.lean[index] += (max(-.35, min(.35, value*.05))-self.lean[index])*min(1., 7*dt)
        pitch, roll = self.lean[0]/2, -self.lean[1]/2
        turn = combine(upright(session.yaw), combine((math.sin(pitch), 0, 0, math.cos(pitch)),
                                                     (0, 0, math.sin(roll), math.cos(roll))))
        for i in (-1.5, 1.5):
            for k in (-1.5, 1.5):
                for j in (-1.5, 1.5):
                    tile = math.floor(x+i)//TILE, math.floor(z+k)//TILE, math.floor(y+j)//BAND
                    self.lay(ui, tile, lambda: surface(campaign.block, tile))
        self.forget(ui, math.floor(x), math.floor(z))
        ui.physics_set(WORLD, "drone", turn=turn, spin=(0, 0, 0),
                       velocity=tuple(a+b*dt for a, b in zip(speed, push)))
        ui.physics_push(WORLD, "drone", force=(0, GRAVITY*DRONE_MASS, 0))
        ui.physics_step(WORLD, dt)
        after = ui.physics_body(WORLD, "drone")
        x, y, z = after["at"]
        self.shock(speed, after["velocity"], dt)
        limit = campaign.size-3
        story.drone = [max(3., min(limit, x)), y, max(3., min(limit, z))]
        self.last, self.turn = list(story.drone), turn
        return True
