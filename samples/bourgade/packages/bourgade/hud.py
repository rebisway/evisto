"""City overview bar and formatting for the sidebar."""


def overview(ui,city,t):
    status = "Objective reached" if city.won else "Banks linked" if city.crossed else "Banks separate"
    metrics = (
        (21,"Residents",f"{city.population}/{city.goal}"),
        (38,"Jobs",str(city.jobs)),
        (51,"Treasury",str(city.cash)),
        (68,"Cash flow",f"{city.last_income:+d}"),
        (86,"Month",str(city.month)),
    )
    ui.begin_canvas((0,100),(0,5),height=.045,background="#172536",equal=False)
    ui.label(t("Bourgade"),(1,3.55),color="#E7F5FF",size=1.28,align="right")
    ui.label(t(status),(1,1.37),color="#A0C2DF",size=.85,align="right")
    for x,label,value in metrics:
        ui.segment((x-.3,.65),(x-.3,4.35),color="#39526C",width=1)
        ui.label(t(label),(x+.7,3.52),color="#A0C2DF",size=.90,align="right")
        color = "#FFD098" if label=="Cash flow" and city.last_income<0 else "#E7F5FF"
        ui.label(value,(x+.7,1.46),color=color,size=1.14,align="right")
    ui.end_canvas()


def toolbar_rows(buttons,columns=7):
    return [buttons[start:start+columns] for start in range(0,len(buttons),columns)]


def dock_tab(ui,label,fill=False):
    ui.begin_canvas((0,1),(0,16),height=None if fill else 16,
                    background="#172536",equal=False,mouse=True)
    pointer = ui.mouse()
    ui.segment((.66,14.55),(.39,14),color="#A6D4EB",width=2)
    ui.segment((.39,14),(.66,13.45),color="#A6D4EB",width=2)
    for index,letter in enumerate(label):
        ui.label(letter,(.53,12.25-index*.86),color="#D2E5F5",size=.84)
    ui.label("Tab",(.53,1.05),color="#A6D4EB",size=.66)
    ui.end_canvas()
    return pointer


def metrics(ui,entries):
    rows = (len(entries)+1)//2
    ui.begin_canvas((0,100),(0,rows*11),height=rows*.11,background="#172536",equal=False)
    for i,(label,value) in enumerate(entries):
        x = 4+50*(i%2)
        y = (rows-i//2)*11
        ui.label(label,(x,y-2.7),color="#A0C2DF",size=.86,align="right")
        ui.label(str(value),(x,y-7.5),color="#E7F5FF",size=1.05,align="right")
    ui.end_canvas()


def welcome(ui,t,title,subtitle):
    ui.begin_canvas((0,100),(0,25),height=.22,background="#172536",equal=False)
    ui.sprite("assets/welcome.png",(50,12.5),width=100,height=25)
    ui.label(t(title),(5,15),color="#EBF7FF",size=2.8,align="right")
    ui.label(t(subtitle),(5,9),color="#A6D4EB",size=1.05,align="right")
    ui.end_canvas()
