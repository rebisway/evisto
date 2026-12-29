"""Places explored, markers and secrets of a campaign, with the map which shows them."""

import math
import time
from textwrap import wrap

from .campaign import GROUND, SAVE_KEY, SIZE
from .hints import objective
from .i18n import tr, translate
from .secrets import ORMA, REACH, VALLEY
from .valley_decor import LEAVES, MASONRY, MOSS
from .voxels import (BRONZE, DARK, FLUID, FRAME, GLASS, GREEN, HULL, RELIC, ROAD, ROCK, SAND, SOIL, SOLAR, VIOLET,
                     HUMUS)
from .world import ACTIVE, COPPER, GRASS, IRON, LIT, PLANK, STATION, STONE, WATER

TILE = 16                    # blocks on the side of a tile, explored as a whole
MARKS = 8                    # markers of the player
SPANS = (100, 200, 400, 800) # blocks across the map
COLUMNS, ROWS = 200, 136
LEFT, BOTTOM, WIDTH, TALL = 30, 38, 1000, 680
SHADES = (.62, .8, 1., 1.16, 1.3)
COLORS = {GRASS: "#5f8a3c", STONE: "#7d8784", PLANK: "#8a5a30", WATER: "#3d86b4", COPPER: "#c0a266", IRON: "#76675e",
          STATION: "#a98548", ACTIVE: "#c98f3a", LIT: "#f2c14e", LEAVES: "#3f6a2c", MASONRY: "#968b72", MOSS: "#6d7f4a",
          SAND: "#bd7a4e", ROCK: "#8a4f38", DARK: "#5e3d36", ROAD: "#d8a878", HULL: "#d9dde0", FRAME: "#4a505a",
          GLASS: "#8fd0d8", GREEN: "#4fae7a", RELIC: "#3fa8a0", SOLAR: "#3556a0", SOIL: "#6b4a34", HUMUS: "#54402e",
          VIOLET: "#8f5fc0", BRONZE: "#a8743f", FLUID: "#3f9fd0"}
CLASSES = {material: index for index, material in enumerate(COLORS)}
MEADOW = len(CLASSES)        # sand once the planet is green
UNKNOWN = "#16262a"


def shaded(color, amount):
    return "#"+"".join(f"{min(255, int(int(color[i:i+2], 16)*amount)):02x}" for i in (1, 3, 5))


COLOR_TABLE = [UNKNOWN]+[shaded(color, amount) for color in (*COLORS.values(), "#7f9448") for amount in SHADES]


class Journey:
    """What the player explored, found and marked. Kept in the save of the campaign."""

    def __init__(self, session, saved):
        self.valley = session.save_key == SAVE_KEY
        self.secrets = VALLEY if self.valley else ORMA if session.save_key == "wildlands2_orma_world" else ()
        saved = saved or {}
        self.found = {index for index in saved.get("found", []) if index < len(self.secrets)}
        self.marks = [tuple(mark) for mark in saved.get("marks", [])][:MARKS]
        self.seen = {tuple(tile) for tile in saved.get("seen", [])}
        self.opened = set()      # hidden secrets which the crates have revealed
        self.last = None
        if not self.seen:
            for x, z in (place[:2] for place in places(session) if place[3] == "done"):
                self.reveal(x, z, 40)

    def save(self):
        return {"found": sorted(self.found), "marks": [list(mark) for mark in self.marks],
                "seen": [list(tile) for tile in sorted(self.seen)]}

    def reveal(self, x, z, radius):
        """Mark the tiles around a point as explored."""
        for a in range(int(x-radius)//TILE, int(x+radius)//TILE+1):
            for b in range(int(z-radius)//TILE, int(z+radius)//TILE+1):
                nearest = (max(a*TILE, min(x, (a+1)*TILE)), max(b*TILE, min(z, (b+1)*TILE)))
                if math.hypot(nearest[0]-x, nearest[1]-z) < radius:
                    self.seen.add((a, b))

    def walk(self, position):
        x, _, z = position
        step = int(x)//4, int(z)//4
        if step != self.last:
            self.last = step
            self.reveal(x, z, 20 if self.valley else 34)

    @property
    def complete(self):
        return bool(self.secrets) and len(self.found) == len(self.secrets)

    def there(self, index):
        """Whether a secret can be seen and taken."""
        return index not in self.found and (not self.secrets[index].plates or index in self.opened)

    def distance(self, position):
        """Distance to the closest secret left to find."""
        return min((math.dist(position, (x+.5, y, z+.5)) for index, (x, y, z) in
                    ((index, secret.cell) for index, secret in enumerate(self.secrets)) if self.there(index)),
                   default=math.inf)

    def take(self, position):
        """Pick up the secret in reach. Return the message to show, or None."""
        for index, secret in enumerate(self.secrets):
            x, y, z = secret.cell
            if self.there(index) and math.dist(position, (x+.5, y, z+.5)) < REACH:
                self.found.add(index)
                if self.complete:
                    return "Every secret is found: your step grows lighter, you walk faster."
                return tr("Secret found: {0} ({1}/{2})", secret.name, len(self.found), len(self.secrets))
        return None

    def toggle_mark(self, x, z, reach):
        """Remove the marker close to a point, or put one there."""
        near = [mark for mark in self.marks if math.hypot(mark[0]-x, mark[1]-z) < reach]
        if near:
            self.marks.remove(near[0])
        elif len(self.marks) < MARKS:
            self.marks.append((round(x), round(z)))
        else:
            return False
        return True

    def visible(self, position, reach=40.):
        """Cells of the secrets to draw around a point."""
        return [secret.cell for index, secret in enumerate(self.secrets) if self.there(index)
                and math.hypot(secret.cell[0]-position[0], secret.cell[2]-position[2]) < reach]


def places(session):
    """Mission areas reached, as (x, z, short name, state, title)."""
    result = []
    if session.save_key == SAVE_KEY:
        from .progress import finished      # which needs the campaigns

        for name, district in session.campaign.districts.items():
            quest = district.quest
            here = quest is session.world
            done = finished(name, quest)
            if done or here:
                title = quest.data["title"]
                result.append((district.x+district.width/2, district.z+min(district.depth, 40)/2, title[:3],
                               "here" if here and not done else "done", title))
    elif hasattr(session.world, "missions"):
        story = session.world
        for index, mission in enumerate(story.missions[:story.index+1]):
            result.append((*mission.site, mission.name, "done" if index < story.index else "here", mission.title))
    return result


def goal(session):
    """Place of the present objective, or None when it has to be found."""
    if session.save_key == SAVE_KEY:
        found = objective(session)
        if not found:
            return None
        x, _, z = session.campaign.districts[found[0]].position(found[2])
        return x, z
    task = session.world.current
    if session.world.over or not task.guided:
        return None
    target = task.target(session.world, session.position)
    return target and (target[0]+.5, target[2]+.5)


class Survey:
    """Ground of the explored tiles seen from above, read a little at each frame."""

    def __init__(self):
        self.tiles = {}      # tile -> bytes of colour indexes, x first
        self.tops = None
        self.version = 0

    def start(self, session):
        """Read again what may have changed around the player."""
        a, b = int(session.position[0])//TILE, int(session.position[2])//TILE
        for tile in [tile for tile in self.tiles if max(abs(tile[0]-a), abs(tile[1]-b)) <= 3]:
            del self.tiles[tile]
        self.tops = None
        self.version += 1

    def columns(self, session):
        """Highest block of the columns which hold something else than the terrain."""
        world, tops = session.campaign, {}
        if hasattr(world, "districts"):
            tops.update(world.landmark_tops)
            for district in world.districts.values():
                for x, y, z in district.quest.blocks:
                    key = x+district.x, z+district.z
                    tops[key] = max(tops.get(key, 0), y+GROUND)
        else:
            for source in (world.base, world.changes):
                for (x, y, z), material in source.items():
                    if material is not None:
                        tops[x, z] = max(tops.get((x, z), 0), y)
        return tops

    def surface(self, world, x, z):
        """Material and height of the top block of a column."""
        top = self.tops.get((x, z), 0)
        if not hasattr(world, "districts"):
            top = max(top, world.height(x, z))
        else:
            district = world.district_at(x, z)
            if district is None:
                if world.tree(x, z):
                    return LEAVES, world.top(x, z)+5
                top = max(top, world.top(x, z))
            else:
                top = max(top, GROUND+4*(district.quest.data["title"].startswith("A05")))
        for y in range(top, max(0, top-6), -1):
            material = world.block(x, y, z)
            if material is not None:
                return material, y
        return STONE, top

    def tile(self, session, key):
        world, size = session.campaign, session.campaign.size if hasattr(session.campaign, "size") else SIZE
        meadow = getattr(session, "climate", 0) > .6
        x0, z0 = key[0]*TILE, key[1]*TILE
        ground = {(x, z): self.surface(world, x, z) if 0 <= x < size and 0 <= z < size else (STONE, 0)
                  for x in range(x0-1, x0+TILE) for z in range(z0-1, z0+TILE)}
        result = bytearray()
        for x in range(x0, x0+TILE):
            for z in range(z0, z0+TILE):
                material, height = ground[x, z]
                slope = height-(ground[x-1, z][1]+ground[x, z-1][1])/2
                shade = 0 if slope < -2 else 1 if slope < 0 else 2 if slope == 0 else 3 if slope <= 2 else 4
                index = MEADOW if material == SAND and meadow else CLASSES.get(material, CLASSES[STONE])
                result.append(1+index*len(SHADES)+shade)
        return bytes(result)

    def work(self, session, center, budget=.007):
        """Read the missing tiles, closest to the centre of the map first."""
        missing = [tile for tile in session.journey.seen if tile not in self.tiles]
        if not missing:
            return
        if self.tops is None:
            self.tops = self.columns(session)
        end = time.perf_counter()+budget
        for tile in sorted(missing, key=lambda tile: math.hypot((tile[0]+.5)*TILE-center[0],
                                                                (tile[1]+.5)*TILE-center[1])):
            self.tiles[tile] = self.tile(session, tile)
            self.version += 1
            if time.perf_counter() > end:
                break


class Atlas:
    """Map tab of the inventory page."""

    def __init__(self):
        self.survey = Survey()
        self.zoom, self.center, self.selected = 1, None, None
        self.image, self.key = b"", None

    def open(self, session):
        self.center, self.selected = (session.position[0], session.position[2]), None
        self.zoom = 1 if session.save_key == SAVE_KEY else 2
        self.survey.start(session)

    # The valley is a long strip: its map lies on its side, with the north to the right.
    @staticmethod
    def flat(session, x, z):
        return (z, -x) if session.save_key == SAVE_KEY else (x, z)

    @staticmethod
    def back(session, u, v):
        return (-v, u) if session.save_key == SAVE_KEY else (u, v)

    def raster(self, session, left, top, step):
        """Colour indexes of the window, row by row from the top."""
        tiles, blank = self.survey.tiles, bytes(TILE*TILE)
        valley = session.save_key == SAVE_KEY
        result = bytearray()
        for row in range(ROWS):
            v = top-(row+1)*step
            for column in range(COLUMNS):
                u = left+column*step
                x, z = (-v-1, u) if valley else (u, v)
                result.append(tiles.get((x >> 4, z >> 4), blank)[(x & 15)*TILE+(z & 15)])
        return bytes(result)

    def draw(self, ui, session, over, pressed, pointer):
        journey = session.journey
        inside = pointer is not None and LEFT < pointer[0] < LEFT+WIDTH and BOTTOM < pointer[1] < BOTTOM+TALL
        self.zoom = max(0, min(len(SPANS)-1, self.zoom-int(ui.wheel())+(ui.key("down")-ui.key("up"))))
        for sign, x, way in (("+", 1290, -1), ("−", 1356, 1)):
            box(ui, x, 720, 30, 24, over(x, 720, 30, 24))
            ui.label(sign, (x, 720), "#f3edda", 1.4)
            if pressed(x, 720, 30, 24):
                self.zoom = max(0, min(len(SPANS)-1, self.zoom+way))
        box(ui, 1474, 720, 78, 24, over(1474, 720, 78, 24))
        ui.label("Centre", (1474, 720), "#f3edda", 1.05)
        if pressed(1474, 720, 78, 24):
            self.center = session.position[0], session.position[2]
        span = SPANS[self.zoom]
        shift = ui.key("right")-ui.key("left")
        if shift:
            u, v = self.flat(session, *self.center)
            self.center = self.back(session, u+shift*span/5, v)
        for way in (-1, 1):
            # Arrows on both sides move the map as well.
            x = LEFT+22 if way < 0 else LEFT+WIDTH-22
            if inside and over(x, 378, 18, 40) and pressed(x, 378, 18, 40):
                u, v = self.flat(session, *self.center)
                self.center, inside = self.back(session, u+way*span/5, v), False
        self.survey.work(session, self.center)
        step = max(1, span//COLUMNS)
        unit = WIDTH/span
        u, v = self.flat(session, *self.center)
        columns, rows = span/COLUMNS, span*TALL/WIDTH
        left, top = math.floor((u-span/2)/step)*step, math.ceil((v+rows/2)/step)*step
        self.paint(ui, session, left, top, step, columns)

        def spot(x, z):
            a, b = self.flat(session, x, z)
            return LEFT+(a-left)*unit, BOTTOM+TALL-(top-b)*unit

        def shown(point, margin=8):
            return (LEFT+margin < point[0] < LEFT+WIDTH-margin and BOTTOM+margin < point[1] < BOTTOM+TALL-margin)

        self.signs(ui, session, spot, shown)
        for way in (-1, 1):
            x = LEFT+22 if way < 0 else LEFT+WIDTH-22
            ui.polygon(((x+9*way, 378), (x-7*way, 392), (x-7*way, 364)), fill="#eed39a" if over(x, 378, 18, 40) else "#9bbab6")
        north = (1, 0) if session.save_key == SAVE_KEY else (0, 1)
        x, y = LEFT+WIDTH-60, BOTTOM+TALL-50
        ui.circle((x, y), 26, "#eed39a", 1, fill="#122427")
        ui.arrow((x-north[0]*16, y-north[1]*16), (x+north[0]*16, y+north[1]*16), "#f3d9a1", 2)
        ui.label("N", (x+north[0]*38, y+north[1]*38), "#f3d9a1", 1.)
        if inside and pressed(LEFT+WIDTH/2, BOTTOM+TALL/2, WIDTH/2, TALL/2):
            a, b = left+(pointer[0]-LEFT)/unit, top-(BOTTOM+TALL-pointer[1])/unit
            if journey.toggle_mark(*self.back(session, a, b), 14/unit):
                ui.data[session.save_key] = session.snapshot()
        self.panel(ui, session, over, pressed)

    def paint(self, ui, session, left, top, step, cell):
        """Ground of the window, computed again only when it changes."""
        if cell < 1:                 # closest zoom: two squares for each block
            key = left, top, "close", self.survey.version
            if key != self.key:
                wide = self.raster(session, left, top, 1)
                self.image = b"".join(bytes(wide[(row//2)*COLUMNS+column//2] for column in range(COLUMNS))
                                      for row in range(ROWS))
        else:
            key = left, top, step, self.survey.version
            if key != self.key:
                self.image = self.raster(session, left, top, step)
        self.key = key
        ui.cells(self.image, COLUMNS, COLOR_TABLE, (LEFT, BOTTOM), (LEFT+WIDTH, BOTTOM+TALL))
        ui.polygon(((LEFT, BOTTOM), (LEFT+WIDTH, BOTTOM), (LEFT+WIDTH, BOTTOM+TALL), (LEFT, BOTTOM+TALL)),
                   color="#345460")

    def signs(self, ui, session, spot, shown):
        journey = session.journey
        for x, z, name, state, _ in places(session):
            point = spot(x, z)
            if shown(point, 30):
                color = "#9fd08a" if state == "done" else "#eed39a"
                ui.polygon([(point[0]+a*30, point[1]+b*15) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
                           fill="#122427", color=color)
                ui.label(name, point, color, 1.)
        rover = getattr(session.world, "rover", None)
        if rover:
            point = spot(rover[0], rover[2])
            if shown(point):
                ui.polygon([(point[0]+a, point[1]+b) for a, b in ((-9, -6), (9, -6), (9, 6), (-9, 6))],
                           fill="#d9dde0", color="#122427")
        for x, _, z in session.campaign.torches:
            point = spot(x+.5, z+.5)
            if shown(point):
                ui.circle(point, 3, fill="#eb913a")
        for index in journey.found:
            x, _, z = journey.secrets[index].cell
            point = spot(x+.5, z+.5)
            if shown(point):
                size = 11 if index == self.selected else 8
                ui.polygon(((point[0], point[1]-size), (point[0]+size, point[1]), (point[0], point[1]+size),
                            (point[0]-size, point[1])), fill="#c79bf0", color="#122427")
        for index, (x, z) in enumerate(journey.marks):
            point = spot(x+.5, z+.5)
            if shown(point, 20):
                ui.segment(point, (point[0], point[1]+24), "#122427", 4)
                ui.polygon(((point[0], point[1]+26), (point[0]+20, point[1]+19), (point[0], point[1]+12)),
                           fill="#62c4f0", color="#122427")
        target = goal(session)
        if target:
            point = spot(*target)
            pulse = 11+3*math.sin(ui.time()*4)
            edge = (max(LEFT+16, min(LEFT+WIDTH-16, point[0])), max(BOTTOM+16, min(BOTTOM+TALL-16, point[1])))
            ui.circle(edge, pulse, "#122427", 5)
            ui.circle(edge, pulse, "#ffd257", 3)
        x, _, z = session.position
        point = spot(x, z)
        if shown(point):
            du, dv = self.flat(session, math.sin(session.yaw), math.cos(session.yaw))
            ui.polygon([(point[0]+a*du-b*dv, point[1]+a*dv+b*du) for a, b in ((18, 0), (-11, 10), (-11, -10))],
                       fill="#ffffff", color="#c8402c", width=2)

    def panel(self, ui, session, over, pressed):
        """Secrets of the campaign: found ones with their text, the others with a clue."""
        journey = session.journey
        box(ui, 1303, 351, 257, 326, False, "#152c33")
        ui.label(tr("Secrets: {0}/{1}", len(journey.found), len(journey.secrets)), (1303, 648), "#f3d9a1", 1.4)
        for index, secret in enumerate(journey.secrets):
            y, found = 606-index*34, index in journey.found
            lit = index == self.selected
            if lit or over(1303, y, 245, 16):
                box(ui, 1303, y, 245, 16, lit)
            if pressed(1303, y, 245, 16):
                self.selected = index
            ui.label(secret.region, (1070, y), "#9bbab6", 1.05, "right")
            ui.label(secret.name if found else "• • •", (1130, y), "#f3edda" if found else "#6f8a88", 1.1, "right")
        text = "Click the map to place or remove a marker."
        if self.selected is not None:
            secret = journey.secrets[self.selected]
            text = secret.note if self.selected in journey.found else tr(
                "On the {0} side of the site, push a crate onto each plate." if secret.plates else
                "At the edge of the area, {0} side. A chime tells when you are close." if journey.valley else
                "In the heights, {0} side of the site. A chime tells when you are close.", secret.side)
        for index, line in enumerate(wrap(translate(text), 46)):
            ui.label(line, (1303, 226-index*27), "#c4d2b8", 1.1)
        for y, color, name in ((112, "#ffd257", "Objective"), (82, "#62c4f0", "Marker"), (52, "#c79bf0", "Secret")):
            ui.circle((1078, y), 7, fill=color)
            ui.label(name, (1100, y), "#9bbab6", 1., "right")


def box(ui, x, y, w, h, lit, fill="#1c303c"):
    ui.polygon(((x-w, y-h), (x+w, y-h), (x+w, y+h), (x-w, y+h)), fill="#2b4952" if lit else fill,
               color="#eed39a" if lit else "#345460")
