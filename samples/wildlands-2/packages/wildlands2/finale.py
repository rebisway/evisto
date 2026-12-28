"""Timed scene3d shots and reusable voxel actors for the Builders' return."""

from array import array
import math

from .campaign import FORGE, GRID, OBSERVATORY, SANCTUARY, TEMPLE, VILLAGE
from .render import SHADER, quad
from .sanctuary import Sanctuary
from .world import COPPER, FACES, LIT, PLANK, WATER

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
    VILLAGE:("The Forgotten Village","Le Village oublié"),
    FORGE:("The Ancient Forge","La Forge ancienne"),
    TEMPLE:("The Water Temple","Le Temple des eaux"),
    GRID:("The Power Grid","Le Réseau énergétique"),
    OBSERVATORY:("The Observatory","L’Observatoire"),
}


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
            cuboid(vertices,(0,-.27,0),(.22,.55,.24),CLOTH)
            cuboid(vertices,(0,-.49,-.06),(.24,.17,.39),PLANK)
        elif name=="arm":
            cuboid(vertices,(0,-.19,0),(.17,.39,.2),CLOAK)
            cuboid(vertices,(0,-.41,-.015),(.15,.16,.18),FACE)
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
        else:
            material = {"crystal":LIT,"door":COPPER,"water":WATER,"tower":CLOTH,"pulse":LIT}[name]
            cuboid(vertices,(0,0,0),extent or (1,1,1),material)
        self.handles[key] = ui.mesh_upload(vertices)
        return self.handles[key]

    def instance(self,ui,name,at,scale=1.,turn=(0,0,0)):
        extent = scale if isinstance(scale,tuple) else None
        return {"mesh":self.mesh(ui,name,extent),"at":at,"scale":1. if extent else scale,"turn":turn}

    def person(self,ui,base,gait=0.,raised=0.,variation=0,yaw=0.):
        turn = yaw/math.tau
        def side_offset(x,y):
            return offset(base,(x*math.cos(yaw),y,-x*math.sin(yaw)))
        pieces = [self.instance(ui,"body",base,1,(turn,0,0))]
        for side in (-1,1):
            pieces.append(self.instance(ui,"leg",side_offset(side*.16,.58),1,
                                        (turn,side*gait,0)))
            pieces.append(self.instance(ui,"arm",side_offset(side*.40,1.37),1,
                                        (turn,-side*gait+(raised if side==1 else 0.),0)))
        if variation:
            tint = "#8aac8f" if variation==1 else "#9a84b5"
            for piece in pieces:
                piece["color"] = tint
        return pieces

    def people(self,ui,gate,t,after=False):
        result = []
        arrivals = ((0,39.8,5.2,0),(-2.2,42.1,4.7,1),(2.3,42.9,4.4,2),
                    (-3.4,44.1,3.8,1),(3.3,44.8,3.4,2))
        for index,(x,start,distance,variation) in enumerate(arrivals):
            if t<start:
                continue
            duration = 11 if index==0 else 6
            walk = ease((t-start)/duration)
            moving = t<start+duration
            z = .15-walk*distance
            if index==0:
                z -= 3.2*ease((t-47)/7.5)
            if after and index==0:
                x = -2.3
            gait = math.sin((t-start)*7.8)*.075 if moving else 0
            base = offset(gate,(x,(abs(gait)*.25),z))
            raised = .12*ease((t-52)/2.0) if index==0 and not after else 0
            result.extend(self.person(ui,base,gait,raised,variation))
        return result

    def effects(self,ui,campaign,t,region=None):
        district = campaign.districts[SANCTUARY]
        key = district.position(district.quest.layout["key_socket"])
        gate = district.position(district.quest.layout["portal"])
        if t<8:
            model = [self.instance(ui,"key",offset(key,(.5,1.24+.32*ease(t/2),.5)),1.18,(t*.15,0,0))]
            for i in range(6):
                angle = t*.76+i*math.tau/6
                model.append(self.instance(ui,"crystal",offset(key,(.5+math.cos(angle)*1.35,
                            1.4+.22*math.sin(2*angle),.5+math.sin(angle)*1.35)),(.18,.37,.18),(t*.1,0,.125)))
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


def draw_finale(ui,session):
    world = session.world
    t = world.finale
    eye,focus,center,next_center,region,fov = shot(session.campaign,t)
    draws = session.mesh.sync_campaign(ui,session.campaign,center,preview=next_center,phase=t)
    draws.extend(session.finale_meshes.effects(ui,session.campaign,t,region))
    ui.scene3d(draws,eye=eye,target=focus,fov=fov,near=.08,far=115,height=755,
               background="#849aa9" if t<33 else "#77798f",shader=SHADER)
    french = str(ui.lang).lower().startswith("fr")
    language = int(french)
    if region:
        title = TITLES[region][language]
    elif t<8:
        title = ("The central key","La clé centrale")[language]
    elif t<33:
        title = ("The sanctuary awakens","Le sanctuaire s’éveille")[language]
    elif t<45:
        title = ("The return passage","Le passage du retour")[language]
    elif t<51:
        title = ("The builders have returned","Les bâtisseurs sont de retour")[language]
    else:
        title = ("You found the way without knowing the destination. Welcome among the builders.",
                 "Vous avez retrouvé le chemin sans connaître la destination. Bienvenue parmi les bâtisseurs.")[language]
    ui.begin_canvas((0,1600),(0,100),height=.084,equal=False,background="#101a22")
    ui.label(title,(30,56),"#f3d9a1",1.14,"right")
    ui.label(("E   Skip","E   Passer")[language],(1380,36),"#b7c9cb",.87,"right")
    ui.end_canvas()
