"""Short campaign endings played over the actual saved mission districts."""

from .campaign import ARCHIVES, AWAKENING, DEPTHS, FORGE, GRID, ISLANDS, OBSERVATORY, TEMPLE, VILLAGE
from .finale import ease, mix, offset
from .render import SHADER

CLOSURES = {
    AWAKENING:("The valley gate opens","La porte de la vallée s’ouvre",(28,1,29),(-8,4,-10),(3,7,-5),"step",10),
    VILLAGE:("Water and light return to the village","L’eau et la lumière reviennent au village",(15,2,26),(-10,6,-18),(7,6,-7),"stage",10),
    FORGE:("The ancient forge burns again","La forge ancienne se rallume",(20,3,24),(-12,7,-9),(6,5,-12),"stage",9),
    TEMPLE:("The wheel feeds the observatory","La roue alimente l’observatoire",(14,3,20),(-9,7,-12),(11,6,-8),"stage",11),
    OBSERVATORY:("The star map reveals the mine","La carte des étoiles révèle la mine",(16,6,26),(-10,7,-10),(7,7,-10),"stage",10),
    DEPTHS:("The underground city wakes","La cité souterraine se rallume",(19,-11,57),(-6,2,-7),(3,1,-9),"stage",9),
    GRID:("The five relays power the island lift","Les cinq relais alimentent l’ascenseur des îles",(15,3,17),(-18,17,-16),(13,14,-13),"online",True),
    ISLANDS:("The sky bridge reaches the archives","Le pont aérien rejoint les archives",(19,30,81),(-15,13,-13),(8,15,2),"stage",10),
    ARCHIVES:("The keeper entrusts you with the central key","Le gardien vous confie la clé centrale",(21,31,40),(-6,3,-7),(4,2,-4),"stage",10),
}
CLOSURE_LENGTH = 8.


def completed_closure(session):
    if session.campaign:
        for name, spec in CLOSURES.items():
            if session.world is session.campaign.districts[name].quest:
                return name if getattr(session.world,spec[-2])==spec[-1] else None
    return None


def draw_closure(ui,session,name,t):
    district = session.campaign.districts[name]
    english,french,point,start,end,_,_ = CLOSURES[name]
    center = district.position(point)
    eye = offset(center,mix(start,end,ease(t/CLOSURE_LENGTH)))
    draws = session.mesh.sync_campaign(ui,session.campaign,center,name==DEPTHS)
    mesh = session.finale_meshes
    if name==AWAKENING and t<3:
        angle = ease(t/3)*.25
        draws.append(mesh.instance(ui,"door",district.position((28.35,2.1,29.3)),(.18,2.1,1.8),(angle,0,0)))
    elif name==VILLAGE:
        well = district.position((11.5,2.5+t*.24,8.5))
        draws.append(mesh.instance(ui,"water",well,(.26,.78,.26)))
    elif name in (FORGE,TEMPLE):
        wheel = district.position((12,1,18) if name==TEMPLE else (20,2,25))
        draws.extend(session.mesh.draw_wheel(ui,wheel,6,.035))
        if name==FORGE:
            draws.append(mesh.instance(ui,"crystal",district.position((21.5,2.35,25.5)),(.7,.19,.3)))
        else:
            draws.append(mesh.instance(ui,"pulse",district.position((17.5,5.6,31.5)),(.12,8,.12)))
    elif name==OBSERVATORY:
        draws.append(mesh.instance(ui,"ring",district.position((16.5,13.4,20.5)),2.1,(0,.25,t*.12)))
        for x,z in ((15,27),(17,27),(16,29),(19,30)):
            draws.append(mesh.instance(ui,"crystal",district.position((x+.5,6.1,z+.5)),(.2,.52,.2),(t*.1,0,0)))
    elif name==DEPTHS:
        builder = district.position((19.5,-13,55.5))
        draws.extend(mesh.people(ui,builder,40.5+t*.44)[:5])
        for i,z in enumerate((51,54,58)):
            if t>i*.9:
                draws.append(mesh.instance(ui,"pulse",district.position((17.5,-10.8,z+.5)),(.12,3,.12)))
    elif name==GRID:
        for i,(x,_,z) in enumerate(district.quest.layout["relays"]):
            if t>i*.55:
                draws.append(mesh.instance(ui,"pulse",district.position((x+.5,7,z+.5)),(.16,8,.16)))
    elif name==ISLANDS:
        draws.append(mesh.instance(ui,"pulse",district.position((19.6,30.18,82+t*2.7)),(1.7,.1,1.1)))
    elif name==ARCHIVES:
        keeper = district.position((21.5,30,39.4))
        projection = mesh.people(ui,keeper,39.9+t*.12)[:5]
        for part in projection:
            part["params"] = (*center,80.)
        draws.extend(projection)
        draws.append(mesh.instance(ui,"key",district.position((21.5,32.4,37.5)),.72,(t*.15,0,0)))
    ui.scene3d(draws,eye=eye,target=center,fov=57,near=.07,far=105,height=750,
               background="#0a1120" if name==DEPTHS else "#879fac",shader=SHADER)
    localized = str(ui.lang).lower().startswith("fr")
    ui.begin_canvas((0,1600),(0,92),height=.089,equal=False,background="#101a22")
    ui.label(french if localized else english,(34,52),"#f3d9a1",1.24,"right")
    ui.label("E  Passer" if localized else "E  Skip",(1380,36),"#b7c9cb",.88,"right")
    ui.end_canvas()
