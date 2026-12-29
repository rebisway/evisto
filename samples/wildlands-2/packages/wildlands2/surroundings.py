"""Life of the valley around the player: lanterns, and birds in the daytime sky."""

from array import array
import math

from .creatures import BIRD_POSES, VALLEY_PLUMAGE, bird
from .sky import DAY
from .render import quad
from .world import CHUNK, COPPER, FACES, IRON

BIRDS = 14
FIELD = 92.                 # the path of a bird repeats at this distance, out of sight
CLEARANCE = 10               # above the ground, higher than the trees


def cage(vertices):
    """Copper frame of a lantern, centred on its light."""
    def cuboid(center, extent, material):
        for normal, face in FACES:
            quad(vertices, tuple(tuple(c+(v-.5)*size for c, v, size in zip(center, point, extent))
                                 for point in face), normal, material)

    cuboid((0, .33, 0), (.52, .08, .52), COPPER)
    cuboid((0, .42, 0), (.26, .10, .26), COPPER)
    cuboid((0, -.36, 0), (.46, .10, .46), COPPER)
    for x in (-.19, .19):
        for z in (-.19, .19):
            cuboid((x, 0, z), (.05, .62, .05), IRON)


def upload(ui, meshes, key, build):
    if key not in meshes.handles:
        vertices = array("f")
        build(vertices)
        meshes.handles[key] = ui.mesh_upload(vertices)
    return meshes.handles[key]


def altitude(meshes, campaign, index, x, z, radius):
    """Height which clears everything under the circle of a bird."""
    key = index, round(x), round(z)
    if key not in meshes.routes:
        spots = [(math.floor(x+radius*math.sin(step*math.tau/24)), math.floor(z+radius*math.cos(step*math.tau/24)))
                 for step in range(24)]
        meshes.routes[key] = max(max(campaign.top(a, b)+CLEARANCE, campaign.landmark_tops.get((a, b), 0)+3)
                                 for a, b in spots)
    return meshes.routes[key]


def flock(ui, meshes, campaign, center, light):
    """Birds which circle over fixed places, beating their wings then gliding."""
    clock = ui.time()
    for index in range(BIRDS):
        # Nearest copy of the place to the player.
        x, z = (home+FIELD*round((here-home)/FIELD) for home, here in
                ((index*37.7 % FIELD, center[0]), (index*61.3 % FIELD, center[2])))
        radius, way = 6.+index*5 % 8, 1 if index % 2 else -1
        angle = way*clock*(3.6+index % 3*.5)/radius+index*2.1
        height = altitude(meshes, campaign, index, x, z, radius)+index % 3*1.2+math.sin(clock*.4+index)
        at = x+radius*math.sin(angle), height, z+radius*math.cos(angle)
        phase = clock*1.6+index*.37
        pose = int(phase*BIRD_POSES) % BIRD_POSES if (phase*.17) % 1. < .55 else 0
        mesh = upload(ui, meshes, ("bird", pose), bird(pose, VALLEY_PLUMAGE))
        # Leans into the turn; the haze is measured from the player.
        yield {"mesh": mesh, "at": at, "scale": 1.5, "turn": (angle/math.tau+way*.25, 0, -way*.05),
               "params": (*(a-b for a, b in zip(center, at)), light)}


def surroundings(ui, meshes, campaign, center, light=DAY):
    """Scene draws around a point of the valley."""
    reach = campaign.radius*CHUNK-4
    draws = []
    for cell in campaign.lanterns:
        at = tuple(value+.5 for value in cell)
        away = math.hypot(at[0]-center[0], at[2]-center[2])
        if away > reach or campaign.block(*cell) is not None:
            continue
        draws.append({"mesh": upload(ui, meshes, "lantern", cage), "at": at,
                      "params": (*(a-b for a, b in zip(center, at)), light)})
        # The light fades in instead of appearing at the limit of the view.
        draws.append(meshes.glow(ui, at, .95*min(1., (reach-away)/10+.15)))
    if light == DAY:
        draws.extend(flock(ui, meshes, campaign, center, light))
    return draws
