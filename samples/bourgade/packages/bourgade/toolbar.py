"""Bitmap toolbar with a shared mouse hit area and localized captions."""

ICONS = (
    "road","home","shop","park","bulldoze","power line","solar plant","thermal plant",
    "water pipe","pumping station","sewer","treatment plant","sorting center","fire station",
    "police station","hospital","school","bus stop","line","traffic","power","water",
    "pollution","waste","fire","security","health","education","transit","pause","resume",
    "new","found","cancel","remove",
)
PARTS = {icon:(index%8,index//8) for index,icon in enumerate(ICONS)}
ATLAS = "assets/toolbar.png"


class Toolbar:
    def __init__(self):
        self.held = False

    def draw(self,ui,rows,caption,active):
        height = .57+.92*len(rows)
        ui.begin_canvas((0,22),(0,height),height=height/22,background="#172536",equal=False,mouse=True)
        pointer = ui.mouse()
        held = bool(pointer and pointer[2])
        pressed = active and held and not self.held
        self.held = held
        clicked = None
        for row,buttons in enumerate(rows):
            y = height-.50-row*.92
            for col,(action,icon,label,selected) in enumerate(buttons):
                x = .55+col*1.04
                hovered = pointer and abs(pointer[0]-x)<.46 and abs(pointer[1]-y)<.44
                if hovered:
                    caption = label
                    if pressed:
                        clicked = action
                u,v = PARTS[icon]
                # Atlas rows 5–9 hold the brighter state for selected and hovered buttons.
                ui.sprite(ATLAS,(x,y),width=.92,height=.88,
                          part=(u,v+5*int(bool(selected or hovered)),8,10))
        # "right" places the label to the right of its anchor.
        ui.label(caption,(.22,.31),color="#D2E5F5",align="right")
        ui.end_canvas()
        return clicked
