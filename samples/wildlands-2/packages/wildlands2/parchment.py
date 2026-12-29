"""The carried parchment and mission clues unlocked by progress."""

from textwrap import wrap

from .campaign import AWAKENING
from .i18n import translate

PARCHMENT = "Founders’ Parchment"
VALLEY_NOTES = (
    (0,"The spring is west of the camp. Follow the glow until you find the stone spring, then fill your canteen with E or Y."),
    (1,"Collect fallen wood and flint along the bank before going to the workbench."),
    (3,"A shelter needs a roof of four by four, an entrance and a bed. Its shape is up to you."),
    (4,"Light the campfire and take a torch into the cave. Three engraved stones wait farther along the path."),
    (6,"The builders carved their answers in stone and counted them in notches."),
    (8,"The tablet from the altar fits the valley gate."),
)
# The requirements are existing mission progress, so previously unlocked notes
# remain available in later districts and in old checkpoints.
MISSION_NOTES = {
    "forgotten-village": ((2,"Repair the well and draw water"),
        (6,"A river never stops in the middle of a map."),
        (7,"The golden shadow of the statue shows where each arm pointed.")),
    "ancient-forge": ((5,"The founders engraved their recipe above the kiln."),
                      (7,"A gear only turns with a neighbour of the same size.")),
    "water-temple": ((8,"Gold marks above each basin show the level the builders kept."),),
    "observatory": ((4,"Each holder takes the lens of its own size."),
                    (6,"The Bird shines above the terrace, north of the chart."),
                    (7,"Follow the light: each mirror throws it where its arrow points.")),
    "depths": ((5,"Each plaque has notches. A junction bears the notches of its plaque."),),
    "floating-islands": ((8,"Match the three ring angles to their floor marks."),),
    "ancient-memory": ((3,"The notches in the capsule rooms count the ages of the city."),
                       (7,"The way back opens to a melody of five notes.")),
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
