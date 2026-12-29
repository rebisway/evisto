import math

from .i18n import LANGUAGES, LOCALE, LocalizedUI, short_code, translate, tr
from .atlas import Journey
from .archives import CAPSULES, RECORDS, Archives
from .awakening import Awakening, PARCHMENT_CELL
from .campaign import ARCHIVES, AWAKENING, DEPTHS, FORGE, GRID, ISLANDS, OBSERVATORY, SANCTUARY, SAVE_KEY, TEMPLE, VILLAGE, Campaign
from .closures import closure_length, completed_closure, draw_closure
from .controls import Controls
from .depths import Depths
from .finale import DURATION, FinaleMeshes, draw_finale
from .expedition import Expedition
from .forge import AncientForge
from . import glyphs, settings
from .hints import Help, beam
from .hotbar import SLOT_KEYS, TOOL_SHADER, Hotbar
from .hud import draw_help, draw_strip
from .islands import RING_TARGETS, SkyIslands
from .parchment import carried, draw_parchment
from .observatory import BIRD, FAINT, Observatory
from .orma_plot import OrmaPlot
from .progress import progress
from .power_grid import FREQUENCIES, PowerGrid
from .reconstruction import DIALOGUE, PROJECTS
from .render import SHADER, TerrainMesh
from .sanctuary import ANGLES, Sanctuary
from .shelter import PLANK_RESERVE, SIDE
from .sky import DAY, NIGHT, sky_draw
from .staging import Stage
from .surroundings import surroundings
from .fabrics import Fabrics
from .flags import Flags
from .motion import Motion, valley_motion
from .sounds import Sounds
from .sandbox import FREE, FREE_SAVE, TUTORIAL, Sandbox
from .temple import STABLE_SECONDS, WaterTemple
from .village import ForgottenVillage
from .workshop import Workshop
from .world import World, load_scenario

SCENARIOS = (
    "awakening", "forgotten-village", "ancient-forge", "water-temple",
    "observatory", "depths", "power-grid", "floating-islands", "ancient-memory",
    "great-return", "river-crossing",
)
SOUNDS = Sounds()
SCENARIO_INFO = {name: load_scenario(name) for name in SCENARIOS}


def save_key(scenario):
    if scenario in (AWAKENING, VILLAGE, FORGE, TEMPLE, OBSERVATORY, DEPTHS, GRID, ISLANDS, ARCHIVES, SANCTUARY):
        return SAVE_KEY
    return "wildlands2_" + scenario.replace("-", "_")


# One button per scenario on the start screen: (title, first mission, or None while it is not playable).
PLOTS = {"orma": OrmaPlot}
MENU_ENTRIES = (("Tutorial", TUTORIAL), ("The Builders' Legacy", AWAKENING), (OrmaPlot.title, "orma"),
                ("The Ten Elemental Realms", None), ("The Drowned Lands", None), ("The Mechanical World", None),
                ("The Last Lighthouse", None), ("Free mode", FREE))


def draw_menu(ui):
    """Centred buttons, in one column or two. Return the session once one is chosen."""
    ui.begin_canvas((0,1600),(0,850),height=.53,equal=False,background="#122427",mouse=True)
    pointer = ui.mouse()
    ui.label("Wildlands 2",(800,765),"#f3d9a1",3.)
    ui.label("Choose a scenario",(800,665),"#9bbab6",1.2)
    chosen = None
    for index,(title,scenario) in enumerate(MENU_ENTRIES):
        two = len(MENU_ENTRIES)>4
        x,y = 800+(index%2*660-330)*two,565-(index//2 if two else index)*110
        over = scenario and pointer is not None and abs(pointer[0]-x)<300 and abs(pointer[1]-y)<44
        ui.polygon(((x-300,y-44),(x+300,y-44),(x+300,y+44),(x-300,y+44)),
                   fill="#2b4952" if over else "#1c303c",color="#eed39a" if over else "#345460")
        ui.label(title,(x,y+15),"#f3edda" if scenario else "#6f8a88",1.5)
        line,part = progress(ui,scenario,PLOTS,SCENARIO_INFO) if scenario else ("Coming soon",None)
        ui.label(line,(x,y-15),"#9bbab6" if scenario else "#6f8a88",1.)
        if part is not None:
            for end,color in ((1.,"#122427"),(part,"#9fd08a" if part>=1 else "#eed39a")):
                if end:
                    ui.polygon(((x-280,y-37),(x-280+560*end,y-37),(x-280+560*end,y-31),(x-280,y-31)),fill=color)
        if not scenario:
            continue
        if over and pointer[2] or ui.key(str(index+1)) or index==0 and ui.key("enter"):
            chosen = scenario
    settings.draw(ui,115)
    current = LOCALE.get()
    for index,(code,name) in enumerate(LANGUAGES):
        x = 260+index*180
        over = pointer is not None and abs(pointer[0]-x)<85 and abs(pointer[1]-40)<24
        ui.label(name,(x,40),"#f3d9a1" if short_code(code)==current else "#f3edda" if over else "#7f9c99",.95)
        if over and pointer[2]:
            ui.set_language(code)
    ui.end_canvas()
    return open_scenario(ui,chosen) if chosen and ui.active() else None


def open_scenario(ui,scenario):
    """Open a scenario, resuming its checkpoint."""
    if scenario in (TUTORIAL, FREE):
        return Sandbox(scenario, SCENARIO_INFO, ui.data.get(FREE_SAVE) if scenario == FREE else None)
    if scenario in PLOTS:
        return Expedition(PLOTS[scenario], ui.data.get(PLOTS[scenario].save_key))
    saved = ui.data.get(save_key(scenario))
    if not saved and save_key(scenario)==SAVE_KEY:
        saved = {"legacy_valley":ui.data.get("wildlands2_awakening") or {},
                 "legacy_village":ui.data.get("wildlands2_forgotten_village") or {}}
    return Session(saved, scenario)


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
        self.controls = Controls(saved.get("pitch",-.06), saved.get("third_person",False))
        self.mesh = TerrainMesh()
        self.finale_meshes = FinaleMeshes()
        self.motion, self.flags = Motion(), Flags()
        self.fabrics, self.stage = Fabrics(), Stage()
        self.workshop = Workshop()
        self.hotbar = Hotbar(saved.get("quick_slot"))
        self.show_help = False
        self.help = Help()
        self.previous_y = False
        self.overlook = False
        self.walk_event = False
        self.closure = None
        self.talking = None
        self.parchment_open = False
        self.parchment_page = 0
        self.journey = Journey(self,saved.get("journey")) if self.campaign else None

    def snapshot(self):
        snapshot = {"spans":self.world.spans,"cleared":self.world.cleared,"step":self.world.step,
                    "position":self.position[:],"yaw":self.yaw,"quick_slot":self.hotbar.selection,
                    "pitch":self.controls.pitch,"third_person":self.controls.third_person}
        if self.campaign:
            if isinstance(self.world,SkyIslands) and self.world.travel:
                snapshot["position"] = self.campaign.districts[ISLANDS].position(self.world.travel[0])
            snapshot["campaign"] = self.campaign.save()
            snapshot["journey"] = self.journey.save()
        return snapshot


    def rigs(self):
        """Mechanisms reached so far, as (rig, whether it is the current objective)."""
        quests = [district.quest for district in self.campaign.districts.values()] if self.campaign else ()
        return [(quest.rig, quest.stage==quest.RIG) for quest in quests
                if hasattr(quest,"rig") and quest.stage>=quest.RIG]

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

    def solid(self,x,y,z):
        """Whether a block fills a cell of the current district."""
        district = self.campaign.district_for_play(self.position)
        return self.campaign.block(*district.position((x,y,z))) is not None

    def shelter_cell(self):
        """Local cell where the next shelter piece would go, or None."""
        cell,before,point = self.controls.trace(self)
        if cell is None or before is None:
            return None
        district = self.campaign.districts[AWAKENING]
        local = tuple(district.local(cell))
        # The upper half of a low piece stacks on it: its top is above the eyes.
        above = (local[0],local[1]+1,local[2])
        if (local in self.world.shelter.cells and local[1]<=2 and before[1]==cell[1]
                and point[1]%1>.5 and not self.solid(*above)):
            return above
        return tuple(district.local(before))

    def building(self):
        return isinstance(self.world,Awakening) and self.world.step==3

    def use_item(self):
        """Right click: place a shelter piece, or the torch in hand."""
        if not self.building():
            return self.hotbar.plant(self)
        cell = self.shelter_cell()
        shelter = self.world.shelter
        if cell is None or not shelter.place(cell,shelter.piece,self.solid,self.local_position()):
            return False
        self.hotbar.animate(self,"hand")
        return True

    def interact(self,choice=None):
        position = self.local_position()
        before = completed_closure(self)
        secret = self.journey and self.journey.take(self.position)
        if secret:
            self.world.message = secret
            self.hotbar.animate(self,"hand")
            return True
        if self.building():
            aimed = self.controls.trace(self)[0]
            if aimed and self.world.shelter.remove(
                    tuple(self.campaign.districts[AWAKENING].local(aimed)),self.solid,position):
                self.hotbar.animate(self,"axe")
                return True
        if isinstance(self.world,Awakening) and self.world.step==7:
            if self.world.turn_disk(position,glyphs.aimed_disk(self)):
                self.hotbar.animate(self,"hand")
                return True
        if isinstance(self.world,Sanctuary) and self.world.stage==10:
            post = self.world.reconstruction
            if post.interact(position):
                self.hotbar.animate(self,"hand")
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
        had_parchment = carried(self)
        self.world.harvest_action = None
        if not self.world.interact(position,choice):
            return False
        if not had_parchment and carried(self):
            self.parchment_page = 0
            self.parchment_open = True
        if self.world.harvest_action:
            self.hotbar.animate(self,self.world.harvest_action)
        if isinstance(self.world, Depths) and self.world.lift_destination is not None:
            district = self.campaign.districts[DEPTHS]
            self.position = district.position(self.world.lift_destination)
            self.world.lift_destination = None
        after = completed_closure(self)
        if after and after!=before:
            self.closure = (after,0.)
        return True


def draw_build_panel(ui, session, active):
    """Piece in hand and state of the shelter rules."""
    world = session.world
    shelter = world.shelter
    covered,square,entrance,bed = shelter.check(session.solid)
    for index,(piece,label) in enumerate((("plank","Plank"),("bed","Bed"))):
        if index:
            ui.same_line()
        mark = " <" if shelter.piece==piece else ""
        if (ui.button(f"{index+1} {translate(label)}{mark}") or ui.key(str(index+1))) and active:
            shelter.piece = piece
    ui.same_line()
    follow = ui.button("N Founders' plan") or ui.key("n")
    ui.text(tr('Roof {0}/{1}  |  Entrance: {2}  |  Sheltered bed: {3}  |  Planks: {4}',
               SIDE*SIDE if square else min(covered,SIDE*SIDE-1),SIDE*SIDE,"yes" if entrance else "no",
               "yes" if bed else "no",max(0,world.inventory.get("planks",0)-PLANK_RESERVE)))
    if active and follow and shelter.follow_plan(session.solid,session.local_position()):
        ui.data[session.save_key] = session.snapshot()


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
    elif panel=="mirror":
        ui.text(tr('Mirror {0}',world.mirror(position)+1))
        left = ui.button("1 "+translate("Turn left")) or ui.key("1")
        ui.same_line()
        right = ui.button("2 "+translate("Turn right")) or ui.key("2")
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
        ui.text(tr("Tray: {0}", " / ".join(translate(CAPSULES[index]) for index in world.order) or "empty"))
        for index,name in enumerate(CAPSULES):
            if index:
                ui.same_line()
            if (ui.button(tr('{0} {1}', index+1, name)) or ui.key(str(index+1))) and active:
                changed = world.queue_capsule(position,index) or changed
        if ui.button("Clear tray") and active:
            changed = world.clear_order(position) or changed
        ui.text("Press E to project the tray.")
    elif panel=="playback":
        for index in world.order:
            ui.text(RECORDS[index])
    elif panel=="calibration":
        for index,name in enumerate(("Low note","Middle note","High note")):
            if index:
                ui.same_line()
            if (ui.button(tr('{0} {1}', index+1, name)) or ui.key(str(index+1))) and active:
                changed = world.set_control(position,index) or changed
        ui.text("Press E to listen to the signal.")
    else:
        for index,mode in enumerate(("Observe","Welcome")):
            if index:
                ui.same_line()
            selected = " ["+translate("selected")+"]" if world.mode==index else ""
            if (ui.button(f"{index+1} {translate(mode)}{selected}") or ui.key(str(index+1))) and active:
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
            label = tr('{0} {1}', row+1, 'Built' if row in world.rows_built else 'Place')
            if ui.button(label) and active:
                changed = world.build_row(position,row) or changed
    elif key=="rings":
        ui.text(tr('Ring {0}', index+1))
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
    ui.text(tr('Reconstruction | Salvage {0} | Quarters {1}/3', post.salvage, sum(post.complete(i) for i in range(len(PROJECTS)))))
    if post.message:
        ui.text(post.message)
    if panel is None:
        session.talking = None
        return
    kind,index = panel
    name,quarter,plan,cost,_,_,depth = PROJECTS[index]
    if kind=="builder":
        ui.text(tr('{0} | Press E to talk', name))
        if session.talking!=index:
            return
        if post.complete(index):
            ui.text(tr('{0}: The {1} is open again. Thank you.', name, quarter.lower()))
        elif index in post.plans:
            ui.text(tr('{0}: Bring salvage to the {1} foundation. Each row costs one.', name, quarter.lower()))
        else:
            ui.text(tr('{0}: {1}', name, DIALOGUE[index]))
            if (ui.button(tr('Trade {0} salvage for {1}', cost, plan)) or ui.key("t")) and active and post.trade(position,index):
                ui.data[session.save_key] = session.snapshot()
    else:
        session.talking = None
        ui.text(tr('{0} | {1}/{2} rows | E places the next row', quarter, len(post.rows[index]), depth))
        for row in range(depth):
            if row:
                ui.same_line()
            label = tr('{0} {1}', row+1, 'Built' if row in post.rows[index] else 'Place')
            if ui.button(label) and active and post.build(position,index,row):
                ui.data[session.save_key] = session.snapshot()


def draw_game(ui, session):
    locale = LOCALE.set(short_code(ui.lang))
    try:
        options = settings.read(ui)
        settings.apply(session,options["quality"])
        screen = LocalizedUI(ui,options["quality"])
        session = draw_localized(screen,session)
        SOUNDS.frame(screen,session,options["sound"])
        return session
    finally:
        LOCALE.reset(locale)


def draw_localized(ui, session):
    if session is None:
        return draw_menu(ui)
    if isinstance(session, (Sandbox, Expedition)):
        return session.draw(ui)
    if ui.active() and ui.key("m"):
        ui.data[session.save_key] = session.snapshot()
        session.mesh.release(ui)
        session.flags.release(ui)
        session.fabrics.release(ui)
        session.finale_meshes.release(ui)
        session.hotbar.release(ui)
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
        session.closure = (name,elapsed) if elapsed<closure_length(name) else None
        return session
    if active and carried(session) and ui.key("j"):
        session.parchment_open = not session.parchment_open
    if session.parchment_open:
        if active and ui.key("escape"):
            session.parchment_open = False
        else:
            draw_parchment(ui,session)
        return session
    if active:
        if ui.key("i"):
            session.workshop.toggle("inventory",session)
        elif ui.key("k"):
            session.workshop.toggle("recipes",session)
        elif ui.key("o") and session.journey:
            session.workshop.toggle("map",session)
        elif session.workshop.mode and ui.key("escape"):
            session.workshop.mode = None
        elif ui.key("l"):
            session.help.ask(session)
        elif ui.key("h"):
            session.show_help = not session.show_help
        elif session.show_help and ui.key("escape"):
            session.show_help = False
    if session.workshop.mode:
        session.workshop.draw(ui,session)
        return session
    if active and session.campaign and not session.overlook:
        for key,slot in SLOT_KEYS.items():
            if ui.key(key) and session.hotbar.equip(session,slot):
                ui.data[session.save_key] = session.snapshot()
        if ui.key("0") and session.hotbar.equip(session,None):
            ui.data[session.save_key] = session.snapshot()
    if active and session.campaign and ui.key("p"):
        session.overlook = not session.overlook
    active = active and not session.overlook and not session.show_help
    controls = session.controls
    flying = isinstance(world,SkyIslands) and bool(world.flight or world.travel)
    if active:
        press = controls.pressed(ui)
        if ui.key("b") or "right_thumb" in press:
            controls.third_person = not controls.third_person
            ui.data[session.save_key] = session.snapshot()
        start = session.position[:]
        dx,dz = controls.move(ui,session,dt,flying)
        if flying:
            controls.lift = controls.speed_up = 0.
            rise = ui.key_down("space") or ui.key("space")
            descend = ui.key_down("c") or ui.key("c")
            boost = 2.7*(2.7 if ui.key_down("shift") else 1.)
            session.air_move(dx*boost,(rise-descend)*5.*dt,dz*boost,dt)
        else:
            controls.jump(ui.key("space") or "a" in press,dt)
            session.move(dx,dz)
        controls.animate(math.hypot(session.position[0]-start[0],session.position[2]-start[2]),dt)
        if session.journey:
            session.journey.walk(session.position)
        world = session.world
        if isinstance(world,Awakening):
            for index in range(3):
                if ui.key(str(index+1)) and world.turn_disk(session.local_position(),index):
                    ui.data[session.save_key] = session.snapshot()
        y_pressed = bool(ui.gamepad("y"))
        interact = (ui.key("e") or ui.key("f") or "right_trigger" in press
                    or (y_pressed and not session.previous_y))
        session.previous_y = y_pressed
        if (ui.key("g") or "left_trigger" in press) and session.use_item():
            ui.data[session.save_key] = session.snapshot()
        if (interact and session.interact()) or session.walk_event or ui.key("v") or ui.data.get(session.save_key) is None:
            ui.data[session.save_key] = session.snapshot()
            session.walk_event = False
    dial = world.dial(session.local_position())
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
    if (depths or islands) and world.tick(dt):
        ui.data[session.save_key] = session.snapshot()
    archives = isinstance(world,Archives)
    if archives:
        world.tick(dt)
    memory_panel = world.panel(session.local_position()) if archives else None
    sanctuary = isinstance(world,Sanctuary)
    if sanctuary:
        world.tick(dt)
    sanctuary_panel = world.panel(session.local_position()) if sanctuary else None
    post = world.reconstruction if sanctuary and world.stage==10 else None
    post_panel = post.panel(session.local_position()) if post else None
    worksite = village or forge or temple or observatory or depths or grid or islands or archives or sanctuary
    building = session.building()
    advice = session.help.current(session)
    x,y,z = session.position
    eye,focus,show_avatar = controls.view(session)
    stream_position = session.position
    if session.overlook:
        show_avatar = False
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
    if survival and (world.step==0 or not world.parchment):
        local = world.steps[0]["cell"] if world.parchment else PARCHMENT_CELL
        district = session.campaign.districts[AWAKENING]
        t = ui.time()
        at = district.position((local[0]+.5,local[1]+.75+math.sin(t*2.1)*.12,local[2]+.5))
        draws.append(session.finale_meshes.glow(ui,at,.85))
    if survival:
        draws.extend(glyphs.draws(ui,session))
    if session.campaign:
        draws.extend(glyphs.mission_draws(ui,session))
        draws.extend(glyphs.journey_draws(ui,session))
    if advice and advice[1]:
        draws.append(beam(ui,session,advice[1]))
    # The stars of the Bird are observed at night.
    light = NIGHT if observatory and world.stage in (5,6) else DAY
    if light==NIGHT:
        for draw in draws:
            if isinstance(draw,dict) and draw.get("params",(0,0,0,0))[3]==DAY:
                draw["params"] = (*draw["params"][:3],NIGHT)
    if not underground:
        draws.append(sky_draw(ui,session.finale_meshes,eye,light,108. if session.overlook else 58.))
        if session.campaign:
            draws.extend(surroundings(ui,session.finale_meshes,session.campaign,stream_position,light))
    if session.campaign:
        draws.extend(valley_motion(ui,session,stream_position,light,underground))
        if not underground:
            draws.extend(session.flags.draws(ui,session,stream_position))
    if islands and world.flight:
        x,y,z = session.position
        craft = glyphs.upload(ui,session.finale_meshes,("aircraft",4),lambda: glyphs.aircraft(4))
        draws.append({"mesh":craft,"at":(x,y+.12,z),"turn":(session.yaw/math.tau,0,0)})
    draws.extend(session.hotbar.scene(ui,session,eye,dt))
    if show_avatar:
        draws.extend(controls.avatar(ui,session))
    local_x, _, local_z = session.local_position()
    below = bool((world.message if worksite or survival else "") or post or (temple and world.stage==8)
                 or (grid and world.generator))
    height = (645 if optics or memory_panel or post_panel else 725 if building or advice and dial else
              750 if below or advice or dial or basin is not None or relay is not None or ring is not None
              or sanctuary_panel else 810)
    if session.show_help:
        draw_help(ui,height*.00062)
    else:
        ui.scene3d(draws,eye=eye,target=focus,fov=67,near=.1,far=115 if session.overlook else 65,height=height,
                   background="#090f17" if underground else "#9ec8cf",shader=TOOL_SHADER)
    destination = world.data["destination"]
    if survival and world.step==0 and not world.parchment:
        status = "Follow the glow to the founders’ parchment"
    elif worksite:
        status = world.status()
    elif world.steps:
        if world.step < len(world.steps):
            status = tr('{0}/{1}  {2}', world.step+1, len(world.steps), world.steps[world.step]['objective'])
        else:
            status = world.data["success"]
    elif world.cleared < len(world.rubble):
        status = tr("Clear the marked rubble  {0} / {1}",world.cleared,len(world.rubble))
    elif world.spans < len(world.data["bridge"]):
        status = tr("Bridge spans  {0} / {1}",world.spans,len(world.data["bridge"]))
    elif math.hypot(local_x-destination[0],local_z-destination[1]) < 2:
        status = world.data.get("success", "Survey point reached")
    else:
        status = world.data.get("goal", "Reach the survey point")
    hint_line = ""
    if sanctuary and world.stage==10 and not session.overlook:
        hint_line = "R  Replay the finale"
    elif completed_closure(session) and not session.overlook:
        hint_line = "R  Replay the mission ending"
    elif session.overlook:
        hint_line = "Overlook  |  P returns to walking"
    elif world.steps and world.step < len(world.steps):
        tx, _, tz = (PARCHMENT_CELL if survival and world.step==0 and not world.parchment else
                     world.target(session.local_position()) if survival else world.steps[world.step]["cell"])
        dx, dz = tx+.5-local_x, tz+.5-local_z
        distance = math.hypot(dx,dz)
        angle = math.remainder(math.atan2(dx,dz)-session.yaw, math.tau)
        if building:
            hint = "G  Place  |  F  Take back  |  N  Founders' plan"
        elif distance <= 2:
            hint = "Press E / Y to interact"
        elif abs(angle) < .35:
            hint = tr('Station ahead  {0:.0f} m', distance)
        else:
            turn = "right" if angle > 0 else "left"
            hint = tr('Turn {0} toward station  {1:.0f} m', turn, distance)
        hint_line = translate(hint) + ("  |  " + translate("P Overlook") if survival else "")
    elif islands and world.flight:
        target = world.next_action(session.local_position())
        tx,ty,tz = target[0]
        lx,ly,lz = session.local_position()
        bearing = math.degrees(math.remainder(math.atan2(tx-lx,tz-lz)-session.yaw, math.tau))
        steering = "Ahead" if abs(bearing)<12 else tr('{0:.0f} deg {1}', abs(bearing), 'right' if bearing>0 else 'left')
        hint_line = tr('{0} | {1:.0f} m | Height {2:+.0f} m | Space up / C down', steering, math.hypot(tx-lx,tz-lz), ty-ly)
    elif worksite and world.available():
        cell,key,_ = world.next_action(session.local_position())
        dx,dz = cell[0]+.5-local_x,cell[2]+.5-local_z
        distance = math.hypot(dx,dz)
        angle = math.remainder(math.atan2(dx,dz)-session.yaw,math.tau)
        turning = dial or ring is not None or basin is not None or sanctuary_panel and sanctuary_panel[0]=="rings" or optics=="mirror"
        pushing = key in ("drawbridge","counterweight")
        hint = ("Push the crates onto the plates" if pushing and distance<=6 else
                "Choose a way" if key=="junction" and distance<=2 else
                "Set it below, then press E / Y" if dial and forge else
                "Use the keys shown below" if turning else "Press E / Y") if distance<=2 else (
            tr('Target ahead: {0:.0f} m', distance) if abs(angle)<.35 else
            tr('Turn {0}: {1:.0f} m', 'right' if angle>0 else 'left', distance))
        hint_line = translate(hint)+"  |  "+translate("P Overlook")
    elif session.campaign:
        hint_line = tr('Campaign A   |   {0}, {1}, {2}', int(x), int(y), int(z))
    elif not world.steps:
        hint_line = tr("GPU chunks  {0}   |   Uploads  {1}   |   Updates  {2}",
                       len(session.mesh.handles),session.mesh.uploads,session.mesh.updates)
    if draw_strip(ui,session,world.data["title"],status,hint_line,ui.active() and not session.overlook):
        ui.data[session.save_key] = session.snapshot()
    if advice:
        ui.text(advice[0],"#f3d9a1")
    if (survival or forge) and world.message:
        ui.text(world.message)
    if (village or temple or observatory or depths or grid or islands or archives or sanctuary) and world.message:
        ui.text(world.message)
    if temple and world.stage==8:
        ui.text(tr('Valve: {0}', "Ready" if world.stable>=STABLE_SECONDS else "Waiting"))
    if basin is not None:
        ui.text(tr('Basin {0} | {1}/8 units', basin+1, world.levels[basin]))
        add = ui.button("1 Add water") or ui.key("1")
        ui.same_line()
        drain = ui.button("2 Drain water") or ui.key("2")
        if active and (add or drain) and world.adjust(session.local_position(),1 if add else 2):
            ui.data[session.save_key] = session.snapshot()
    if ring is not None and not session.overlook:
        ui.text(tr('Ring {0}', ring+1))
        left = ui.button("1 Turn -90") or ui.key("1")
        ui.same_line()
        right = ui.button("2 Turn +90") or ui.key("2")
        if active and (left or right) and world.rotate(session.local_position(),-1 if left else 1):
            ui.data[session.save_key] = session.snapshot()
    if grid and world.generator:
        signals = "   |   ".join(tr('R{0} {1}', i+1, 'GREEN' if on else 'OFF') for i,on in enumerate(world.signals()))
        ui.text(signals, "#d0e7ca" if all(world.signals()) else "#f3d9a1")
    if relay is not None and not world.online and not session.overlook:
        control = None
        if relay==4:
            for index,name in enumerate(("A","B","C")):
                if index:
                    ui.same_line()
                state = "ON" if world.switches[index] else "OFF"
                if ui.button(tr('{0} {1} {2}', index+1, name, state)) or ui.key(str(index+1)):
                    control = index
        else:
            ui.text(tr('Relay {0}', relay+1))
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
    if dial and not session.overlook:
        title,labels = dial
        ui.text(title)
        for index,label in enumerate(labels):
            if index:
                ui.same_line()
            if (ui.button(f"{index+1} {translate(label)}") or ui.key(str(index+1))) and active:
                if world.turn_dial(session.local_position(),index):
                    ui.data[session.save_key] = session.snapshot()
                    break
    if building:
        draw_build_panel(ui, session, active)
    return session
