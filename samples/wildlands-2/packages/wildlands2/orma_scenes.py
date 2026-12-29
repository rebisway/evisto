"""Living scenery, closing scenes and finale of the second campaign."""

import math

from .building import FLOOR, pad_center
from .finale import ease, mix, offset
from .flags import pole
from .staging import film, salute, walk, wave
from .surroundings import upload
from .voxels import CLOTHING, FLUID, GREEN, SAND
from .world import LIT
from .orma import CRASH, GREENHOUSE, LAUNCH, MINE, PLAIN, RELICS, RESERVE, SOLAR_RIDGE, STATION, SUMMITS, elevation

FINALE = 74.
WATERS = (262, 202)
# Closing scene of each mission: caption, site and shots, as (end, eyes, focuses, angle) from that site.
CLOSINGS = (
    ("The signal rises. Something answers.", CRASH, (
        (3.6, ((3., 2.2, 9.5), (4., 2.6, 8.5)), ((9, 1.6, 0), (9.3, 3.4, 2)), 58),
        (9.5, ((-6, 7, 18), (-1, 5, 11)), ((8, 6, 2), (9, 16, 2)), 60))),
    ("Lamps light up one after the other", SOLAR_RIDGE, (
        (4., ((3.5, 2.6, 3.5), (5.5, 2., 5.)), ((10.5, 2.9, 8.5), (10.5, 3.4, 8.5)), 56),
        (9., ((-4, 14, 22), (0, 7, 17)), ((-2, 1, -2), (-2, 1, -2)), 60))),
    ("Water, clear and cold", WATERS, (
        (4., ((7, 3., 14), (3.5, 2.1, 13)), ((-1, .3, 9), (-5, .3, 10.5)), 58),
        (9., ((-1, 7, 2), (-6, 3, -3)), ((-10, 1, -10), (-10, 1.3, -11)), 60))),
    ("The first shoots open", GREENHOUSE, (
        (4., ((25.5, 4.2, 12.5), (23.5, 3.2, 9.5)), ((17, 1.6, 5), (17, 1.8, 5)), 56),
        (9., ((16, 10, -8), (9, 7, -5)), ((0, 1, 6), (0, 1, 6)), 60))),
    ("Orma, as it once was", RELICS, (
        (3.6, ((9.5, 2.4, 16.5), (7.5, 1.9, 14.)), ((2, 1.4, 10), (2, 1.5, 10)), 56),
        (12.5, ((-18, 15, 20), (16, 11, 18)), ((0, 5, -1), (0, 4, 1)), 60))),
    ("The chain runs on its own", MINE, (
        (4., ((16.5, 4.5, 21.5), (14, 3.6, 19.5)), ((10, 2.2, 13), (10, 2.4, 13)), 58),
        (9., ((20, 14, 16), (-8, 10, 14)), ((2, 2, -4), (2, 2, -4)), 60))),
    ("The first rain", STATION, (
        (6., ((-24, 19, -24), (4, 12, -22)), ((0, 5, 0), (0, 4, 0)), 60),
        (10., ((5.4, 1.7, 6.6), (4.4, 1.5, 7.6)), ((1, 1.4, 10.5), (1, 2.2, 10.5)), 52))),
    ("Life takes hold", RESERVE, (
        (3.6, ((-6., 2.2, 18), (-8, 1.7, 17)), ((-10.5, 1.2, 12.5), (-11, 1.2, 12.5)), 56),
        (10., ((-26, 20, -26), (20, 10, -26)), ((0, 2, 0), (0, 2, 0)), 60))),
    ("The fleet has heard you. It carries refugees.", LAUNCH, (
        (3.4, ((7.5, 2., 17), (6., 1.7, 15.5)), ((-3, 3.5, 7), (-3, 4., 7)), 58),
        (9., ((20, 8, 26), (24, 4, 28)), ((-3, 5, 7), (-3, 5, 7)), 60),
        (14., ((10.5, 1.4, 21.), (11.2, 1.3, 21.8)), ((7., 3.2, 16.), (6.5, 6., 14.5)), 60))),
)
# Missions whose last shot shows the new flag, for this long.
SALUTES = {0: 4., 1: 4., 2: 4., 3: 4., 5: 4., 6: 4., 7: 4.}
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
    start = 51+index*.55
    if t < start:
        return
    a, b, c = field_center(story)
    angle = -2.35+(index % 4-1.5)*.36
    reach = 5.+(index//4)*2.4+(index % 3)*.7
    points = [(a+.5+math.sin(angle)*away, b, c+.5+math.cos(angle)*away) for away in (3.2, reach)]
    place, yaw, gait, step = walk(points, t-start, 1.2)
    rest = t-start-(reach-3.2)/1.2
    if rest > 0:
        # Some greet, the others look around at their new home.
        yaw += .5*math.sin(rest*.7+index)*ease(rest)
    raised = wave(rest-.4) if index % 3 == 0 and .4 < rest < 7 else 0.
    brush.person(place, gait, yaw, index % 3, .68 if index in (3, 8) else 1., raised=raised, step=step)


def explorer(brush, site, points, t, pace=1.5, raised=0., helmet=True):
    """The player, on the way between places of a site."""
    place, yaw, gait, step = walk([at(site, *point) for point in points], t, pace)
    brush.person(place, gait, yaw, helmet=helmet, raised=raised, step=step)


def closing(session, brush, index, t, puff):
    """Effects of a mission ending. `puff` adds a cloud of grains."""
    story, clock = session.world, brush.clock
    if index == 0:
        explorer(brush, CRASH, ((5.5, 0, 6.5), (7.5, 0, 4.5)), t, 1.1, wave(t-5))
        if t < 2.6:
            puff("mast", "dust", at(CRASH, 9.5, .1, 2.5), SAND, 1-t/2.6)
        for step in range(8):
            rise = (t-3.6-step*.35)*11
            if 0 < rise < 90:
                brush.shapes(("signal",), lambda: (((0, 0, 0), (.4, 1.6, .4), LIT),), at(CRASH, 9.5, 7+rise, 2.5))
        puff("signal", "sparks", at(CRASH, 9.5, 6.2, 2.5), LIT, ease((t-3.4)/.5)*(1-ease((t-7)/1.5)))
        if t > 7:
            answer = max(8., 74-(t-7)*30)
            brush.shapes(("answer",), lambda: (((0, 0, 0), (.5, 3., .5), GREEN),), at(CRASH, 9.5, answer, 2.5))
    elif index == 1:
        explorer(brush, SOLAR_RIDGE, ((7.5, 0, 3.5), (8.7, 0, 5.2)), t, 1., wave(t-2))
        for step in range(9):
            if t > 4+step*.35:
                brush.model("lamp", at(SOLAR_RIDGE, -12+step*3, 0, 6), 1.6)
                if t < 4.8+step*.35:
                    puff(f"lamp{step}", "sparks", at(SOLAR_RIDGE, -11.5+step*3, 1.2, 6.5), LIT, .5)
    elif index == 2:
        explorer(brush, WATERS, ((-1, 0, 15.5), (-8, 0, 15.8)), t, 1.7)
        level = ease((t-3.5)/5)
        for tank in range(3):
            brush.add("water", at(WATERS, -13.5+tank*2, .35+level*1.1, -11.5), 1.02)
        puff("outlet", "splash", at(WATERS, -10.5, .4, 13.5), FLUID)
        puff("fountain", "splash", at(WATERS, -6, .9, -8), FLUID, ease((t-3.5)/1.2))
    elif index == 3:
        for tank, (x, z) in enumerate(((19.3, 2.7), (19.3, 7.3), (14.7, 7.3))):
            puff(f"tank{tank}", "splash", at(GREENHOUSE, x+.5, .7, z+.5), FLUID, .35)
        explorer(brush, GREENHOUSE, ((22.5, 0, 4.5), (22, 0, 5.5)), t, .6, wave(t-1.6))
        for place in story.task(3, 7).plants(story):
            brush.plant("sprout", (place[0]+1, place[1], place[2]), ease((t-4)/4.5))
        for step in range(6):
            angle = clock*1.3+step*1.6
            brush.bee(at(GREENHOUSE, -2+math.cos(angle)*2.4, 1.8+math.sin(angle*1.7)*.4, 6+math.sin(angle)*2.4),
                      -angle/math.tau, step)
    elif index == 4:
        explorer(brush, RELICS, ((-1, 0, 13.5), (.5, 0, 11.5)), t, 1., wave(t-2.2)*.7)
        puff("archive", "motes", at(RELICS, 1, 1.2, 9.5), LIT)
        # The projection shows a wood where only sand is left.
        for step in range(26):
            angle, away = step*2.4, 4+step*.6
            grown = ease((t-3.4-step*.2)/2.2)
            if grown > 0:
                place = at(RELICS, math.cos(angle)*away, 0, 3+math.sin(angle)*away)
                brush.add(("fern", "palm", "bulb")[step % 3], place, grown*.9, (angle, 0, 0), "#9fe8ff")
        for step in range(3):
            puff(f"wood{step}", "motes", at(RELICS, math.cos(step*2.1)*8, .3, 3+math.sin(step*2.1)*8), LIT, ease((t-4.5)/2))
    elif index == 5:
        explorer(brush, MINE, ((14, 0, 16), (13, 0, 15.5)), t, .8, wave(t-1.8))
        for step in range(5):
            if t > 4+step*.7:
                brush.model("lamp", at(MINE, -8+step*4, 0, -3), 1.8)
        for step, x in enumerate((9, 13)):
            puff(f"chimney{step}", "smoke", at(MINE, x+.5, 9.4, -14.5), CLOTHING)
        puff("furnace", "sparks", at(MINE, -1.5, 1.2, -12.5), LIT, ease((t-4)/1))
    elif index == 6 and t > 1.4:
        brush.weather("drop", 260, 2.1)
        # Drops bounce on the ground around the player.
        for step in range(3):
            puff(f"drops{step}", "splash", at(STATION, -1+step*2., .02, 12+step % 2*2.4), FLUID, .12)
        explorer(brush, STATION, ((-1.5, 0, 7.5), (1, 0, 10.5)), t-5.2, 1.6, wave(t-7.6))
    elif index == 7:
        for step in range(3):
            x = -13.5+step*4
            brush.model("swarm", at(RESERVE, x, .3*math.sin(clock+step), 12))
        explorer(brush, RESERVE, ((-7, 0, 14.5), (-9, 0, 14.5)), t, .8, wave(t-2.6)*.6)
        for step in range(6):
            brush.bird(at(RESERVE, -14+(t-3)*3+step*2, 8+step % 3*1.3, -6+step*2+t), .2, step)
        puff("life", "motes", at(RESERVE, 0, .3, 0), LIT, ease((t-4)/2))
    elif index == 8:
        a, b, c = pad_center(story.task(8, 2), 9)
        lift = max(0., t-4.2)**2*1.7
        speed = max(0., t-4.2)*3.4
        pad, fire = (a+.5, b+.2, c+.5), ease((t-3.2)/.8)
        brush.add("rocket4", (a+.5, b+lift, c+.5), 1.25)
        if fire:
            brush.add("flame", (a+.5, b+lift+.2, c+.5), 1.+.15*math.sin(clock*31))
            puff("engine", "fire", (a+.5, b+lift+.6, c+.5), LIT, fire, (0., speed, 0.))
        puff("vapour", "steam", (a+1.6, b+4.+lift, c+.5), CLOTHING, 1-ease((t-4.2)/1))
        puff("ground", "blast", pad, CLOTHING, fire*(1-ease((lift-9)/16)))
        explorer(brush, LAUNCH, ((1.5, 0, 11.), (5., 0, 17.5)), t, 1.2, wave(t-9.6))
        if t > 9:
            for step in range(5):
                brush.add("ship", at(LAUNCH, -46+step*13+(t-9)*3, 34+step % 2*6, -62-step*7), 1.1, (.25, 0, 0))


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


def length(index):
    """Seconds of a scene."""
    return FINALE if index == 9 else CLOSINGS[index][2][-1][0]+SALUTES.get(index, 0.)


def play(ui, session, index, t):
    """Draw one frame of a mission ending. Return its length."""
    # The mechanisms, the crates and the walkers are shown around the player.
    position = session.position
    try:
        return finale(ui, session, t) if index == 9 else ending(ui, session, index, t)
    finally:
        session.position = position


def ending(ui, session, index, t):
    text, site, shots = CLOSINGS[index]
    shots, flag = [(end, [at(site, *eye) for eye in eyes], [at(site, *focus) for focus in focuses], angle)
                   for end, eyes, focuses, angle in shots], None
    last = shots[-1][0]
    if index in SALUTES:
        flag = session.flags.cells(session).get(index)
        if flag:
            shots.append(salute(session.campaign.solid, flag, last+SALUTES[index]))
    eye, focus, angle = film(shots, t)
    clouds = 0
    if index == 6:
        session.climate, clouds = .06+.36*ease((t-1.5)/6), min(7, int(t*2.4))
    elif index == 7:
        session.climate = .42+.28*ease((t-3.4)/6)
    elif index == 8 and 3.4 < t < 9:
        focus = offset(focus, (0, min(46, max(0., t-4.4)**2*1.6), 0))
    session.campaign.climate = session.climate
    session.position = list(focus)
    params = session.light(focus, clouds if index == 6 else None)
    brush = session.brush(ui, params, focus)
    draws = session.landscape(ui, focus, params, brush, 3.)

    def puff(name, kind, place, material, strength=1., drift=(0., 0., 0.)):
        draws.extend(session.stage.cloud(ui, session.finale_meshes, name, kind, place, material, params, strength, drift))

    closing(session, brush, index, t, puff)
    if flag and t > last:
        x, y, z = flag
        place, yaw, gait, step = walk(((x-2.5, y, z+2.5), (x-.7, y, z+1.4)), t-last, 1.6)
        brush.person(place, gait, yaw, helmet=session.plot.masked(session.world), raised=wave(t-last-1.5), step=step)
        puff("flag", "motes", (x+.5, y+3.5, z+.5), LIT, 1-ease((t-last-2)/1.5))
    draws.extend(session.flags.draws(ui, session, focus))
    draws.extend(session.fabrics.draws(ui, session.world, focus))
    session.render(ui, draws+brush.draws, camera(session, eye), focus, params, 750, angle)
    caption(ui, text)
    return length(index)


def banners(ui, session, brush, pad, clock):
    """Two flags beside the way of the settlers."""
    cloths = []
    for index, (x, z) in enumerate(((-9.5, -4.5), (-4.5, -9.5))):
        a, b, c = offset(pad, (x, -.5, z))
        cloths.append({"name": f"banner {index}", "size": (2.4, 1.5), "at": (a+1.26, b+4.4, c), "turn": (0., 0., 0., 1.),
                       "pins": "left", "color": ("#c8443c", "#2f7fa8")[index]})
        brush.draws.append({"mesh": upload(ui, session.finale_meshes, ("flag pole",), lambda vertices: pole(vertices, False)),
                            "at": (a, b, c), "params": brush.params})
    gust = 5+1.5*math.sin(clock*2.1), .4*math.sin(clock*2.3), 1.8*math.sin(clock*.9)
    return cloths, gust


def down_rate(share):
    """Slope of `ease`, over six."""
    share = min(1., max(0., share))
    return share*(1-share)/11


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
    elif t < 58:
        eye, focus = offset(pad, mix((-15, 4.2, -12), (-14.5, 2.6, -8.5), ease((t-50)/8))), offset(pad, (-5, 1.1, -3))
    elif t < 65.5:
        eye = offset(pad, mix((-13.4, 1.5, -6.6), (-12.6, 1.1, -5.6), ease((t-58)/7.5)))
        focus = offset(pad, (-10., .5, -3.7))
    else:
        eye = offset(pad, mix((-15, 3.5, -14), (-27, 19, -27), ease((t-65.5)/8)))
        focus = offset(pad, mix((-4, 1.5, -3), (-3, 1, -2), ease((t-65.5)/8)))
    session.climate = .78+.21*ease((t-4)/20)
    session.campaign.climate = session.climate
    params = session.light(focus, clouds)
    center = near_eye or focus
    brush = session.brush(ui, params, center)
    over, story.index = story.index, 9       # the lander is drawn by the scene itself
    step, story.step = story.step, 9
    session.position = list(center)
    draws = session.landscape(ui, center, params, brush, 3.)
    story.index, story.step = over, step

    def puff(name, kind, place, material, strength=1., drift=(0., 0., 0.)):
        draws.extend(session.stage.cloud(ui, session.finale_meshes, name, kind, place, material, params, strength, drift))

    if t < 10:
        for index, summit in enumerate(SUMMITS):
            if t > 1+index*1.6:
                x, z = summit
                brush.shapes(("tower beam",), lambda: (((0, 0, 0), (.3, 30., .3), LIT),),
                             (x+.5, elevation(x, z)+25, z+.5))
                puff(f"tower{index}", "motes", (x+.5, elevation(x, z)+8.5, z+.5), LIT)
    elif 10 <= t < 19:
        brush.weather("drop", 260, 2.1)
    if 22 <= t < 35:
        place = at(PLAIN, -9.5, 0, 17.5) if t < 28 else (top[0]+.5, elevation(*top)+1., top[1]-3.5)
        lifted = ease((t-23.5)/2.2)
        brush.person(place, 0., math.pi if t < 28 else 0., raised=.2*(1-abs(2*lifted-1)) if t < 28 else wave(t-30.5))
        if t < 28:
            brush.add("visor", offset(place, (.45*lifted, .55*math.sin(lifted*math.pi)-.9*lifted, .35*lifted)), 1.)
    if 35 <= t:
        down = ease((t-37)/11)
        place = offset(pad, (0, 58*(1-down), 26*(1-down)))
        place = (place[0], pad[1]-.5+(place[1]-pad[1]), place[2])
        brush.add("ship", place, 1.35, (.12*(1-down), 0, 0))
        if t < 48.5:
            power, speed = 1-ease((t-47.8)/.7), -58*6*down_rate((t-37)/11)
            for x in (-2, 2):
                brush.add("flame", offset(place, (x, 1.2, 0)), .9+.12*math.sin(clock*29+x))
                puff(f"nozzle{x}", "fire", offset(place, (x, .8, 0)), LIT, power, (0., speed, speed*26/58))
        puff("landing", "blast", offset(pad, (0, -.4, 0)), SAND, ease((t-43.5)/2.5)*(1-ease((t-47.5)/2)))
        for x in (-3.2, 3.2):
            puff(f"valve{x}", "steam", offset(pad, (x, 1.2, 0)), CLOTHING, ease((t-48.2)/.5)*(1-ease((t-55)/3)))
        # The player welcomes them beside the pad.
        welcome, yaw, gait, step = walk([offset(pad, point) for point in ((-12.5, -.5, -10.5), (-8.6, -.5, -7.2))], t-48.5, 1.3)
        brush.person(welcome, gait, yaw, raised=wave(t-53) if t < 58 else 0., step=step)
        for index in range(4):
            brush.add("ship", offset(pad, (-60+index*34+(t-35)*2.2, 62+index*7, 70+index*14)), .9)
    if t >= 50:
        for index in range(12):
            colonist(brush, story, index, t)
        # A child plants the first tree outside a greenhouse.
        grown = ease((t-60.5)/4)
        points = [offset(pad, point) for point in ((-5.5, -.5, -4.5), (-9.1, -.5, -3.8))]
        place, yaw, gait, step = walk(points, t-56, 1.3)
        brush.person(place, gait, yaw, 1, .62, raised=.16*ease((t-59.2)/.6)*(1-ease((t-61.4)/.8)), step=step)
        if t > 60:
            brush.add("fern", offset(pad, (-10.2, -.5, -3.6)), .1+.34*grown+.5*ease((t-65)/8))
            puff("planted", "motes", offset(pad, (-10.2, -.3, -3.6)), LIT, ease((t-60.5)/1)*(1-ease((t-68)/3))*.4)
    for index in range(3):
        if t > 24:
            brush.bird(offset(focus, (-9+index*3+(t % 9)*2, 7+index, 9-index*2)), .25, index)
    cloths, gust = banners(ui, session, brush, pad, clock) if t >= 35 else ((), None)
    draws.extend(session.flags.draws(ui, session, center))
    draws.extend(session.fabrics.hang(ui, cloths, gust, center))
    session.render(ui, draws+brush.draws, camera(session, eye), focus, params, 750, 56)
    caption(ui, next(text for end, text in FINALE_CAPTIONS if t < end or end == FINALE))
    return FINALE


