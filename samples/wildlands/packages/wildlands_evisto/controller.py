import math

from .game import Game
from .material import MATERIAL
from .terrain import LOG, NAMES, PLANK, SAVE, MAX_HEIGHT, MAX_SIDE, MIN_HEIGHT, MIN_SIDE, SCALE, STONE, SWATCHES, clamp, sky
from .biomes import BIOME_NAMES
from .tool import SWING, pickaxe
from .camera import view as camera_view
from .watchtower import BRIDGE, CLUES, FINALE_LENGTH, LIGHT_CUE, SYMBOLS
from . import journal

WORLD_TITLES = ("EXPLORATION · NATURAL WORLD", "CREATIVE · FLAT WORLD", "SCENARIO · THE WATCHTOWER")

def axis(ui, name):
    value = ui.gamepad(name) or 0
    return 0.0 if abs(value)<.17 else math.copysign((abs(value)-.17)/.83,value)

def rect(ui,x,y,w,h,fill,edge=None):
    ui.polygon(((x,y),(x+w,y),(x+w,y+h),(x,y+h)),fill=fill,color=edge or fill,width=1)

MUSIC = "assets/wildlands.mp3"
HELP = (
    ("MOVE", (("WASD / ZQSD", "Walk"), ("Mouse wheel", "Forward / back, one block a notch"), ("Arrows", "Look"),
              ("Click the bottom strip", "Capture the mouse"), ("Esc", "Release the mouse"),
              ("Space", "Jump"), ("Shift", "Run"), ("T", "Fly / land"), ("Space / E", "Up / down in flight"),
              ("B", "First person / third person"), ("K", "Field map"))),
    ("ACT", (("F / Left click", "Harvest"), ("G / Right click", "Place a block"), ("1–6 / 1–8", "Select a material in Exploration / Creative"),
             ("C", "Workbench, then 1 planks, 2 pickaxe"), ("V", "Save the game in the presentation"),
             ("H", "This window"), ("M", "Music on / off"), ("F11", "Widget full screen"), ("F5", "Leave the presentation"))),
    ("MENUS", (("P", "Pause / resume"), ("Pause, N", "New world"), ("Pause, R", "Return to camp"),
               ("New world, F / X", "Switch Exploration / Creative"), ("New world", "Type a size, Tab next field"),
               ("New world, Arrows", "+/- 10, then Enter generates"),
               ("Ctrl+S", "After F5: keep the game on disk"))),
    ("GAMEPAD", (("Sticks", "Move / look"), ("RT / LT", "Harvest / place"), ("A / B", "Jump; up / down in flight"),
                 ("LB / RB", "Select"), ("Left stick click", "Fly / land"), ("Right stick click", "Switch camera"), ("X", "Workbench"),
                 ("Start", "Pause"), ("Pause, Y", "New world"))),
)

def help_window(ui):
    """Takes the place of the 3D view."""
    ui.begin_canvas((0,1600),(0,728),height=.455,equal=False,background="#101a1c")
    ui.label("COMMANDS", (800,690), "#f6e2ae", 1.6)
    ui.label("H or P to close", (800,30), "#9eb3ac", .9)
    for column,(title,rows) in enumerate(HELP):
        x = 40+column*400
        ui.label(title, (x,625), "#bca272", 1.15, "right")
        for row,(key,action) in enumerate(rows):
            ui.label(key, (x,570-row*56), "#fff0cb", .95, "right")
            ui.label(action, (x,546-row*56), "#c4d2b8", .82, "right")
    ui.end_canvas()

def hud(ui, g, hit, now):
    rect(ui,0,0,1600,112,"#101a1c")
    rect(ui,0,110,1600,2,"#bca272")
    ui.label("T H E  W A T C H T O W E R" if g.challenge else "W I L D L A N D S", (18,86), "#f6e2ae", 1.17, "right")
    ui.label("SEED  %d   ·   %d x %d x %d" % (g.world.seed, g.world.width, g.world.length, g.world.height), (18,62), "#9eb3ac", .77, "right")
    biome = BIOME_NAMES[g.world.biome_at(g.pos[0],g.pos[2])]
    goats, boars = g.wildlife.nearby(g.pos)
    status = "CREATIVE  /  Unlimited materials" if g.creative else "%s  /  Goats %d  ·  Boars %d" % (biome,goats,boars)
    if g.challenge:
        spans = sum(g.world.block(*c)==PLANK for c in BRIDGE)
        status = "BRIDGE %d / %d   ·   CLUES %d / 3%s" % (spans,len(BRIDGE),len(g.challenge.clues),"   ·   BEACON LIT" if g.challenge.lit else "")
    ui.label(status,
             (18,44), "#d8d0a6", .80, "right")
    footer = "Click here to capture mouse  ·  Esc releases" if not g.captured else "Mouse captured  ·  Left harvest  /  Right place"
    ui.label(footer, (18,24), "#c4d2b8", .77, "right")
    if g.mode == "play":
        pitch = 85 if g.unlimited else 104
        for j,material in enumerate(g.palette):
            x = (420 if g.unlimited else 484)+j*pitch
            color = "#d9b779" if j == g.slot else "#324644"
            rect(ui,x,39,pitch-8,60,"#283a38" if j == g.slot else "#192725",color)
            rect(ui,x+8,78,11,11,SWATCHES[j])
            ui.label(str(j+1), (x+pitch-24,84), "#b0c1b6", .7)
            ui.label("∞" if g.unlimited else str(g.counts[material]), (x+(pitch-8)/2,74), "#fff0cb", 1.1)
            ui.label(NAMES[material], (x+(pitch-8)/2,53), "#ccdbd2", .73)
        text = g.notice if now < g.notice_until else (
            "Aim: "+NAMES.get(hit[2],"open ground")+"   ·   "+("Stone pickaxe equipped" if g.pickaxe else "Craft a stone pickaxe to mine copper"))
        if g.creative:
            text = "%s   ·   %s" % ("FLYING: Space / E" if g.fly else "ON FOOT: T to fly",
                                     g.notice if now < g.notice_until else NAMES[g.palette[g.slot]])
        if g.challenge:
            text = g.notice if now < g.notice_until else g.challenge.context(g)
        ui.label(text, (790,20), "#e8dcb9", .86)
        ui.label("WASD / ZQSD / Wheel   Move   ·   Arrows   Look", (1127,86), "#d8e2d5", .79, "right")
        ui.label("F / G   Harvest / Place   ·   Space   Jump", (1127,63), "#d8e2d5", .79, "right")
        controls = "E / Y  Interact  ·  J  Journal  ·  V  Save" if g.challenge else "C  Craft  ·  V  Save  ·  P  Pause  ·  T  Fly  ·  H  Help"
        if g.challenge and g.challenge.lit:
            controls = "J  Journal  ·  T  Fly  ·  V  Save  ·  P  Pause"
        ui.label(controls, (1127,40), "#d8e2d5", .79, "right")
        ui.label("B / Right stick click  Camera   ·   K / Back  Map", (1127,17), "#9eb3ac", .79, "right")
        if g.chart.pin:
            ui.label(g.chart.direction(g.pos),(18,9),"#8ce0cb",.74,"right")
    elif g.mode == "finale":
        elapsed = g.challenge.elapsed
        ui.label("THE BEACON RETURNS" if elapsed >= LIGHT_CUE else "THE VALLEY WAITS",
                 (790,77),"#f6e2ae",1.3)
        rect(ui,518,43,544,3,"#253939")
        rect(ui,518,43,544*elapsed/FINALE_LENGTH,3,"#e6b76d")
        ui.label("Enter / A   Skip",(790,22),"#c4d2b8",.86)
    elif g.mode == "journal":
        ui.label("Watchtower expedition",(790,70),"#f6e2ae",1.08)
        ui.label("K opens the map from the valley.",(790,34),"#d8e2d5",.88)
    elif g.mode == "map":
        heading = g.chart.direction(g.pos) if g.chart.pin else "Place a waypoint on surveyed ground."
        ui.label(heading,(790,70),"#8ce0cb",1.01)
        ui.label(g.notice if now < g.notice_until else "Position and waypoints are saved with the world.",
                 (790,34),"#d8e2d5",.87)
    elif g.mode == "beacon":
        challenge = g.challenge
        for i in range(3):
            x = 440+i*335
            active = i == challenge.selected
            rect(ui,x-124,57,248,43,"#26352e","#c79e5c" if active else "#344844")
            ui.label("%d   %s" % (i+1,SYMBOLS[challenge.dials[i]]),(x,78),"#f6e2ae",.97)
            ui.label(CLUES[i],(x,44),"#c4d2b8",.72)
        hint = "1–3 Turn dials   ·   Pad LB / RB + A   ·   E / Y Light beacon   ·   P / B Back"
        ui.label(g.notice if now < g.notice_until else hint,(790,19),"#e8dcb9",.81)
    elif g.mode == "help":
        ui.label("M   Music on / off   ·   H / P   Back to the game", (790,56), "#c4d2b8", .91)
    elif g.mode == "craft":
        ui.label("WORKBENCH", (790,91), "#f6e2ae", 1.1)
        a = "#f6e2ae" if g.recipe == 0 else "#bfd1c8"
        b = "#f6e2ae" if g.recipe == 1 else "#bfd1c8"
        ui.label("1   1 Timber  →  4 Planks", (608,58), a, .99)
        ui.label("2   2 Planks + 3 Stone  →  Stone Pickaxe", (1000,58), b, .99)
        ui.label(g.notice if now < g.notice_until else "Timber %d   /   Planks %d   /   Stone %d" %
                 (g.counts[LOG],g.counts[PLANK],g.counts[STONE]), (790,23), "#d6c6a0", .84)
        ui.label("C / X   Back", (1360,61), "#bfd1c8", .9)
        ui.label("Pad LB / RB + A   Craft", (1360,31), "#bfd1c8", .83)
    else:
        title = WORLD_TITLES[g.new_world] if g.mode == "new" else "EXPEDITION PAUSED"
        ui.label(title, (790,84), "#f6e2ae", 1.25)
        if g.mode == "new" and g.new_world != 2:
            width, length, height = (v+"_" if i == g.field else v for i,v in enumerate(g.new_size))
            ui.label("Width %s  x  Length %s  (%d-%d)     Height %s  (%d-%d)     F5 then Ctrl+S keeps the game" %
                     (width,length,MIN_SIDE,MAX_SIDE,height,MIN_HEIGHT,MAX_HEIGHT), (790,63), "#fff0cb", .95)
        if g.mode == "new" and g.new_world == 2:
            ui.label("Rebuild the bridge. Read the marked stones. Relight the beacon.",(790,63),"#fff0cb",.95)
        sub = "F / X   Switch world mode     Tab   Next field     Enter / A   Replace     P / B   Cancel" if g.mode == "new" else "P / Start   Resume     V   Save     N / Y   New world     R   Return to camp"
        ui.label(sub, (790,43), "#c4d2b8", .91)

def draw(ui, game):
    if game is None:
        game = Game(ui.data.get(SAVE))
    g = game
    now = ui.time()
    dt = clamp(now-(g.time if g.time is not None else now),0,.05)
    g.time = now
    active = ui.active()
    pad = {name for name in ("a","b","x","y","start","left_bumper","right_bumper",
            "left_trigger","right_trigger","left_thumb","right_thumb","back","up") if (ui.gamepad(name) or 0)>.55} if active else set()
    press = pad-g.previous
    g.previous = pad
    tap = lambda k: active and ui.key(k)
    held = lambda k: active and ui.key_down(k)
    if g.last_save is None and active:
        g.save(ui,now)
    pause = tap("p") or "start" in press
    craft = tap("c") or "x" in press
    save = tap("v")
    if active and g.music:
        ui.sound(MUSIC, volume=.5, loop=True)     # a looping sound is started once
    if g.mode != "new" and tap("m"):
        g.music = not g.music
        if not g.music:
            ui.stop_sound()
    map_key = tap("k") or "back" in press
    journal_key = tap("j") or "up" in press
    if g.mode == "finale":
        if active:
            g.challenge.elapsed = min(FINALE_LENGTH,g.challenge.elapsed+dt)
            if tap("enter") or "a" in press or g.challenge.elapsed >= FINALE_LENGTH:
                save |= g.challenge.finish_finale(g)
    elif g.mode == "journal":
        if journal_key or tap("enter") or pause or "a" in press or "b" in press:
            g.mode = "play"
        elif active and g.challenge.lit and (tap("r") or "x" in press):
            g.challenge.start_finale(g)
        elif active and not g.challenge.lit and (tap("i") or "y" in press):
            g.challenge.hint = min(2,g.challenge.hint+1)
    elif g.mode == "play" and g.challenge and journal_key:
        g.challenge.hint = 0
        g.mode = "journal"
    elif g.mode == "map":
        if map_key or pause or "b" in press:
            g.mode = "play"
        elif active:
            if tap("space") or "y" in press:
                g.chart.recenter(g.pos)
            dx = held("right")-held("left")+axis(ui,"left_x")
            dz = held("up")-held("down")+axis(ui,"left_y")
            g.chart.move(dx,dz,dt)
            g.chart.magnify(ui.wheel()+("right_trigger" in press)-("left_trigger" in press))
            if tap("e") or "a" in press:
                marked = g.chart.mark(*g.chart.center)
                g.say("Waypoint set." if marked else "Explore this area before marking it.")
                save |= marked
            if (tap("delete") or "x" in press) and g.chart.pin is not None:
                g.chart.pin = None
                g.say("Waypoint cleared.")
                save = True
    elif g.mode == "play" and map_key:
        g.mode = "map"
        g.chart.recenter(g.pos)
        g.chart.mouse_held = False
        g.notice_until = 0
    elif g.mode not in ("new","beacon") and tap("h"):
        g.mode = "play" if g.mode == "help" else "help"
    elif g.mode == "help":
        if pause:
            g.mode = "play"
    elif g.mode == "new":
        if tap("f") or "x" in press:
            g.new_world = (g.new_world+1)%3
        for digit in "0123456789":
            if tap(digit):
                g.new_size[g.field] = (g.new_size[g.field]+digit)[-4:].lstrip("0")
        if tap("backspace"):
            g.new_size[g.field] = g.new_size[g.field][:-1]
        if tap("tab") or "left_bumper" in press or "right_bumper" in press:
            g.field = (g.field+1)%3
        step = 10*(tap("up") or tap("right"))-10*(tap("down") or tap("left"))
        if step:
            g.new_size[g.field] = str(int(clamp(int(g.new_size[g.field] or 0)+step,*((MIN_HEIGHT,MAX_HEIGHT) if g.field == 2 else (MIN_SIDE,MAX_SIDE)))))
        if tap("enter") or "a" in press:
            third_person = g.third_person
            game = g = Game(size=[int(v or 0) for v in g.new_size],creative=g.new_world == 1,tower=g.new_world == 2)
            g.third_person = third_person
            g.save(ui,now)
        elif pause or "b" in press:
            g.mode = "pause"
    elif g.mode == "beacon":
        challenge = g.challenge
        if pause or "b" in press:
            g.mode = "play"
        else:
            challenge.selected = (challenge.selected+("right_bumper" in press)-("left_bumper" in press))%3
            dial = next((i for i in range(3) if tap(str(i+1))),None)
            if dial is not None or "a" in press:
                challenge.selected = challenge.selected if dial is None else dial
                i = challenge.selected
                challenge.dials[i] = (challenge.dials[i]+1)%len(SYMBOLS)
                g.notice_until = 0
                save = True
            if tap("e") or "y" in press:
                save = challenge.try_light(g) or save
    elif pause:
        g.mode = "play" if g.mode != "play" else "pause"
        save = True
    elif craft and g.mode in ("play","craft"):
        if g.challenge:
            g.say("Bridge planks are already in your pack.")
        elif g.creative:
            g.say("All building materials are available in the hotbar.")
        else:
            g.mode = "craft" if g.mode == "play" else "play"
    elif g.mode == "pause":
        if tap("n") or "y" in press:
            g.mode = "new"
        if tap("r"):
            g.spawn()
            g.mode,save = "play",True
    elif g.mode == "craft":
        if "left_bumper" in press or "right_bumper" in press:
            g.recipe = 1-g.recipe
        if tap("1"):
            save = g.craft(0) or save
        elif tap("2"):
            save = g.craft(1) or save
        elif "a" in press:
            save = g.craft(g.recipe) or save
    if active and g.mode == "play" and not (map_key or journal_key):
        if tap("b") or "right_thumb" in press:
            g.third_person = not g.third_person
            g.say("Third-person camera." if g.third_person else "First-person camera.")
            save = True
        for i in range(len(g.palette)):
            if tap(str(i+1)):
                g.slot = i
        g.slot = (g.slot+("right_bumper" in press)-("left_bumper" in press))%len(g.palette)
        turn = (held("right")-held("left"))*1.65+axis(ui,"right_x")*2.25
        lift = (held("up")-held("down"))*1.35+axis(ui,"right_y")*1.65
        g.yaw = (g.yaw+turn*dt)%math.tau
        g.pitch = clamp(g.pitch+lift*dt,-1.47,1.47)
        side = held("d")-(held("a") or held("q"))+axis(ui,"left_x")
        forward = (held("w") or held("z"))-held("s")+axis(ui,"left_y")
        # one notch of the wheel is one block, walked at the usual pace
        g.glide = clamp(g.glide+ui.wheel(),-6,6)
        if g.glide:
            step = min(abs(g.glide),(11 if g.fly else 4.25)*dt)
            if not forward:
                forward = math.copysign(1,g.glide)
            g.glide = math.copysign(abs(g.glide)-step,g.glide) if abs(g.glide) > step else 0.0
            g.changed = True
        if tap("t") or "left_thumb" in press:
            g.toggle_flight()
            save = True
        x,_,z = g.pos
        if g.fly:
            g.soar(side,forward,(held("space") or "a" in pad)-(held("e") or "b" in pad),held("shift"),dt)
            g.changed = g.changed or held("space") or held("e") or "a" in pad or "b" in pad
        else:
            g.move(side,forward,tap("space") or "a" in press,held("shift"),dt)
        if g.challenge and not g.fly and g.pos[1] < 5:
            g.spawn()
            g.say("Back at camp. Your bridge and clues are safe.")
            save = True
        g.avatar.update(math.hypot(g.pos[0]-x,g.pos[2]-z),dt)
        if abs(side)+abs(forward)+abs(turn)+abs(lift)>0:
            g.changed = True
        hit = g.target()
        if g.challenge and (tap("e") or "y" in press):
            save = g.challenge.interact(g) or save
        if tap("f") or "right_trigger" in press:
            save = g.mine(hit) or save
        if tap("g") or "left_trigger" in press:
            save = g.build(hit) or save
        g.wildlife.update(g.world,dt,g.pos)
        g.changed |= g.chart.reveal(g.pos[0],g.pos[2])
    if g.mode in ("map","journal"):
        if g.mode == "map":
            save |= g.chart.draw(ui,g,active)
        else:
            journal.draw(ui,g)
        if active and (save or g.changed):
            g.save(ui,now)
        ui.begin_canvas((0,1600),(0,112),height=.070,equal=False,background="#101a1c")
        ui.capture_mouse(False)
        g.captured = False
        g.mouse_held = [False,False]
        hud(ui,g,(None,None,0),now)
        ui.end_canvas()
        return game
    hit, distance = g.trace()
    eyes = g.eye()
    direction = g.facing()
    eye, focus, show_avatar = camera_view(g.world,eyes,direction,g.yaw,g.third_person,distance)
    highlight = hit[0] is not None and g.mode == "play"
    lit = bool(g.challenge and g.challenge.lit)
    finale = g.mode == "finale"
    if finale:
        eye,focus = g.challenge.camera()
        show_avatar = False
        lit = g.challenge.elapsed>=LIGHT_CUE
    params = (*(hit[0] if highlight else (0,0,0)),float(highlight)+2.0*lit+4.0*finale)
    actors = g.wildlife.geometry()
    progress = clamp((now-g.swung)/SWING,0,1)
    if show_avatar:
        actors += g.avatar.geometry(g.pos,g.yaw,g.fly,not g.grounded,g.pickaxe,progress)
    elif g.pickaxe and g.mode == "play":
        actors += pickaxe(eye,direction,progress)
    if finale:
        yaw = math.atan2(focus[0]-eye[0],focus[2]-eye[2])
        blocks = g.world.geometry(eye[0],eye[2],yaw,0)
    else:
        blocks = g.world.geometry(g.pos[0],g.pos[2],g.yaw,g.pitch)
    terrain = sky(eye)+blocks
    if g.mode == "help":
        help_window(ui)
    else:
        ui.mesh(terrain[:60000-len(actors)]+actors, height=728, shader=MATERIAL,
            eye=tuple(v*SCALE for v in eye),
            target=tuple(v*SCALE for v in focus),
            fov=67, params=params, background="#8fa9ac")
    ui.begin_canvas((0,1600),(0,112),height=.070,equal=False,mouse=True,background="#101a1c")
    capture = ui.capture_mouse(active and g.mode == "play")
    had_capture = g.captured
    g.captured = capture is not None
    if capture:
        dx,dy,left,right = capture
        if dx or dy:
            g.yaw = (g.yaw+dx*.0024)%math.tau
            g.pitch = clamp(g.pitch+dy*.0024,-1.47,1.47)
            g.changed = True
        if had_capture and left and not g.mouse_held[0]:
            save = g.mine(g.target()) or save
        if had_capture and right and not g.mouse_held[1]:
            save = g.build(g.target()) or save
        g.mouse_held = [left,right]
    else:
        g.mouse_held = [False,False]
    hud(ui,g,hit,now)
    ui.end_canvas()
    if active and (save or (g.changed and now-g.last_save>=8)):
        g.save(ui,now)
        if tap("v"):
            g.say("Expedition saved.")
    return game
