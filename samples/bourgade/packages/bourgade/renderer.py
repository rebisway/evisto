"""Build district meshes once and submit their handles to Evisto each frame."""

from array import array
import math
from .terrain import CHUNK

FACES = (
    ((0,1,0),((0,1,1),(1,1,1),(1,1,0),(0,1,0))),
    ((1,0,0),((1,0,0),(1,1,0),(1,1,1),(1,0,1))),
    ((-1,0,0),((0,0,1),(0,1,1),(0,1,0),(0,0,0))),
    ((0,0,1),((1,0,1),(1,1,1),(0,1,1),(0,0,1))),
    ((0,0,-1),((0,0,0),(0,1,0),(1,1,0),(1,0,0))),
)
SHADER = """
vec4 shade(vec3 p, vec3 n, vec2 uv) {
    vec3 palette[13]=vec3[](
        vec3(.32,.44,.28),vec3(.09,.36,.43),vec3(.24,.27,.29),
        vec3(.87,.75,.55),vec3(.56,.23,.16),vec3(.46,.61,.63),
        vec3(.96,.77,.39),vec3(.29,.44,.27),vec3(.46,.33,.23),
        vec3(.72,.67,.53),vec3(.51,.60,.28),vec3(.90,.91,.69),vec3(.52,.63,.40));
    int m=clamp(int(uv.x+.5),0,12);
    vec3 color=palette[m];
    float ground_tone=sin(p.x*.62+sin(p.z*.41))*sin(p.z*.61-p.x*.17);
    float fleck=fract(sin(dot(floor(p.xz*15.),vec2(12.9898,78.233)))*43758.55);
    if(m==0 || m==7 || m==12) color*=.92+.19*ground_tone+.045*fleck;
    if(m==1) {
        float t=param[0].w;
        float ripples=sin(p.z*14.-t*2.+3.*sin(p.x*3.1+t*.9));
        color=mix(color,vec3(.20,.56,.58),.16+.19*smoothstep(.15,.94,ripples));
    }
    if(m==9) {
        vec2 face=abs(n.x)>.5?p.zy:p.xy;
        color*=.81+.19*smoothstep(.03,.07,fract(face.y*8.));
    }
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
            if kind=="road":
                if water:
                    box(vertices,x,.02,z,1,.12,1,9)
                    box(vertices,x+.12,-.17,z+.12,.14,.24,.14,9)
                    box(vertices,x+.74,-.17,z+.74,.14,.24,.14,9)
                road_y = .145 if water else .012
                box(vertices,x+.04,road_y,z+.04,.92,.022,.92,2)
                for a,b in terrain.neighbors(cell):
                    if city.tiles.get((a,b))!="road":
                        continue
                    vx,vz = a-x,b-z
                    box(vertices,x+.5+min(0,vx)*.43-(.035 if not vx else 0),road_y+.025,
                        z+.5+min(0,vz)*.43-(.035 if not vz else 0),
                        .43 if vx else .07,.008,.43 if vz else .07,
                        11 if cell in city.connected else 8)
            elif kind in ("home","shop"):
                height = (.57+.007*city.people.get(cell,0)) if kind=="home" else .85
                box(vertices,x+.11,0,z+.11,.78,height,.78,3 if kind=="home" else 5)
                for dx in (.24,.60):
                    box(vertices,x+dx,height*.39,z+.09,.15,.17,.045,
                        6 if city.connected_to_road(cell) else 2)
                if kind=="home":
                    roof(vertices,x+.115,height,z+.115)
                else:
                    box(vertices,x+.07,height,z+.07,.86,.13,.86,2)
                    box(vertices,x+.11,.2,z+.02,.78,.13,.14,4)
            elif kind=="park" or (not water and not shore and (x*23+z*13)%43==0):
                if kind=="park":
                    box(vertices,x+.06,.005,z+.06,.88,.025,.88,12)
                    box(vertices,x+.06,.034,z+.45,.88,.025,.10,9)
                box(vertices,x+.42,0,z+.43,.12,.43,.12,8)
                box(vertices,x+.24,.25,z+.25,.49,.43,.48,7)
                box(vertices,x+.33,.63,z+.33,.31,.23,.31,10)
    return vertices


class Renderer:
    def __init__(self):
        self.handles = {}
        self.cursor = None

    def close(self,ui):
        for handle in self.handles.values():
            ui.mesh_release(handle)
        self.handles.clear()
        if self.cursor is not None:
            ui.mesh_release(self.cursor)
            self.cursor = None

    def draw(self,ui,city,camera,aim):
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
        eye,target = camera.look()
        # With hover, scene3d returns a world point plus pointer buttons.
        # The game floors the world X/Z to select a tile, even atop a roof.
        return ui.scene3d(draws,eye=eye,target=target,fov=44,near=.2,far=115,
                          height=650,background="#88a9aa",shader=SHADER,hover=True)

