import math

from .render import SHADER, TerrainMesh
from .world import World, load_scenario

SCENARIOS = ("river-crossing", "forgotten-village", "ancient-forge")


def save_key(scenario):
    return "wildlands2_" + scenario.replace("-", "_")


def draw_menu(ui):
    ui.begin_canvas((0,1600),(0,900),height=.65,equal=False,background="#122427")
    ui.label("WILDLANDS 2",(110,705),"#f3d9a1",2.5,"right")
    ui.label("Choose a scenario",(110,550),"#d0e7ca",1.5,"right")
    for number, scenario in enumerate(SCENARIOS, 1):
        info = SCENARIO_INFO[scenario]
        label = f"{number}   {info['title']}  /  {info['summary']}"
        ui.label(label, (110,410-(number-1)*110),"#dce4dc",1.17,"right")
    ui.end_canvas()
    for number, scenario in enumerate(SCENARIOS, 1):
        if (ui.button(SCENARIO_INFO[scenario]["title"]) or ui.key(str(number))) and ui.active():
            return Session(ui.data.get(save_key(scenario)), scenario)
    return None


SCENARIO_INFO = {name: load_scenario(name) for name in SCENARIOS}


class Session:
    def __init__(self,saved,scenario="river-crossing"):
        saved = saved or {}
        self.save_key = save_key(scenario)
        self.world = World(SCENARIO_INFO[scenario], saved.get("spans",0), saved.get("cleared",0), saved.get("step",0))
        self.position = list(saved.get("position",self.world.data["spawn"]))
        self.yaw = float(saved.get("yaw",0))
        self.mesh = TerrainMesh()
        self.previous_y = False

    def snapshot(self):
        return {"spans":self.world.spans,"cleared":self.world.cleared,"step":self.world.step,"position":self.position[:],"yaw":self.yaw}


def draw_game(ui, session):
    if session is None:
        return draw_menu(ui)
    if ui.active() and ui.key("m"):
        ui.data[session.save_key] = session.snapshot()
        session.mesh.release(ui)
        return draw_menu(ui)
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
        if (repair and world.interact(session.position)) or ui.key("v") or ui.data.get(session.save_key) is None:
            ui.data[session.save_key] = session.snapshot()
    x,y,z = session.position
    eye = (x,y+1.57,z)
    focus = (x+math.sin(session.yaw),y+1.37,z+math.cos(session.yaw))
    draws = session.mesh.sync(ui,world)
    ui.scene3d(draws,eye=eye,target=focus,fov=65,near=.1,far=65,height=720,
               background="#9ec8cf",shader=SHADER)
    ui.begin_canvas((0,1600),(0,110),height=.067,equal=False,background="#122427")
    ui.label(world.data["title"],(24,78),"#f3d9a1",1.3,"right")
    destination = world.data["destination"]
    if world.steps:
        if world.step < len(world.steps):
            status = f"{world.step+1}/{len(world.steps)}  {world.steps[world.step]['objective']}"
        else:
            status = world.data["success"]
    elif world.cleared < len(world.rubble):
        status = "Clear the marked rubble  %d / %d" % (world.cleared,len(world.rubble))
    elif world.spans < len(world.data["bridge"]):
        status = "Bridge spans  %d / %d" % (world.spans,len(world.data["bridge"]))
    elif math.hypot(x-destination[0],z-destination[1]) < 2:
        status = world.data.get("success", "Survey point reached")
    else:
        status = world.data.get("goal", "Reach the survey point")
    ui.label(status,(24,37),"#d0e7ca",1.07,"right")
    ui.label("WASD / ZQSD Move   |   Arrows Look   |   E / Y Interact   |   V Checkpoint   |   M Menu",
             (840,72),"#dce4dc",.86,"right")
    if world.steps and world.step < len(world.steps):
        tx, _, tz = world.steps[world.step]["cell"]
        dx, dz = tx+.5-x, tz+.5-z
        distance = math.hypot(dx,dz)
        angle = math.remainder(math.atan2(dx,dz)-session.yaw, math.tau)
        if distance <= 2:
            hint = "Press E / Y to interact"
        elif abs(angle) < .35:
            hint = f"Station ahead  {distance:.0f} m"
        else:
            turn = "right" if angle > 0 else "left"
            hint = f"Turn {turn} toward station  {distance:.0f} m"
        ui.label(hint,(1050,36),"#f3d9a1",.95,"right")
    elif not world.steps:
        ui.label("GPU chunks  %d   |   Uploads  %d   |   Updates  %d" %
                 (len(session.mesh.handles),session.mesh.uploads,session.mesh.updates),
                 (840,36),"#9bbab6",.95,"right")
    ui.end_canvas()
    return session
