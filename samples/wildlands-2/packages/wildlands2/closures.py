"""Short campaign endings played over the actual saved mission districts."""

import math

from .campaign import ARCHIVES, AWAKENING, DEPTHS, FORGE, GRID, ISLANDS, OBSERVATORY, TEMPLE, VILLAGE
from .finale import ease
from .hotbar import TOOL_SHADER
from .sky import DAY, sky_draw
from .motion import valley_motion
from .progress import VALLEY
from .staging import film, salute, walk, wave
from .surroundings import surroundings
from .world import LIT, STONE, WATER

STEAM = 23                                   # the white material of render.py
SALUTE = 4.                                  # seconds in front of the new flag
# Caption, shots as (end, eyes, focuses, angle) in the district, whether the flag follows, progress to reach.
CLOSURES = {
    AWAKENING:("The valley gate opens",(
        (4.2,((31.5,3.8,22),(30.2,3.,23.4)),((28.4,2,29.5),(28.4,2.2,29.5)),55),
        (8.5,((30.,3.6,38.5),(29.2,2.7,36.8)),((28.4,2,30),(28.4,1.9,31)),57)),True,"step",10),
    VILLAGE:("Water and light return to the village",(
        (4.,((17,4.2,14),(15.2,3.2,12.2)),((11.5,2,8.5),(11.5,2.6,8.5)),55),
        (8.5,((5,10,10),(22,8,19)),((15,2,26),(15,2,26)),57)),True,"stage",10),
    FORGE:("The ancient forge burns again",(
        (4.,((28,3.6,25),(25.6,3.1,24)),((20.5,2.6,25.5),(20.5,2.8,25.5)),55),
        (8.5,((8,10,19),(26,8,24)),((20,3,24),(20,3,24)),57)),True,"stage",9),
    TEMPLE:("The wheel feeds the observatory",(
        (4.,((18,3.8,12),(16.4,2.8,13.6)),((12.5,2,18.5),(12.5,2.6,18.5)),55),
        (8.5,((5,10,8),(25,9,12)),((14,3,20),(16,4,24)),57)),True,"stage",11),
    OBSERVATORY:("The star map reveals the mine",(
        (4.,((11.6,8.6,23.4),(13.2,7.6,24.8)),((17,6,28.5),(17,6.2,28.5)),55),
        (8.5,((5,9.5,18),(6.4,12,15)),((16,6,26),(16,6,26)),57)),True,"stage",10),
    DEPTHS:("The underground city wakes",(
        (4.,((21.5,-9.4,60.5),(21.2,-10.6,59.6)),((19.5,-11.6,55.5),(19.5,-11.4,55.5)),55),
        (10.,((19,-9,44),(20,-10,50)),((19,-11,57),(19,-11,57)),60)),False,"stage",9),
    GRID:("The five relays power the island lift",(
        (4.,((21,4.6,11),(20,3.8,13)),((15,2.6,17),(15,2.8,17)),55),
        (9.,((-3,20,1),(28,17,4)),((15,3,17),(15,4,17)),57)),True,"online",True),
    ISLANDS:("The sky bridge reaches the archives",(
        (4.5,((12.,32.6,89),(13.6,32.2,88)),((19.6,31.2,84),(19.6,31.2,85.5)),55),
        (11.,((6,41,68),(27,45,81)),((19,30,81),(19,30,84)),57)),False,"stage",10),
    ARCHIVES:("The keeper entrusts you with the central key",(
        (4.5,((22.4,33.6,28.4),(21.7,32.8,33.4)),((21.5,31.4,38.6),(21.5,31.7,38.6)),52),
        (9.5,((22.8,33.2,34.6),(20.6,32.6,35.3)),((21.5,31.6,38.4),(21.5,31.8,38.2)),52)),False,"stage",10),
}


def closure_length(name):
    _, shots, flagged, _, _ = CLOSURES[name]
    return shots[-1][0]+SALUTE*flagged


def completed_closure(session):
    if session.campaign:
        for name, spec in CLOSURES.items():
            if session.world is session.campaign.districts[name].quest:
                return name if getattr(session.world,spec[-2])==spec[-1] else None
    return None


def draw_closure(ui,session,name,t):
    # The mechanisms and the crates are shown around the player.
    position = session.position
    try:
        ending(ui,session,name,t)
    finally:
        session.position = position


def ending(ui,session,name,t):
    campaign, mesh = session.campaign, session.finale_meshes
    district = campaign.districts[name]
    caption, shots, flagged, _, _ = CLOSURES[name]
    shots = [(end,[district.position(eye) for eye in eyes],[district.position(focus) for focus in focuses],angle)
             for end,eyes,focuses,angle in shots]
    last = shots[-1][0]
    number = next(index for index,(region,_,_) in enumerate(VALLEY) if region==name)
    flag = session.flags.cells(session).get(number) if flagged else None

    def solid(x,y,z):
        return campaign.block(x,y,z) not in (None,WATER)

    if flag:
        shots.append(salute(solid,flag,last+SALUTE))
    eye,center,angle = film(shots,t)
    session.position = list(center)
    draws = session.mesh.sync_campaign(ui,campaign,center,name==DEPTHS)

    def puff(key,kind,place,material,strength=1.,drift=(0.,0.,0.)):
        draws.extend(session.stage.cloud(ui,mesh,key,kind,place if flag and key=="flag" else district.position(place),
                                         material,(*center,DAY),strength,drift))

    def person(points,start,pace=1.4,raised=0.,variation=0):
        place,yaw,gait,step = walk(points,t-start,pace)
        draws.extend(mesh.person(ui,place,gait,raised,variation,yaw,step))

    def local(*points):
        return [district.position(point) for point in points]

    late = max(0.,t-shots[0][0])                      # seconds since the second shot
    if name==AWAKENING:
        amount = ease((t-.6)/3)
        draws.append(mesh.instance(ui,"door",district.position((28.35,2.1,29.3)),(.18,2.1,1.8),(amount*.25,0,0)))
        puff("gate","dust",(28.4,1.1,29.3),STONE,.7*(1-ease((t-2.5)/1.5)))
        person(local((29.5,1,25.5),(28.6,1,28),(28.5,1,33)),2.2,1.3)
    elif name==VILLAGE:
        draws.append(mesh.instance(ui,"water",district.position((11.5,2.5+min(t,6.)*.24,8.5)),(.26,.78,.26)))
        puff("well","splash",(11.5,2.6,8.5),WATER,ease(t/2))
        for index,(x,z,turn) in enumerate(((14.4,6.6,-.8),(8.7,6.8,.9),(9.,11.2,2.4))):
            draws.extend(mesh.person(ui,district.position((x,1,z)),0.,wave(t-1.6-index*.5),index,
                                     math.atan2(11.5-x,8.5-z)+math.pi))
    elif name in (FORGE,TEMPLE):
        wheel = district.position((12,1,18) if name==TEMPLE else (20,2,25))
        draws.extend(session.mesh.draw_wheel(ui,wheel,6,.035))
        if name==FORGE:
            draws.append(mesh.instance(ui,"crystal",district.position((21.5,2.35,25.5)),(.7,.19,.3)))
            puff("hearth","sparks",(21.5,2.6,25.5),LIT,ease(t/1.5))
            puff("hood","smoke",(21.5,4.6,25.5),STEAM,ease((t-1)/2)*.35)
        else:
            draws.append(mesh.instance(ui,"pulse",district.position((17.5,5.6,31.5)),(.12,8,.12)))
            puff("wheel","splash",(12.5,1.4,18.5),WATER,ease(t/1.2))
            puff("rise","motes",(17.5,3.,31.5),LIT,ease(late/1.5))
    elif name==OBSERVATORY:
        for index,(x,z) in enumerate(((15,27),(17,27),(16,29),(19,30))):
            if t>.5+index*.6:
                draws.append(mesh.glow(ui,district.position((x+.5,6.1,z+.5)),.5))
        puff("stars","motes",(17,5.8,28.5),LIT,ease((t-2)/1.5))
    elif name==DEPTHS:
        builder = district.position((19.5,-13,55.5))
        draws.extend(mesh.people(ui,builder,40.5+t*.44)[:len(mesh.person(ui,builder))])
        puff("steps","dust",(19.5,-12.9,55),STONE,.3*(1-ease((t-2)/2)))
        for i,z in enumerate((51,54,58)):
            if late>i*.9:
                draws.append(mesh.instance(ui,"pulse",district.position((17.5,-10.8,z+.5)),(.12,3,.12)))
                puff(f"lamp{i}","motes",(17.5,-11.6,z+.5),LIT,.6)
    elif name==GRID:
        for i,(x,_,z) in enumerate(district.quest.layout["relays"]):
            if late>i*.55:
                draws.append(mesh.instance(ui,"pulse",district.position((x+.5,7,z+.5)),(.16,8,.16)))
                puff(f"relay{i}","sparks",(x+.5,3.2,z+.5),LIT,1-ease((late-i*.55-.8)/.6))
    elif name==ISLANDS:
        draws.append(mesh.instance(ui,"pulse",district.position((19.6,30.18,82+min(t,6.)*2.7)),(1.7,.1,1.1)))
        puff("bridge","motes",(19.6,30.3,82+min(t,6.)*2.7),LIT)
        puff("mist","dust",(19.6,27.5,88),STEAM,.5)
        person(local((19.6,30,79.5),(19.6,30,88.5)),1.,1.1)
    elif name==ARCHIVES:
        keeper = district.position((21.5,30,39.4))
        projection = mesh.people(ui,keeper,39.9+t*.12)[:len(mesh.person(ui,keeper))]
        for part in projection:
            part["params"] = (*center,80.)
        draws.extend(projection)
        draws.append(mesh.instance(ui,"key",district.position((21.5,32.4,37.5)),.72,(t*.15,0,0)))
        puff("key","motes",(21.5,31.6,37.5),LIT,ease(t/2)*.7)
    if flag and t>last:
        x,y,z = flag
        person(((x-2.5,y,z+2.5),(x-.7,y,z+1.4)),last,1.6,wave(t-last-1.5))
        puff("flag","motes",(x+.5,y+3.5,z+.5),LIT,1-ease((t-last-2)/1.5))
    draws.extend(valley_motion(ui,session,center,DAY,name==DEPTHS))
    if name!=DEPTHS:
        draws.append(sky_draw(ui,mesh,eye,radius=98.))
        draws.extend(surroundings(ui,mesh,campaign,center))
        draws.extend(session.flags.draws(ui,session,center))
    ui.scene3d(draws,eye=eye,target=center,fov=angle,near=.07,far=105,height=750,
               background="#0a1120" if name==DEPTHS else "#879fac",shader=TOOL_SHADER)
    ui.begin_canvas((0,1600),(0,92),height=.089,equal=False,background="#101a22")
    ui.label(caption,(34,52),"#f3d9a1",1.24,"right")
    ui.label("E  Skip",(1380,36),"#b7c9cb",.88,"right")
    ui.end_canvas()
