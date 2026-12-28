"""The carried parchment and mission clues unlocked by progress."""

from textwrap import wrap

from .campaign import AWAKENING
from .i18n import translate

PARCHMENT = "Founders’ Parchment"
VALLEY_NOTES = (
    (0,"The spring is west of the camp. Follow the glow until you find the stone spring, then fill your canteen with E or Y."),
    (1,"Collect fallen wood and flint along the bank before going to the workbench."),
    (3,"After crafting an axe, follow the shelter markers. Build the floor first, then the posts, roof and bed."),
    (4,"Light the campfire and take a torch into the cave. Three engraved stones farther along the path point to the altar."),
    (6,"The carvings show a growing leaf, a river and the dawn. Read the waystones before setting the disks."),
    (8,"The tablet from the altar fits the valley gate."),
)
# The requirements are existing mission progress, so previously unlocked notes
# remain available in later districts and in old checkpoints.
MISSION_NOTES = {
    "forgotten-village": ((2,"Repair the well and draw water"),
        (6,"Attic: the river enters from the east; match the west edge of the map."),
        (7,"The old dial reads north, east, south.")),
    "ancient-forge": ((5,"The mold shows two green circles and one gray circle."),
                      (7,"The matching gear has twelve teeth.")),
    "water-temple": ((8,"Keep the levels stable: first = twice second; last = first + 2; total 17."),),
    "observatory": ((6,"Observe the four bright stars. Return to this eyepiece to check the pattern."),
                    (7,"First mirror: a quarter turn. Second mirror: zero.")),
    "depths": ((7,"Plaques: left, right, straight"),),
    "power-grid": ((1,"Circuit: A and C closed; B open."),),
    "floating-islands": ((8,"Match the three ring angles to their floor marks."),),
    "ancient-memory": ((3,"Timeline: settle the city, mine its power, supply water, chart the sky, then depart."),
                       (7,"Two channels must stay active at once. Channel 2 interferes with the return.")),
    "great-return": ((5,"Align the three rings to the engraved angles"),),
}


def carried(session):
    return session.campaign is not None and session.campaign.districts[AWAKENING].quest.parchment


def pages(session):
    districts = session.campaign.districts
    valley = districts[AWAKENING].quest
    result = [("Valley notes",[note for step,note in VALLEY_NOTES if valley.step>=step])]
    for name,rules in MISSION_NOTES.items():
        quest = districts[name].quest
        progress = len(quest.surveyed) if name=="power-grid" and quest.generator else (
            0 if name=="power-grid" else quest.stage)
        known = [note for stage,note in rules if progress>=stage]
        if known:
            result.append((quest.data["title"],known))
    return result


def draw_parchment(ui,session):
    if ui.button("Close parchment"):
        session.parchment_open = False
        return
    entries = pages(session)
    session.parchment_page = ui.combo("Parchment pages",min(session.parchment_page,len(entries)-1),
                                      [title for title,_ in entries])
    title,notes = entries[session.parchment_page]
    ui.begin_canvas((0,1000),(0,600),height=.72,equal=False,background="#17232a")
    outline = ((100,53),(79,76),(86,530),(105,551),(883,557),(921,541),
               (916,74),(893,48),(380,58))
    ui.polygon(outline,fill="#ddbd83",color="#8c6438",width=3)
    ui.polygon(((100,505),(902,513),(912,541),(891,560),(109,552),(86,531)),
               fill="#ecce96",color="#a67b48",width=2)
    ui.polygon(((98,55),(905,54),(915,79),(893,88),(104,85),(84,72)),
               fill="#c6a06a",color="#977248",width=2)
    for x,y,size in ((144,155,12),(860,415,13),(180,460,10),(823,118,7),(452,83,8)):
        ui.circle((x,y),size,"#c7a773",1)
    ui.label(PARCHMENT,(500,482),"#4c3021",1.82)
    ui.label(title,(500,444),"#6c4a31",1.12)
    ui.segment((190,427),(808,427),"#a27849",1)
    paragraphs = [wrap(translate(note),width=94) for note in notes]
    leading = min(24.,(265-8*len(paragraphs))/max(1,sum(map(len,paragraphs))))
    y = 392
    for lines in paragraphs:
        for index,line in enumerate(lines):
            ui.label(("•  " if index==0 else "    ")+line,(148,y),"#492f23",1.09,"right")
            y -= leading
        y -= 8
    ui.label("Read the clues again whenever you need them.",(500,112),"#765337",.88)
    ui.end_canvas()
