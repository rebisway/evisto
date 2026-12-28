"""Extraction and metallurgy in the shared campaign quarry."""

from .valley_decor import MASONRY, MOSS
from .world import ACTIVE, COPPER, IRON, LIT, PLANK, STONE, World


ORE = {"copper":COPPER,"iron":IRON,"clay":MOSS,"wood":PLANK}
GOALS = (
    "Survey the copper vein and iron deposits",
    "Break a surface copper sample, then reinforce the pickaxe at the bench",
    "Mine eight copper ore and eight iron ore",
    "Collect wood and make six charcoal at the hearth",
    "Dig clay and restore the kiln with twelve refractory bricks",
    "Choose the alloy ratio at the kiln",
    "Fire a clay mold and cast the temple key",
    "Cast a replacement gear with the right tooth count",
    "Fit the gear and start the forge with the temple key",
    "Forge online | Temple key and forge seal recovered",
)


class AncientForge(World):
    def __init__(self, data, saved):
        super().__init__(data)
        progress = saved.get("forge", {})
        self.stage = progress.get("stage",0)
        self.inventory = dict(progress.get("inventory",{}))
        self.mined = {key:set(value) for key,value in progress.get("mined",{}).items()}
        self.stations = data["forge"]["stations"]
        self.deposits = data["forge"]["deposits"]
        self.message = ""
        for key,cell in self.stations.items():
            self.put(cell,LIT if self.stage>=9 and key in ("kiln","console") else ACTIVE)
        for material,cells in self.deposits.items():
            for index, cell in enumerate(cells):
                if index not in self.mined.get(material,()):
                    self.put(cell,ORE[material])
        if self.stage>=5:
            self.put(self.stations["kiln"],LIT)
        if self.stage>=9:
            self.light_channels()
        else:
            for x in (15,16):
                self.put((x,1,30),PLANK)
                self.put((x,2,30),PLANK)

    def save(self):
        return dict(stage=self.stage,inventory=self.inventory.copy(),
                    mined={name:sorted(indices) for name,indices in self.mined.items()})

    def put(self, cell, material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def light_channels(self):
        for x in (15,16):
            self.put((x,1,30),None)
            self.put((x,2,30),None)
        for x in range(17,21):
            self.put((x,0,28),LIT)

    def status(self):
        if self.stage==2:
            return f"Mine copper {self.inventory.get('copper',0)}/8 and iron {self.inventory.get('iron',0)}/8"
        return GOALS[self.stage]

    @staticmethod
    def distance_sq(position, cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def available(self):
        stage = self.stage
        keys = ()
        station = None
        if stage==0:
            station = "survey"
        elif stage==1:
            if self.inventory.get("copper",0):
                station = "bench"
            else:
                return [(self.deposits["copper"][0],"copper",0)]
        elif stage==2:
            keys = tuple(key for key in ("copper","iron") if self.inventory.get(key,0)<8)
        elif stage==3:
            if self.inventory.get("wood",0)<3:
                keys = ("wood",)
            else:
                station = "hearth"
        elif stage==4:
            if self.inventory.get("clay",0)<12:
                keys = ("clay",)
            else:
                station = "kiln"
        elif stage==5:
            station = "kiln"
        elif stage==6:
            if self.inventory.get("clay",0)<1:
                keys = ("clay",)
            else:
                station = "mold"
        elif stage==7:
            station = "anvil"
        elif stage==8:
            station = "console"
        if station:
            return [(self.stations[station],station,None)]
        return [(cell,key,index) for key in keys for index,cell in enumerate(self.deposits[key])
                if index not in self.mined.get(key,())]

    def next_action(self, position):
        return min(self.available(),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def current_station(self):
        if self.stage==5:
            return dict(cell=self.stations["kiln"],hint="The mold shows two green circles and one gray circle.",
                        choices=["1 copper + 2 iron","2 copper + 1 iron","3 copper"],answer=2)
        if self.stage==7:
            return dict(cell=self.stations["anvil"],hint="The matching gear has twelve teeth.",
                        choices=["8 teeth","10 teeth","12 teeth"],answer=3)
        return None

    def station_in_reach(self, position):
        station = self.current_station()
        return station is not None and self.distance_sq(position,station["cell"])<=4

    def craft(self, costs, item, count=1):
        if any(self.inventory.get(key,0)<amount for key,amount in costs.items()):
            return False
        for key,amount in costs.items():
            self.inventory[key] -= amount
        self.inventory[item] = self.inventory.get(item,0)+count
        return True

    def interact(self, position, choice=None):
        target = self.next_action(position)
        if target is None or self.distance_sq(position,target[0])>4:
            return False
        station = self.current_station()
        if station and choice!=station["answer"]:
            return False
        cell,key,index = target
        if index is not None:
            self.mined.setdefault(key,set()).add(index)
            self.put(cell,None)
            quantity = 6 if key=="clay" else 1
            self.inventory[key] = self.inventory.get(key,0)+quantity
            self.message = f"Collected {quantity} {key}"
            if self.stage==2 and all(self.inventory.get(ore,0)==8 for ore in ("copper","iron")):
                self.stage += 1
            return True

        if self.stage==6 and not self.inventory.get("key mold"):
            if not self.craft({"clay":1},"key mold"):
                return False
            self.message = "Mold fired. Interact again to cast the key."
            return True
        recipes = {1:({"copper":1},"reinforced pickaxe",1),
                   3:({"wood":3},"charcoal",6),
                   4:({"clay":12,"charcoal":2},"kiln repaired",1),
                   5:({"copper":2,"iron":1,"charcoal":2},"alloy",1),
                   6:({"alloy":1,"key mold":1},"temple key",1),
                   7:({"copper":2,"iron":1,"charcoal":2},"twelve-tooth gear",1),
                   8:({"twelve-tooth gear":1},"forge seal",1)}
        recipe = recipes.get(self.stage)
        if self.stage==8 and not self.inventory.get("temple key"):
            return False
        if recipe and not self.craft(*recipe):
            return False
        self.message = ("Crafted " + recipe[1]) if recipe else "Survey recorded"
        self.stage += 1
        if self.stage in (5,9):
            self.put(self.stations["kiln"],LIT)
        if self.stage==9:
            self.put(self.stations["console"],LIT)
            self.light_channels()
        return True


def forge_architecture():
    blocks = {}
    for x0,x1,z0,z1,h,doors in (
        (10,16,7,12,6,{(13,7),(13,12)}),
        (17,26,15,21,10,{(21,15),(21,21)}),
        (11,24,26,30,9,{(16,26),(15,30),(16,30)})):
        for x in range(x0,x1+1):
            for z in range(z0,z1+1):
                wall = x in (x0,x1) or z in (z0,z1)
                if wall:
                    for y in range(1,h-(x+2*z)%3):
                        if y < 3 and (x,z) in doors:
                            continue
                        if 3<=y<=5 and (x%5==1 or z%7==3):
                            continue
                        blocks[x,y,z] = MASONRY if (x+y+z)%8 else MOSS
                if (x*7+z*11)%9>2:
                    blocks[x,h+(x-x0)%3,z] = PLANK
    for z in range(3,24):
        for y in range(1,6+(z*3)%8):
            blocks[2,y,z] = STONE if y%5 else COPPER
            blocks[30,y,z] = STONE if y%6 else IRON
    for x in (19,24):
        for y in range(10,18):
            for z in (17,18):
                blocks[x,y,z] = MASONRY
    for z in (4,13,22):
        for x in (8,28):
            blocks[x,3,z] = LIT
            blocks[x,2,z] = MASONRY
            blocks[x,1,z] = MASONRY
    return blocks
