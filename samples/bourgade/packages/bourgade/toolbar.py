"""Bitmap toolbar with a shared mouse hit area and localized captions."""

ICONS = (
    "road","home","shop","park","bulldoze","power line","solar plant","thermal plant",
    "water pipe","pumping station","sewer","treatment plant","sorting center","fire station",
    "police station","hospital","school","bus stop","line","traffic","power","water",
    "pollution","waste","fire","security","health","education","transit","pause","resume",
    "new","found","cancel","remove","factory","freight","rail track","rail station","rail",
    "community center","quality","budget","loan","archive","save","load","auto",
)
PARTS = {icon:(index%8,index//8) for index,icon in enumerate(ICONS)}
ATLAS = "assets/toolbar.png"


class Toolbar:
    def __init__(self):
        self.held = False

    def draw(self,ui,groups,caption,active,columns=7):
        width = columns*1.04+.18
        height = .62+sum(.98*len(rows)+(.52 if title else 0) for title,rows in groups)
        ui.begin_canvas((0,width),(0,height),height=height/width,background="#172536",equal=False,mouse=True)
        pointer = ui.mouse()
        held = bool(pointer and pointer[2])
        pressed = active and held and not self.held
        self.held = held
        clicked = None
        y = height-.50
        for title,rows in groups:
            if title:
                ui.label(title,(.16,y+.14),color="#96B8D5",size=.86,align="right")
                y -= .52
            for buttons in rows:
                for col,(action,icon,label,selected) in enumerate(buttons):
                    x = .61+col*1.04
                    hovered = pointer and abs(pointer[0]-x)<.46 and abs(pointer[1]-y)<.44
                    if hovered:
                        caption = label
                        if pressed:
                            clicked = action
                    u,v = PARTS[icon]
                    # The bottom half of the atlas contains the selected state.
                    ui.sprite(ATLAS,(x,y),width=.92,height=.88,
                              part=(u,v+6*int(bool(selected or hovered)),8,12))
                y -= .98
        # "right" places the label to the right of its anchor.
        ui.label(caption,(.16,.31),color="#D2E5F5",size=.88,align="right")
        ui.end_canvas()
        return clicked
