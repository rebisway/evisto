"""Birds and bees. They face +z; each pose of the wings is a mesh of its own."""

import math

from .render import quad
from .voxels import BULB, CLOTHING, FRAME, TRUNK
from .world import LIT

BIRD_POSES, BEE_POSES = 8, 2
# Materials of the plumage: dark, white, beak, eyes.
PLUMAGE = (TRUNK, CLOTHING, BULB, FRAME)
VALLEY_PLUMAGE = (24, 23, 25, 24)          # those of render.SHADER


def spindle(vertices, center, radius, length, materials, slices=8):
    """Ellipsoid along z, with one material per ring from back to front."""
    rings = len(materials)

    def point(ring, piece):
        up, angle = math.pi*(ring/rings-.5), math.tau*piece/slices
        return math.cos(up)*math.cos(angle), math.cos(up)*math.sin(angle), math.sin(up)

    for ring, material in enumerate(materials):
        for piece in range(slices):
            normals = (point(ring, piece), point(ring, piece+1), point(ring+1, piece+1), point(ring+1, piece))
            corners = tuple(tuple(c+v*r for c, v, r in zip(center, normal, (radius, radius, length)))
                            for normal in normals)
            quad(vertices, corners, tuple(sum(values)/4 for values in zip(*normals)), material)


def blade(vertices, corners, material):
    """Thin surface seen from both sides."""
    quad(vertices, corners, (0, 1, 0), material)
    quad(vertices, corners[::-1], (0, 1, 0), material)


def bird(pose, plumage=PLUMAGE):
    dark, white, beak, eye = plumage
    swing = math.sin(math.tau*pose/BIRD_POSES)
    inner, outer = .15+.6*swing, .6*math.sin(math.tau*(pose/BIRD_POSES-.16))-.1

    def build(vertices):
        spindle(vertices, (0, 0, 0), .11, .34, (dark, dark, white, white, white, white))
        spindle(vertices, (0, .07, .34), .085, .11, (white,)*4)
        spindle(vertices, (0, .05, .46), .028, .09, (beak,)*3, 5)
        for side in (-1, 1):
            spindle(vertices, (side*.07, .1, .39), .016, .016, (eye,)*3, 5)
            blade(vertices, ((side*.03, .02, -.26), (side*.17, .03, -.58), (0, .03, -.52), (0, .03, -.26)), dark)
            # Arm and hand of the wing, the hand late on the arm.
            elbow = (.42*math.cos(inner), .05+.42*math.sin(inner))
            tip = (elbow[0]+.5*math.cos(outer), elbow[1]+.5*math.sin(outer))
            blade(vertices, ((side*.05, .05, .16), (side*elbow[0], elbow[1], .2),
                             (side*elbow[0], elbow[1], -.12), (side*.05, .05, -.16)), white)
            blade(vertices, ((side*elbow[0], elbow[1], .2), (side*tip[0], tip[1], -.06),
                             (side*tip[0], tip[1], -.14), (side*elbow[0], elbow[1], -.12)), dark)
    return build


def bee(pose):
    height = (.13, -.02)[pose]

    def build(vertices):
        spindle(vertices, (0, -.01, -.09), .062, .13, (FRAME, LIT, FRAME, LIT, FRAME, LIT))
        spindle(vertices, (0, .01, .06), .055, .06, (BULB,)*4)
        spindle(vertices, (0, 0, .13), .04, .035, (FRAME,)*4)
        for side in (-1, 1):
            blade(vertices, ((side*.02, .055, .07), (side*.2, .055+height, .05),
                             (side*.19, .055+height, -.05), (side*.02, .055, .02)), CLOTHING)
            blade(vertices, ((side*.02, .055, .02), (side*.14, .055+height*.8, -.05),
                             (side*.11, .055+height*.8, -.12), (side*.02, .055, -.02)), CLOTHING)
    return build


CREATURES = {**{f"bird{pose}": bird(pose) for pose in range(BIRD_POSES)},
             **{f"bee{pose}": bee(pose) for pose in range(BEE_POSES)}}
