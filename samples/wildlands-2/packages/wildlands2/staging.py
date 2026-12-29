"""Tools of the closing scenes and finales: camera shots, clouds of grains and people on their way."""

from array import array
import math

from .finale import cuboid, ease, mix
from .surroundings import upload

FEW = 60                     # grains without the graphics card
# Ages come from the clock alone: a cloud looks the same whenever its shot starts.
CODE = """
float hash(float n) { return fract(sin(n * 12.9898) * 43758.5453); }
void compute(uint i)
{
    float clock = param[0].w, strength = param[1].w, life = param[3].x, radius = param[3].y, away = param[3].z;
    float rise = param[3].w, weight = param[4].x, size = param[4].y;
    vec3 from = param[1].xyz, drift = param[2].xyz;
    float n = float(i), turn = clock / life + hash(n * 0.713), share = fract(turn), age = share * life;
    float lap = mod(floor(turn), 512.0) * 0.37;
    float a = hash(n + lap), b = hash(n * 1.7 + lap), c = hash(n * 2.3 + lap);
    vec3 way = vec3(cos(6.2832 * a), 0.0, sin(6.2832 * a));
    float slow = (1.0 - exp(-1.5 * age)) / 1.5;
    vec3 at = from - drift * age + way * (radius * sqrt(b) + away * (0.35 + 0.65 * c) * slow);
    at.y += rise * (0.5 + 0.7 * b) * (weight > 0.0 ? age : slow) - 0.5 * weight * age * age;
    float shown = clamp((strength - hash(n * 3.1)) * 5.0, 0.0, 1.0) * min(1.0, share * 8.0) * (1.0 - share * share);
    buffer0[2 * i] = vec4(at, size * (0.5 + c) * (0.6 + 0.8 * share) * shown);
    buffer0[2 * i + 1] = vec4(0.0, sin(3.1416 * c + share), 0.0, cos(3.1416 * c + share));
}
"""


def random(value):
    return math.sin(value*12.9898)*43758.5453 % 1.


class Cloud:
    """How grains move: seconds, first ring, speed outwards, speed upwards, weight, and size of a grain."""

    def __init__(self, many, life, radius, away, rise, weight, size):
        self.many, self.settings = many, (life, radius, away, rise, weight, size)


CLOUDS = {
    "dust": Cloud(900, 2.6, .8, 3.2, 1.1, 0., .13),
    "blast": Cloud(2600, 3.4, 1.2, 9., 2.2, 0., .3),
    "smoke": Cloud(700, 3., .3, .8, 2.6, 0., .2),
    "steam": Cloud(500, 2., .15, .7, 1.8, 0., .11),
    "fire": Cloud(700, .55, .3, .9, -7., 0., .2),
    "sparks": Cloud(260, 1.1, .15, 2.4, 3.6, 6., .05),
    "splash": Cloud(600, 1., .12, 1.5, 4.2, 9., .07),
    "motes": Cloud(300, 4., 2.2, .3, .7, 0., .045),
}


class Stage:
    """Draws the clouds of a scene."""

    def __init__(self):
        self.compute = True

    def cloud(self, ui, meshes, name, kind, place, material, params, strength=1., drift=(0., 0., 0.)):
        """`name` tells apart the clouds shown together; `drift` is the speed of what throws the grains."""
        if strength <= 0:
            return []
        cloud = CLOUDS[kind]
        mesh = upload(ui, meshes, ("grain", material), lambda vertices: cuboid(vertices, (0, 0, 0), (1, 1, 1), material))
        clock = ui.time() % 4096.
        if self.compute:
            try:
                buffer = f"wildlands2.{kind}.{name}"
                made = ui.gpu_buffer(buffer, cloud.many)
                ui.gpu_compute(CODE, [buffer], cloud.many, params=(clock, *place, strength, *drift, 0., *cloud.settings))
                if made is not None:
                    return [{"mesh": mesh, "buffer": buffer, "params": params}]
            except (RuntimeError, ValueError):
                pass
            self.compute = False
        return self.few(mesh, clock, place, strength, drift, cloud, params)

    @staticmethod
    def few(mesh, clock, place, strength, drift, cloud, params):
        """The formulas of the shader, for fewer and larger grains."""
        life, radius, away, rise, weight, size = cloud.settings
        copies = array("f")
        larger = min(2.2, (cloud.many/FEW)**.33)
        for n in range(FEW):
            lap, share = divmod(clock/life+random(n*.713), 1.)
            lap, age = lap % 512*.37, share*life
            a, b, c = random(n+lap), random(n*1.7+lap), random(n*2.3+lap)
            shown = min(1., max(0., (strength-random(n*3.1))*5))*min(1., share*8)*(1-share*share)
            if shown <= 0:
                continue
            slow = (1-math.exp(-1.5*age))/1.5
            reach = radius*math.sqrt(b)+away*(.35+.65*c)*slow
            at = (place[0]-drift[0]*age+math.cos(math.tau*a)*reach,
                  place[1]-drift[1]*age+rise*(.5+.7*b)*(age if weight else slow)-.5*weight*age*age,
                  place[2]-drift[2]*age+math.sin(math.tau*a)*reach)
            half = math.pi*c+share
            copies.extend((*(p-q for p, q in zip(at, params)), larger*size*(.5+c)*(.6+.8*share)*shown,
                           0, math.sin(half), 0, math.cos(half)))
        return [{"mesh": mesh, "at": tuple(params[:3]), "transforms": copies, "params": (0., 0., 0., params[3])}] if copies else []


def film(shots, t):
    """Camera of a scene: eye, focus and angle. A shot is (end, eyes, focuses, angle), with first and last places."""
    start = 0.
    for end, eyes, focuses, angle in shots:
        if t < end or end == shots[-1][0]:
            share = ease((t-start)/(end-start))
            return mix(*eyes, share), mix(*focuses, share), angle
        start = end


def sight(solid, eye, focus):
    """Whether nothing hides the focus."""
    count = max(2, math.ceil(math.dist(eye, focus)*2))
    return not any(solid(*(math.floor(value) for value in mix(eye, focus, step/count))) for step in range(count-1))


def salute(solid, flag, end):
    """Last shot of a scene, in front of the new flag."""
    x, y, z = flag
    focus = x+1.2, y+2.9, z+.5
    ways = ((.35, 1), (-.35, 1), (1, .35), (-1, .35), (.35, -1), (-.35, -1))
    for a, c in ways:
        eyes = tuple((focus[0]+a*reach, y+height, focus[2]+c*reach) for reach, height in ((8.5, 2.6), (6., 1.9)))
        if all(sight(solid, eye, focus) for eye in eyes):
            break
    return end, eyes, (focus, (focus[0], y+3.3, focus[2])), 55


def walk(points, t, pace=1.5):
    """Someone on their way: place, angle of the model, swing and pace of the legs."""
    left = max(0., t)*pace
    for a, b in zip(points, points[1:]):
        length = math.dist(a, b)
        yaw = math.atan2(b[0]-a[0], b[2]-a[2])+math.pi
        if left < length:
            moving = t > 0
            return (mix(a, b, left/length), yaw, math.sin(t*7.8)*.075 if moving else 0.,
                    math.cos(t*7.8)*.7 if moving else 0.)
        left -= length
    return points[-1], yaw, 0., 0.


def wave(t):
    """Swing of a raised arm which says hello."""
    return ease(t/.6)*(.38+.05*math.sin(t*9))
