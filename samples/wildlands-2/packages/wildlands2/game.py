import math

from .archives import CAPSULES, RECORDS, Archives
from .awakening import Awakening, BUILD_NAMES, PLAN
from .campaign import ARCHIVES, AWAKENING, DEPTHS, FORGE, GRID, ISLANDS, OBSERVATORY, SANCTUARY, SAVE_KEY, TEMPLE, VILLAGE, Campaign
from .closures import CLOSURE_LENGTH, completed_closure, draw_closure
from .depths import Depths
from .finale import DURATION, FinaleMeshes, draw_finale
from .forge import AncientForge
from .islands import RING_TARGETS, SkyIslands
from .observatory import BIRD, FAINT, Observatory
from .power_grid import FREQUENCIES, PowerGrid
from .reconstruction import DIALOGUE, PROJECTS
from .render import SHADER, TerrainMesh
from .sanctuary import ANGLES, Sanctuary
from .temple import STABLE_SECONDS, WaterTemple
from .village import ForgottenVillage
from .world import World, load_scenario

SHORTCUTS = ("river-crossing", "forgotten-village", "ancient-forge")
SCENARIOS = (
    "awakening", "forgotten-village", "ancient-forge", "water-temple",
    "observatory", "depths", "power-grid", "floating-islands", "ancient-memory",
    "great-return", "river-crossing",
)
SCENARIO_INFO = {name: load_scenario(name) for name in SCENARIOS}
MENU_SELECTION = "wildlands2_menu_selection"


def save_key(scenario):
    if scenario in (AWAKENING, VILLAGE, FORGE, TEMPLE, OBSERVATORY, DEPTHS, GRID, ISLANDS, ARCHIVES, SANCTUARY):
        return SAVE_KEY
    return "wildlands2_" + scenario.replace("-", "_")


def draw_menu(ui):
    selected = ui.data.get(MENU_SELECTION, "awakening")
    if selected not in SCENARIO_INFO:
        selected = "awakening"
    titles = [SCENARIO_INFO[name]["title"] for name in SCENARIOS]
    index = ui.combo("Scenario", SCENARIOS.index(selected), titles)
    scenario = SCENARIOS[index]
    if scenario != selected:
        ui.data[MENU_SELECTION] = scenario
    launch = ui.button("Play / Resume") or ui.key("enter")
    for number, shortcut in enumerate(SHORTCUTS, 1):
        if ui.key(str(number)):
            scenario, launch = shortcut, True
    if launch and ui.active():
        ui.data[MENU_SELECTION] = scenario
        saved = ui.data.get(save_key(scenario))
        if not saved and scenario in (AWAKENING, VILLAGE, FORGE, TEMPLE, OBSERVATORY, DEPTHS, GRID, ISLANDS, ARCHIVES, SANCTUARY):
            saved = {"legacy_valley":ui.data.get("wildlands2_awakening") or {},
                     "legacy_village":ui.data.get("wildlands2_forgotten_village") or {}}
        return Session(saved, scenario)
    ui.begin_canvas((0,1600),(0,600),height=.48,equal=False,background="#122427")
    info = SCENARIO_INFO[scenario]
    ui.label("The Builders' Legacy",(110,460),"#f3d9a1",2.4,"right")
    ui.label(info["title"],(110,300),"#d0e7ca",1.6,"right")
    ui.label(info["summary"],(110,195),"#dce4dc",1.2,"right")
    ui.label("Shortcuts: 1 River Crossing   |   2 Village   |   3 Forge",
             (110,79),"#9bbab6",1.0,"right")
    if scenario in (AWAKENING, VILLAGE, FORGE, TEMPLE, OBSERVATORY, DEPTHS, GRID, ISLANDS, ARCHIVES, SANCTUARY):
        ui.label("A01 through A10 share one checkpoint.",(110,125),"#d0e7ca",1.0,"right")
    ui.end_canvas()
    return None


class Session:
    def __init__(self,saved,scenario="river-crossing"):
        saved = saved or {}
        self.save_key = save_key(scenario)
        data = SCENARIO_INFO[scenario]
        self.campaign = None
        if scenario in (AWAKENING, VILLAGE, FORGE, TEMPLE, OBSERVATORY, DEPTHS, GRID, ISLANDS, ARCHIVES, SANCTUARY):
            campaign_save = saved.get("campaign")
            legacy = saved.get({AWAKENING:"legacy_valley", VILLAGE:"legacy_village"}.get(scenario), {})
            village = saved.get("legacy_village", {})
            self.campaign = Campaign(SCENARIO_INFO, campaign_save or {
                AWAKENING:saved.get("legacy_valley", {}),
                "village_spans":village.get("spans",0),"village_cleared":village.get("cleared",0)})
            district = self.campaign.districts[scenario]
            if scenario == AWAKENING and not legacy.get("survival"):
                legacy = {}
            spawn = district.position(legacy.get("position", data["spawn"]))
            if scenario == TEMPLE and not self.campaign.districts[FORGE].quest.inventory.get("temple key"):
                previous = self.campaign.districts[FORGE]
                spawn = previous.position(previous.quest.data["spawn"])
            if scenario == OBSERVATORY and self.campaign.districts[TEMPLE].quest.stage<11:
                previous = self.campaign.districts[TEMPLE]
                spawn = previous.position(previous.quest.data["spawn"])
            if scenario == DEPTHS and self.campaign.districts[OBSERVATORY].quest.stage<10:
                previous = self.campaign.districts[OBSERVATORY]
                spawn = previous.position(previous.quest.data["spawn"])
            if scenario == GRID and self.campaign.districts[DEPTHS].quest.stage<9:
                previous = self.campaign.districts[DEPTHS]
                spawn = previous.position(previous.quest.data["spawn"])
            if scenario == ISLANDS and not self.campaign.districts[GRID].quest.online:
                previous = self.campaign.districts[GRID]
                spawn = previous.position(previous.quest.data["spawn"])
            if scenario == ARCHIVES and not self.campaign.bridge_open():
                previous = self.campaign.districts[ISLANDS]
                spawn = previous.position(previous.quest.data["spawn"])
            if scenario == SANCTUARY and not self.campaign.sanctuary_pass_open():
                previous = self.campaign.districts[ARCHIVES]
                spawn = previous.position(previous.quest.data["spawn"])
            self.position = list(saved.get("position",spawn))
            if campaign_save and "village" not in campaign_save:
                prior = self.campaign.district_for_play(self.position)
                x,y,z = self.position
                if prior is self.campaign.districts[VILLAGE] and self.campaign.walk(x,y,z) is None:
                    self.position = prior.position(prior.quest.data["spawn"])
            self.world = self.campaign.district_for_play(self.position).quest
        else:
            self.world = World(data, saved.get("spans",0), saved.get("cleared",0), saved.get("step",0))
            self.position = list(saved.get("position",data["spawn"]))
        self.yaw = float(saved.get("yaw",0))
        self.mesh = TerrainMesh()
        self.finale_meshes = FinaleMeshes()
        self.previous_y = False
        self.choice_error = False
        self.overlook = False
        self.walk_event = False
        self.closure = None
        self.talking = None

    def snapshot(self):
        snapshot = {"spans":self.world.spans,"cleared":self.world.cleared,"step":self.world.step,
                    "position":self.position[:],"yaw":self.yaw}
        if self.campaign:
            if isinstance(self.world,SkyIslands) and self.world.travel:
                snapshot["position"] = self.campaign.districts[ISLANDS].position(self.world.travel[0])
            snapshot["campaign"] = self.campaign.save()
        return snapshot


    def local_position(self):
        if self.campaign:
            return self.campaign.district_for_play(self.position).local(self.position)
        return self.position

    def move(self, dx, dz):
        x,y,z = self.position
        if self.campaign:
            height = self.campaign.walk(x+dx,y,z)
            if height is not None:
                x,y = x+dx,height
            height = self.campaign.walk(x,y,z+dz)
            if height is not None:
                z,y = z+dz,height
        else:
            if self.world.can_walk(x+dx,z):
                x += dx
            if self.world.can_walk(x,z+dz):
                z += dz
        self.position = [x,y,z]
        if self.campaign:
            self.world = self.campaign.district_for_play(self.position).quest
            if isinstance(self.world, Depths) and self.world.walk_event(self.local_position()):
                self.walk_event = True

    def air_move(self, dx, dy, dz, dt):
        district = self.campaign.districts[ISLANDS]
        if self.world.travel:
            local,checkpoint = self.world.move_travel(dt)
        else:
            local,checkpoint = self.world.advance_flight(self.local_position(),dx,dy,dz,dt)
        self.position = district.position(local)
        self.walk_event = self.walk_event or checkpoint

    def interact(self):
        position = self.local_position()
        before = completed_closure(self)
        if isinstance(self.world,Sanctuary) and self.world.stage==10:
            post = self.world.reconstruction
            if post.interact(position):
                return True
            panel = post.panel(position)
            if panel:
                kind,index = panel
                if kind=="builder":
                    self.talking = None if self.talking==index else index
                    post.message = ""
                elif not post.complete(index):
                    row = next(row for row in range(PROJECTS[index][6]) if row not in post.rows[index])
                    return post.build(position,index,row)
            return False
        if not self.world.interact(position):
            return False
        if isinstance(self.world, Depths) and self.world.lift_destination is not None:
            district = self.campaign.districts[DEPTHS]
            self.position = district.position(self.world.lift_destination)
            self.world.lift_destination = None
        after = completed_closure(self)
        if after and after!=before:
            self.closure = (after,0.)
        return True


def draw_build_panel(ui, session, active):
    world = session.world
    layer = world.build_layer()
    tiles = PLAN[layer]
    built = world.built[layer]
    ui.text(f"{BUILD_NAMES[layer]}  {len(built)}/{len(tiles)}  |  Click a tile or press B for the next tile")
    place_next = active and ui.key("b")
    for coordinate in tiles:
        x, z = coordinate
        if coordinate != tiles[0] and x > 0:
            ui.same_line()
        label = f"{x+1},{z+1}" if coordinate not in built else f"Done {x+1},{z+1}"
        clicked = ui.button(label)
        if active and (place_next or clicked) and world.build(session.local_position(), coordinate):
            ui.data[session.save_key] = session.snapshot()
            return


def draw_observatory_panel(ui, session, panel, active):
    world = session.world
    position = session.local_position()
    changed = False
    if panel=="telescope":
        ui.begin_canvas((0,8),(0,5),height=.20,equal=True,background="#080f21")
        ui.circle((4,2.5),2.18,"#56718e",1)
        for x,y in FAINT:
            ui.circle((2.5+x,4-y),.032,fill="#576982")
        for x,y in BIRD:
            ui.circle((2.5+x,4-y),.15,fill="#2b4667")
            ui.circle((2.5+x,4-y),.07,fill="#f8eaca")
        ui.end_canvas()
    elif panel=="chart":
        ui.text("Plot only the bright stars. Row 1 is the top. Press E to check.")
        for row in range(4):
            for column in range(4):
                if column:
                    ui.same_line()
                cell = (column,row)
                symbol = "*" if cell in world.stars else "."
                if ui.button(f"{symbol} {column+1},{row+1}") and active:
                    changed = world.toggle_star(position,cell) or changed
    elif panel in ("mirror_a","mirror_b"):
        index = world.locked_mirrors
        angle = math.radians(world.mirrors[index])
        ui.begin_canvas((0,10),(0,4),height=.14,equal=True,background="#081d29")
        center = (5,2)
        ui.segment(center,(5+2*math.cos(angle),2+1.6*math.sin(angle)),"#89d9f6",3)
        receiver = (5,3.6) if index==0 else (7,2)
        ui.circle(receiver,.2,"#f1cb84",2)
        ui.circle(center,.17,fill="#f6e1bb")
        ui.end_canvas()
        left = ui.button("1 Turn -90") or ui.key("1")
        ui.same_line()
        right = ui.button("2 Turn +90") or ui.key("2")
        if active and (left or right):
            changed = world.rotate(position,-1 if left else 1)
    elif panel=="map":
        ui.begin_canvas((0,10),(0,5),height=.18,equal=True,background="#0c2533")
        points = ((2,1.3),(4,2.1),(5,3.6),(7.5,2.8))
        for a,b in zip(points,points[1:]):
            ui.segment(a,b,"#4dd7ed",2)
        for point in points:
            ui.circle(point,.13,fill="#a9f4f3")
        ui.label("Mine",(7.5,3.5),"#fcdfb2",1.1)
        ui.end_canvas()
    if changed:
        ui.data[session.save_key] = session.snapshot()


def draw_archive_panel(ui, session, panel, active):
    world = session.world
    position = session.local_position()
    changed = False
    if panel=="projection":
        ui.text("Timeline: settle the city, mine its power, supply water, chart the sky, then depart.")
        ui.text("Tray: "+(" / ".join(CAPSULES[index] for index in world.order) or "empty"))
        for index,name in enumerate(CAPSULES):
            if index:
                ui.same_line()
            if (ui.button(f"{index+1} {name}") or ui.key(str(index+1))) and active:
                changed = world.queue_capsule(position,index) or changed
        if ui.button("Clear tray") and active:
            changed = world.clear_order(position) or changed
        ui.text("Press E to project the tray.")
    elif panel=="playback":
        for index in world.order:
            ui.text(RECORDS[index])
    elif panel=="calibration":
        ui.text("Two channels must stay active at once. Channel 2 interferes with the return.")
        for index,on in enumerate(world.channels):
            if index:
                ui.same_line()
            if (ui.button(f"{index+1} {'ON' if on else 'OFF'}") or ui.key(str(index+1))) and active:
                changed = world.set_control(position,index) or changed
        ui.text("Press E to test the combined signal.")
    else:
        ui.text("Observe returns images. Welcome opens the return path.")
        for index,mode in enumerate(("Observe","Welcome")):
            if index:
                ui.same_line()
            selected = " [selected]" if world.mode==index else ""
            if (ui.button(f"{index+1} {mode}{selected}") or ui.key(str(index+1))) and active:
                changed = world.set_control(position,index) or changed
        ui.text("Press E to confirm the return mode.")
    if changed:
        ui.data[session.save_key] = session.snapshot()


def draw_sanctuary_panel(ui, session, panel, active):
    world = session.world
    position = session.local_position()
    key,index = panel
    changed = False
    if key=="foundation":
        ui.text("Choose a row for the 9 x 9 foundation. Press E to place rows and then supports.")
        for row in range(9):
            if row:
                ui.same_line()
            label = f"{row+1} {'Built' if row in world.rows_built else 'Place'}"
            if ui.button(label) and active:
                changed = world.build_row(position,row) or changed
    elif key=="rings":
        ui.text(f"Ring {index+1} | {world.rings[index]} degrees | Engraving {ANGLES[index]} degrees")
        left = ui.button("1 Turn -90") or ui.key("1")
        ui.same_line()
        right = ui.button("2 Turn +90") or ui.key("2")
        if active and (left or right):
            changed = world.rotate(position,-1 if left else 1)
    else:
        ui.text("Confirm the return only when the five feeds and the landing zone are ready.")
        if (ui.button("Confirm: Open the portal") or ui.key("enter")) and active:
            changed = world.interact(position,"open")
    if changed:
        ui.data[session.save_key] = session.snapshot()


def draw_reconstruction(ui,session,panel,active):
    post = session.world.reconstruction
    position = session.local_position()
    ui.text(f"Reconstruction | Salvage {post.salvage} | Quarters {sum(post.complete(i) for i in range(len(PROJECTS)))}/3")
    if post.message:
        ui.text(post.message)
    if panel is None:
        session.talking = None
        return
    kind,index = panel
    name,quarter,plan,cost,_,_,depth = PROJECTS[index]
    if kind=="builder":
        ui.text(f"{name} | Press E to talk")
        if session.talking!=index:
            return
        if post.complete(index):
            ui.text(f"{name}: The {quarter.lower()} is open again. Thank you.")
        elif index in post.plans:
            ui.text(f"{name}: Bring salvage to the {quarter.lower()} foundation. Each row costs one.")
        else:
            ui.text(f"{name}: {DIALOGUE[index]}")
            if (ui.button(f"Trade {cost} salvage for {plan}") or ui.key("t")) and active and post.trade(position,index):
                ui.data[session.save_key] = session.snapshot()
    else:
        session.talking = None
        ui.text(f"{quarter} | {len(post.rows[index])}/{depth} rows | E places the next row")
        for row in range(depth):
            if row:
                ui.same_line()
            label = f"{row+1} {'Built' if row in post.rows[index] else 'Place'}"
            if ui.button(label) and active and post.build(position,index,row):
                ui.data[session.save_key] = session.snapshot()


def draw_game(ui, session):
    if session is None:
        return draw_menu(ui)
    if ui.active() and ui.key("m"):
        ui.data[session.save_key] = session.snapshot()
        session.mesh.release(ui)
        session.finale_meshes.release(ui)
        return draw_menu(ui)
    world = session.world
    dt = max(0,min(.05,ui.dt()))
    active = ui.active()
    if isinstance(world,Sanctuary) and world.stage==10:
        if active and world.finale is None and ui.key("r"):
            session.overlook = False
            world.finale = 0.
        if world.finale is not None:
            if active and ui.key("e"):
                world.finale = None
                return session
            draw_finale(ui,session)
            if active:
                world.finale += max(0.,min(.25,ui.dt()))
                if world.finale>=DURATION:
                    world.finale = None
            return session
    if active and session.closure is None and ui.key("r"):
        name = completed_closure(session)
        if name:
            session.overlook = False
            session.closure = (name,0.)
    if session.closure is not None:
        name,elapsed = session.closure
        if active and ui.key("e"):
            session.closure = None
            return session
        draw_closure(ui,session,name,elapsed)
        elapsed += max(0.,min(.25,ui.dt())) if active else 0.
        session.closure = (name,elapsed) if elapsed<CLOSURE_LENGTH else None
        return session
    if active and session.campaign and ui.key("p"):
        session.overlook = not session.overlook
    active = active and not session.overlook
    if active:
        held = ui.key_down
        session.yaw += (held("right")-held("left"))*1.7*dt
        sideways = held("d")-(held("a") or held("q"))
        forward = (held("w") or held("z"))-held("s")
        sn,cs = math.sin(session.yaw),math.cos(session.yaw)
        step = 4.1*dt/max(1,math.hypot(sideways,forward))
        dx,dz = (sn*forward+cs*sideways)*step,(cs*forward-sn*sideways)*step
        if isinstance(world,SkyIslands) and (world.flight or world.travel):
            rise = held("space") or ui.key("space")
            descend = held("c") or ui.key("c")
            dy = (rise-descend)*5.*dt
            session.air_move(dx*2.7,dy,dz*2.7,dt)
        else:
            session.move(dx,dz)
        world = session.world
        y_pressed = bool(ui.gamepad("y"))
        interact = ui.key("e") or (y_pressed and not session.previous_y)
        session.previous_y = y_pressed
        if (interact and session.interact()) or session.walk_event or ui.key("v") or ui.data.get(session.save_key) is None:
            ui.data[session.save_key] = session.snapshot()
            session.walk_event = False
    station = world.current_station()
    puzzle = station if station and station.get("choices") and world.station_in_reach(session.local_position()) else None
    survival = isinstance(world, Awakening)
    village = isinstance(world, ForgottenVillage)
    forge = isinstance(world, AncientForge)
    temple = isinstance(world, WaterTemple)
    if temple:
        world.tick(dt)
    basin = world.basin_panel(session.local_position()) if temple else None
    observatory = isinstance(world, Observatory)
    optics = world.panel(session.local_position()) if observatory else None
    depths = isinstance(world, Depths)
    underground = depths and session.local_position()[1]<0
    grid = isinstance(world, PowerGrid)
    if grid:
        world.tick(dt)
    relay = world.panel(session.local_position()) if grid else None
    islands = isinstance(world,SkyIslands)
    ring = world.panel(session.local_position()) if islands else None
    archives = isinstance(world,Archives)
    memory_panel = world.panel(session.local_position()) if archives else None
    sanctuary = isinstance(world,Sanctuary)
    if sanctuary:
        world.tick(dt)
    sanctuary_panel = world.panel(session.local_position()) if sanctuary else None
    post = world.reconstruction if sanctuary and world.stage==10 else None
    post_panel = post.panel(session.local_position()) if post else None
    worksite = village or forge or temple or observatory or depths or grid or islands or archives or sanctuary
    building = survival and world.step == 3 and world.station_in_reach(session.local_position())
    if not puzzle:
        session.choice_error = False
    x,y,z = session.position
    eye = (x,y+1.57,z)
    focus = (x+math.sin(session.yaw),y+1.37,z+math.cos(session.yaw))
    stream_position = session.position
    if session.overlook:
        if sanctuary:
            eye,focus = (1028,137,1681),(1048,106,1705)
            stream_position = (1048,106,1705)
        elif archives:
            eye,focus = (1029,131,1597),(1048,103,1621)
            stream_position = (1048,103,1621)
        elif islands:
            x,y,z = session.position
            eye,focus = (x-16,max(y+17,115),z-13),(x+3,max(y,90),z+16)
            stream_position = session.position
        elif grid:
            eye,focus = (1027,114,1415),(1044,75,1434)
            stream_position = (1044,75,1434)
        elif depths:
            z = session.position[2]
            if underground:
                eye,focus = (session.position[0],session.position[1]+3,z-.6),(session.position[0],session.position[1]+1,z+9)
            else:
                eye,focus = (1034,101,1304),(1044,77,1314)
            stream_position = session.position
        elif observatory:
            eye,focus = (1023,109,1234),(1044,78,1256)
            stream_position = (1044,78,1256)
        elif temple:
            eye,focus = (1010,109,1159),(1040,76,1185)
            stream_position = (1040,76,1185)
        elif forge:
            eye,focus = (1017,108,1093),(1038,77,1111)
            stream_position = (1038,77,1111)
        elif village:
            eye,focus = (1015,109,1027),(1037,75,1047)
            stream_position = (1037,75,1047)
        else:
            eye,focus = (1010.5,119,949.5),(1042.5,85,982.5)
            stream_position = (1035,85,976)
    draws = (session.mesh.sync_campaign(ui,session.campaign,stream_position,underground)
             if session.campaign else session.mesh.sync(ui,world))
    if sanctuary and world.stage==10:
        district = session.campaign.districts[SANCTUARY]
        gate = district.position(world.layout["portal"])
        draws.extend(session.finale_meshes.people(ui,gate,60.,after=True))
        for index,project in enumerate(PROJECTS):
            base = district.position(project[4])
            draws.extend(session.finale_meshes.person(ui,base,variation=index))
            if index in post.plans and not post.complete(index):
                x,z = project[5]
                for row in range(project[6]):
                    if row not in post.rows[index]:
                        draws.append(session.finale_meshes.instance(
                            ui,"pulse",district.position((x+2.5,30.028,z+row+.5)),(4.85,.035,.76)))
    if temple:
        district = session.campaign.districts[TEMPLE]
        wheel = district.position(world.layout["wheel"])
        draws.extend(session.mesh.draw_wheel(ui,wheel,world.blades,dt))
    local_x, _, local_z = session.local_position()
    ui.scene3d(draws,eye=eye,target=focus,fov=65,near=.1,far=115 if session.overlook else 65,height=525 if optics or memory_panel or post_panel else 605 if building else 665 if puzzle or basin is not None or relay is not None or ring is not None or sanctuary_panel else 720,
               background="#090f17" if underground else "#9ec8cf",shader=SHADER)
    ui.begin_canvas((0,1600),(0,110),height=.067,equal=False,background="#122427")
    ui.label(world.data["title"],(24,78),"#f3d9a1",1.3,"right")
    destination = world.data["destination"]
    if worksite:
        status = world.status()
    elif world.steps:
        if world.step < len(world.steps):
            status = f"{world.step+1}/{len(world.steps)}  {world.steps[world.step]['objective']}"
        else:
            status = world.data["success"]
    elif world.cleared < len(world.rubble):
        status = "Clear the marked rubble  %d / %d" % (world.cleared,len(world.rubble))
    elif world.spans < len(world.data["bridge"]):
        status = "Bridge spans  %d / %d" % (world.spans,len(world.data["bridge"]))
    elif math.hypot(local_x-destination[0],local_z-destination[1]) < 2:
        status = world.data.get("success", "Survey point reached")
    else:
        status = world.data.get("goal", "Reach the survey point")
    ui.label(status,(24,37),"#d0e7ca",1.07,"right")
    ui.label("WASD / ZQSD Move   |   Arrows Look   |   E / Y Interact   |   V Checkpoint   |   M Menu",
             (840,72),"#dce4dc",.86,"right")
    if sanctuary and world.stage==10 and not session.overlook:
        ui.label("R  Replay the finale",(1050,36),"#f3d9a1",.95,"right")
    elif completed_closure(session) and not session.overlook:
        ui.label("R  Replay the mission ending",(1050,36),"#f3d9a1",.95,"right")
    elif session.overlook:
        ui.label("Overlook  |  P returns to walking",(1050,36),"#f3d9a1",.95,"right")
    elif world.steps and world.step < len(world.steps):
        tx, _, tz = world.target(session.local_position()) if survival else world.steps[world.step]["cell"]
        dx, dz = tx+.5-local_x, tz+.5-local_z
        distance = math.hypot(dx,dz)
        angle = math.remainder(math.atan2(dx,dz)-session.yaw, math.tau)
        if building:
            hint = "Use the building grid below"
        elif puzzle:
            hint = "Try another setting" if session.choice_error else "Choose 1, 2 or 3 below"
        elif distance <= 2:
            hint = "Press E / Y to interact"
        elif abs(angle) < .35:
            hint = f"Station ahead  {distance:.0f} m"
        else:
            turn = "right" if angle > 0 else "left"
            hint = f"Turn {turn} toward station  {distance:.0f} m"
        ui.label(hint + ("  |  P Overlook" if survival else ""),(1050,36),"#f3d9a1",.95,"right")
    elif islands and world.flight:
        target = world.next_action(session.local_position())
        tx,ty,tz = target[0]
        lx,ly,lz = session.local_position()
        bearing = math.degrees(math.remainder(math.atan2(tx-lx,tz-lz)-session.yaw, math.tau))
        steering = "Ahead" if abs(bearing)<12 else f"{abs(bearing):.0f} deg {'right' if bearing>0 else 'left'}"
        ui.label(f"{steering} | {math.hypot(tx-lx,tz-lz):.0f} m | Height {ty-ly:+.0f} m | Space up / C down",
                 (840,36),"#f3d9a1",.95,"right")
    elif worksite and world.available():
        cell,key,_ = world.next_action(session.local_position())
        dx,dz = cell[0]+.5-local_x,cell[2]+.5-local_z
        distance = math.hypot(dx,dz)
        angle = math.remainder(math.atan2(dx,dz)-session.yaw,math.tau)
        hint = ("Try another setting" if session.choice_error else "Use the choices below") if puzzle else "Press E / Y" if distance<=2 else (
            f"Target ahead: {distance:.0f} m" if abs(angle)<.35 else
            f"Turn {'right' if angle>0 else 'left'}: {distance:.0f} m")
        ui.label(hint+"  |  P Overlook",(1050,36),"#f3d9a1",.95,"right")
    elif session.campaign:
        ui.label(f"Campaign A   |   {int(x)}, {int(y)}, {int(z)}",(875,36),"#9bbab6",.95,"right")
    elif not world.steps:
        ui.label("GPU chunks  %d   |   Uploads  %d   |   Updates  %d" %
                 (len(session.mesh.handles),session.mesh.uploads,session.mesh.updates),
                 (840,36),"#9bbab6",.95,"right")
    ui.end_canvas()
    if survival or forge:
        items = "   |   ".join(f"{name.title()} {amount}" for name, amount in world.inventory.items() if amount)
        ui.text(items or "Inventory empty")
        if world.message:
            ui.text(world.message)
    if (village or temple or observatory or depths or grid or islands or archives or sanctuary) and world.message:
        ui.text(world.message)
    if temple and world.stage==8:
        stable = "Ready" if world.stable>=STABLE_SECONDS else "Waiting"
        ui.text(f"Valve: {stable} | First = twice second; last = first + 2; total 17")
    if basin is not None:
        ui.text(f"Basin {basin+1} | {world.levels[basin]}/8 units")
        add = ui.button("1 Add water") or ui.key("1")
        ui.same_line()
        drain = ui.button("2 Drain water") or ui.key("2")
        if active and (add or drain) and world.adjust(session.local_position(),1 if add else 2):
            ui.data[session.save_key] = session.snapshot()
    if ring is not None and not session.overlook:
        ui.text(f"Ring {ring+1} | {world.rings[ring]} degrees | Floor mark {RING_TARGETS[ring]} degrees")
        left = ui.button("1 Turn -90") or ui.key("1")
        ui.same_line()
        right = ui.button("2 Turn +90") or ui.key("2")
        if active and (left or right) and world.rotate(session.local_position(),-1 if left else 1):
            ui.data[session.save_key] = session.snapshot()
    if grid and world.generator:
        signals = "   |   ".join(f"R{i+1} {'GREEN' if on else 'OFF'}" for i,on in enumerate(world.signals()))
        ui.text(signals, "#d0e7ca" if all(world.signals()) else "#f3d9a1")
    if relay is not None and not world.online and not session.overlook:
        control = None
        if relay==4:
            ui.text("Circuit: A and C closed; B open.")
            for index,name in enumerate(("A","B","C")):
                if index:
                    ui.same_line()
                state = "ON" if world.switches[index] else "OFF"
                if ui.button(f"{index+1} {name} {state}") or ui.key(str(index+1)):
                    control = index
        else:
            ui.text(f"Relay {relay+1} frequency {world.frequencies[relay]} | Plate: {FREQUENCIES[relay]} marks")
            if ui.button("1 Lower") or ui.key("1"):
                control = -1
            ui.same_line()
            if ui.button("2 Raise") or ui.key("2"):
                control = 1
        if active and control is not None and world.tune(session.local_position(),control):
            ui.data[session.save_key] = session.snapshot()
    if post and not session.overlook:
        draw_reconstruction(ui,session,post_panel,active)
    if sanctuary_panel and not session.overlook:
        draw_sanctuary_panel(ui,session,sanctuary_panel,active)
    if memory_panel and not session.overlook:
        draw_archive_panel(ui,session,memory_panel,active)
    if optics and not session.overlook:
        draw_observatory_panel(ui,session,optics,active)
    if building:
        draw_build_panel(ui, session, active)
    if puzzle:
        ui.text(puzzle["hint"])
        for number, label in enumerate(puzzle["choices"], 1):
            if number > 1:
                ui.same_line()
            if (ui.button(f"{number}  {label}") or ui.key(str(number))) and active:
                session.choice_error = not world.interact(session.local_position(), number)
                if not session.choice_error:
                    ui.data[session.save_key] = session.snapshot()
                    break
    return session
