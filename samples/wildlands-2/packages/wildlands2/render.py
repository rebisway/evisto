from array import array
import math

from .world import CHUNK, FACES, FLOWER, PLANK, TUFT, WATER

GLOW = 22                    # ball of light, see FinaleMeshes.glow

SHADER = """
const int QUALITY=2;
float hash2(vec2 p) {
    vec3 q=fract(vec3(p.xyx)*.1031);
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float valueNoise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    vec2 w=f*f*(3.-2.*f);
    return mix(mix(hash2(i),hash2(i+vec2(1,0)),w.x),
               mix(hash2(i+vec2(0,1)),hash2(i+1.),w.x),w.y);
}
float weather(vec2 p) {
    if(QUALITY==0) return .66*valueNoise(p)+.34*valueNoise(p*2.13);
    return .54*valueNoise(p)+.27*valueNoise(p*2.13)+.13*valueNoise(p*4.29)+.06*valueNoise(p*8.6);
}
vec3 sky(vec3 d, float light) {
    bool night=light>2.5 && light<3.5;
    float up=max(d.y,0.);
    vec3 low=night?vec3(.10,.14,.24):vec3(.74,.84,.84);
    vec3 high=night?vec3(.015,.025,.075):vec3(.20,.43,.68);
    vec3 color=mix(low,high,pow(up,.55));
    vec3 toSun=normalize(vec3(-.55,.62,-.42));
    float glow=max(dot(d,toSun),0.);
    if(night) {
        vec2 grid=d.xz/(.35+up)*46.;
        float star=hash2(floor(grid));
        color+=vec3(.8,.86,1.)*step(.984,star)*smoothstep(.42,.08,length(fract(grid)-.5))*smoothstep(.04,.3,up);
        color+=vec3(.85,.9,1.)*smoothstep(.9988,.9993,glow)+vec3(.10,.13,.2)*pow(glow,40.);
    } else {
        color+=vec3(1.,.86,.55)*(smoothstep(.9985,.9995,glow)+.30*pow(glow,24.)+.14*pow(glow,4.));
    }
    vec2 drift=d.xz/(up+.16)*1.25+vec2(param[0].w*.006,0.);
    float cloud=smoothstep(.50,.76,weather(drift))*smoothstep(.02,.24,up);
    vec3 lit=night?vec3(.12,.15,.23):mix(vec3(.78,.84,.88),vec3(1.,.98,.92),weather(drift*1.9+.07));
    return mix(color,lit,cloud*(night?.5:.86));
}
vec4 shade(vec3 p, vec3 normal, vec2 uv) {
    int item=int(uv.x+.5);
    vec3 n=normalize(normal);
    // The dome normals point to the camera.
    if(item==19) return vec4(sky(-n,param[3].w),1.);
    if(item==22) {
        // Ball of light on a card facing the camera. The view has no transparency:
        // pixels are dropped at random, more and more towards the rim.
        float r=length(p.xy), t=param[0].w;
        float wave=valueNoise(p.xy*2.6+vec2(t*.5,-t*.7));
        float density=pow(max(0.,1.-r*(.92+.16*wave)),2.1)*1.9*(.92+.08*sin(t*2.3));
        float grain=fract(52.9829189*fract(dot(floor(gl_FragCoord.xy)+5.588*floor(mod(t*60.,64.)),vec2(.06711056,.00583715))));
        if(density<=grain) discard;
        vec3 light=mix(vec3(1.,.60,.18),vec3(1.,.85,.48),smoothstep(.75,.3,r));
        return vec4(mix(light,vec3(1.,.98,.88),smoothstep(.36,.05,r)),1.);
    }
    if(item==20 || item==21) {
        // Grass blades and flowers cut out of crossed cards.
        float across=p.x*12.;
        float height=fract(p.y);
        float blade=hash2(vec2(floor(across),floor(p.x)+floor(p.z)*7.));
        if(height>.16+.42*blade || abs(fract(across)-.5)>.42-height*.55) discard;
    }
    bool top=abs(n.y)>.5;
    vec2 cell=top?p.xz:(abs(n.x)>.5?p.zy:p.xy);
    float footprint=max(length(dFdx(cell)),length(dFdy(cell)));
    float coarse=weather(cell*.39);
    float detail=mix(weather(cell*5.4),.5,smoothstep(.03,.24,footprint));
    float flecks=mix(valueNoise(cell*24.),.5,smoothstep(.012,.065,footprint));
    vec3 color=mix(vec3(.12,.22,.11),vec3(.39,.48,.20),smoothstep(.21,.76,coarse));
    if(item==1 && !top) {
        float soil=weather(cell*vec2(4.,13.));
        color=mix(vec3(.18,.12,.08),vec3(.44,.30,.15),soil);
        color=mix(color,vec3(.29,.40,.15),smoothstep(.79,.98,fract(p.y))*detail);
    } else if(item==1) {
        color=mix(color,vec3(.55,.53,.26),smoothstep(.58,.8,detail)*.48);
    }
    if(item==2 || item==11 || item==14) {
        vec2 face=cell;
        if(!top) face.x+=floor(face.y*2.4)*.36;
        vec2 scale=item==2?vec2(1.65,2.4):vec2(1.85,3.15);
        vec2 seams=fract(face*scale+(detail-.5)*.11);
        float edge=min(min(seams.x,1.-seams.x),min(seams.y,1.-seams.y));
        float aa=max(.012,footprint*.63);
        float joints=smoothstep(.018-aa,.045+aa,edge);
        float chip=hash2(floor(face*scale));
        vec3 dark=item==2?vec3(.18,.24,.28):vec3(.23,.24,.23);
        vec3 pale=item==2?vec3(.57,.61,.58):vec3(.62,.54,.42);
        color=mix(dark,pale,.28*chip+.47*coarse+.25*detail);
        float strata=sin((cell.y+weather(cell*.6)*.41)*33.);
        color*=.82+.13*joints+.1*flecks+.07*strata;
        color+=vec3(.11)*smoothstep(.035,.076,edge)*(1.-smoothstep(.077,.16,edge));
        float moss=smoothstep(item==14?.33:.56,.78,weather(cell*.62+vec2(8.,3.)));
        color=mix(color,mix(vec3(.15,.23,.09),vec3(.43,.48,.16),detail),
                  moss*(item==14?.88:.51));
    }
    if(item==3 || item==7) {
        float row=floor(cell.y*4.);
        vec2 board=vec2(cell.x+hash2(vec2(row,4.))*4.,cell.y);
        float grain=valueNoise(board*vec2(2.2,38.)+vec2(0.,valueNoise(board*3.)*2.1));
        float seam=min(fract(board.y*4.),1.-fract(board.y*4.));
        color=mix(vec3(.17,.085,.044),vec3(.57,.35,.17),grain*.64+coarse*.36);
        color*=mix(.48,1.,smoothstep(.02,.07+footprint,seam));
        color*=.8+.28*hash2(vec2(floor(board.x*.5),row));
    }
    if(item==4 || item==12) {
        float t=param[0].w;
        vec2 flow=cell+vec2(0.,t*(top?.4:2.9));
        float ribbon=weather(flow*vec2(5.,top?4.:.8));
        float foam=valueNoise(flow*vec2(12.,top?9.:1.65))*.36+ribbon*.64;
        color=mix(vec3(.055,.25,.31),vec3(.49,.81,.82),smoothstep(.24,.74,foam));
        color=mix(color,vec3(.86,.95,.93),smoothstep(.66,.83,foam)*(top?.45:1.));
    }
    if(item==20) color=mix(vec3(.16,.29,.09),vec3(.55,.64,.24),fract(p.y)*2.);
    if(item==21) {
        float kind=hash2(floor(p.xz)+3.);
        vec3 petal=kind<.4?vec3(.93,.78,.24):kind<.7?vec3(.82,.38,.45):vec3(.75,.76,.95);
        color=mix(vec3(.20,.35,.11),petal,smoothstep(.24,.3,fract(p.y)));
    }
    if(item==5) color=mix(vec3(.23,.22,.15),vec3(.29,.63,.45),smoothstep(.4,.69,detail));
    if(item==6) color=mix(vec3(.27,.29,.29),vec3(.57,.24,.12),smoothstep(.4,.68,detail));
    if(item==8) color=mix(vec3(.41,.19,.09),vec3(.96,.69,.27),detail);
    if(item==9) color=mix(vec3(.67,.23,.055),vec3(1.,.88,.45),detail);
    if(item==10) {
        float leaves=weather(cell*8.);
        color=mix(vec3(.07,.18,.09),vec3(.45,.55,.18),leaves*.63+coarse*.37);
        color*=.78+.24*detail;
    }
    // Plumage of the birds: white, dark, beak.
    if(item==23) color=vec3(.93,.92,.88);
    if(item==24) color=vec3(.20,.21,.26);
    if(item==25) color=vec3(.93,.55,.16);
    if(item==13) color=mix(vec3(.43,.68,.71),vec3(.85,.96,.96),detail);
    if(item==16) color=mix(vec3(.12,.22,.35),vec3(.31,.44,.55),detail);
    if(item==17) color=mix(vec3(.36,.20,.11),vec3(.81,.59,.37),detail);
    if(item==18) color=mix(vec3(.27,.29,.34),vec3(.54,.56,.52),detail);
    if(param[3].w>79. && item>=16 && item<=18) {
        float beam=.45+.45*sin(p.y*59.-param[0].w*8.);
        if(beam<.18) discard;
        return vec4(mix(vec3(.10,.41,.62),vec3(.62,.95,1.),beam),1.);
    }
    if(item==15) {
        float t=param[0].w;
        if(param[3].w>=10.) {
            float reveal=smoothstep(33.,42.,param[3].w-10.);
            if(reveal<.999 && (reveal<=0. || weather(p.xy*1.6)>.23+reveal*.62)) discard;
        }
        vec2 swirl=cell+vec2(.17*t,-.34*t);
        float shimmer=weather(swirl*3.1+vec2(sin(t+cell.y),cos(t*.7+cell.x)));
        color=mix(vec3(.25,.13,.69),vec3(.57,.98,1.),smoothstep(.26,.72,shimmer));
        return vec4(color,1.);
    }
    float sun=max(dot(n,normalize(vec3(-.55,.86,-.42))),0.);
    // Cool light from the sky, warm light from the sun, darker corners from uv.y.
    float corner=1.-.17*clamp(uv.y,0.,3.);
    color*=(vec3(.55,.63,.72)*(.86+.18*n.y)+vec3(.68,.56,.37)*sun)*corner;
    if((item==4 || item==12) && top) {
        vec3 view=normalize(p-param[3].xyz-vec3(0.,1.6,0.));
        float rim=pow(1.-min(1.,abs(view.y)),3.);
        if(param[3].w>.5) color=mix(color,vec3(.66,.80,.86),rim*.55);
    }
    if(item==9) color+=vec3(.29,.115,.019);
    // The haze hides the edge of the chunks drawn, see settings.VALLEY.
    float sight=QUALITY==0?34.:QUALITY==1?44.:54.;
    if(param[3].w>1.5 && param[3].w<2.5) {
        float lamp=1.-smoothstep(2.,21.,distance(p,param[3].xyz));
        color*=vec3(.28,.39,.45)+vec3(.84,.80,.69)*lamp;
        if(item==9) color+=vec3(.21,.21,.08);
    } else if(param[3].w>2.5 && param[3].w<3.5) {
        color*=item==9?vec3(1.05,.95,.8):vec3(.24,.31,.50);
        color=mix(color,vec3(.09,.13,.22),smoothstep(sight*.33,sight-2.,distance(p,param[3].xyz))*.92);
    } else if(param[3].w>.5) {
        float haze=smoothstep(sight*.37,param[3].w<1.5?sight:sight*1.48,distance(p,param[3].xyz));
        color=mix(color,vec3(.72,.82,.82),haze*(param[3].w<1.5?.86:.6));
    }
    return vec4(color,1.);
}
"""


def quad(vertices, corners, normal, material, shades=(0,0,0,0)):
    # Split along the lighter diagonal, so that dark corners stay round.
    order = (0,1,2,0,2,3) if shades[0]+shades[2] <= shades[1]+shades[3] else (1,2,3,1,3,0)
    for i in order:
        vertices.extend((*corners[i],*normal,material,shades[i]))


def corner_shades(block, corners, normal):
    """Number of blocks around each corner of a face, on its open side."""
    axis = 0 if normal[0] else 1 if normal[1] else 2
    layer = corners[0][axis]-(normal[axis] < 0)
    result = []
    for x,y,z in corners:
        if axis == 0:
            cells = ((layer,y-1,z-1),(layer,y-1,z),(layer,y,z-1),(layer,y,z))
        elif axis == 1:
            cells = ((x-1,layer,z-1),(x-1,layer,z),(x,layer,z-1),(x,layer,z))
        else:
            cells = ((x-1,y-1,layer),(x-1,y,layer),(x,y-1,layer),(x,y,layer))
        result.append(sum(block(*cell) for cell in cells))
    return result


class TerrainMesh:
    def __init__(self):
        self.handles = {}
        self.uploads = self.updates = 0
        self.water = None
        self.wheel = None
        self.wheel_blades = -1
        self.wheel_turn = 0.
        self.corners = True     # darker corners

    def release(self, ui):
        for handle in self.handles.values():
            ui.mesh_release(handle)
        self.handles.clear()
        if self.wheel is not None:
            ui.mesh_release(self.wheel)
            self.wheel = None
            self.wheel_blades = -1
        if self.water is not None:
            ui.mesh_release(self.water)
            self.water = None

    def draw_wheel(self, ui, at, blades, dt):
        if blades == 6:
            self.wheel_turn = (self.wheel_turn + dt*.21)%1.
        if self.wheel_blades != blades:
            vertices = array("f")
            def beam(angle, width, start, end):
                sn,cs = math.sin(angle),math.cos(angle)
                corners = tuple((cs*x-sn*y,sn*x+cs*y,z)
                                for x,y,z in ((start,-width,-.28),(end,-width,-.28),
                                (end,width,-.28),(start,width,-.28),(start,-width,.28),
                                (end,-width,.28),(end,width,.28),(start,width,.28)))
                for face,normal in (((0,3,2,1),(0,0,-1)),((4,5,6,7),(0,0,1)),
                                    ((0,1,5,4),(sn,-cs,0)),((3,7,6,2),(-sn,cs,0)),
                                    ((0,4,7,3),(-cs,-sn,0)),((1,2,6,5),(cs,sn,0))):
                    quad(vertices,tuple(corners[i] for i in face),normal,PLANK)
            beam(0,.35,-.65,.65)
            for index in range(blades):
                beam(index*math.tau/6,.30,.15,2.4)
            if self.wheel is None:
                self.wheel = ui.mesh_upload(vertices)
            else:
                ui.mesh_update(self.wheel,vertices)
            self.wheel_blades = blades
        x,y,z = at
        return [{"mesh":self.wheel,"at":(x+.5,y+2.35,z+.5),"turn":(0,0,self.wheel_turn)}]

    def sync_campaign(self, ui, campaign, position, underground=False, preview=None, phase=None):
        visible,upcoming,preview_center = campaign.stream(position,preview)
        for chunk in self.handles.keys() - campaign.loaded:
            ui.mesh_release(self.handles.pop(chunk))
        def nearest(chunks, center):
            cx,cz = center
            return sorted(campaign.dirty & chunks,key=lambda cell:
                          ((cell[0]-cx)**2+(cell[1]-cz)**2,cell))
        visible_work = nearest(visible,campaign.center)
        incoming_work = nearest(upcoming-visible,preview_center) if preview_center else []
        budget = 5 if phase is not None else 3
        reserved = min(3,len(incoming_work))
        selected = visible_work[:budget-reserved]
        selected += incoming_work[:budget-len(selected)]
        for chunk in selected:
            vertices = array("f")
            seen = {}

            def filled(*cell):
                if cell not in seen:
                    seen[cell] = campaign.block(*cell) is not None
                return seen[cell]

            for corners,normal,material in campaign.faces(chunk):
                flat = material in (WATER,TUFT,FLOWER)
                quad(vertices,corners,normal,material,
                     (0,0,0,0) if flat or not self.corners else corner_shades(filled,corners,normal))
            if vertices:
                if chunk in self.handles:
                    ui.mesh_update(self.handles[chunk],vertices)
                    self.updates += 1
                else:
                    self.handles[chunk] = ui.mesh_upload(vertices)
                    self.uploads += 1
            campaign.dirty.remove(chunk)
        mode = 10+phase if phase is not None else 2 if underground else 1
        return [{"mesh":self.handles[chunk],"params":(*position,mode)}
                for chunk in sorted(visible & self.handles.keys())]

    def sync(self,ui,world):
        for chunk in sorted(world.dirty)[:6]:
            vertices = array("f")
            cx,cz = chunk
            for x in range(cx*CHUNK,(cx+1)*CHUNK):
                for z in range(cz*CHUNK,(cz+1)*CHUNK):
                    for y in range(4):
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
