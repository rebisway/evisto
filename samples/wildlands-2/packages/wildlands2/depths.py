"""Mine hoist, lake crossing and physical maze in the Depths district."""

from .i18n import tr
from .rigs import SENT_BACK, Rig
from .valley_decor import MASONRY, MOSS
from .world import ACTIVE, LIT, PLANK, STONE, World

SILL = -14
CEILING = -7
DIRECTIONS = ("Left","Right","Straight")
ROUTE = (0,1,2)
GOALS = (
    "Assemble the headlamp and metal pick",
    "Fit the hoist cable and crank, then descend",
    "Brace the gallery with four supports",
    "Lower the drawbridge across the underground lake",
    "Mine four conducting crystals",
    "Read the three chevron plaques",
    "Repair the guide with two crystals and its spare axle",
    "Follow the plaque directions through the three junctions",
    "Use a conducting crystal to relight the underground city",
    "City lit | Take the stairs behind the generator to the plateau",
)


class Depths(World):
    RIG = 3                  # stage of the drawbridge

    def __init__(self,data,saved):
        super().__init__(data)
        state = saved.get("depths",{})
        self.layout = data["depths"]
        self.stage = state.get("stage",0)
        self.hoist = state.get("hoist",0)
        self.supports = state.get("supports",0)
        self.spans = state.get("spans",0)
        self.crystals = set(state.get("crystals",[]))
        self.charge = state.get("charge",0)
        self.plaques = set(state.get("plaques",[]))
        self.junction = state.get("junction",0)
        # The crates look alike: the deck shows their weight. It only comes down under the two heaviest.
        self.rig = Rig("deck","bridge",(16,SILL+1,17),
                       (((17,SILL+1,12),2),((19,SILL+1,12),3),((20,SILL+1,10),1),((22,SILL+1,12),4)),
                       (((18,SILL+1,15),1),((21,SILL+1,15),1)),7,2,False)
        self.rig.load(state.get("crates"))
        self.has_coordinates = False
        self.lift_destination = None
        self.message = ""
        self.last_maze_cell = None
        for cell,material in list(self.blocks.items()):
            x,y,z = cell
            if z>=9:
                self.blocks.pop(cell)
                self.blocks[x,SILL,z] = material
        for key in ("equipment","hoist","guide","generator"):
            self.put(self.layout[key],ACTIVE)
        for cell in self.layout["supports"][:self.supports]:
            self.brace(cell)
        for cell in self.data["bridge"][:self.spans]:
            self.put(cell,PLANK)
        for index,cell in enumerate(self.layout["crystals"]):
            if index not in self.crystals:
                self.put(cell,LIT)
        for index,cell in enumerate(self.layout["plaques"]):
            self.put(cell,LIT if index in self.plaques else MASONRY)
        for exits in self.layout["exits"]:
            for x,z in exits:
                self.put((x,SILL+3,z),MOSS)
        if self.stage>=9:
            self.light_city()
        else:
            for x in (19,20):
                for y in (SILL+2,SILL+3):
                    self.put((x,y,61),PLANK)

    def save(self):
        return dict(stage=self.stage,hoist=self.hoist,supports=self.supports,spans=self.spans,
                    crystals=sorted(self.crystals),charge=self.charge,plaques=sorted(self.plaques),
                    junction=self.junction,crates=self.rig.save())

    @staticmethod
    def surface(x,z):
        if z>=61 and x in (19,20):
            return min(0,z-74)
        return SILL if z>=9 else 0

    def put(self,cell,material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def geometry(self,x,y,z):
        material = self.blocks.get((x,y,z))
        if material is not None:
            return material
        if z<9:
            return STONE if y<0 else None
        if z>=61 and x in (19,20):
            return STONE if y<=self.surface(x,z) else None
        if y<SILL-1 or CEILING<=y<0:
            return STONE
        if 17<=z<=22:
            if x<8 or x>25:
                return STONE if SILL<=y<CEILING else None
            return None
        if self.data["rows"][z][x]=="." and SILL<=y<CEILING:
            return STONE
        return None

    def brace(self,cell):
        x,y,z = cell
        for dy in range(4):
            self.put((x,y+dy,z),PLANK)
        for side in (-1,1):
            self.put((x+side,y+3,z),PLANK)

    def light_city(self):
        for x in (19,20):
            for y in (SILL+2,SILL+3):
                self.put((x,y,61),None)
        self.put(self.layout["generator"],LIT)
        for x in (13,24):
            for z in (51,54,58):
                self.put((x,SILL+3,z),LIT)

    @staticmethod
    def distance_sq(position,cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def status(self):
        if self.stage==1 and not self.has_coordinates:
            return "Read the map at the observatory to locate the shaft"
        if self.stage==1:
            return ("Fit cable","Fit crank","Operate the repaired hoist")[self.hoist]
        if self.stage==2:
            return tr('Install gallery supports: {0}/4', self.supports)
        if self.stage==3:
            return "Load the counterweight to lower the drawbridge"
        if self.stage==4:
            return tr('Mine conducting crystals: {0}/4', len(self.crystals))
        if self.stage==5:
            return tr('Read plaques: {0}/3', len(self.plaques))
        if self.stage==7:
            return tr('Junction {0}/3 | Its notches match one of the plaques', self.junction+1)
        return GOALS[self.stage]

    def available(self,position=None):
        layout,stage = self.layout,self.stage
        if stage==2:
            return [(layout["supports"][self.supports],"support",self.supports)]
        if stage==3:
            return [(self.rig.target(position or self.layout["landing"]),"drawbridge",0)]
        if stage in (4,5):
            key = "crystals" if stage==4 else "plaques"
            return [(cell,key,index) for index,cell in enumerate(layout[key]) if index not in getattr(self,key)]
        if stage==7:
            return [(self.crossing(self.junction),"junction",self.junction)]
        key = {0:"equipment",1:"hoist",6:"guide",8:"generator"}.get(stage)
        return [(layout[key],key,0)] if key else []

    def crossing(self,index):
        """Middle of a junction: the target must not give the way out."""
        left,_,ahead = self.layout["exits"][index]
        return [ahead[0],SILL,left[1]]

    def next_action(self,position):
        return min(self.available(position),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def tick(self,dt):
        """Run the drawbridge. Return True when the state must be saved."""
        if self.stage!=self.RIG or not self.rig.tick(dt):
            return False
        self.message = SENT_BACK if max(self.rig.loads)>=0 and not self.rig.matched() else ""
        if self.rig.locked:
            for cell in self.data["bridge"]:
                self.put(cell,PLANK)
            self.spans = len(self.data["bridge"])
            self.stage += 1
        return True

    def walk_event(self,position):
        if self.stage!=7 or position[1]>=0:
            return False
        x,_,z = position
        cell = int(x),int(z)
        if cell==self.last_maze_cell:
            return False
        self.last_maze_cell = cell
        exits = [tuple(exit) for exit in self.layout["exits"][self.junction]]
        if cell not in exits:
            return False
        direction = exits.index(cell)
        if direction!=ROUTE[self.junction]:
            self.message = tr('{0} leads to a dead end. Check the plaque.', DIRECTIONS[direction])
            return False
        self.junction += 1
        self.message = tr('{0} confirmed.', DIRECTIONS[direction])
        self.stage += self.junction==3
        return True

    def interact(self,position,choice=None):
        landing = self.layout["landing"]
        surface = self.layout["surface"]
        action = self.next_action(position)
        # On the landing, an objective in reach comes before the ride up.
        busy = (action is not None and position[1]<0 and action[0][1]<0
                and self.distance_sq(position,action[0])<=4)
        if self.stage==self.RIG and self.rig.take(position):
            self.message = ""
            return True
        if self.stage>=2:
            if not busy and position[1]<0 and (position[0]-landing[0])**2+(position[2]-landing[2])**2<.64:
                self.lift_destination = surface
                return True
            if position[1]>=0 and self.distance_sq(position,self.layout["hoist"])<=4:
                self.lift_destination = landing
                return True
        if not action:
            return False
        cell,key,index = action
        if (position[1]<0)!=(cell[1]<0) or self.distance_sq(position,cell)>4:
            return False
        self.message = ""
        if key=="hoist":
            if not self.has_coordinates:
                self.message = "Locate the shaft with the observatory map first."
                return False
            if self.hoist<2:
                self.hoist += 1
                return True
            self.lift_destination = landing
        elif key=="support":
            self.brace(cell)
            self.supports += 1
            self.stage += self.supports==4
            return True
        elif key=="crystals":
            self.crystals.add(index)
            self.charge += 1
            self.harvest_action = "pick"
            self.put(cell,None)
            self.stage += len(self.crystals)==4
            return True
        elif key=="plaques":
            self.plaques.add(index)
            self.put(cell,LIT)
            self.stage += len(self.plaques)==3
            return True
        elif key=="guide":
            if self.charge<2:
                return False
            self.charge -= 2
            self.put(cell,LIT)
        elif key=="generator":
            if self.charge<1:
                return False
            self.charge -= 1
            self.light_city()
        else:
            if key!="equipment":
                return False
        self.stage += 1
        return True


def depths_architecture():
    blocks = {}
    for x,z in ((11,6),(20,6),(14,8),(17,8)):
        for y in range(1,7):
            blocks[x,y,z] = MASONRY
    for x in range(14,18):
        blocks[x,6,8] = PLANK
    for x,z in ((10,52),(16,52),(22,52),(10,56),(16,56),(22,56),(10,59),(16,59),(22,59)):
        for dx in (0,1):
            for dz in (0,1):
                for dy in (1,2,3,4):
                    blocks[x+dx,SILL+dy,z+dz] = MOSS if dy==4 else MASONRY
    for x in (17,21):
        for y in range(SILL+1,SILL+5):
            blocks[x,y,54] = MASONRY
    for x in range(17,22):
        blocks[x,SILL+5,54] = MASONRY
    return blocks
