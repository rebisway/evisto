"""Voxel item models shared by workshop previews and inventory icons."""

import math
from array import array
from functools import lru_cache

from .render import quad
from .world import FACES


PALETTE = ("#996338","#d8a66a","#71818c","#d7ded9","#ba6e3f","#e7ae56",
           "#3e454d","#48a78b","#45cce4","#eb813a","#9f8bd4","#e6cc92")


def box(x,y,z,w,h,d,material):
    return ((x,y,z),(w,h,d),material)


HANDLE = box(0,-.04,0,.19,1.68,.22,0)
INGOT = (box(0,-.15,0,1.56,.43,.79,4),box(0,.15,0,1.28,.2,.62,5))
SHARD = (box(0,0,0,.52,1.39,.51,8),box(-.27,-.28,0,.39,.7,.4,7),
         box(.38,-.16,.06,.27,.87,.3,8))
GEAR = tuple(box(x,y,0,.33,.33,.31,5) for x,y in
             ((-.67,-.67),(0,-.88),(.67,-.67),(-.88,0),(.88,0),
              (-.67,.67),(0,.88),(.67,.67))) + (
    box(0,.48,0,1.28,.46,.32,4),box(0,-.48,0,1.28,.46,.32,4),
    box(-.48,0,0,.43,.62,.32,4),box(.48,0,0,.43,.62,.32,4))
MODELS = {
    "grip":(box(0,-.31,0,.37,.70,.34,6),box(0,.15,0,.40,.37,.39,1),box(-.17,.23,.09,.19,.23,.22,4)),
    "hand":(box(0,-.3,0,.40,1.10,.37,4),box(0,.35,0,.42,.49,.42,1)),
    "wood":(box(0,-.17,0,1.67,.65,.66,0),box(.69,-.17,0,.28,.62,.62,1),
            box(-.2,.35,.05,1.25,.36,.4,0)),
    "planks":(box(0,-.38,0,1.66,.25,.84,0),box(.08,-.08,.06,1.5,.25,.7,1),
              box(-.08,.22,0,1.58,.25,.66,1)),
    "flint":(box(0,-.24,0,.79,.53,.74,2),box(.08,.2,0,.58,.47,.52,3),
             box(.26,.55,0,.22,.33,.3,2)),
    "coal":(box(-.34,-.21,0,.67,.62,.65,6),box(.36,-.16,.06,.7,.72,.74,6),
            box(.12,.38,.01,.46,.4,.48,2)),
    "copper":(box(0,-.2,0,1.21,.73,.85,2),box(-.3,.24,.14,.53,.42,.55,7),
              box(.32,.23,-.14,.42,.37,.49,4)),
    "iron":(box(0,-.19,0,1.28,.76,.88,6),box(-.24,.29,.2,.56,.4,.46,2),
            box(.36,.17,.22,.44,.44,.47,3)),
    "clay":(box(0,-.18,0,1.41,.63,.94,4),box(-.12,.25,.08,1.02,.37,.73,1)),
    "axe":(HANDLE,box(.29,.62,0,.76,.54,.27,2),box(.68,.62,0,.24,.7,.31,3)),
    "reinforced pickaxe":(HANDLE,box(0,.65,0,1.47,.24,.27,4),
                          box(-.65,.5,0,.31,.29,.23,5),box(.65,.5,0,.31,.29,.23,5)),
    "campfire":(box(0,-.54,0,1.58,.27,.39,0),box(0,-.31,0,.45,.26,1.35,1),
                box(0,.03,0,.71,.46,.57,9),box(.12,.37,0,.39,.39,.33,5),
                box(.12,.66,0,.18,.24,.23,11)),
    "torches":(HANDLE,box(0,.63,0,.41,.32,.42,6),box(0,.91,0,.39,.28,.33,9),
               box(.08,1.11,0,.21,.23,.22,5)),
    "canteen":(box(0,-.14,0,.96,1.14,.54,1),box(0,.57,0,.39,.27,.34,4),
               box(0,.76,0,.44,.15,.37,5),box(0,-.14,.29,.55,.41,.07,8)),
    "tablet":(box(0,0,0,1.16,1.39,.22,2),box(0,.26,.13,.8,.15,.04,5),
              box(-.19,-.12,.13,.44,.14,.04,5)),
    "charcoal":(box(-.37,-.11,0,.47,.8,.53,6),box(.1,-.18,.06,.43,.69,.64,6),
                box(.49,.08,-.08,.39,.62,.49,2)),
    "kiln repaired":(box(0,-.53,0,1.58,.24,.83,4),box(-.62,-.04,0,.31,.77,.83,4),
                    box(.62,-.04,0,.31,.77,.83,4),box(0,.47,0,1.58,.3,.85,1),
                    box(0,-.06,-.34,.92,.72,.17,6),box(0,-.29,-.13,.53,.28,.21,9)),
    "alloy":INGOT,
    "key mold":(box(0,-.23,-.17,1.39,1.09,.39,4),box(0,.03,.07,.29,.59,.08,6),
                box(.19,-.23,.07,.55,.17,.08,6),box(0,.35,.07,.55,.27,.08,6)),
    "temple key":(box(0,-.1,0,.23,1.29,.21,5),box(0,.66,0,.69,.49,.28,4),
                  box(.2,-.44,0,.55,.18,.2,5),box(.21,-.68,0,.48,.17,.2,5)),
    "twelve-tooth gear":GEAR,
    "forge seal":(box(0,0,0,1.15,1.25,.2,4),box(0,0,.14,.75,.73,.1,5),
                  box(0,0,.22,.33,.49,.06,9)),
    "salvage":(box(-.36,-.2,0,.68,.53,.61,2),box(.31,-.16,.05,.6,.7,.56,4),
               box(-.13,.32,-.05,.59,.43,.57,3)),
    "rope":(box(0,-.33,0,1.43,.17,.5,1),box(0,.31,0,1.43,.17,.5,1),
            box(-.64,0,0,.19,.64,.5,0),box(.64,0,0,.19,.64,.5,0)),
    "crystal":SHARD,
    "capsule":(box(0,0,0,.69,1.08,.63,10),box(0,-.62,0,.77,.19,.73,2),
               box(0,.62,0,.77,.19,.73,2),box(0,.07,.34,.39,.5,.08,8)),
    "Founders’ Parchment":(box(0,0,0,1.26,1.33,.16,11),box(0,-.63,0,1.42,.24,.31,0),
                            box(0,.63,0,1.42,.24,.31,1),box(-.12,.15,.09,.70,.075,.04,4),
                            box(-.16,-.16,.09,.55,.075,.04,4)),
    "plan":(box(0,0,0,1.28,1.41,.14,8),box(0,.65,0,1.4,.15,.28,3),
            box(0,-.65,0,1.4,.15,.28,3),box(-.15,.22,.09,.75,.08,.04,11),
            box(.08,-.12,.09,.71,.08,.04,11)),
    "conductor":(box(0,-.12,0,1.53,.29,.5,4),box(-.56,-.11,0,.34,.48,.57,3),
                 box(.56,-.11,0,.34,.48,.57,3),box(0,.05,.04,.48,.1,.29,8)),
}
ALIASES = {"bucket":"canteen","flax":"wood","conducting crystal":"crystal",
           "blue crystal":"crystal","lightstone":"crystal","navigation module":"capsule",
           "archive module":"capsule","memory capsule":"capsule","portal plan":"plan",
           "central key":"temple key","building plan":"plan","headlamp":"forge seal",
           "metal pick":"reinforced pickaxe","spyglass":"canteen","lens":"crystal",
           "copper panel":"alloy","city seal":"forge seal","replica crystal":"crystal",
           "grappling hook":"axe"}


def model(item):
    return MODELS.get(ALIASES.get(item,item),MODELS["salvage"])


def faces(item):
    for center,extent,material in model(item):
        bounds = [(c-r*.5,c+r*.5) for c,r in zip(center,extent)]
        for normal,face in FACES:
            yield tuple(tuple(bounds[axis][p[axis]] for axis in range(3)) for p in face),normal,material


def preview_vertices(item):
    vertices = array("f")
    for corners,normal,material in faces(item):
        quad(vertices,corners,normal,material)
    return vertices


def shade(hex_color, amount):
    rgb = (int(hex_color[i:i+2],16) for i in (1,3,5))
    return "#"+"".join(f"{int(value*amount):02x}" for value in rgb)


@lru_cache(maxsize=64)
def icon(item):
    projected = []
    for vertices,normal,material in faces(item):
        nx,ny,nz = normal
        if nx+ny+nz<=0:
            continue
        uv = tuple((.866*(x-z),.34*y+.59*(y-.52*(x+z))) for x,y,z in vertices)
        depth = sum(x+y+z for x,y,z in vertices)/4
        projected.append((depth,uv,shade(PALETTE[material],.68+.12*nx+.29*ny+.09*nz)))
    coordinates = [point for _,points,_ in projected for point in points]
    lo = tuple(min(p[i] for p in coordinates) for i in (0,1))
    hi = tuple(max(p[i] for p in coordinates) for i in (0,1))
    scale = 1/max(hi[0]-lo[0],hi[1]-lo[1])
    center = tuple((a+b)*.5 for a,b in zip(lo,hi))
    return tuple((tuple(((x-center[0])*scale,(y-center[1])*scale) for x,y in points),color)
                 for _,points,color in sorted(projected,key=lambda entry:entry[0]))


def draw_icon(ui,item,x,y,size):
    for points,color in icon(item):
        ui.polygon([(x+a*size,y+b*size) for a,b in points],fill=color)



def draw_model(ui,item,x,y,size,turn):
    """The model turning around its vertical axis, seen from slightly above."""
    c,s = math.cos(turn),math.sin(turn)
    tilt,rise = .90,.43
    projected = []
    for vertices,(nx,ny,nz),material in faces(item):
        right,front = c*nx+s*nz,c*nz-s*nx
        if front*tilt+ny*rise<=0:
            continue
        points,depth = [],0.
        for a,b,d in vertices:
            across,near = c*a+s*d,c*d-s*a
            points.append((x+across*size,y+(b*tilt-near*rise)*size))
            depth += near*tilt+b*rise
        projected.append((depth,points,shade(PALETTE[material],.68+.10*right+.25*ny+.14*front)))
    for _,points,color in sorted(projected,key=lambda entry:entry[0]):
        ui.polygon(points,fill=color)
