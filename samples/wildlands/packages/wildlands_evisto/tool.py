import math

from .terrain import SCALE

SWING = .3
HANDLE, GRIP, STEEL, EDGE = range(21,25)


def pickaxe(eye, facing, progress):
    """Build the tool in camera space, with the longer tip pointing inward."""
    fx, fy, fz = facing
    length = math.hypot(fx, fz) or 1.0
    right = (fz/length, 0.0, -fx/length)
    up = (fy*right[2], fz*right[0]-fx*right[2], -fy*right[0])
    strike = math.sin(math.pi*max(0.0,min(1.0,progress)))**1.35
    roll = .49+.82*strike
    tilt = -.21+.48*strike
    c,s = math.cos(roll),math.sin(roll)
    ct,st = math.cos(tilt),math.sin(tilt)

    def point(x,y,z,material):
        # Tilt the head into depth so the cutting face and bevel are both visible.
        y,z = y*ct-z*st,y*st+z*ct+.29*x
        side = .288-.122*strike+x*c-y*s
        high = -.205-.023*strike+x*s+y*c
        deep = .447+.093*strike+z
        return tuple((eye[i]+right[i]*side+up[i]*high+facing[i]*deep)*SCALE
                     for i in range(3))+(material,0.0)

    return tool_mesh(point)


def tool_mesh(point):
    mesh = []

    def bar(sections, vertical, material, polished=False):
        for i in range(len(sections)-1):
            rings = []
            for axis,center,radius,depth in sections[i:i+2]:
                ring = ((center-radius,-depth),(center+radius,-depth),
                        (center+radius,depth),(center-radius,depth))
                rings.append([(w,axis,z) if vertical else (axis,w,z) for w,z in ring])
            for side in range(4):
                nxt = (side+1)%4
                quad = (rings[0][side],rings[0][nxt],rings[1][nxt],rings[1][side])
                tone = EDGE if polished and (side == 0 or i in (0,len(sections)-2)) else material
                if vertical:
                    quad = quad[::-1]
                mesh.extend(point(*quad[j],tone) for j in (0,1,2,0,2,3))
            for end in (0,1):
                if i+end in (0,len(sections)-1):
                    face = rings[end]
                    if bool(end) == vertical:
                        face = face[::-1]
                    mesh.extend(point(*face[j],material) for j in (0,1,2,0,2,3))

    bar(((-.135,0,.009,.008),(-.035,-.003,.009,.008),(.145,0,.007,.006)),True,HANDLE)
    bar(((-.14,0,.009,.009),(-.128,0,.012,.011),(-.065,-.002,.011,.010),
         (-.057,-.002,.009,.008)),True,GRIP)
    bar(((.115,0,.011,.010),(.149,0,.011,.010)),True,STEEL)
    bar(((-.112,.105,.0015,.002),(-.075,.129,.006,.007),(-.030,.147,.009,.010),
         (.018,.147,.011,.010),(.052,.137,.008,.008),(.075,.119,.002,.003)),False,STEEL,True)
    return mesh
