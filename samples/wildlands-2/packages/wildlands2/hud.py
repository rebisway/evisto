"""The single line under the view (status, quick slots, menu icons) and the command list."""

from . import settings
from .i18n import tr
from .item_models import draw_icon

SLOT_X = (1122, 1186, 1250)
BUTTONS = (("inventory", 1318, "Inventory  |  I"), ("recipes", 1380, "Workshop  |  K"), ("map", 1442, "Map  |  O"),
           ("hint", 1504, "Help  |  L"), ("help", 1566, "Commands  |  H"))
ICONS_LEFT = 1088            # clicks right of this never capture the mouse
COMMANDS = (
    ("WASD / ZQSD / Wheel", "Move"), ("Arrows / Mouse", "Look"),
    ("Click the bottom line", "Capture the mouse"), ("Esc", "Release the mouse"),
    ("Shift", "Run"), ("Space", "Jump"), ("C", "Descend in flight"), ("B", "First / third person"),
    ("F / E / Left click", "Interact"), ("G / Right click", "Place a torch"),
    ("7 8 9", "Quick slots"), ("0", "Stow"), ("I", "Inventory"), ("K", "Workshop"), ("O", "Map"),
    ("P", "Overlook"), ("J", "Parchment"), ("L", "Help: clue, place, solution"), ("R", "Replay a mission ending"), ("M", "Menu"),
)


def draw_help(ui, height, commands=COMMANDS):
    """Takes the place of the 3D view."""
    ui.begin_canvas((0,1600),(0,800),height=height-.026,equal=False,background="#101a1c")
    ui.label("Commands",(800,745),"#f3d9a1",1.6)
    half = (len(commands)+1)//2
    for index,(key,action) in enumerate(commands):
        x = 200+index//half*700
        y = 665-index%half*61
        ui.label(key,(x,y),"#fff0cb",1.0,"right")
        ui.label(action,(x+300,y),"#c4d2b8",1.0,"right")
    ui.label("H or Esc to close",(800,40),"#9bbab6",.9)
    ui.end_canvas()
    settings.buttons(ui)


def box(ui,x,selected):
    ui.polygon(((x-30,4),(x+30,4),(x+30,60),(x-30,60)),
               fill="#2b4952" if selected else "#1c303c",color="#eed39a" if selected else "#345460")


def draw_button(ui,name,x):
    ink = "#e8dcb9"
    if name == "inventory":          # backpack
        ui.polygon(((x-14,14),(x+14,14),(x+14,40),(x-14,40)),fill="#9a7347",color=ink)
        ui.polyline(((x-8,40),(x-6,49),(x+6,49),(x+8,40)),ink,3)
        ui.segment((x-14,29),(x+14,29),ink,2)
    elif name == "recipes":          # hammer
        ui.segment((x-13,13),(x+6,36),"#b98a55",6)
        ui.polygon(((x-5,42),(x+7,52),(x+19,37),(x+7,27)),fill="#aebcc2",color=ink)
    elif name == "map":              # folded sheet with a cross
        ui.polygon(((x-17,16),(x-6,21),(x+6,16),(x+17,21),(x+17,49),(x+6,44),(x-6,49),(x-17,44)),fill="#ddbd83",color=ink)
        ui.segment((x-6,21),(x-6,49),"#a67b48",2)
        ui.segment((x+6,16),(x+6,44),"#a67b48",2)
        for side in (-1,1):
            ui.segment((x+8,31-4*side),(x+15,31+4*side),"#c8402c",3)
    elif name == "hint":             # light bulb
        ui.circle((x,36),12,fill="#f2c14e")
        ui.polygon(((x-6,14),(x+6,14),(x+6,26),(x-6,26)),fill="#aebcc2",color=ink)
    else:
        ui.label("?",(x,32),ink,1.8)


def draw_strip(ui,session,title,status,hint,active):
    """Draw the line and handle its icons. Return True when the equipped slot changed."""
    controls, hotbar = session.controls, session.hotbar
    ui.begin_canvas((0,1600),(0,64),height=.04,equal=False,background="#122427",mouse=True)
    pointer = ui.mouse()
    down = pointer is not None and pointer[2]
    click = active and down and not hotbar.pressed and not controls.captured
    hotbar.pressed = down
    hover = None
    changed = False
    if session.campaign:
        stock = hotbar.stock(session)
        for (key,slot,default,label),x in zip(hotbar.slots,SLOT_X):
            item,count = stock.get(slot,(default,0))
            box(ui,x,slot==hotbar.selection and count>0)
            draw_icon(ui,item,x,30,34)
            ui.label(key,(x-21,48),"#b9d1d6",.75)
            ui.label(str(count),(x+19,15),"#efd08a",.8)
            if pointer is not None and abs(pointer[0]-x)<30:
                hover = label if count else "Empty"
                if click:
                    changed = hotbar.equip(session,slot) or changed
    for name,x,label in BUTTONS:
        opened = session.show_help if name=="help" else session.help.level>0 if name=="hint" else session.workshop.mode==name
        box(ui,x,opened)
        draw_button(ui,name,x)
        if pointer is not None and abs(pointer[0]-x)<30:
            hover = label
            if click:
                if name=="hint":
                    session.help.ask(session)
                elif name=="help":
                    session.show_help = not session.show_help
                else:
                    session.show_help = False
                    session.workshop.toggle(name,session)
    ui.label(tr('{0}  —  {1}',title,status),(14,44),"#d0e7ca",.95,"right")
    ui.label(hover or hotbar.notice or hint,(14,17),"#f3d9a1",.85,"right")
    if not controls.captured:
        ui.label("Click here to capture the mouse",(830,17),"#9bbab6",.75,"right")
    over_icons = pointer is not None and pointer[0]>ICONS_LEFT
    left,right = controls.capture(ui,session,active and not session.show_help
                                  and (controls.captured or not over_icons))
    ui.end_canvas()
    if left and session.interact():
        changed = True
    if right and session.use_item():
        changed = True
    return changed
