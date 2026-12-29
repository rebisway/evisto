"""Observation, star plotting and optical alignment in the mountain district."""

from .i18n import tr
from .valley_decor import MASONRY, MOSS
from .puzzles import trace
from .world import ACTIVE, COPPER, LIT, PLANK, STONE, World

BIRD = {(0,1),(1,0),(2,1),(1,3)}
FAINT = ((0,0),(3,0),(3,2),(0,3),(2,3))
MIRRORS = ("mirror_a","mirror_b","mirror_c")
MIRROR_STARTS,MIRROR_ANSWER = [180,0,270],[0,90,180]
LAMP = (10,5,29)             # its light comes down to the first mirror
QUARTERS = ((1,0),(0,1),(-1,0),(0,-1))
GOALS = (
    "Build the four-step access ramp","Assemble the spyglass at the workbench",
    "Find the three marked lenses","Restore the dome with eight copper panels",
    "Fit each lens in the holder of its size","Observe the Bird through the telescope",
    "Plot the four bright stars on the chart","Guide the light to the projector",
    "Insert the blue crystal and project the network map","Read the underground city coordinates",
    "Coordinates recorded | Celestial seal secured",
)


class Observatory(World):
    def __init__(self,data,saved):
        super().__init__(data)
        state = saved.get("observatory",{})
        self.layout = data["observatory"]
        self.stage = state.get("stage",0)
        self.ramp = state.get("ramp",0)
        self.lenses = set(state.get("lenses",[]))
        self.holders = list(state.get("holders",[2,0,1]))
        self.panels = state.get("panels",0)
        self.stars = set(map(tuple,state.get("stars",[])))
        self.mirrors = list(state.get("mirrors",MIRROR_STARTS))
        if len(self.mirrors)!=len(MIRRORS):          # saves with two separate mirrors
            self.mirrors = list(MIRROR_ANSWER if self.stage>7 else MIRROR_STARTS)
        self.pillars = {(x,z) for x,y,z in observatory_architecture() if y==6}
        self.has_crystal = False
        self.message = ""
        for cell,material in list(self.blocks.items()):
            x,y,z = cell
            if z>=11:
                self.blocks.pop(cell)
                self.blocks[x,y+4,z] = material
        for key,cell in self.layout["stations"].items():
            self.put(cell,LIT if self.stage>=9 and key in ("projector","map") else ACTIVE)
        for index,cell in enumerate(self.layout["lenses"]):
            if index not in self.lenses:
                self.put(cell,LIT)
        for step in range(self.ramp):
            self.place_step(step)
        for panel in range(self.panels):
            self.place_panel(panel)
        self.put(LAMP,LIT)
        if self.stage>7:
            self.show_mirrors()
        if self.stage>=9:
            self.project(True)
        if self.stage>=10:
            self.open_pass()
        else:
            for x in (15,16):
                self.put((x,5,31),PLANK)

    def save(self):
        return dict(stage=self.stage,ramp=self.ramp,lenses=sorted(self.lenses),panels=self.panels,
                    holders=self.holders[:],
                    stars=sorted(self.stars),mirrors=self.mirrors[:])

    @staticmethod
    def surface(x,z):
        if z>=11:
            return 4
        if x in (15,16) and 7<=z<=10:
            return z-6
        return 0

    def put(self,cell,material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def place_step(self,index):
        z,y = 7+index,1+index
        for x in (15,16):
            for height in range(y+1):
                self.put((x,height,z),PLANK if height==y else STONE)

    def place_panel(self,index):
        x,z = ((13,19),(14,18),(15,18),(16,18),(17,18),(18,19),(18,20),(13,20))[index]
        self.put((x,12,z),COPPER)

    def show_mirrors(self):
        for name in MIRRORS:
            self.put(self.layout["stations"][name],LIT)

    def beam(self):
        """Straight parts of the light and cells it crosses, on the ground plan."""
        places = self.layout["stations"]
        mirrors = {(places[name][0],places[name][2]):QUARTERS[angle//90] for name,angle in zip(MIRRORS,self.mirrors)}
        goal = places["projector"][0],places["projector"][2]
        parts,crossed = trace((LAMP[0],LAMP[2]),(0,-1),mirrors,lambda x,z:(x,z) in self.pillars)
        if goal in crossed:          # the light ends in the projector
            start,_ = parts[-1]
            parts[-1] = start,goal
        return parts,crossed

    def open_pass(self):
        for x in (15,16):
            self.put((x,5,31),None)

    def project(self,on):
        for x,z in ((15,28),(16,28),(17,28),(16,29),(15,30),(17,30)):
            self.put((x,4,z),LIT if on else STONE)
        for key in ("projector","map"):
            self.put(self.layout["stations"][key],LIT)

    @staticmethod
    def distance_sq(position,cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def status(self):
        if self.stage==0:
            return tr('Build the four-step access ramp: {0}/4', self.ramp)
        if self.stage==2:
            return tr('Find the marked lenses: {0}/3', len(self.lenses))
        if self.stage==3:
            return tr('Restore the dome with copper panels: {0}/8', self.panels)
        return GOALS[self.stage]

    def available(self):
        if self.stage==2:
            return [(cell,"lens",index) for index,cell in enumerate(self.layout["lenses"])
                    if index not in self.lenses]
        if self.stage==0:
            return [([15,self.ramp+1,7+self.ramp],"ramp",0)]
        key = {1:"bench",3:"dome",4:"mounts",5:"telescope",6:"chart",8:"projector",9:"map"}.get(self.stage)
        if self.stage==7:
            # The last mirror reached by the light.
            cells = {(cell[0],cell[2]):cell for cell in map(self.layout["stations"].get,MIRRORS)}
            return [([cells[cell] for cell in self.beam()[1] if cell in cells][-1],"mirror",0)]
        return [(self.layout["stations"][key],key,0)] if key else []

    def next_action(self,position):
        return min(self.available(),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def panel(self,position):
        if self.stage==7:
            return None if self.mirror(position) is None else "mirror"
        target = self.next_action(position)
        if target and self.distance_sq(position,target[0])<=4:
            if target[1] in ("telescope","chart","map"):
                return target[1]
        if self.stage==6 and self.distance_sq(position,self.layout["stations"]["telescope"])<=4:
            return "telescope"
        return None

    def mirror(self,position):
        """Index of the mirror in reach, or None."""
        cells = [self.layout["stations"][name] for name in MIRRORS]
        index = min(range(len(cells)),key=lambda i:self.distance_sq(position,cells[i]))
        return index if self.distance_sq(position,cells[index])<=4 else None

    def dial(self,position):
        if self.stage!=4 or self.distance_sq(position,self.layout["stations"]["mounts"])>4:
            return None
        return "Lens holders",("Swap the first two","Swap the last two")

    def turn_dial(self,position,index):
        if self.dial(position) is None or index not in (0,1):
            return False
        lenses = self.holders
        lenses[index],lenses[index+1] = lenses[index+1],lenses[index]
        self.stage += lenses==[0,1,2]
        return True

    def toggle_star(self,position,cell):
        if self.panel(position)!="chart" or not all(0<=axis<4 for axis in cell):
            return False
        self.stars.symmetric_difference_update({cell})
        self.message = ""
        return True

    def rotate(self,position,direction):
        index = self.mirror(position)
        if self.stage!=7 or index is None or direction not in (-1,1):
            return False
        # A quarter turn to the right goes the same way as on the arrow.
        self.mirrors[index] = (self.mirrors[index]-90*direction)%360
        self.message = ""
        goal = self.layout["stations"]["projector"]
        if (goal[0],goal[2]) in self.beam()[1]:
            self.show_mirrors()
            self.stage += 1
            self.message = "The light reaches the projector."
        return True

    def interact(self,position,choice=None):
        target = self.next_action(position)
        if target is None or self.distance_sq(position,target[0])>4:
            return False
        cell,key,index = target
        self.message = ""
        if key=="ramp":
            self.place_step(self.ramp)
            self.ramp += 1
            self.stage += self.ramp==4
            return True
        if key=="lens":
            self.lenses.add(index)
            self.put(cell,None)
            self.stage += len(self.lenses)==3
            return True
        if key=="dome":
            self.place_panel(self.panels)
            self.panels += 1
            self.stage += self.panels==8
            return True
        if key=="mounts":
            return False
        if key=="telescope":
            self.message = "Observe the four bright stars. Return to this eyepiece to check the pattern."
        elif key=="chart" and self.stars!=BIRD:
            self.message = "The chart must match all four bright stars, with no extras."
            return False
        elif key=="mirror":
            return False
        elif key=="projector":
            if not self.has_crystal:
                self.message = "Power the Water Temple generator to release the blue crystal."
                return False
            self.project(True)
        elif key=="map":
            self.open_pass()
            self.message = "The Mine District is marked on the projected network."
        self.stage += 1
        return True


def observatory_architecture():
    blocks = {}
    for x,z in ((10,17),(20,17),(10,22),(20,22),(12,26),(20,26),(12,30),(20,30)):
        for y in range(5,12):
            blocks[x,y,z] = MASONRY if y!=10 else MOSS
        blocks[x,12,z] = LIT
    for z in range(17,23):
        for x in range(10,21):
            edge = min(x-10,20-x,z-17,22-z)
            if edge<2:
                blocks[x,11+edge,z] = COPPER if (x+2*z)%5 else MASONRY
    for z in (14,16):
        for x in range(5,9):
            if x!=7:
                blocks[x,5,z] = MASONRY
                blocks[x,6,z] = MOSS
    return blocks
