"""Timed scene3d shots and reusable voxel actors for the Builders' return."""

from array import array
import math

from .campaign import FORGE, GRID, OBSERVATORY, SANCTUARY, TEMPLE, VILLAGE
from .hotbar import TOOL_SHADER
from .render import GLOW, quad
from .sanctuary import Sanctuary
from .sky import DAY, sky_draw
from .surroundings import surroundings, upload
from .world import COPPER, FACES, LIT, PLANK, STONE, WATER

DURATION = 60.
CLOAK, FACE, CLOTH = 16,17,18
FLYOVER = (
    (VILLAGE,(15,0,17),(-21,32,-21),(17,26,-4)),
    (FORGE,(16,0,19),(-19,31,-13),(16,25,-17)),
    (TEMPLE,(17,0,20),(20,30,-21),(-16,29,-17)),
    (GRID,(15,0,16),(-18,26,-18),(16,22,-9)),
    (OBSERVATORY,(16,4,22),(17,31,-18),(-17,25,-12)),
)
TITLES = {
    VILLAGE:"The Forgotten Village",
    FORGE:"The Ancient Forge",
    TEMPLE:"The Water Temple",
    GRID:"The Power Grid",
    OBSERVATORY:"The Observatory",
}
# Caption shown until each time, in seconds.
CAPTIONS = (
    (8,"The central key"),(33,"The sanctuary awakens"),(45,"The return passage"),
    (51,"The builders have returned"),
    (DURATION,"You found the way without knowing the destination. Welcome among the builders."),
)


def mix(a,b,t):
    return tuple(x+(y-x)*t for x,y in zip(a,b))


def offset(a,b):
    return tuple(x+y for x,y in zip(a,b))


def ease(t):
    t = min(1.,max(0.,t))
    return t*t*(3.-2.*t)


def shot(campaign,t):
    district = campaign.districts[SANCTUARY]
    key = district.position(district.quest.layout["key_socket"])
    gate = district.position(district.quest.layout["portal"])
    if t<8:
        eye = offset(key,mix((-2,2,-4.6),(1.6,1.8,-2.5),ease(t/8)))
        next_site = campaign.districts[VILLAGE].position(FLYOVER[0][1])
        return eye,offset(key,(.5,1.1,.5)),key,next_site,None,49
    if t<20:
        index = min(4,int((t-8)/2.4))
        region,center,start,end = FLYOVER[index]
        focus = campaign.districts[region].position(center)
        eye = offset(focus,mix(start,end,ease((t-8-index*2.4)/2.4)))
        following = (campaign.districts[FLYOVER[index+1][0]].position(FLYOVER[index+1][1])
                     if index<4 else gate)
        return eye,focus,focus,following,region,57
    if t<33:
        tower = district.position((19,36,17))
        eye = offset(tower,mix((-23,22,-18),(15,13,16),ease((t-20)/13)))
        return eye,tower,tower,None,None,56
    if t<45:
        eye = offset(gate,mix((-10,7,-19),(6,4,-14),ease((t-33)/12)))
        return eye,offset(gate,(0,5,0)),gate,None,None,50
    eye = offset(gate,mix((6,3.8,-12),(3.25,2.4,-9.6),ease((t-45)/15)))
    return eye,offset(gate,(0,1.65,-6.8)),gate,None,None,48


def cuboid(vertices,center,extent,material):
    bounds = [(c-r/2,c+r/2) for c,r in zip(center,extent)]
    for normal,face in FACES:
        quad(vertices,tuple(tuple(bounds[axis][point[axis]] for axis in range(3))
                            for point in face),normal,material)


class FinaleMeshes:
    def __init__(self):
        self.handles = {}
        self.routes = {}     # altitudes of the birds, see surroundings.py

    def release(self,ui):
        for handle in self.handles.values():
            ui.mesh_release(handle)
        self.handles.clear()

    def mesh(self,ui,name,extent=None):
        key = (name,extent)
        if key in self.handles:
            return self.handles[key]
        vertices = array("f")
        if name=="body":
            cuboid(vertices,(0,1.08,0),(.62,.85,.39),CLOAK)
            cuboid(vertices,(0,.77,0),(.54,.17,.41),COPPER)
            cuboid(vertices,(0,1.76,-.015),(.39,.40,.37),FACE)
            cuboid(vertices,(0,1.96,.02),(.43,.11,.44),CLOTH)
            cuboid(vertices,(0,1.37,.19),(.53,.44,.12),CLOTH)
            for x in (-.093,.093):
                cuboid(vertices,(x,1.78,-.206),(.060,.050,.025),PLANK)
        elif name=="leg":
            cuboid(vertices,(0,-.13,0),(.22,.30,.24),CLOTH)
        elif name=="shin":
            cuboid(vertices,(0,-.13,0),(.205,.30,.22),CLOTH)
            cuboid(vertices,(0,-.21,-.06),(.24,.17,.39),PLANK)
        elif name=="arm":
            cuboid(vertices,(0,-.10,0),(.17,.24,.2),CLOAK)
        elif name=="forearm":
            cuboid(vertices,(0,-.09,0),(.155,.20,.18),CLOAK)
            cuboid(vertices,(0,-.21,-.015),(.15,.16,.17),FACE)
        elif name=="key":
            cuboid(vertices,(0,.04,0),(.12,.76,.10),COPPER)
            cuboid(vertices,(0,.41,0),(.37,.27,.11),LIT)
            cuboid(vertices,(.12,-.28,0),(.28,.11,.10),COPPER)
            cuboid(vertices,(.12,-.43,0),(.28,.11,.10),COPPER)
        elif name=="ring":
            for index in range(24):
                angle=index*math.tau/24
                cuboid(vertices,(math.cos(angle)*1.8,math.sin(angle)*1.8,0),(.48,.48,.26),
                       LIT if index%6==0 else COPPER)
        elif name=="glow":
            quad(vertices,((-1,-1,0),(1,-1,0),(1,1,0),(-1,1,0)),(0,0,1),GLOW)
        else:
            material = {"crystal":LIT,"door":COPPER,"water":WATER,"tower":CLOTH,"pulse":LIT}[name]
            cuboid(vertices,(0,0,0),extent or (1,1,1),material)
        self.handles[key] = ui.mesh_upload(vertices)
        return self.handles[key]

    def instance(self,ui,name,at,scale=1.,turn=(0,0,0)):
        extent = scale if isinstance(scale,tuple) else None
        return {"mesh":self.mesh(ui,name,extent),"at":at,"scale":1. if extent else scale,"turn":turn}

    def glow(self,ui,at,radius):
        """Ball of light without a clear edge. The interface turns it to the camera."""
        return {"mesh":self.mesh(ui,"glow"),"at":at,"scale":radius,"glow":True}

    def person(self,ui,base,gait=0.,raised=0.,variation=0,yaw=0.,step=0.,seated=False):
        """A person. `gait`: swing of the legs, in turns; `step`: its pace, from -1 to 1, which bends the knees."""
        turn = yaw/math.tau
        pieces = []

        def limb(names,x,y,length,swing,bend):
            """Two parts: the second one bends at the end of the first."""
            angle = swing*math.tau
            for name,share,part in ((names[0],0,swing),(names[1],1,swing+bend)):
                up, ahead = y-share*length*math.cos(angle), -share*length*math.sin(angle)
                place = (x*math.cos(yaw)+ahead*math.sin(yaw),up,ahead*math.cos(yaw)-x*math.sin(yaw))
                pieces.append(self.instance(ui,name,offset(base,place),1,(turn,part,0)))

        # The hips go down when the legs part.
        hips = .58 if seated else .58-.56*(1-math.cos(gait*math.tau))
        pieces.append(self.instance(ui,"body",offset(base,(0,hips-.58,0)),1,(turn,0,0)))
        for side in (-1,1):
            swing = side*gait
            bend = -.22 if seated else -.17*max(0.,side*step)-.25*max(0.,-swing)
            limb(("leg","shin"),side*.16,hips,.29,.22 if seated else swing,bend)
            limb(("arm","forearm"),side*.40,hips+.79,.22,
                 .1 if seated else -swing+(raised if side==1 else 0.),.09 if seated else .03+abs(gait)*.6)
        if variation:
            tint = "#8aac8f" if variation==1 else "#9a84b5"
            for piece in pieces:
                piece["color"] = tint
        return pieces

    def people(self,ui,gate,t):
        result = []
        arrivals = ((0,39.8,5.2,0),(-2.2,42.1,4.7,1),(2.3,42.9,4.4,2),
                    (-3.4,44.1,3.8,1),(3.3,44.8,3.4,2),(-1.2,46.4,3.1,2),(1.2,47.2,2.9,0),
                    (-4.4,48.,3.0,0),(4.4,48.8,2.7,1),(0,50.,2.2,1))
        for index,(x,start,distance,variation) in enumerate(arrivals):
            if t<start:
                continue
            duration = 11 if index==0 else 6
            walk = ease((t-start)/duration)
            moving = t<start+duration
            z = .15-walk*distance
            if index==0:
                z -= 3.2*ease((t-47)/7.5)
            gait = math.sin((t-start)*7.8)*.075 if moving else 0
            base = offset(gate,(x,(abs(gait)*.25),z))
            raised = .12*ease((t-52)/2.0) if index==0 else 0
            greeting = t-start-duration-.6
            if index%3==1 and 0<greeting<6:
                raised = ease(greeting/.6)*ease((6-greeting)/.6)*(.38+.05*math.sin(greeting*9))
            step = math.cos((t-start)*7.8)*.7 if moving else 0.
            result.extend(self.person(ui,base,gait,raised,variation,step=step))
        return result

    def effects(self,ui,campaign,t,region=None):
        district = campaign.districts[SANCTUARY]
        key = district.position(district.quest.layout["key_socket"])
        gate = district.position(district.quest.layout["portal"])
        if t<8:
            model = [self.instance(ui,"key",offset(key,(.5,1.24+.32*ease(t/2),.5)),1.18,(t*.15,0,0))]
            for i in range(6):
                angle = t*.76+i*math.tau/6
                model.append(self.glow(ui,offset(key,(.5+math.cos(angle)*1.35,
                            1.4+.22*math.sin(2*angle),.5+math.sin(angle)*1.35)),.4))
            return model
        if region:
            center = campaign.districts[region].position(next(point for name,point,_,_ in FLYOVER if name==region))
            return [self.instance(ui,"pulse",offset(center,(i*2-4,.7,-2+i)),(.09,1.4+i*.27,.09))
                    for i in range(5) if (t-8)%2.4>i*.27]
        if t<33:
            basin = district.position((12,29,25))
            amount = ease((t-20)/4)
            models = [self.instance(ui,"water",offset(basin,(.5,.1,.5)),(5.1,.14,4.8))]
            for side in (-1,1):
                models.append(self.instance(ui,"door",offset(basin,(side*(1.25+2.55*amount)+.5,.26,.5)),(2.5,.22,4.8)))
            for index,(x,z) in enumerate(((14,12),(24,12),(14,20),(24,20))):
                rise = ease((t-21-index*.9)/5.)
                if rise:
                    models.append(self.instance(ui,"tower",district.position((x,22+16*rise,z)),(.92,16,.92)))
            for i,(x,y,z) in enumerate(district.quest.layout["rings"]):
                models.append(self.instance(ui,"ring",district.position((x,32.4,z)),1.12,
                                            (0,0,(1-ease((t-25)/7))*(t-20)*.4+i*.14)))
            return models
        models = self.people(ui,gate,t)
        if 52<=t:
            handoff = ease((t-54)/4)
            models.append(self.instance(ui,"key",offset(gate,(.38+1.6*handoff,1.25+handoff*.62,-8.4-.8*handoff)),
                                        .65,(t*.2,0,0)))
        return models


def finale_title(t,region):
    if region:
        return TITLES[region]
    for end,title in CAPTIONS:
        if t<end:
            return title
    return CAPTIONS[-1][1]


def clouds(ui,session,center,t,region):
    """Dust, water and sparks of the finale."""
    if region:
        return []
    district, params, result = session.campaign.districts[SANCTUARY], (*center,DAY), []

    def puff(name,kind,place,material,strength=1.):
        result.extend(session.stage.cloud(ui,session.finale_meshes,name,kind,place,material,params,strength))

    if t<8:
        puff("key","motes",offset(center,(.5,.9,.5)),LIT,ease((t-1.5)/2))
    elif t<33:
        basin = offset(district.position((12,29,25)),(.5,.3,.5))
        for side in (-1,1):
            puff(f"basin{side}","blast",offset(basin,(side*2.4,0,0)),STONE,.5*(1-ease((t-23.5)/1.5)))
        puff("basin","splash",basin,WATER,ease((t-23.5)/2))
        for index,(x,z) in enumerate(((14,12),(24,12),(14,20),(24,20))):
            age = t-21-index*.9
            puff(f"tower{index}","dust",offset(district.position((x,30,z)),(0,.3,0)),STONE,ease(age/.5)*(1-ease((age-4)/1.5)))
        for index,(x,_,z) in enumerate(district.quest.layout["rings"]):
            puff(f"ring{index}","sparks",district.position((x,32.4,z)),LIT,ease((t-30.5)/.6)*(1-ease((t-32)/1)))
    else:
        puff("portal","motes",offset(center,(0,.6,.4)),LIT,ease((t-33)/3))
        puff("opening","blast",offset(center,(0,.1,-.4)),STONE,.35*ease((t-36)/1)*(1-ease((t-39)/2)))
    return result


def banners(ui,session,gate,t):
    """Two flags beside the way of the builders."""
    cloths, draws = [], []
    if t<33:
        return session.fabrics.hang(ui,cloths,None,gate)
    for index,x in enumerate((-6.2,4.2)):
        a,b,c = offset(gate,(x,0,-4.6))
        cloths.append({"name":f"banner {index}","size":(2.2,1.4),"at":(a+1.16,b+4.5,c),"turn":(0.,0.,0.,1.),
                       "pins":"left","color":("#c8443c","#2f7fa8")[index]})
        draws.append({"mesh":upload(ui,session.finale_meshes,("flag pole",),mast),"at":(a,b,c),
                      "params":(*(p-q for p,q in zip(gate,(a,b,c))),DAY)})
    clock = ui.time()
    gust = 4.6+1.5*math.sin(clock*2.1),.4*math.sin(clock*2.3),1.8*math.sin(clock*.9)
    return draws+session.fabrics.hang(ui,cloths,gust,gate,-1.)


def mast(vertices):
    cuboid(vertices,(0,2.7,0),(.11,5.4,.11),COPPER)
    cuboid(vertices,(0,.1,0),(.5,.2,.5),COPPER)
    cuboid(vertices,(0,5.48,0),(.22,.22,.22),LIT)


def draw_finale(ui,session):
    world = session.world
    t = world.finale
    eye,focus,center,next_center,region,fov = shot(session.campaign,t)
    draws = session.mesh.sync_campaign(ui,session.campaign,center,preview=next_center,phase=t)
    draws.extend(session.finale_meshes.effects(ui,session.campaign,t,region))
    draws.extend(clouds(ui,session,center,t,region))
    draws.extend(banners(ui,session,center,t))
    draws.extend(session.flags.draws(ui,session,center))
    draws.append(sky_draw(ui,session.finale_meshes,eye,radius=108.))
    draws.extend(surroundings(ui,session.finale_meshes,session.campaign,center))
    ui.scene3d(draws,eye=eye,target=focus,fov=fov,near=.08,far=115,height=755,
               background="#849aa9" if t<33 else "#77798f",shader=TOOL_SHADER)
    ui.begin_canvas((0,1600),(0,100),height=.084,equal=False,background="#101a22")
    ui.label(finale_title(t,region),(30,56),"#f3d9a1",1.14,"right")
    ui.label("E  Skip",(1380,36),"#b7c9cb",.87,"right")
    ui.end_canvas()
