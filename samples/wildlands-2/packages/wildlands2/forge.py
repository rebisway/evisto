"""Extraction and metallurgy in the shared campaign quarry."""

from .i18n import tr
from .recipes import KEY_MOLD, forge_recipe
from .valley_decor import MASONRY, MOSS
from .world import ACTIVE, COPPER, IRON, LIT, PLANK, STONE, World


ORE = {"copper":COPPER,"iron":IRON,"clay":MOSS,"wood":PLANK}
ALLOY = ("copper","copper","iron")
GEAR_TEETH = 12
TEETH_RANGE = 8,14
GOALS = (
    "Survey the copper vein and iron deposits",
    "Break a surface copper sample, then reinforce the pickaxe at the bench",
    "Mine eight copper ore and eight iron ore",
    "Collect wood and make six charcoal at the hearth",
    "Dig clay and restore the kiln with twelve refractory bricks",
    "Fill the crucible like the engraved mold",
    "Fire a clay mold and cast the temple key",
    "Cast a gear which matches its neighbour",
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
        self.surveyed = set(progress.get("surveyed",[]))
        self.crucible = list(progress.get("crucible",[]))
        self.teeth = progress.get("teeth",TEETH_RANGE[0])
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
        return dict(stage=self.stage,inventory=self.inventory.copy(),surveyed=sorted(self.surveyed),
                    crucible=self.crucible[:],teeth=self.teeth,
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

    def outcrops(self):
        """Points to survey: the copper vein and three iron deposits."""
        iron = self.deposits["iron"]
        return [self.deposits["copper"][0],iron[0],iron[len(iron)//2],iron[-1]]

    def status(self):
        if self.stage==0:
            return tr('Survey the copper vein and the iron deposits: {0}/4',len(self.surveyed))
        if self.stage==2:
            return tr('Mine copper {0}/8 and iron {1}/8', self.inventory.get('copper',0), self.inventory.get('iron',0))
        return GOALS[self.stage]

    @staticmethod
    def distance_sq(position, cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def available(self):
        stage = self.stage
        keys = ()
        station = None
        if stage==0:
            return [(cell,"outcrop",index) for index,cell in enumerate(self.outcrops())
                    if index not in self.surveyed]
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
        return None

    def dial(self, position):
        key = {5:"kiln",7:"anvil"}.get(self.stage)
        if key is None or self.distance_sq(position,self.stations[key])>4:
            return None
        if self.stage==5:
            return "Crucible",("Copper","Iron","Empty it")
        return "Gear blank",("Smaller","Larger")

    def turn_dial(self, position, index):
        controls = self.dial(position)
        if controls is None or not 0<=index<len(controls[1]):
            return False
        self.message = ""
        if self.stage==5:
            if index==2:
                self.crucible.clear()
            elif len(self.crucible)<len(ALLOY):
                self.crucible.append(("copper","iron")[index])
        else:
            low,high = TEETH_RANGE
            self.teeth = max(low,min(high,self.teeth+(2 if index else -2)))
        return True

    def craft(self, costs, item, count=1):
        if any(self.inventory.get(key,0)<amount for key,amount in costs.items()):
            return False
        for key,amount in costs.items():
            self.inventory[key] -= amount
        self.inventory[item] = self.inventory.get(item,0)+count
        return True

    def current_recipe(self):
        return forge_recipe(self.stage,self.inventory)

    def recipe_in_reach(self,position):
        target = self.next_action(position)
        return bool(target and target[2] is None and self.distance_sq(position,target[0])<=4)

    def interact(self, position, choice=None):
        target = self.next_action(position)
        if target is None or self.distance_sq(position,target[0])>4:
            return False
        cell,key,index = target
        if key=="outcrop":
            self.surveyed.add(index)
            self.stage += len(self.surveyed)==4
            return True
        if self.stage==5 and sorted(self.crucible)!=sorted(ALLOY):
            self.message = "The crucible does not match the engraved mold."
            return False
        if self.stage==7 and self.teeth!=GEAR_TEETH:
            self.message = "This gear does not mesh with its neighbour."
            return False
        if index is not None:
            self.mined.setdefault(key,set()).add(index)
            self.put(cell,None)
            self.harvest_action = "pick" if key in ("copper","iron","clay") else "hand"
            quantity = 6 if key=="clay" else 1
            self.inventory[key] = self.inventory.get(key,0)+quantity
            self.message = tr('Collected {0} {1}', quantity, key)
            if self.stage==2 and all(self.inventory.get(ore,0)==8 for ore in ("copper","iron")):
                self.stage += 1
            return True

        recipe = self.current_recipe()
        if self.stage==8 and not self.inventory.get("temple key"):
            return False
        if recipe and not self.craft(dict(recipe.costs),recipe.item,recipe.count):
            return False
        if recipe==KEY_MOLD:
            self.message = "Mold fired. Interact again to cast the key."
            return True
        self.message = tr("Crafted {0}",recipe.item) if recipe else "Survey recorded"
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
