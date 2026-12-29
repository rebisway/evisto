"""Village quest objects in local A02 block coordinates."""

from .i18n import tr
from .valley_decor import CASCADE, LEAVES, MASONRY, MOSS
from .world import ACTIVE, LIT, PLANK, STONE, World

# Quarter turns clockwise which separate each map fragment from its right place.
MAP_TURNS = (1,2,3)
# Statue arms, clockwise from north. The first arm must point north, then east, then south.
HEADINGS = ((0,1),(1,0),(0,-1),(-1,0))
ARM_STARTS = (2,3,0)


class ForgottenVillage(World):
    def __init__(self, data, saved):
        progress = saved.get("village", {})
        super().__init__(data, progress.get("spans", saved.get("village_spans",0)),
                         progress.get("cleared", 0))
        self.objects = data["village"]
        self.stage = progress.get("stage",0)
        self.bucket = progress.get("bucket",False)
        self.water = progress.get("water",False)
        self.stones = progress.get("stones",min(8,self.cleared*2))
        self.flax = set(progress.get("flax",[]))
        self.fragments = set(progress.get("fragments",[]))
        self.map_parts = progress.get("map_parts",0)
        self.arms = progress.get("arms",0)
        self.map_turn = progress.get("map_turn",MAP_TURNS[min(self.map_parts,2)])
        self.arm_heading = progress.get("arm_heading",ARM_STARTS[min(self.arms,2)])
        self.message = ""
        for key in ("square","well","rope","map_table","statue","lever","ledger"):
            self.put(self.objects[key],MASONRY)
        for key in ("flax","fragments"):
            collected = getattr(self,key)
            for i,cell in enumerate(self.objects[key]):
                if i not in collected:
                    self.put(cell, LEAVES if key=="flax" else ACTIVE)
        if not self.bucket:
            self.put(self.objects["bucket"],PLANK)
        if self.stage < 3:
            for cell in self.rubble:
                if cell not in self.rubble[:self.cleared]:
                    self.put(cell,MOSS)
        if self.stage < 9:
            x,y,z = self.objects["door"]
            for dy in (0,1):
                self.put((x,y+dy,z),PLANK)
        if self.water:
            self.put((11,2,8),CASCADE)
        if self.map_parts == 3:
            self.put(self.objects["map_table"],LIT)
        self.show_statue()
        if self.stage >= 10:
            self.light_archives()
        else:
            for x in (15,16):
                for y in (1,2):
                    self.put((x,y,30),PLANK)

    def save(self):
        return dict(stage=self.stage,bucket=self.bucket,water=self.water,stones=self.stones,
                    flax=sorted(self.flax),fragments=sorted(self.fragments),
                    map_parts=self.map_parts,arms=self.arms,
                    map_turn=self.map_turn,arm_heading=self.arm_heading,spans=self.spans,cleared=self.cleared)

    def put(self, cell, material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def show_statue(self):
        for index, cell in enumerate(((18,3,24),(19,3,23),(18,3,22))):
            if index < self.arms:
                self.put(cell,LIT)

    def light_archives(self):
        for x in (15,16):
            for y in (1,2):
                self.put((x,y,30),None)
        for cell in ((14,3,26),(16,3,26),(15,2,29)):
            self.put(cell,LIT)
        self.put((16,1,6),CASCADE)

    @staticmethod
    def distance_sq(position, cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def available(self):
        o = self.objects
        if self.stage == 0:
            return [(o["square"],"square",0)]
        if self.stage == 1:
            return [(self.rubble[self.cleared],"rubble",self.cleared)]
        if self.stage == 2:
            return [(o["well"] if self.bucket else o["bucket"],"well" if self.bucket else "bucket",0)]
        if self.stage == 3:
            return ([(cell,"flax",i) for i,cell in enumerate(o["flax"]) if i not in self.flax]
                    or [(o["rope"],"rope",0)])
        if self.stage == 4:
            return [(self.data["bridge"][self.spans],"bridge",0)]
        if self.stage == 5:
            return [(cell,"fragments",i) for i,cell in enumerate(o["fragments"]) if i not in self.fragments]
        if 6 <= self.stage < 10:
            key = ("map_table","statue","lever","ledger")[self.stage-6]
            return [(o[key],key,0)]
        return []

    def next_action(self, position):
        return min(self.available(),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def current_station(self):
        return None

    def dial(self, position):
        key = {6:"map_table",7:"statue"}.get(self.stage)
        if key is None or self.distance_sq(position,self.objects[key]) > 4:
            return None
        title = (tr('Fragment {0}',self.map_parts+1) if self.stage == 6 else tr('Arm {0}',self.arms+1))
        return title,("Turn left","Turn right")

    def turn_dial(self, position, index):
        if self.dial(position) is None or index not in (0,1):
            return False
        step = 1 if index else -1
        if self.stage == 6:
            self.map_turn = (self.map_turn+step)%4
            if self.map_turn == 0:
                self.map_parts += 1
                if self.map_parts == 3:
                    self.put(self.objects["map_table"],LIT)
                    self.stage += 1
                else:
                    self.map_turn = MAP_TURNS[self.map_parts]
        else:
            self.arm_heading = (self.arm_heading+step)%4
            if self.arm_heading == self.arms:
                self.arms += 1
                self.show_statue()
                if self.arms == 3:
                    self.stage += 1
                else:
                    self.arm_heading = ARM_STARTS[self.arms]
        return True

    def interact(self, position, choice=None):
        if self.stage in (6,7):
            return False
        action = self.next_action(position)
        if action is None or self.distance_sq(position,action[0]) > (9 if self.stage == 4 else 4):
            return False
        cell,key,index = action
        self.message = ""
        if key == "rubble":
            self.put(cell,None)
            self.stones += 2 if self.cleared < 3 else 1
            self.cleared += 1
            self.stage += self.cleared == len(self.rubble)
        elif key == "bucket":
            self.bucket = True
            self.put(cell,None)
        elif key == "well":
            if not self.water:
                if self.stones < 8:
                    return False
                self.stones -= 8
                self.water = True
                self.put((11,2,8),CASCADE)
                self.message = "Well repaired with eight salvaged stones. Interact to draw water."
            else:
                self.stage += 1
        elif key in ("flax","fragments"):
            collected = getattr(self,key)
            collected.add(index)
            self.put(cell,None)
            self.stage += key=="fragments" and len(collected)==3
        elif key == "bridge":
            if not self.place_span(position):
                return False
            self.stage += self.spans == len(self.data["bridge"])
        else:
            if key == "lever":
                x,y,z = self.objects["door"]
                self.put((x,y,z),None)
                self.put((x,y+1,z),None)
            if key == "ledger":
                self.light_archives()
            self.stage += 1
            if key == "rope" and self.spans == len(self.data["bridge"]):
                self.stage += 1
        return True

    def status(self):
        objectives = ("Find the cracked column",tr('Clear rubble {0}/5', self.cleared),
                      "Repair the well and draw water" if self.bucket else "Find the bucket",
                      tr('Gather flax {0}/6', len(self.flax)) if len(self.flax)<6 else "Twist the flax into rope",
                      tr('Build the two-wide bridge {0}/6', self.spans),tr('Recover map fragments {0}/3', len(self.fragments)),
                      tr('Orient map fragments {0}/3', self.map_parts),tr('Align statue arms {0}/3', self.arms),
                      "Pull the lever with the rope","Enter the archives and read the forge plans",
                      "Forge plans recovered | Follow the road behind the archives")
        return objectives[self.stage]


def village_architecture():
    blocks = {}
    def place(x,y,z,material):
        blocks[x,y,z] = material
    # House, ruined granary and hall. The lower openings are walkable.
    for x0,x1,z0,z1,h,doors in (
        (4,10,9,13,6,{(7,9)}),(4,10,21,26,8,{(7,21)}),
        (11,19,26,30,9,{(15,26),(15,30),(16,30)}),(22,28,21,26,10,{(25,21)}),
        (21,27,4,7,5,{(24,7)}),(22,28,11,13,5,{(24,11)})):
        for x in range(x0,x1+1):
            for z in range(z0,z1+1):
                wall = x in (x0,x1) or z in (z0,z1)
                if wall:
                    height = h-(x*17+z*13)%3
                    for y in range(1,height):
                        if (x,y,z) in ((14,3,26),(16,3,26)) or (y < 3 and (x,z) in doors):
                            continue
                        if y in (3,4) and (x%5==1 or z%7==3):
                            continue
                        place(x,y,z,MOSS if (x+y+z)%8==0 else MASONRY)
                if (x*7+z*11)%9>1:
                    y = h+min(x-x0,x1-x)//2
                    place(x,y,z,PLANK)
    for x,z in ((10,7),(11,7),(12,7),(10,8),(12,8),(10,9),(11,9),(12,9)):
        place(x,1,z,MASONRY)
    for y in range(2,8):
        place(18,y,23,MASONRY)
    for x in range(16,21):
        place(x,6,23,MASONRY)
    for offset in range(-5,6):
        place(25+offset,9,20,PLANK)
        place(25,9+offset,20,PLANK)
        if abs(offset)>=2:
            place(25+offset,10,20,STONE)
            place(26,9+offset,20,STONE)
    for z in (14,18):
        for x in (14,17):
            place(x,1,z,MASONRY)
            place(x,2,z,PLANK)
    for y in range(2,6):
        place(15,y,5,MOSS)
    return blocks
