import math

from .render import SHADER, TerrainMesh
from .world import World, load_scenario

SAVE = "wildlands2_river_crossing"


class Session:
    def __init__(self,saved):
        saved = saved or {}
        self.world = World(load_scenario("river-crossing"),saved.get("spans",0))
        self.position = list(saved.get("position",self.world.data["spawn"]))
        self.yaw = float(saved.get("yaw",0))
        self.mesh = TerrainMesh()
        self.previous_y = False

    def snapshot(self):
        return {"spans":self.world.spans,"position":self.position[:],"yaw":self.yaw}


def draw_game(ui, session):
    if session is None:
        session = Session(ui.data.get(SAVE))
    world = session.world
    dt = max(0,min(.05,ui.dt()))
    active = ui.active()
    if active:
        held = ui.key_down
        session.yaw += (held("right")-held("left"))*1.7*dt
        sideways = held("d")-(held("a") or held("q"))
        forward = (held("w") or held("z"))-held("s")
        sn,cs = math.sin(session.yaw),math.cos(session.yaw)
        step = 4.1*dt/max(1,math.hypot(sideways,forward))
        x,y,z = session.position
        nx = x+(sn*forward+cs*sideways)*step
        nz = z+(cs*forward-sn*sideways)*step
        if world.can_walk(nx,z):
            x = nx
        if world.can_walk(x,nz):
            z = nz
        session.position = [x,y,z]
        y_pressed = bool(ui.gamepad("y"))
        repair = ui.key("e") or (y_pressed and not session.previous_y)
        session.previous_y = y_pressed
        if (repair and world.place_span(session.position)) or ui.key("v") or ui.data.get(SAVE) is None:
            ui.data[SAVE] = session.snapshot()
    x,y,z = session.position
    eye = (x,y+1.57,z)
    focus = (x+math.sin(session.yaw),y+1.37,z+math.cos(session.yaw))
    draws = session.mesh.sync(ui,world)
    ui.scene3d(draws,eye=eye,target=focus,fov=65,near=.1,far=65,height=720,
               background="#9ec8cf",shader=SHADER)
    ui.begin_canvas((0,1600),(0,110),height=.067,equal=False,background="#122427")
    ui.label(world.data["title"],(24,78),"#f3d9a1",1.3,"right")
    destination = world.data["destination"]
    reached = math.hypot(x-destination[0],z-destination[1]) < 2
    status = "Survey point reached" if reached else "Bridge spans  %d / %d" % (world.spans,len(world.data["bridge"]))
    ui.label(status,(24,37),"#d0e7ca",1.07,"right")
    ui.label("WASD / ZQSD  Move   ·   Arrows  Look   ·   E / Y  Repair   ·   V  Checkpoint",
             (700,72),"#dce4dc",.95,"right")
    ui.label("GPU chunks  %d   ·   Uploads  %d   ·   Updates  %d" %
             (len(session.mesh.handles),session.mesh.uploads,session.mesh.updates),
             (700,36),"#9bbab6",.95,"right")
    ui.end_canvas()
    return session
