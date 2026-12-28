from .chart import GOLD, GRID, INK, MINT, PAPER, rect


def draw(ui, game):
    quest = game.challenge
    ui.begin_canvas((0,1600),(0,728),height=.42,equal=False,background=INK)
    ui.label("T H E   W A T C H T O W E R",(76,670),GOLD,1.9,"right")
    ui.label("Expedition journal",(76,621),PAPER,1.12,"right")
    rect(ui,76,151,870,420,"#18272c",GRID)
    rect(ui,980,151,544,420,"#18272c",GRID)
    ui.label("OBJECTIVES",(120,526),GOLD,1.06,"right")
    for i,(done,title,status) in enumerate(quest.objectives(game)):
        y = 410-i*103
        rect(ui,120,y,780,76,"#1d3032",GRID)
        ui.label("✓" if done else "0"+str(i+1),(156,y+37),MINT if done else GOLD,1.2)
        ui.label(title,(204,y+47),PAPER,1.20,"right")
        ui.label(status,(204,y+21),MINT if done else "#a5bbb5",.87,"right")
    ui.label("FIELD NOTES",(1022,526),GOLD,1.06,"right")
    visible = sorted(quest.clues)
    if not visible:
        ui.label("Read the stone markers to collect clues.",(1022,477),PAPER,.94,"right")
    else:
        from .watchtower import CLUES

        for i,clue in enumerate(visible):
            ui.label("%d. %s" % (clue+1,CLUES[clue]),(1022,475-i*32),PAPER,.83,"right")
    ui.label("NEXT STEP",(1022,350),GOLD,1.06,"right")
    words = quest.guidance(game).split()
    line = []
    y = 310
    for word in words:
        if len(" ".join(line+[word]))>48:
            ui.label(" ".join(line),(1022,y),PAPER,.94,"right")
            y -= 28
            line = []
        line.append(word)
    ui.label(" ".join(line),(1022,y),PAPER,.94,"right")
    ui.label(("R / X  Replay the finale" if quest.lit else "I / Y  More help  ·  Hint %d / 3" % (quest.hint+1)),(1022,201),MINT,.91,"right")
    ui.label("J / Enter / A  Return to the valley",(76,102),PAPER,.94,"right")
    ui.end_canvas()
