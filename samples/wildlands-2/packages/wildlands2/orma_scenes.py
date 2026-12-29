"""Living scenery, closing scenes and finale of the second campaign."""

import math

from .building import FLOOR, pad_center
from .finale import ease, mix, offset
from .voxels import GREEN
from .world import LIT
from .orma import CRASH, GREENHOUSE, LAUNCH, MINE, PLAIN, RELICS, RESERVE, SOLAR_RIDGE, STATION, SUMMITS, elevation

LENGTH = 9.
FINALE = 65.
# Closing scene of each mission: caption, centre, first and last place of the camera from that centre.
CLOSINGS = (
    ("The signal rises. Something answers.", (CRASH, (8, 4, 2)), (-14, 3, 16), (-9, 1, 9)),
    ("Lamps light up one after the other", (SOLAR_RIDGE, (-2, 1, -2)), (18, 13, 18), (12, 6, 14)),
    ("Water, clear and cold", ((262,202), (-10, 1, -10)), (9, 6, 12), (4, 2, 7)),
    ("The first shoots open", (GREENHOUSE, (0, 1, 6)), (16, 9, -14), (9, 6, -11)),
    ("Orma, as it once was", (RELICS, (0, 6, -2)), (-18, 9, 22), (16, 5, 20)),
    ("The chain runs on its own", (MINE, (2, 2, -4)), (18, 12, 20), (-10, 8, 18)),
    ("The first rain", (STATION, (0, 5, 0)), (-24, 14, -24), (10, 3, -20)),
    ("Life takes hold", (RESERVE, (0, 2, 0)), (-26, 18, -26), (20, 8, -26)),
    ("The fleet has heard you. It carries refugees.", (LAUNCH, (0, 4, 6)), (20, 6, 24), (24, 2, 26)),
)
FINALE_CAPTIONS = (
    (10, "The three towers breathe together"), (22, "The sky opens"), (35, "Air, at last"),
    (50, "The fleet is here"), (FINALE, "We are home."),
)


def at(site, x, y, z):
    return (site[0]+x, FLOOR+y, site[1]+z)


def smoke(brush, place, count=5, rise=2.4, scale=1.):
    for index in range(count):
        phase = (brush.clock*.35+index/count) % 1.
        brush.add("plume", (place[0]+.5+math.sin(index*2.1+phase*3)*.25, place[1]+phase*rise, place[2]+.5),
                  scale*(.5+phase*1.2), (phase*.3, 0, 0))


def field_center(story):
    return pad_center(story.task(9, 6), 15)


def extras(brush, session):
    """Moving parts which show the progress: machines, vapour, rocket, colony."""
    story, clock = session.world, brush.clock
    x, _, z = brush.position

    def close(site, reach=90):
        return math.hypot(x-site[0], z-site[1]) < reach

    if close(CRASH):
        if story.index == 0 and story.step == 5:
            patched = story.task(0, 5).hits or [0, 0, 0]
            for hit, place in zip(patched, ((12, 1, 6), (17, 1, 9), (20, 1, 5))):
                if not hit:
                    smoke(brush, at(CRASH, *place), 6, 1.8)
        if story.index or story.step > 6:
            brush.add("dish", at(CRASH, 9.5, 5.6, 2.5), .8, ((clock*.02) % 1., 0, 0))
    if close(MINE) and (story.index > 5 or story.index == 5 and story.step > 4):
        for index in range(6):
            place = (clock*.9+index*3) % 17
            brush.add("ingot", at(MINE, -10+place, .55, -5.5))
        smoke(brush, at(MINE, 9, 9.2, -15), 6, 4., 1.6)
        smoke(brush, at(MINE, 13, 9.2, -15), 6, 4., 1.6)
    if close(RELICS) and story.index >= 4 and not (story.index == 4 and story.step < 7) and story.drone is None:
        brush.add("drone", at(RELICS, 4.5, 1.25, 11.5), .8)
    if story.index >= 8 and close(LAUNCH, 140):
        parts = 4 if story.index > 8 else story.task(8, 3).count
        if parts and story.index == 8:
            place = pad_center(story.task(8, 2), 9)
            brush.model(f"rocket{parts}", place, 1.25)
    if story.over and close(PLAIN, 110):
        a, b, c = field_center(story)
        brush.model("ship", (a, b, c), 1.35)
        if session.scene is None:
            homes = [(a+.5+math.sin(index*.9-2.8)*(6+index % 3*2), b, c+.5+math.cos(index*.9-2.8)*(6+index % 3*2))
                     for index in range(12)]
            for person in session.motion.crowd(brush.ui, "colony", session, homes, 7.).near(brush.position, 90):
                brush.person(person.at, person.gait, person.yaw, person.index % 3,
                             .68 if person.index in (3, 8) else 1., step=person.step)
        else:
            for index in range(12):
                colonist(brush, story, index, 60.)


def colonist(brush, story, index, t):
    """One of the twelve settlers walking from the lander to the colony."""
    a, b, c = field_center(story)
    start = 51+index*.55
    if t < start:
        return
    angle = -2.35+(index % 4-1.5)*.36
    reach = 5.+(index//4)*2.4+(index % 3)*.7
    walk = ease((t-start)/5.)
    moving = 0 < walk < 1
    distance = 3.2+(reach-3.2)*walk
    gait = math.sin((t-start)*8)*.08 if moving else 0.
    place = (a+.5+math.sin(angle)*distance, b, c+.5+math.cos(angle)*distance)
    brush.person(place, gait, angle+math.pi, index % 3, .68 if index in (3, 8) else 1.,
                 step=math.cos((t-start)*8)*.7 if moving else 0.)


def closing(session, brush, index, t):
    """Effects of a mission ending."""
    story, clock = session.world, brush.clock
    if index == 0:
        for step in range(6):
            rise = (t-1.-step*.35)*9
            if 0 < rise < 70:
                brush.shapes(("signal",), lambda: (((0, 0, 0), (.4, 1.6, .4), LIT),), at(CRASH, 9.5, 8+rise, 2.5))
        if t > 5:
            answer = max(8., 74-(t-5)*22)
            brush.shapes(("answer",), lambda: (((0, 0, 0), (.5, 3., .5), GREEN),), at(CRASH, 9.5, answer, 2.5))
    elif index == 1:
        for step in range(9):
            if t > step*.6:
                brush.model("lamp", at(SOLAR_RIDGE, -12+step*3, 0, 6), 1.6)
    elif index == 2:
        level = ease(t/6)
        for tank in range(3):
            brush.add("water", at((262,202), -13.5+tank*2, .35+level*1.1, -11.5), 1.02)
        for drop in range(12):
            angle, phase = drop*math.tau/12, (clock*.8+drop*.21) % 1.
            brush.add("water", at((262,202), -6+math.cos(angle)*phase*1.4, .8+3.2*phase*(1-phase)*1.6,
                                  -8+math.sin(angle)*phase*1.4), .16)
    elif index == 3:
        for place in story.task(3, 7).plants(story):
            brush.plant("sprout", (place[0]+1, place[1], place[2]), ease((t-1)/6))
        for step in range(4):
            angle = clock*1.3+step*1.6
            brush.bee(at(GREENHOUSE, -2+math.cos(angle)*2.4, 1.8+math.sin(angle*1.7)*.4, 6+math.sin(angle)*2.4),
                      -angle/math.tau, step)
    elif index == 4:
        # The projection shows a wood where only sand is left.
        for step in range(14):
            angle, away = step*2.4, 4+step*.75
            grown = ease((t-.4-step*.25)/2.5)
            if grown > 0:
                place = at(RELICS, math.cos(angle)*away, 0, 3+math.sin(angle)*away)
                brush.add(("fern", "palm", "bulb")[step % 3], place, grown*.9, (angle, 0, 0), "#9fe8ff")
    elif index == 5:
        for step in range(5):
            if t > step*1.1:
                brush.model("lamp", at(MINE, -8+step*4, 0, -3), 1.8)
    elif index == 6 and t > 2.:
        brush.weather("drop", 260, 2.1)
    elif index == 7:
        for step in range(3):
            brush.bird(at(RESERVE, -8+t*3+step*2, 9+step, -4+step*2+t), .2, step)
    elif index == 8:
        a, b, c = pad_center(story.task(8, 2), 9)
        lift = max(0., t-1.5)**2*1.5
        brush.add("rocket4", (a+.5, b+lift, c+.5), 1.25)
        if t > 1.2:
            brush.add("flame", (a+.5, b+lift+.2, c+.5), 1.+.15*math.sin(clock*31))
            for step in range(8):
                angle = step*math.tau/8
                brush.add("plume", (a+.5+math.cos(angle)*(1.5+t*.5), b+.4, c+.5+math.sin(angle)*(1.5+t*.5)), 2.4)


def caption(ui, text):
    ui.begin_canvas((0,1600), (0,92), height=.089, equal=False, background="#101a22")
    ui.label(text, (34,52), "#f3d9a1", 1.24, "right")
    ui.label("E  Skip", (1380,36), "#b7c9cb", .88, "right")
    ui.end_canvas()


def camera(session, eye):
    """Keep the camera above the ground."""
    x, y, z = eye
    floor = max(elevation(math.floor(x)+a, math.floor(z)+b) for a in (-1, 0, 1) for b in (-1, 0, 1))
    return (x, max(y, floor+2.2), z)


def play(ui, session, index, t):
    """Draw one frame of a mission ending. Return its length."""
    if index == 9:
        return finale(ui, session, t)
    text, (site, center), start, end = CLOSINGS[index]
    focus = at(site, *center)
    eye = camera(session, offset(focus, mix(start, end, ease(t/LENGTH))))
    clouds = 0
    if index == 0:
        focus = offset(focus, (0, 7*ease(t/3), 0))
    elif index == 6:
        session.climate, clouds = .06+.36*ease((t-2)/6), min(7, int(t*2.4))
    elif index == 7:
        session.climate = .42+.28*ease((t-.5)/7.5)
    elif index == 8:
        focus = offset(focus, (0, min(40, max(0., t-2.5)**2*1.1), 0))
    session.campaign.climate = session.climate
    params = session.light(focus, clouds if index == 6 else None)
    brush = session.brush(ui, params, focus)
    draws = session.landscape(ui, focus, params, brush, 3.)
    closing(session, brush, index, t)
    session.render(ui, draws+brush.draws, eye, focus, params, 750, 60)
    caption(ui, text)
    return LENGTH


def finale(ui, session, t):
    """The first breath: towers, rain, blue sky, landing and settlers."""
    story, clock = session.world, ui.time()
    pad = tuple(value+.5 for value in field_center(story))
    top = SUMMITS[1]
    clouds, near_eye = 1, None
    if t < 10:
        middle = (SUMMITS[1][0], elevation(*SUMMITS[1])+7, SUMMITS[1][1]-22)
        eye, focus = offset(middle, mix((-52, 20, -44), (30, 14, -52), ease(t/10))), middle
    elif t < 22:
        middle = at(PLAIN, 0, 3, 0)
        eye, focus = offset(middle, mix((-34, 24, -40), (-18, 9, -34), ease((t-10)/12))), middle
        clouds = 6 if t < 18 else 2
    elif t < 28:
        middle = at(PLAIN, -9.5, 1.5, 17.5)
        eye, focus = offset(middle, mix((-3, 1.2, 6), (3.5, .8, 4.5), ease((t-22)/6))), middle
        near_eye = middle
    elif t < 35:
        middle = (top[0]+.5, elevation(*top)+2.4, top[1]-3.5)
        eye, focus = offset(middle, mix((2.5, 1.6, 7.), (7, 5, 11), ease((t-28)/7))), offset(middle, (0, 1, -14))
    elif t < 50:
        eye = offset(pad, mix((-20, 3, -20), (-14, 2.2, -17), ease((t-35)/15)))
        focus = offset(pad, (0, 3+26*(1-ease((t-37)/11)), 0))
    else:
        eye, focus = offset(pad, mix((-15, 4.2, -12), (-14.5, 2.6, -7.5), ease((t-50)/12))), offset(pad, (-5, 1.1, -3))
    session.climate = .78+.21*ease((t-4)/20)
    session.campaign.climate = session.climate
    params = session.light(focus, clouds)
    center = near_eye or focus
    brush = session.brush(ui, params, center)
    over, story.index = story.index, 9       # the lander is drawn by the scene itself
    step, story.step = story.step, 9
    draws = session.landscape(ui, center, params, brush, 3.)
    story.index, story.step = over, step
    if t < 10:
        for index, summit in enumerate(SUMMITS):
            if t > 1+index*1.6:
                x, z = summit
                brush.shapes(("tower beam",), lambda: (((0, 0, 0), (.3, 30., .3), LIT),),
                             (x+.5, elevation(x, z)+25, z+.5))
    elif 10 <= t < 19:
        brush.weather("drop", 260, 2.1)
    if 22 <= t < 35:
        place = at(PLAIN, -9.5, 0, 17.5) if t < 28 else (top[0]+.5, elevation(*top)+1., top[1]-3.5)
        lifted = ease((t-23.5)/2.2)
        brush.person(place, 0., math.pi if t < 28 else 0., raised=.2*(1-abs(2*lifted-1)))
        if t < 28:
            brush.add("visor", offset(place, (.45*lifted, .55*math.sin(lifted*math.pi)-.9*lifted, .35*lifted)), 1.)
    if 35 <= t:
        down = ease((t-37)/11)
        place = offset(pad, (0, 58*(1-down), 26*(1-down)))
        place = (place[0], pad[1]-.5+(place[1]-pad[1]), place[2])
        brush.add("ship", place, 1.35, (.12*(1-down), 0, 0))
        if t < 48.5:
            for x in (-2, 2):
                brush.add("flame", offset(place, (x, 1.2, 0)), .9+.12*math.sin(clock*29+x))
        for index in range(4):
            brush.add("ship", offset(pad, (-60+index*34+(t-35)*2.2, 62+index*7, 70+index*14)), .9)
    if t >= 50:
        for index in range(12):
            colonist(brush, story, index, t)
        grown = ease((t-58)/5)
        if grown:
            brush.add("fern", offset(pad, (-10.2, -.5, -3.6)), .12+.3*grown)
            brush.person(offset(pad, (-9.1, -.5, -3.8)), 0., 1.7, 1, .62)
    for index in range(3):
        if t > 24:
            brush.bird(offset(focus, (-9+index*3+(t % 9)*2, 7+index, 9-index*2)), .25, index)
    session.render(ui, draws+brush.draws, camera(session, eye), focus, params, 750, 56)
    caption(ui, next(text for end, text in FINALE_CAPTIONS if t < end or end == FINALE))
    return FINALE


