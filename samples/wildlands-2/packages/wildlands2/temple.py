"""Hydraulic controls and persistent works in the Water Temple."""

from .i18n import tr
from .valley_decor import CASCADE, MASONRY, MOSS
from .world import ACTIVE, LIT, PLANK, STONE, World

TARGET_LEVELS = [6,3,8]
STABLE_SECONDS = 2


class WaterTemple(World):
    def __init__(self, data, saved):
        super().__init__(data)
        state = saved.get("temple",{})
        self.layout = data["temple"]
        self.stage = state.get("stage",0)
        self.intake = state.get("intake",0)
        self.channel = state.get("channel",0)
        self.blades = state.get("blades",0)
        self.conduits = list(state.get("conduits",[0,0,0]))
        self.levels = list(state.get("levels",[0,0,0]))
        self.stable = 0.
        self.has_key = False
        self.message = ""
        for key in ("bench","spring","wheel","valve","generator"):
            self.put(self.layout[key],ACTIVE)
        for cell in self.layout["intake"][self.intake:]:
            self.put(cell,MOSS)
        for cell in self.layout["main"][:self.channel]:
            self.put(cell,CASCADE)
        for index,path in enumerate(self.layout["conduits"]):
            for cell in path[:self.conduits[index]]:
                self.put(cell,CASCADE)
            self.paint_basin(index)
        if self.stage==0:
            self.put((15,1,5),PLANK)
            self.put((16,1,5),PLANK)
        if self.stage<9:
            self.put((22,1,31),PLANK)
            self.put((23,1,31),PLANK)
        if self.stage>=5:
            self.connect_collector()
        if self.stage>=9:
            self.put(self.layout["valve"],LIT)
        if self.stage==9:
            self.put(self.layout["crystal"],LIT)
        if self.stage>=11:
            self.open_pass()
        else:
            for x in (22,23):
                self.put((x,1,35),PLANK)

    def save(self):
        return dict(stage=self.stage,intake=self.intake,channel=self.channel,blades=self.blades,
                    conduits=self.conduits[:],levels=self.levels[:])

    def put(self, cell, material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def open_pass(self):
        self.put(self.layout["generator"],LIT)
        for x in (22,23):
            self.put((x,1,35),None)

    def connect_collector(self):
        for x,z in ((10,19),(11,19),(12,19),(13,19),(14,19),(14,20)):
            self.put((x,0,z),CASCADE)

    def paint_basin(self,index):
        x,_,z = self.layout["basins"][index]
        for offset in range(8):
            dx,dz = offset%4-1,offset//4+1
            self.put((x+dx,0,z+dz),CASCADE if offset<self.levels[index] else STONE)
        self.put((x,1,z), LIT if self.levels[index]==TARGET_LEVELS[index] else ACTIVE)

    def tick(self,dt):
        if self.stage==8 and self.levels==TARGET_LEVELS:
            self.stable = min(STABLE_SECONDS,self.stable+dt)
        else:
            self.stable = 0.

    def status(self):
        objectives = ("Unlock the temple with the hydraulic key" if self.has_key else "Finish the ancient forge to obtain the hydraulic key",
          "Seal a bucket at the workbench","Fill the bucket at the spring",
          tr('Clear the intake: {0}/3', self.intake),tr('Line the main channel: {0}/6', self.channel),
          tr('Fit the wooden wheel blades: {0}/6', self.blades),
          tr("Connect the three side conduits: {0}", " / ".join(
              f"{done}:{len(path)}" for done,path in zip(self.conduits,self.layout["conduits"]))),
          "",
          tr('Basins: {0} | Open the central valve when stable', ' / '.join(map(str,self.levels))),
          "Retrieve the blue crystal","Install the blue crystal in the generator",
          "Water generator online | Follow the rear path to the observatory")
        return objectives[self.stage]

    @staticmethod
    def distance_sq(position, cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def available(self):
        layout,stage = self.layout,self.stage
        if stage==3:
            return [(layout["intake"][self.intake],"intake",0)]
        if stage==4:
            return [(layout["main"][self.channel],"channel",0)]
        if stage==6:
            return [(path[self.conduits[index]],"conduit",index)
                    for index,path in enumerate(layout["conduits"]) if self.conduits[index]<len(path)]
        if stage==8:
            return [(cell,"basin",index) for index,cell in enumerate(layout["basins"])] + [(layout["valve"],"valve",0)]
        key = {0:"gate",1:"bench",2:"spring",5:"wheel",9:"crystal",10:"generator"}.get(stage)
        return [(layout[key],key,0)] if key else []

    def next_action(self, position):
        return min(self.available(),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def current_station(self):
        return None

    def basin_panel(self,position):
        target = self.next_action(position)
        if self.stage==8 and target and target[1]=="basin" and self.distance_sq(position,target[0])<=4:
            return target[2]
        return None

    def adjust(self, position, choice):
        basin = self.basin_panel(position)
        if choice not in (1,2) or basin is None:
            return False
        level = max(0,min(8,self.levels[basin]+(1 if choice==1 else -1)))
        if level==self.levels[basin]:
            return False
        self.levels[basin] = level
        self.stable = 0.
        self.paint_basin(basin)
        return True

    def interact(self, position, choice=None):
        target = self.next_action(position)
        if target is None or self.distance_sq(position,target[0])>4:
            return False
        cell,key,index = target
        self.message = ""
        if key=="gate":
            if not self.has_key:
                self.message = "The bronze lock needs the key from the Ancient Forge."
                return False
            for x in (15,16):
                self.put((x,1,5),None)
        elif key=="intake":
            self.put(cell,None)
            self.intake += 1
            self.stage += self.intake==len(self.layout["intake"])
            return True
        elif key=="channel":
            self.put(cell,CASCADE)
            self.channel += 1
            if self.channel==len(self.layout["main"]):
                self.connect_collector()
                self.stage += 1
            return True
        elif key=="wheel":
            self.blades += 1
            self.stage += self.blades==6
            return True
        elif key=="conduit":
            self.put(cell,CASCADE)
            self.conduits[index] += 1
            if all(done==len(path) for done,path in zip(self.conduits,self.layout["conduits"])):
                self.stage = 8
            return True
        elif key=="basin":
            return self.adjust(position,choice)
        elif key=="valve":
            if self.stable<STABLE_SECONDS:
                self.message = "Keep the levels stable: first = twice second; last = first + 2; total 17."
                return False
            self.put((22,1,31),None)
            self.put((23,1,31),None)
            self.put(self.layout["valve"],LIT)
            self.put(self.layout["crystal"],LIT)
        elif key=="crystal":
            self.put(cell,None)
        elif key=="generator":
            self.open_pass()
        self.stage += 1
        return True


def temple_architecture():
    blocks = {}
    for z in (5,31):
        door = (15,16) if z==5 else (22,23)
        for x in range(5,33):
            height = 8 if min(abs(x-d) for d in door)<4 else 3
            for y in range(1,height):
                if x not in door or y>=4:
                    blocks[x,y,z] = MASONRY if (x+y)%7 else MOSS
    for x in (5,32):
        for z in range(6,31):
            for y in range(1,4+(z*13)%6):
                blocks[x,y,z] = MASONRY if (y+z)%8 else MOSS
    for x,z in ((6,11),(30,14),(6,25),(30,26)):
        for y in range(1,10):
            blocks[x,y,z] = MASONRY
        blocks[x,10,z] = LIT
    for x,z in ((8,23),(14,28),(23,23)):
        for dx in range(-2,4):
            for dz in range(1,4):
                if dx in (-2,3) or dz==3:
                    blocks[x+dx,1,z+dz] = MASONRY
    return blocks
