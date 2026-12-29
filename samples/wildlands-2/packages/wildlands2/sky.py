"""Sky dome drawn around the camera, lit for the day or the night."""

from array import array
import math

SKY = 19
DAY, NIGHT = 1., 3.          # also the terrain light, see render.SHADER
RADIUS = 58.
RINGS, SLICES = 10, 20


def dome(ui, meshes):
    if "sky" not in meshes.handles:
        def point(ring, piece):
            height = -math.pi/2+math.pi*ring/RINGS
            angle = math.tau*piece/SLICES
            return (math.cos(height)*math.sin(angle), math.sin(height), math.cos(height)*math.cos(angle))

        vertices = array("f")
        for ring in range(RINGS):
            for piece in range(SLICES):
                corners = (point(ring, piece), point(ring, piece+1), point(ring+1, piece+1), point(ring+1, piece))
                # Both windings: the dome is seen from the inside.
                for index in (0, 1, 2, 0, 2, 3, 2, 1, 0, 3, 2, 0):
                    x, y, z = corners[index]
                    vertices.extend((x, y, z, -x, -y, -z, SKY, 0))
        meshes.handles["sky"] = ui.mesh_upload(vertices)
    return meshes.handles["sky"]


def sky_draw(ui, meshes, eye, light=DAY, radius=RADIUS):
    return {"mesh": dome(ui, meshes), "at": tuple(eye), "scale": radius, "params": (*eye, light)}
