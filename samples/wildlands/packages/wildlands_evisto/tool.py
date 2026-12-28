import math

from .terrain import FACES, LOG, SCALE, STONE, TRIS

SWING = .3                              # seconds of a stroke
DEPTH = .265                            # blocks ahead of the eye: just past the near plane


def pickaxe(eye, facing, progress):
    """Triangles of the pickaxe held at the lower right; progress goes from 0 to 1 along a stroke."""
    fx, fy, fz = facing
    length = math.hypot(fx, fz) or 1
    right = (fz/length, 0.0, -fx/length)
    up = (fy*right[2], fz*right[0]-fx*right[2], -fy*right[0])
    angle = .45+1.1*math.sin(math.pi*progress)
    c, s = math.cos(angle), math.sin(angle)
    mesh = []

    def box(x0, x1, y0, y1, thick, material):
        vertices = []
        for a, b, d in ((0,0,0),(0,0,1),(0,1,0),(0,1,1),(1,0,0),(1,0,1),(1,1,0),(1,1,1)):
            x, y = (x1 if a else x0), (y1 if b else y0)
            # turned around the grip, in the plane of the screen
            side, height = .19+x*c-y*s, -.17+x*s+y*c
            ahead = DEPTH+(d-.5)*thick
            vertices.append(tuple((eye[i]+right[i]*side+up[i]*height+facing[i]*ahead)*SCALE
                                  for i in range(3))+(material, 0.0))
        for _, corners in FACES:
            mesh.extend(vertices[corners[i][0]*4+corners[i][1]*2+corners[i][2]] for i in TRIS)

    box(-.008, .008, -.03, .14, .012, LOG)
    box(-.05, .05, .125, .15, .016, STONE)
    box(-.07, -.05, .11, .137, .012, STONE)
    box(.05, .07, .11, .137, .012, STONE)
    return mesh
