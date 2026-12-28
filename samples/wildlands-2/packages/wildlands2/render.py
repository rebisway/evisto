from array import array

from .world import CHUNK, FACES, WATER

SHADER = """
vec4 shade(vec3 p, vec3 normal, vec2 uv) {
    int item=int(uv.x+.5);
    vec3 n=normalize(normal);
    vec3 color=vec3(.27,.49,.28);
    if(item==1 && n.y<.5) color=vec3(.37,.27,.17);
    if(item==2) color=vec3(.42,.50,.53);
    if(item==3) color=vec3(.68,.46,.24);
    if(item==4) color=vec3(.24,.57,.60);
    vec2 cell=abs(n.y)>.5?p.xz:(abs(n.x)>.5?p.zy:p.xy);
    float grain=fract(sin(dot(floor(cell*9.),vec2(17.2,69.3)))*45758.2);
    if(item==5) color=mix(vec3(.25,.23,.18),vec3(.21,.60,.44),smoothstep(.38,.72,grain));
    if(item==6) color=mix(vec3(.33,.32,.30),vec3(.66,.27,.12),smoothstep(.38,.72,grain));
    if(item==7) color=mix(vec3(.22,.20,.19),vec3(.52,.27,.17),grain);
    if(item==8) color=mix(vec3(.71,.32,.09),vec3(1.,.75,.24),grain);
    if(item==9) color=mix(vec3(.56,.12,.04),vec3(1.,.91,.54),grain);
    float lines=1.-.19*(1.-smoothstep(.028,.065,fract(cell.y*4.)));
    if(item==3) color*=lines;
    color*=.81+.20*grain;
    color*=.65+.46*max(dot(n,normalize(vec3(-.5,.9,-.35))),0.);
    return vec4(color,1.);
}
"""


def quad(vertices, corners, normal, material):
    for i in (0,1,2,0,2,3):
        vertices.extend((*corners[i],*normal,material,0))


class TerrainMesh:
    def __init__(self):
        self.handles = {}
        self.uploads = self.updates = 0
        self.water = None

    def release(self, ui):
        for handle in self.handles.values():
            ui.mesh_release(handle)
        self.handles.clear()
        if self.water is not None:
            ui.mesh_release(self.water)
            self.water = None

    def sync(self,ui,world):
        for chunk in sorted(world.dirty)[:6]:
            vertices = array("f")
            cx,cz = chunk
            for x in range(cx*CHUNK,(cx+1)*CHUNK):
                for z in range(cz*CHUNK,(cz+1)*CHUNK):
                    for y in (0,1):
                        material = world.blocks.get((x,y,z))
                        if material is None:
                            continue
                        for normal,corners in FACES:
                            a,b,c = normal
                            if (x+a,y+b,z+c) not in world.blocks:
                                quad(vertices,tuple((x+i,y+j,z+k) for i,j,k in corners),normal,material)
            if vertices:
                if chunk in self.handles:
                    ui.mesh_update(self.handles[chunk],vertices)
                    self.updates += 1
                else:
                    self.handles[chunk] = ui.mesh_upload(vertices)
                    self.uploads += 1
            elif chunk in self.handles:
                ui.mesh_release(self.handles.pop(chunk))
            world.dirty.remove(chunk)
        if self.water is None:
            vertices = array("f")
            width,length = len(world.data["rows"][0]),len(world.data["rows"])
            quad(vertices,((0,-.17,length),(width,-.17,length),(width,-.17,0),(0,-.17,0)),(0,1,0),WATER)
            self.water = ui.mesh_upload(vertices)
        return [self.water,*self.handles.values()]
