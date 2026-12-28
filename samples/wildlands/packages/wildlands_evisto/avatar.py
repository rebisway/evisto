import math

from .terrain import FACES, SCALE, TRIS
from .tool import tool_mesh

COAT, CLOTH, LEATHER, SKIN, HAIR, SCARF, HARDWARE = range(25,32)


class Avatar:
    def __init__(self):
        self.stride = 0.0
        self.activity = 0.0

    def update(self, distance, dt):
        self.stride = (self.stride+distance*5.2)%math.tau
        speed = distance/max(dt,.001)
        self.activity += (min(1.0,speed/3.2)-self.activity)*min(1.0,12*dt)

    def geometry(self, position, yaw, flying, airborne, equipped, strike):
        mesh = []
        sx,cz = math.sin(yaw),math.cos(yaw)
        x,y,z = position
        swing = math.sin(self.stride)*self.activity*.64
        bob = abs(math.sin(self.stride))*self.activity*.038
        if flying or airborne:
            swing, bob = 0, 0

        def place(a,b,c,material):
            return ((x+cz*a+sx*c)*SCALE,(y+b+bob)*SCALE,(z-sx*a+cz*c)*SCALE,material,0.0)

        def box(bounds, material, transform=place):
            a,b,c,A,B,C = bounds
            for _,corners in FACES:
                v = tuple(transform(A if i else a,B if j else b,C if k else c,material)
                          for i,j,k in corners)
                mesh.extend(v[i] for i in TRIS)

        def hinge(side, height, angle):
            sn,cs = math.sin(angle),math.cos(angle)

            def transform(a,b,c, material):
                return place(a+side,height+b*cs-c*sn,b*sn+c*cs,material)

            return transform

        for side in (-1,1):
            angle = side*swing if not flying else .20+side*.17
            leg = hinge(side*.135,.88,angle)
            box((-.118,-.72,-.115,.118,.04,.115),CLOTH,leg)
            box((-.126,-.88,-.124,.126,-.65,.205),LEATHER,leg)
            if not flying and not airborne:
                # The sole drops back onto the ground at the low point of each stride.
                box((-.127,-.882,-.125,.127,-.837,.209),HAIR,leg)
        box((-.286,.83,-.164,.286,1.43,.164),COAT)
        box((-.292,.86,-.173,.292,.94,.175),LEATHER)
        box((-.07,.872,.169,.07,.948,.194),HARDWARE)
        box((-.16,1.36,-.17,.16,1.48,.171),SCARF)
        box((-.102,1.13,-.242,.046,1.42,-.173),SCARF)
        box((-.211,1.43,-.191,.211,1.819,.196),SKIN)
        box((-.221,1.67,-.214,.221,1.835,.205),HAIR)
        box((-.217,1.52,-.217,.217,1.72,-.183),HAIR)
        for side in (-1,1):
            box((side*.103-.026,1.615,.196,side*.103+.026,1.654,.205),HAIR)
            box((side*.182-.032,1.10,-.188,side*.182+.032,1.443,-.161),LEATHER)
        box((-.178,1.01,-.309,.178,1.345,-.172),LEATHER)
        box((-.19,1.267,-.321,.19,1.364,-.172),CLOTH)
        box((-.040,1.18,-.322,.04,1.265,-.308),HARDWARE)
        for side in (-1,1):
            angle = -side*swing + (-.39 if flying else 0)
            if side == 1 and equipped:
                angle -= .48 + math.sin(math.pi*strike)*.90
            arm = hinge(side*.381,1.4,angle)
            box((-.092,-.44,-.105,.092,.01,.105),COAT,arm)
            box((-.091,-.55,-.103,.091,-.385,.103),SKIN,arm)
            if side == 1 and equipped:
                mesh.extend(tool_mesh(lambda a,b,c,m: arm(a*2.7,-.49+b*1.6,.105+c*2.7+b*1.65,m)))
        return mesh
