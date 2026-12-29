"""Dust raised by the rover and by the drone, computed on the graphics card.

OpenGL has no compute shader: a small cloud is then computed here, with the same formulas.
"""

from array import array
import math

from .finale import cuboid
from .surroundings import upload
from .voxels import SAND

BUFFER = "wildlands2.dust"
MANY, FEW = 1600, 36
LIFE = 1.5                   # seconds of a grain
# buffer0: place and size, then quaternion. buffer1: speed, then age.
CODE = """
float hash(float n) { return fract(sin(n * 12.9898) * 43758.5453); }
void compute(uint i)
{
    float dt = param[0].w, strength = param[1].w, yaw = param[2].x, spread = param[2].y, clock = param[2].z;
    vec3 from = param[1].xyz;
    float n = float(i), life = %.2f, turn = clock / life + n / param[0].y, age = fract(turn) * life;
    float a = hash(n + floor(turn) * 0.37), b = hash(n * 1.7 + floor(turn) * 0.61), c = hash(n * 2.3 + floor(turn) * 0.83);
    if (age < dt)                                   // a new grain
    {
        vec3 side = vec3(cos(yaw), 0.0, -sin(yaw)), back = vec3(-sin(yaw), 0.0, -cos(yaw));
        vec3 at, speed;
        if (spread > 0.0)                           // blown in a ring by the drone
        {
            vec3 way = vec3(cos(6.2832 * a), 0.0, sin(6.2832 * a));
            at = from + way * spread * (0.4 + 0.6 * b);
            speed = way * (2.0 + 3.0 * c) + vec3(0.0, 0.7 * b, 0.0);
        }
        else                                        // thrown by the rear wheels
        {
            at = from + side * ((a < 0.5 ? -0.88 : 0.88) + 0.3 * (b - 0.5)) + vec3(0.0, 0.1 * c, 0.0);
            speed = back * (0.6 + 1.6 * c) + side * 1.4 * (b - 0.5) + vec3(0.0, 0.7 + 1.5 * a * b, 0.0);
        }
        buffer0[2 * i] = vec4(at, 0.0);
        buffer1[2 * i] = vec4(speed, hash(n * 3.1 + floor(turn)) < strength ? 0.03 + 0.08 * b : 0.0);
        float half_turn = 3.1416 * c;
        buffer0[2 * i + 1] = vec4(0.0, sin(half_turn), 0.0, cos(half_turn));
    }
    vec4 speed = buffer1[2 * i];
    speed.xyz *= exp(-1.6 * dt);
    speed.y -= 0.5 * dt;
    buffer1[2 * i] = speed;
    buffer0[2 * i].xyz += speed.xyz * dt;
    float share = age / life;
    buffer0[2 * i].w = speed.w * min(1.0, share * 6.0) * (1.0 - share);
}
""" % LIFE


def random(value):
    return math.sin(value*12.9898)*43758.5453 % 1.


class Dust:
    def __init__(self):
        self.clock, self.rest = 0., 99.      # seconds, and since the last grain was thrown
        self.grains = {}                     # number -> place, speed, size and turn, without the graphics card
        self.compute = True

    @staticmethod
    def source(session):
        """Place, strength, angle and width of the cloud, or None."""
        story, vehicles = session.world, session.vehicles
        if vehicles.kind == "rover" and story.driving and len(vehicles.pose) == 40:
            strength = min(1., (abs(vehicles.speed)-1.5)/8)*vehicles.ground/4
            return (vehicles.rear(), strength, story.rover[3], 0.) if strength > 0 else None
        if story.drone is not None:
            x, y, z = story.drone
            ground = session.campaign.height(math.floor(x), math.floor(z))+1.
            strength = 1-(y-ground)/5.
            return ((x, ground+.08, z), min(1., strength), 0., 1.) if strength > 0 else None
        return None

    def draws(self, ui, session, params, dt):
        source = self.source(session)
        self.rest = 0. if source else self.rest+dt
        if self.rest > LIFE:                 # no grain left
            self.grains.clear()
            return []
        place, strength, yaw, spread = source or (session.position, 0., 0., 0.)
        self.clock = (self.clock+dt) % (LIFE*4096)
        mesh = upload(ui, session.finale_meshes, "grain", lambda vertices: cuboid(vertices, (0, 0, 0), (1, 1, 1), SAND))
        if self.compute:
            try:
                made = [ui.gpu_buffer(name, MANY) for name in (BUFFER, BUFFER+".speed")]
                ui.gpu_compute(CODE, [BUFFER, BUFFER+".speed"], MANY, params=(dt, *place, strength, yaw, spread, self.clock))
                if made[0] is not None:
                    return [{"mesh": mesh, "buffer": BUFFER, "params": params}]
            except (RuntimeError, ValueError):
                pass
            self.compute = False
        return self.few(mesh, place, strength, yaw, spread, params, dt)

    def few(self, mesh, place, strength, yaw, spread, params, dt):
        copies = array("f")
        sn, cs = math.sin(yaw), math.cos(yaw)
        for number in range(FEW):
            lap, share = divmod(self.clock/LIFE+number/FEW, 1.)
            if share*LIFE < dt:
                a, b, c = (random(number*k+lap*j) for k, j in ((1, .37), (1.7, .61), (2.3, .83)))
                if random(number*3.1+lap) >= strength:
                    self.grains.pop(number, None)
                    continue
                if spread:
                    way = math.cos(math.tau*a), math.sin(math.tau*a)
                    at = [place[0]+way[0]*(.4+.6*b), place[1], place[2]+way[1]*(.4+.6*b)]
                    speed = [way[0]*(2+3*c), .7*b, way[1]*(2+3*c)]
                else:
                    side = (-.88 if a < .5 else .88)+.3*(b-.5)
                    at = [place[0]+cs*side, place[1]+.1*c, place[2]-sn*side]
                    speed = [-sn*(.6+1.6*c)+cs*1.4*(b-.5), .7+1.5*a*b, -cs*(.6+1.6*c)-sn*1.4*(b-.5)]
                self.grains[number] = at, speed, .1+.14*b, math.pi*c
            if number not in self.grains:
                continue
            at, speed, size, half = self.grains[number]
            for axis in range(3):
                speed[axis] *= math.exp(-1.6*dt)
                at[axis] += speed[axis]*dt
            speed[1] -= .5*dt
            copies.extend((*(a-b for a, b in zip(at, params)), size*min(1., share*6)*(1-share),
                           0, math.sin(half), 0, math.cos(half)))
        return [{"mesh": mesh, "at": tuple(params[:3]), "transforms": copies, "params": params}] if copies else []
