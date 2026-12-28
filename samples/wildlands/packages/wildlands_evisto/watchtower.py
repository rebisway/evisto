import math
from functools import lru_cache

BRIDGE = tuple((18,7,z) for z in range(20,25))
CONSOLE = (18.5,8,31.5)
MARKERS = ((14.5,8,17.5),(23.5,8,26.5),(13.5,8,29.5))
SYMBOLS = ("Sun","Moon","Pine","Wave")
CLUES = ("The first dial is the light that rules the tide.",
         "The middle dial keeps its needles through winter.",
         "The last dial rises to start the day.")
ANSWER = (1,2,0)
PLAQUE, TRIM, LENS = 32,33,34


def ground(x,z):
    return 2 if 20 <= z <= 24 else 7


@lru_cache(maxsize=1)
def landmarks():
    from .terrain import LOG, LEAVES, PLANK, STONE, SAND

    scene = {}
    for z in (*range(15,20),*range(25,35)):
        for x in (18,19):
            scene[x,7,z] = SAND
    for z in (19,25):
        for x in (17,19):
            scene[x,8,z] = LOG
            scene[x,9,z] = TRIM
    for x,z in ((7,12),(12,11),(26,16),(30,17),(8,27),(10,32),(27,29),(30,32)):
        for y in range(8,12):
            scene[x,y,z] = LOG
        for y,r in ((11,2),(12,2),(13,1),(14,0)):
            for dx in range(-r,r+1):
                for dz in range(-r,r+1):
                    if abs(dx)+abs(dz)<=r+1:
                        scene.setdefault((x+dx,y,z+dz),LEAVES)
    for i,(px,_,pz) in enumerate(MARKERS):
        x,z = int(px),int(pz)
        scene[x,8,z],scene[x,9,z] = STONE,PLAQUE
        scene[x-1,8,z+1] = TRIM
        if i != 0:
            scene[x+1,8,z+1] = STONE
    for x in range(16,22):
        for z in range(29,35):
            for y in range(8,16):
                corner = x in (16,21) and z in (29,34)
                edge = x in (16,21) or z in (29,34)
                doorway = z == 29 and x in (18,19) and y <= 10
                window = y in (12,13) and (
                    (x in (16,21) and z in (31,32)) or (z in (29,34) and x in (18,19)))
                if y == 15 or (edge and not (doorway or window)):
                    scene[x,y,z] = LOG if corner else TRIM if y in (11,14,15) else STONE
            if (x in (16,21) or z in (29,34)) and (x+z)%2:
                scene[x,16,z] = TRIM
    for x,z in ((17,30),(20,30),(17,33),(20,33)):
        for y in range(16,20):
            scene[x,y,z] = LOG
    for x in range(17,21):
        for z in range(30,34):
            scene[x,19,z] = PLANK
    scene[18,20,31],scene[18,21,31] = LENS,TRIM
    scene[18,8,32],scene[18,9,32] = TRIM,PLAQUE
    return scene


def chunk(world, cx, cz):
    from .terrain import BEDROCK, CHUNK, EARTH, GRASS, STONE, WATER

    data = bytearray(CHUNK*CHUNK*world.height)
    scene = landmarks()
    for a in range(CHUNK):
        for b in range(CHUNK):
            x,z = cx*CHUNK+a,cz*CHUNK+b
            surface = ground(x,z)
            for y in range(world.height):
                material = (BEDROCK if y == 0 else STONE if y < surface-2 or y <= 2 else
                            EARTH if y < surface else GRASS if y == surface else
                            WATER if surface == 2 and y <= 4 else 0)
                data[(a*CHUNK+b)*world.height+y] = scene.get((x,y,z),material)
    return data


def nearby(pos, point, reach=2.7):
    return math.dist(pos,point) <= reach


class Watchtower:
    def __init__(self, saved=None):
        saved = saved or {}
        self.clues = set(saved.get("clues", ())) & {0,1,2}
        self.dials = [int(v)%4 for v in saved.get("dials",(0,0,0))[:3]]
        self.dials += [0]*(3-len(self.dials))
        self.selected = 0
        self.lit = bool(saved.get("lit"))

    def snapshot(self):
        return {"clues":sorted(self.clues),"dials":self.dials[:],"lit":self.lit}

    def next_span(self, world):
        from .terrain import PLANK

        return next((cell for cell in BRIDGE if world.block(*cell) != PLANK),None)

    def can_build(self, world, cell, item):
        from .terrain import PLANK

        return item == PLANK and cell == self.next_span(world)

    def context(self, game):
        if self.lit:
            return "Beacon lit. The watchtower is restored."
        span = self.next_span(game.world)
        if span is not None and nearby(game.pos,(18.5,8,span[2]+.3),3.05):
            return "E / Y   Lay the next bridge span"
        for i,point in enumerate(MARKERS):
            if nearby(game.pos,point):
                return "E / Y   Read stone marker %d" % (i+1)
        if nearby(game.pos,CONSOLE):
            return "E / Y   Inspect the beacon console"
        if span:
            return "Follow the sandy path to the broken bridge."
        if len(self.clues) < 3:
            return "Find the three marked stones: camp, east bank, west of tower."
        return "Enter the tower and set its three dials."

    def interact(self, game):
        from .terrain import PLANK

        if self.lit:
            return False
        span = self.next_span(game.world)
        if span is not None and nearby(game.pos,(18.5,8,span[2]+.3),3.05):
            slot = game.slot
            game.slot = game.palette.index(PLANK)
            built = game.build((None,span,0))
            game.slot = slot
            if built:
                game.say("Bridge repaired." if self.next_span(game.world) is None else "Bridge span laid. Move forward to reach the next.")
            return built
        for i,point in enumerate(MARKERS):
            if nearby(game.pos,point):
                self.clues.add(i)
                game.say(CLUES[i])
                return True
        if nearby(game.pos,CONSOLE):
            if span is not None or len(self.clues) < 3:
                game.say("Repair the bridge and read all three stone markers first.")
                return False
            game.mode = "beacon"
        return False

    def try_light(self,game):
        if self.next_span(game.world) is not None or len(self.clues) != 3:
            return False
        if tuple(self.dials) != ANSWER:
            game.say("The beacon stays dark. Check the stone markers.")
            return False
        self.lit = True
        game.mode = "play"
        game.say("Beacon lit. The watchtower is restored.")
        return True
