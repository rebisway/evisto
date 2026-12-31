"""Build district meshes once and submit their handles to Evisto each frame."""

from array import array
import math
from .power import CONDUCTORS
from .terrain import CHUNK
from .water import PIPE, PUMP
from .sewage import SEWER, TREATMENT
from .waste import CENTER, LOAD as WASTE_LOAD, TRUCK_CAPACITY
from .fire import FLAMMABLE, RANGE, STATION
from .police import POLICE_STATION, SERVICED
from .health import HOSPITAL
from .education import SCHOOL
from .transit import STOP
from .freight import FACTORY
from .rail import STATION as RAIL_STATION, elevation, train_pose
from .quality import COMMUNITY

FACES = (
    ((0,1,0),((0,1,1),(1,1,1),(1,1,0),(0,1,0))),
    ((1,0,0),((1,0,0),(1,1,0),(1,1,1),(1,0,1))),
    ((-1,0,0),((0,0,1),(0,1,1),(0,1,0),(0,0,0))),
    ((0,0,1),((1,0,1),(1,1,1),(0,1,1),(0,0,1))),
    ((0,0,-1),((0,0,0),(0,1,0),(1,1,0),(1,0,0))),
)
SHADER = """
vec4 shade(vec3 p, vec3 n, vec2 uv) {
    vec3 palette[25]=vec3[](
        vec3(.32,.44,.28),vec3(.09,.36,.43),vec3(.24,.27,.29),
        vec3(.87,.75,.55),vec3(.56,.23,.16),vec3(.46,.61,.63),
        vec3(.96,.77,.39),vec3(.29,.44,.27),vec3(.46,.33,.23),
        vec3(.72,.67,.53),vec3(.51,.60,.28),vec3(.90,.91,.69),vec3(.52,.63,.40),
        vec3(.20,.75,.39),vec3(.98,.67,.15),vec3(.89,.22,.15),
        vec3(.81,.30,.13),vec3(.12,.22,.29),vec3(.69,.75,.75),
        vec3(.15,.80,.95),vec3(.12,.24,.50),vec3(.65,.39,.19),vec3(.25,.55,1.),
        vec3(1.,.31,.055),vec3(1.,.81,.26));
    int m=clamp(int(uv.x+.5),0,24);
    vec3 color=palette[m];
    float ground_tone=sin(p.x*.62+sin(p.z*.41))*sin(p.z*.61-p.x*.17);
    float fleck=fract(sin(dot(floor(p.xz*15.),vec2(12.9898,78.233)))*43758.55);
    if(m==0 || m==7 || m==12) color*=.92+.19*ground_tone+.045*fleck;
    if(m==1) {
        float t=param[0].w;
        float ripples=sin(p.z*14.-t*2.+3.*sin(p.x*3.1+t*.9));
        color=mix(color,vec3(.20,.56,.58),.16+.19*smoothstep(.15,.94,ripples));
    }
    if(m==2) color*=.85+.11*fleck;
    if(m==9) {
        vec2 face=abs(n.x)>.5?p.zy:p.xy;
        color*=.81+.19*smoothstep(.03,.07,fract(face.y*8.));
    }
    if(m>=23) return vec4(color,1.);
    return vec4(color*(.68+.46*max(0.,dot(n,normalize(vec3(-.5,.9,-.35))))),1.);
}
"""


class Camera:
    def __init__(self,position):
        self.x,self.z = position
        self.distance = 27.

    def look(self):
        return ((self.x+self.distance*.64,self.distance*.95,self.z-self.distance*.76),
                (self.x,0,self.z))

    def move(self,dx,dz,size):
        self.x = min(size-1,max(0,self.x+dx))
        self.z = min(size-1,max(0,self.z+dz))


def quad(vertices,corners,normal,material):
    # mesh_upload reads eight float32 values per vertex: position, normal, UV.
    # This shader uses UV.x to select a material, so one mesh can hold a district.
    for index in (0,1,2,0,2,3):
        vertices.extend((*corners[index],*normal,material,0))


def box(vertices,x,y,z,w,h,d,m):
    for normal,face in FACES:
        quad(vertices,tuple((x+a*w,y+b*h,z+c*d) for a,b,c in face),normal,m)


def roof(vertices,x,y,z):
    for points,n in (
        (((0,0,0),(.5,.31,0),(.5,.31,1),(0,0,1)),(-.53,.85,0)),
        (((.5,.31,0),(1,0,0),(1,0,1),(.5,.31,1)),(.53,.85,0))):
        quad(vertices,tuple((x+a*.77,y+b,z+c*.77) for a,b,c in points),n,4)


def road_geometry(vertices,city,cell,water):
    x,z = cell
    links = [(a-x,b-z) for a,b in city.terrain.neighbors(cell)
             if city.tiles.get((a,b))=="road"]
    y = .09 if water else .018
    box(vertices,x+.23,y-.013,z+.23,.54,.026,.54,2)
    if water:
        box(vertices,x+.19,-.10,z+.19,.62,.18,.62,9)
        box(vertices,x+.34,-.23,z+.34,.32,.17,.32,9)
    for dx,dz in links:
        if dx:
            a = x+(.5 if dx>0 else 0)
            box(vertices,a,y-.012,z+.20,.5,.026,.60,18)
            box(vertices,a,y+.002,z+.245,.5,.020,.51,2)
            box(vertices,a+.10,y+.024,z+.485,.27,.005,.03,11)
            if water:
                for edge in (.19,.78):
                    box(vertices,a,y+.04,z+edge,.5,.038,.03,18)
                    box(vertices,a+.18,y,z+edge,.04,.12,.04,9)
        else:
            b = z+(.5 if dz>0 else 0)
            box(vertices,x+.20,y-.012,b,.60,.026,.5,18)
            box(vertices,x+.245,y+.002,b,.51,.020,.5,2)
            box(vertices,x+.485,y+.024,b+.10,.03,.005,.27,11)
            if water:
                for edge in (.19,.78):
                    box(vertices,x+edge,y+.04,b,.03,.038,.5,18)
                    box(vertices,x+edge,y,b+.18,.04,.12,.04,9)


def chunk_vertices(city,chunk):
    vertices = array("f")
    cx,cz = chunk
    terrain = city.terrain
    for x in range(cx*CHUNK,(cx+1)*CHUNK):
        for z in range(cz*CHUNK,(cz+1)*CHUNK):
            cell = (x,z)
            if not terrain.contains(cell):
                continue
            water = terrain.water(cell)
            shore = not water and any(terrain.water(n) for n in terrain.neighbors(cell))
            box(vertices,x,-.18 if water else -.08,z,1,.01 if water else .08,1,
                1 if water else 9 if shore else 0)
            kind = city.tiles.get(cell)
            if cell in city.rail.tracks:
                rail_geometry(vertices,city,cell,water)
            if kind=="road":
                road_geometry(vertices,city,cell,water)
            elif kind in ("home","shop"):
                height = (.57+.007*city.people.get(cell,0)) if kind=="home" else .85
                box(vertices,x+.11,0,z+.11,.78,height,.78,3 if kind=="home" else 5)
                for dx in (.24,.60):
                    box(vertices,x+dx,height*.39,z+.09,.15,.17,.045,
                        6 if city.power.powered(cell) else 2)
                if kind=="home":
                    roof(vertices,x+.115,height,z+.115)
                else:
                    box(vertices,x+.07,height,z+.07,.86,.13,.86,2)
                    box(vertices,x+.11,.2,z+.02,.78,.13,.14,4)
            elif kind=="solar plant":
                box(vertices,x+.08,0,z+.08,.84,.07,.84,9)
                for offset in (.13,.52):
                    box(vertices,x+offset,.07,z+.21,.34,.12,.58,18)
                    for row in range(3):
                        box(vertices,x+offset,.19,z+.22+row*.19,.34,.025,.17,20)
            elif kind=="thermal plant":
                box(vertices,x+.09,0,z+.08,.82,.08,.84,9)
                box(vertices,x+.15,.08,z+.13,.55,.49,.70,21)
                box(vertices,x+.12,.57,z+.10,.60,.09,.75,2)
                box(vertices,x+.72,.08,z+.24,.14,.95,.18,18)
                box(vertices,x+.70,.87,z+.22,.18,.10,.22,16)
            elif kind==PUMP:
                box(vertices,x+.09,0,z+.09,.82,.09,.82,9)
                box(vertices,x+.18,.09,z+.16,.64,.41,.62,18)
                box(vertices,x+.13,.50,z+.11,.74,.08,.72,20)
                box(vertices,x+.30,.58,z+.29,.40,.19,.40,22)
                box(vertices,x+.40,.77,z+.39,.20,.045,.20,18)
                for a,b in terrain.neighbors(cell):
                    if terrain.water((a,b)):
                        dx,dz = a-x,b-z
                        box(vertices,x+.45+min(0,dx)*.64,.055,z+.45+min(0,dz)*.64,
                            .10+abs(dx)*.64,.11,.10+abs(dz)*.64,22)
            elif kind==TREATMENT:
                box(vertices,x+.07,0,z+.07,.86,.06,.86,9)
                for offset in (.13,.52):
                    box(vertices,x+offset,.06,z+.15,.35,.13,.61,18)
                    box(vertices,x+offset+.04,.19,z+.19,.27,.012,.53,1)
                    box(vertices,x+offset+.05,.19,z+.44,.25,.025,.05,12)
                box(vertices,x+.41,.06,z+.68,.18,.35,.22,7)
                box(vertices,x+.38,.41,z+.65,.24,.055,.28,18)
            elif kind==COMMUNITY:
                box(vertices,x+.055,0,z+.065,.89,.06,.87,12)
                box(vertices,x+.12,.06,z+.13,.76,.53,.58,18)
                box(vertices,x+.08,.59,z+.09,.84,.075,.66,7)
                box(vertices,x+.41,.06,z+.69,.18,.31,.033,17)
                for dx in (.19,.65):
                    box(vertices,x+dx,.24,z+.70,.14,.15,.025,19)
                box(vertices,x+.17,.061,z+.79,.66,.025,.10,9)
            elif kind==RAIL_STATION:
                box(vertices,x+.055,0,z+.065,.89,.06,.87,9)
                box(vertices,x+.12,.06,z+.13,.76,.53,.58,18)
                box(vertices,x+.09,.59,z+.09,.82,.08,.70,20)
                box(vertices,x+.35,.06,z+.70,.27,.39,.035,17)
                box(vertices,x+.20,.39,z+.71,.14,.12,.021,22)
                box(vertices,x+.66,.39,z+.71,.14,.12,.021,22)
                box(vertices,x+.13,.064,z+.78,.74,.075,.14,11)
            elif kind==FACTORY:
                box(vertices,x+.055,0,z+.065,.89,.06,.87,9)
                box(vertices,x+.12,.06,z+.13,.72,.56,.63,21)
                for dx in (.12,.36,.60):
                    box(vertices,x+dx,.61,z+.13,.22,.07,.63,18)
                    box(vertices,x+dx,.67,z+.13,.12,.08,.63,17)
                box(vertices,x+.61,.63,z+.20,.14,.53,.17,18)
                box(vertices,x+.59,1.10,z+.18,.18,.08,.21,16)
                box(vertices,x+.26,.07,z+.74,.30,.34,.037,17)
                box(vertices,x+.16,.065,z+.79,.57,.03,.13,14)
                for dx in (.22,.61):
                    box(vertices,x+dx,.10,z+.81,.12,.105,.10,21)
            elif kind==STOP:
                box(vertices,x+.15,0,z+.19,.70,.065,.63,18)
                for dx in (.22,.73):
                    box(vertices,x+dx,.065,z+.29,.045,.36,.065,17)
                box(vertices,x+.18,.42,z+.25,.65,.062,.36,19)
                box(vertices,x+.23,.09,z+.28,.52,.25,.033,22)
                box(vertices,x+.81,.06,z+.66,.035,.43,.042,17)
                box(vertices,x+.765,.39,z+.64,.12,.11,.06,19)
            elif kind==SCHOOL:
                box(vertices,x+.055,0,z+.065,.89,.06,.87,9)
                box(vertices,x+.12,.06,z+.13,.76,.53,.58,21)
                box(vertices,x+.08,.59,z+.09,.84,.075,.66,16)
                box(vertices,x+.39,.06,z+.69,.21,.30,.03,17)
                for dx in (.19,.65):
                    box(vertices,x+dx,.24,z+.70,.14,.15,.025,22)
                box(vertices,x+.425,.665,z+.285,.15,.22,.15,18)
                box(vertices,x+.405,.88,z+.265,.19,.06,.19,16)
                box(vertices,x+.20,.06,z+.83,.60,.025,.085,14)
                for dx in (.24,.45,.66):
                    box(vertices,x+dx,.085,z+.84,.095,.006,.064,11)
            elif kind==HOSPITAL:
                box(vertices,x+.055,0,z+.065,.89,.06,.87,9)
                box(vertices,x+.12,.06,z+.12,.76,.76,.69,18)
                box(vertices,x+.09,.82,z+.09,.82,.08,.75,22)
                box(vertices,x+.41,.07,z+.79,.18,.33,.045,17)
                for dx in (.19,.65):
                    box(vertices,x+dx,.26,z+.80,.13,.19,.026,20)
                box(vertices,x+.36,.49,z+.82,.28,.085,.026,16)
                box(vertices,x+.46,.41,z+.82,.08,.25,.026,16)
                box(vertices,x+.18,.90,z+.2,.27,.11,.26,18)
            elif kind==POLICE_STATION:
                box(vertices,x+.07,0,z+.07,.86,.06,.86,9)
                box(vertices,x+.13,.06,z+.13,.74,.62,.68,18)
                box(vertices,x+.10,.68,z+.10,.80,.08,.74,20)
                box(vertices,x+.42,.06,z+.79,.16,.34,.035,17)
                for dx in (.21,.62):
                    box(vertices,x+dx,.35,z+.80,.17,.13,.025,22)
                box(vertices,x+.34,.53,z+.81,.32,.11,.028,20)
                box(vertices,x+.48,.55,z+.839,.04,.06,.015,11)
            elif kind==STATION:
                box(vertices,x+.07,0,z+.07,.86,.06,.86,9)
                box(vertices,x+.12,.06,z+.11,.76,.62,.70,16)
                box(vertices,x+.09,.68,z+.08,.82,.08,.76,18)
                for dx in (.18,.53):
                    box(vertices,x+dx,.09,z+.79,.27,.39,.025,17)
                    box(vertices,x+dx,.44,z+.80,.27,.055,.03,11)
                box(vertices,x+.66,.73,z+.23,.16,.32,.20,9)
                box(vertices,x+.63,1.04,z+.20,.22,.07,.26,16)
            elif kind==CENTER:
                box(vertices,x+.06,0,z+.06,.88,.07,.88,9)
                box(vertices,x+.13,.07,z+.13,.74,.62,.56,18)
                box(vertices,x+.10,.69,z+.10,.80,.08,.64,7)
                box(vertices,x+.23,.08,z+.68,.43,.38,.035,17)
                for dx,material in ((.17,13),(.43,22),(.69,14)):
                    box(vertices,x+dx,.07,z+.77,.17,.19,.15,material)
            elif kind in (PIPE,SEWER):
                box(vertices,x+.28,0,z+.28,.44,.05,.44,18)
                box(vertices,x+.37,.05,z+.37,.26,.038,.26,22 if kind==PIPE else 21)
            elif kind=="power line":
                box(vertices,x+.47,0,z+.47,.06,.47,.06,8)
                box(vertices,x+.35,.41,z+.35,.30,.04,.30,18)
                for a,b in terrain.neighbors(cell):
                    if city.tiles.get((a,b)) in CONDUCTORS:
                        dx,dz = a-x,b-z
                        box(vertices,x+.49+min(0,dx)*.5,.46,z+.49+min(0,dz)*.5,
                            .02+abs(dx)*.5,.02,.02+abs(dz)*.5,2)
            elif kind=="park" or (not water and not shore and (x*23+z*13)%43==0):
                if kind=="park":
                    box(vertices,x+.06,.005,z+.06,.88,.025,.88,12)
                    box(vertices,x+.06,.034,z+.45,.88,.025,.10,9)
                box(vertices,x+.42,0,z+.43,.12,.43,.12,8)
                box(vertices,x+.24,.25,z+.25,.49,.43,.48,7)
                box(vertices,x+.33,.63,z+.33,.31,.23,.31,10)
    return vertices


def rail_geometry(vertices,city,cell,water):
    x,z = cell
    y = elevation(city,cell)
    if water:
        box(vertices,x+.23,y-.10,z+.23,.54,.11,.54,9)
        box(vertices,x+.38,-.20,z+.38,.24,.31,.24,18)
    box(vertices,x+.28,y-.022,z+.28,.44,.026,.44,21)
    for a,b in city.terrain.neighbors(cell):
        if (a,b) not in city.rail.tracks:
            continue
        dx,dz = a-x,b-z
        if dx:
            start = x+.5+.5*min(dx,0)
            box(vertices,start,y-.021,z+.29,.50,.024,.42,9 if water else 21)
            for offset in (.35,.62):
                box(vertices,start,y+.005,z+offset,.50,.013,.028,18)
        else:
            start = z+.5+.5*min(dz,0)
            box(vertices,x+.29,y-.021,start,.42,.024,.50,9 if water else 21)
            for offset in (.35,.62):
                box(vertices,x+offset,y+.005,start,.028,.013,.50,18)


class Renderer:
    def __init__(self):
        self.handles = {}
        self.cursor = None
        self.detail_meshes = {}

    def close(self,ui):
        for handle in self.handles.values():
            ui.mesh_release(handle)
        self.handles.clear()
        for handle in self.detail_meshes.values():
            ui.mesh_release(handle)
        self.detail_meshes.clear()
        if self.cursor is not None:
            ui.mesh_release(self.cursor)
            self.cursor = None

    def traffic_draws(self,ui,city,traffic,overlay,visible):
        poses = array("f")
        for x,y,z,yaw in traffic.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in visible:
                poses.extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        draws = []
        if poses:
            if "car" not in self.detail_meshes:
                v = array("f")
                box(v,-.086,0,-.16,.172,.074,.32,16)
                box(v,-.063,.073,-.067,.126,.055,.14,17)
                for x in (-.091,.066):
                    for z in (-.102,.067):
                        box(v,x,-.013,z,.028,.045,.063,2)
                box(v,-.067,.026,.148,.135,.021,.015,11)
                self.detail_meshes["car"] = ui.mesh_upload(v)
            # Send one compact buffer of XYZ, scale and quaternion per car.
            # The geometry handle is reused; animated transforms change each frame.
            draws.append({"mesh":self.detail_meshes["car"],"transforms":poses,"pick":False})
        if overlay:
            layers = [array("f") for _ in range(3)]
            for tile in traffic.demand.keys() | traffic.waiting.keys() | city.freight.road_load.keys():
                if city.terrain.chunk(tile) not in visible:
                    continue
                x,z = tile
                height = .118 if city.terrain.water(tile) else .044
                layers[traffic.band(city,tile)].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
            for band,transforms in enumerate(layers):
                if not transforms:
                    continue
                if band not in self.detail_meshes:
                    v = array("f")
                    box(v,-.225,0,-.225,.45,.004,.45,13+band)
                    self.detail_meshes[band] = ui.mesh_upload(v)
                draws.append({"mesh":self.detail_meshes[band],"transforms":transforms,"pick":False})
        return draws

    def utility_draws(self,ui,city,view):
        grid = city.power if view=="power" else city.water
        materials = (15,14,19 if view=="power" else 22)
        layers = [array("f") for _ in range(3)]
        for cell,band in grid.bands.items():
            if city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            kind = city.tiles[cell]
            height = .13 if city.terrain.water(cell) else .045
            # Raise building indicators above the roof so they remain visible.
            if kind in ("home","shop"):
                height = 1.24 if kind=="home" else 1.02
            elif kind==PUMP:
                height = .84
            elif kind==PIPE:
                height = .10
            elif kind==TREATMENT:
                height = .48
            elif kind==STATION:
                height = 1.14
            elif kind==POLICE_STATION:
                height = .79
            elif kind==HOSPITAL:
                height = 1.04
            elif kind==SCHOOL:
                height = .96
            elif kind==FACTORY:
                height = 1.21
            elif kind==RAIL_STATION:
                height = .71
            elif kind==COMMUNITY:
                height = .70
            elif kind==CENTER:
                height = .79
            elif kind!="road":
                height = 1.07 if kind=="thermal plant" else .50
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = (view,band)
            if key not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.21,0,-.21,.42,.018,.42,materials[band])
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def waste_draws(self,ui,city,overlay):
        poses = array("f")
        for x,y,z,yaw in city.waste.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                poses.extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        if poses:
            if "truck" not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.11,.025,-.235,.22,.07,.47,17)
                box(vertices,-.107,.09,-.22,.214,.18,.28,7)
                box(vertices,-.098,.097,.07,.196,.15,.15,13)
                box(vertices,-.086,.16,.218,.172,.07,.013,20)
                box(vertices,-.105,.12,-.235,.21,.10,.018,18)
                for x in (-.122,.086):
                    for z in (-.16,-.075,.136):
                        box(vertices,x,0,z,.036,.08,.065,2)
                self.detail_meshes["truck"] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes["truck"],"transforms":poses,"pick":False}
        if not overlay:
            return
        layers = [array("f") for _ in range(3)]
        waste = city.waste
        for cell,kind in city.tiles.items():
            if kind not in WASTE_LOAD and kind!=CENTER or city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            if kind==CENTER:
                band = 0 if cell in waste.centers else 2
                height = .80
            else:
                band = (2 if cell not in waste.reachable else
                        1 if waste.pending.get(cell,0)>=TRUCK_CAPACITY else 0)
                height = 1.24 if kind=="home" else 1.02
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = ("waste",band)
            if key not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.21,0,-.21,.42,.018,.42,13+band)
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def pollution_draws(self,ui,city):
        layers = [array("f") for _ in range(4)]
        sewage = city.sewage
        # Instance a small tile marker over affected surfaces and plant roofs.
        for cell in sewage.pollution.keys() | sewage.active_plants.keys():
            if city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            kind = city.tiles.get(cell)
            height = .135 if city.terrain.water(cell) else .055
            if kind in ("home","shop"):
                height = 1.24 if kind=="home" else 1.02
            elif kind==TREATMENT:
                height = .48
            band = sewage.level(cell)
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = ("pollution",band)
            if key not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.25,0,-.25,.50,.012,.50,(13,11,14,15)[band])
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def fire_draws(self,ui,city,overlay):
        service = city.fire
        layers = {key:array("f") for key in ("engine","flame","smoke","spray")}
        for x,y,z,yaw in service.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                layers["engine"].extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        for cell,incident in service.fires.items():
            if city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            phase = service.clock*7+x*.9+z*.8
            scale = min(1.35,.86+incident.age*.025)
            layers["flame"].extend((x+.48,1.,z+.51,scale*(.89+.12*math.sin(phase)),0.,0.,0.,1.))
            for puff in range(3):
                drift = (service.clock*1.35+puff/3)%1.
                layers["smoke"].extend((x+.51+drift*.51,1.32+drift*1.05,z+.48-drift*.28,
                                        .45+drift*.8,0.,0.,0.,1.))
        for engine in service.engines.values():
            if not engine.returning and engine.spraying and city.terrain.chunk(engine.target) in self.handles:
                x,z = engine.target
                phase = (service.clock*4)%1.
                layers["spray"].extend((x+.5,1.12+phase*.28,z+.5,1.-phase*.5,0.,0.,0.,1.))
        if overlay:
            for band in range(3):
                layers[("coverage",band)] = array("f")
            for cell,kind in city.tiles.items():
                if (kind not in FLAMMABLE and kind!=STATION) or city.terrain.chunk(cell) not in self.handles:
                    continue
                x,z = cell
                distance = service.coverage.get(cell)
                if kind==STATION:
                    band,height = (0 if cell in service.stations else 2),1.14
                else:
                    band = 2 if distance is None else int(distance>RANGE//2)
                    height = 1.24 if kind=="home" else 1.02
                layers[("coverage",band)].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for key,transforms in layers.items():
            if not transforms:
                continue
            mesh_key = ("fire",key)
            if mesh_key not in self.detail_meshes:
                vertices = array("f")
                if key=="engine":
                    box(vertices,-.11,.03,-.23,.22,.10,.46,16)
                    box(vertices,-.104,.13,-.22,.208,.13,.27,16)
                    box(vertices,-.099,.13,.06,.198,.14,.164,16)
                    box(vertices,-.084,.18,.223,.168,.061,.012,20)
                    box(vertices,-.073,.272,.10,.146,.025,.039,22)
                    for x in (-.123,.087):
                        for z in (-.145,.128):
                            box(vertices,x,0,z,.036,.08,.079,2)
                        box(vertices,x+.01,.185,-.203,.024,.024,.21,18)
                elif key=="flame":
                    box(vertices,-.19,-.04,-.15,.38,.28,.30,23)
                    box(vertices,-.12,.15,-.11,.24,.31,.22,23)
                    box(vertices,-.064,.04,-.082,.13,.29,.17,24)
                elif key=="smoke":
                    box(vertices,-.19,0,-.16,.38,.21,.32,2)
                    box(vertices,-.12,.18,-.12,.25,.12,.24,17)
                elif key=="spray":
                    for x,z in ((-.09,-.07),(.02,.05),(.11,-.04),(-.04,.13)):
                        box(vertices,x,abs(x),z,.035,.075,.035,19)
                else:
                    box(vertices,-.21,0,-.21,.42,.018,.42,13+key[1])
                self.detail_meshes[mesh_key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[mesh_key],"transforms":transforms,"pick":False}

    def police_draws(self,ui,city,overlay):
        police = city.police
        poses = array("f")
        for x,y,z,yaw in police.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                poses.extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        if poses:
            if "patrol" not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.094,.018,-.177,.188,.076,.354,20)
                box(vertices,-.096,.061,-.088,.192,.025,.171,18)
                box(vertices,-.073,.093,-.061,.146,.060,.128,17)
                box(vertices,-.071,.153,-.014,.142,.023,.032,22)
                for x in (-.106,.075):
                    for z in (-.115,.067):
                        box(vertices,x,0,z,.031,.064,.058,2)
                self.detail_meshes["patrol"] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes["patrol"],"transforms":poses,"pick":False}
        if not overlay:
            return
        layers = [array("f") for _ in range(5)]
        for cell,kind in city.tiles.items():
            if (kind not in SERVICED and kind!=POLICE_STATION) or city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            if kind==POLICE_STATION:
                band,height = (4 if cell in police.stations else 0),.80
            else:
                risk = police.risk.get(cell,0)
                band = 3 if risk>=6 or cell in police.calls else 2 if risk>=3 else int(cell in police.coverage)
                height = 1.24 if kind=="home" else 1.02
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = ("police",band)
            if key not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.21,0,-.21,.42,.018,.42,(18,13,14,15,22)[band])
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def health_draws(self,ui,city,overlay):
        health = city.health
        poses = array("f")
        for x,y,z,yaw in health.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                poses.extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        if poses:
            if "ambulance" not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.102,.025,-.22,.204,.12,.43,18)
                box(vertices,-.102,.144,-.217,.204,.101,.287,18)
                box(vertices,-.087,.145,.07,.174,.071,.11,20)
                box(vertices,-.072,.246,.024,.144,.024,.035,22)
                box(vertices,-.073,.245,-.118,.146,.014,.036,16)
                box(vertices,-.018,.245,-.171,.036,.014,.142,16)
                for x in (-.116,.082):
                    for z in (-.149,.104):
                        box(vertices,x,0,z,.034,.075,.071,2)
                self.detail_meshes["ambulance"] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes["ambulance"],"transforms":poses,"pick":False}
        if not overlay:
            return
        layers = [array("f") for _ in range(5)]
        for cell,kind in city.tiles.items():
            if kind not in ("home",HOSPITAL) or city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            if kind==HOSPITAL:
                band,height = (4 if cell in health.hospitals else 0),1.04
            else:
                strain = health.strain.get(cell,0)
                band = 3 if cell in health.calls else 2 if strain>=4 else int(cell in health.coverage)
                height = 1.24
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = ("health",band)
            if key not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.21,0,-.21,.42,.018,.42,(18,13,14,15,22)[band])
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def education_draws(self,ui,city,overlay):
        education = city.education
        poses = array("f")
        for x,y,z,yaw in education.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                poses.extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        if poses:
            if "school bus" not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.11,.025,-.245,.22,.113,.49,14)
                box(vertices,-.11,.135,-.24,.22,.11,.405,14)
                box(vertices,-.088,.16,.164,.176,.07,.015,20)
                for x in (-.114,.105):
                    for z in (-.203,-.12,-.037,.046):
                        box(vertices,x,.159,z,.009,.061,.061,17)
                    box(vertices,x,.106,-.24,.009,.02,.405,17)
                for x in (-.125,.089):
                    for z in (-.17,.155):
                        box(vertices,x,0,z,.036,.08,.074,2)
                self.detail_meshes["school bus"] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes["school bus"],"transforms":poses,"pick":False}
        if not overlay:
            return
        layers = [array("f") for _ in range(4)]
        for cell,kind in city.tiles.items():
            if kind not in ("home",SCHOOL) or city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            if kind==SCHOOL:
                band,height = (3 if cell in education.schools else 2),.96
            else:
                waiting = education.students.get(cell,0)-education.enrolled.get(cell,0)
                band = 2 if cell not in education.coverage else int(waiting>0)
                height = 1.24
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = ("education",band)
            if key not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.21,0,-.21,.42,.018,.42,(13,14,15,22)[band])
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def transit_draws(self,ui,city,overlay):
        transit = city.transit
        poses = array("f")
        for x,y,z,yaw in transit.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                poses.extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        if poses:
            if "transit bus" not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.12,.025,-.278,.24,.135,.556,19)
                box(vertices,-.12,.15,-.272,.24,.108,.54,18)
                box(vertices,-.10,.176,.269,.20,.061,.012,20)
                for x in (-.122,.116):
                    for z in (-.23,-.145,-.06,.025,.11,.195):
                        box(vertices,x,.174,z,.006,.062,.067,17)
                box(vertices,-.082,.082,.277,.164,.028,.012,11)
                for x in (-.132,.093):
                    for z in (-.19,.176):
                        box(vertices,x,0,z,.039,.079,.081,2)
                self.detail_meshes["transit bus"] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes["transit bus"],"transforms":poses,"pick":False}
        if not overlay:
            return
        layers = [array("f") for _ in range(3)]
        roads = {road for corridor in transit.corridors.values() for road in corridor.path}
        for x,z in roads:
            if city.terrain.chunk((x,z)) in self.handles:
                height = .127 if city.terrain.water((x,z)) else .052
                layers[0].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for cell,kind in city.tiles.items():
            if kind==STOP and city.terrain.chunk(cell) in self.handles:
                x,z = cell
                band = 1 if cell in transit.stop_options else 2
                layers[band].extend((x+.5,.52,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = ("transit",band)
            if key not in self.detail_meshes:
                vertices = array("f")
                half = .17 if band==0 else .22
                box(vertices,-half,0,-half,half*2,.011,half*2,(13,22,15)[band])
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def freight_draws(self,ui,city,overlay):
        freight = city.freight
        poses = array("f")
        for x,y,z,yaw in freight.poses(city):
            if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                poses.extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        if poses:
            if "freight truck" not in self.detail_meshes:
                vertices = array("f")
                box(vertices,-.12,.025,-.278,.24,.084,.55,2)
                box(vertices,-.116,.107,-.269,.232,.175,.365,21)
                box(vertices,-.120,.28,-.270,.24,.020,.37,11)
                box(vertices,-.103,.106,.108,.206,.151,.158,14)
                box(vertices,-.086,.164,.265,.172,.07,.012,20)
                for x in (-.131,.092):
                    for z in (-.187,-.085,.173):
                        box(vertices,x,0,z,.039,.079,.081,2)
                self.detail_meshes["freight truck"] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes["freight truck"],"transforms":poses,"pick":False}
        if not overlay:
            return
        layers = [array("f") for _ in range(4)]
        for x,z in freight.road_load:
            if city.terrain.chunk((x,z)) in self.handles:
                height = .128 if city.terrain.water((x,z)) else .057
                layers[0].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for cell,kind in city.tiles.items():
            if kind not in (FACTORY,"shop") or city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            if kind==FACTORY:
                band,height = (3 if cell in freight.factories else 2),1.21
            else:
                band,height = (1 if freight.inventory.get(cell,0)>0 else 2),1.02
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if not transforms:
                continue
            key = ("freight",band)
            if key not in self.detail_meshes:
                vertices = array("f")
                half = .17 if not band else .22
                box(vertices,-half,0,-half,2*half,.011,2*half,(14,13,15,22)[band])
                self.detail_meshes[key] = ui.mesh_upload(vertices)
            yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def rail_draws(self,ui,city,overlay):
        rail = city.rail
        layers = {key:array("f") for key in ("passenger","coach","cargo","wagon")}
        for line in rail.routes.values():
            poses = [("passenger",train_pose(city,line.path,line.distance,line.direction))]
            trailing = line.distance-.70*line.direction
            if 0<=trailing<=len(line.path)-1:
                poses.append(("coach",train_pose(city,line.path,trailing,line.direction)))
            for key,(x,y,z,yaw) in poses:
                if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                    layers[key].extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        for delivery in city.freight.trucks.values():
            if delivery.rail_line is None:
                continue
            poses = [("cargo",train_pose(city,delivery.path,delivery.distance))]
            if delivery.distance>=.70:
                poses.append(("wagon",train_pose(city,delivery.path,delivery.distance-.70)))
            for key,(x,y,z,yaw) in poses:
                if city.terrain.chunk((math.floor(x),math.floor(z))) in self.handles:
                    layers[key].extend((x,y,z,1.,0.,math.sin(yaw/2),0.,math.cos(yaw/2)))
        if overlay:
            layers.update(active=array("f"),station=array("f"),offline=array("f"))
            active_tracks = {cell for route in rail.routes.values() for cell in route.path}
            stations = {cell for key in rail.routes for cell in key}
            for x,z in active_tracks:
                if city.terrain.chunk((x,z)) in self.handles:
                    layers["active"].extend((x+.5,elevation(city,(x,z))+.028,z+.5,1.,0.,0.,0.,1.))
            for cell,kind in city.tiles.items():
                if kind==RAIL_STATION and city.terrain.chunk(cell) in self.handles:
                    x,z = cell
                    layers["station" if cell in stations else "offline"].extend((x+.5,.71,z+.5,1.,0.,0.,0.,1.))
        for key,transforms in layers.items():
            if not transforms:
                continue
            mesh_key = ("rail",key)
            if mesh_key not in self.detail_meshes:
                v = array("f")
                if key in ("active","station","offline"):
                    half = .16 if key=="active" else .23
                    box(v,-half,0,-half,2*half,.013,2*half,{"active":13,"station":22,"offline":15}[key])
                else:
                    material = {"passenger":22,"coach":18,"cargo":14,"wagon":21}[key]
                    box(v,-.125,.023,-.32,.25,.07,.64,17)
                    box(v,-.125,.092,-.30,.25,.18,.60,material)
                    box(v,-.115,.269,-.285,.23,.025,.57,18)
                    for x in (-.135,.10):
                        for z in (-.21,.17):
                            box(v,x,.006,z,.035,.065,.074,2)
                    for x in (-.127,.124):
                        for z in (-.22,-.08,.06,.20):
                            box(v,x,.176,z,.005,.073,.092,20 if key!="wagon" else 21)
                    box(v,-.087,.195,.30,.174,.056,.008,20 if key!="wagon" else 21)
                self.detail_meshes[mesh_key] = ui.mesh_upload(v)
            yield {"mesh":self.detail_meshes[mesh_key],"transforms":transforms,"pick":False}

    def quality_draws(self,ui,city):
        layers = [array("f") for _ in range(4)]
        for cell,kind in city.tiles.items():
            if kind not in ("home",COMMUNITY) or city.terrain.chunk(cell) not in self.handles:
                continue
            x,z = cell
            if kind==COMMUNITY:
                band,height = (3 if cell in city.quality.centers else 2),.70
            else:
                score = city.quality.score(city,cell)
                band = 0 if score>=72 else 1 if score>=55 else 2
                height = 1.24
            layers[band].extend((x+.5,height,z+.5,1.,0.,0.,0.,1.))
        for band,transforms in enumerate(layers):
            if transforms:
                key = ("quality",band)
                if key not in self.detail_meshes:
                    vertices = array("f")
                    box(vertices,-.21,0,-.21,.42,.018,.42,(13,14,15,22)[band])
                    self.detail_meshes[key] = ui.mesh_upload(vertices)
                yield {"mesh":self.detail_meshes[key],"transforms":transforms,"pick":False}

    def draw(self,ui,city,camera,aim,traffic,view):
        cx,cz = city.terrain.chunk((int(camera.x),int(camera.z)))
        limit = city.terrain.size//CHUNK
        radius = 3 if camera.distance>35 else 2
        visible = {(x,z) for x in range(max(0,cx-radius),min(limit,cx+radius+1))
                   for z in range(max(0,cz-radius),min(limit,cz+radius+1))}
        # Evict meshes when the camera travels. The city data stays in Python.
        for chunk in self.handles.keys()-visible:
            ui.mesh_release(self.handles.pop(chunk))
        dirty = (visible-self.handles.keys()) | (visible & city.dirty)
        for chunk in sorted(dirty,key=lambda c:(c[0]-cx)**2+(c[1]-cz)**2)[:4]:
            vertices = chunk_vertices(city,chunk)
            if chunk in self.handles:
                ui.mesh_update(self.handles[chunk],vertices)
            else:
                self.handles[chunk] = ui.mesh_upload(vertices)
            city.dirty.discard(chunk)
        draws = [self.handles[c] for c in sorted(self.handles)]
        if aim is not None and city.terrain.contains(aim):
            if self.cursor is None:
                marker = array("f")
                for x,z,w,d in ((.04,.04,.92,.035),(.04,.925,.92,.035),
                                 (.04,.075,.035,.85),(.925,.075,.035,.85)):
                    box(marker,x,.027,z,w,.012,d,11)
                self.cursor = ui.mesh_upload(marker)
            draws.append({"mesh":self.cursor,"at":(aim[0],.17 if city.terrain.water(aim) else 0,aim[1]),"pick":False})
        draws.extend(self.traffic_draws(ui,city,traffic,view=="traffic",self.handles.keys()))
        if view in ("power","water"):
            draws.extend(self.utility_draws(ui,city,view))
        elif view=="pollution":
            draws.extend(self.pollution_draws(ui,city))
        draws.extend(self.waste_draws(ui,city,view=="waste"))
        draws.extend(self.fire_draws(ui,city,view=="fire"))
        draws.extend(self.police_draws(ui,city,view=="security"))
        draws.extend(self.health_draws(ui,city,view=="health"))
        draws.extend(self.education_draws(ui,city,view=="education"))
        draws.extend(self.transit_draws(ui,city,view=="transit"))
        draws.extend(self.freight_draws(ui,city,view=="freight"))
        draws.extend(self.rail_draws(ui,city,view=="rail"))
        if view=="quality":
            draws.extend(self.quality_draws(ui,city))
        eye,target = camera.look()
        # With hover, scene3d returns a world point plus pointer buttons.
        # The game floors the world X/Z to select a tile, even atop a roof.
        return ui.scene3d(draws,eye=eye,target=target,fov=44,near=.2,far=115,
                          height=563,
                          background="#88a9aa",shader=SHADER,hover=True)

