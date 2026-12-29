"""Elevator, grappling, free flight and sanctuary mechanisms."""

import math

from .i18n import tr
from .rigs import SENT_BACK, Rig
from .valley_decor import MASONRY, MOSS
from .world import ACTIVE, COPPER, LIT, PLANK, STONE, World

RING_TARGETS = (0,90,180)
AIRCRAFT_PARTS = ("Frame","Sail","Cores","Rudder")
GOALS = (
    "Gather six pieces of lightstone from the two outcrops",
    "Assemble the grappling hook at the bench",
    "Balance the lift with its counterweight",
    "Install three cores and ride the powered lift",
    "Activate the return beacon on the first island",
    "Recover three navigation modules. Use E at a grapple post to cross.",
    "Launch the aircraft",
    "Fly through the three wind beacons, then land at the sanctuary",
    "Turn the three sanctuary rings to their floor marks",
    "Recover the archive access module",
    "Archive module secured | Island seal recovered",
)


class SkyIslands(World):
    RIG = 2                  # stage of the counterweight

    def __init__(self,data,saved):
        super().__init__(data)
        state = saved.get("islands",{})
        self.layout = data["sky"]
        self.stage = state.get("stage",0)
        self.stone = set(state.get("stone",[]))
        self.anchors = set(state.get("anchors",[]))
        self.cores = state.get("cores",0)
        self.modules = set(state.get("modules",[]))
        self.aircraft = state.get("aircraft",4 if self.stage>6 else 0)
        self.flight = state.get("flight",False)
        self.beacons = state.get("beacons",0)
        self.rings = list(state.get("rings",[90,180,270]))
        # Studs give the weight of the crates. The platform must float at the golden marks.
        self.rig = Rig("lift","lift",(20,1,13),
                       (((23,1,8),3),((25,1,8),1),((27,1,8),6),((29,1,8),2),((26,1,5),4)),
                       (((24,1,11),1),((26,1,11),1),((28,1,11),1)),9)
        self.rig.load(state.get("crates"))
        self.has_power = False
        self.travel = None
        self.message = ""
        self.platforms = {}
        for x0,x1,z0,z1,y in self.layout["islands"]:
            for x in range(x0,x1+1):
                for z in range(z0,z1+1):
                    edge = min(x-x0,x1-x,z-z0,z1-z)
                    self.platforms[x,z] = y
                    for dy in range(min(7,edge+2+(x*7+z*13)%3)):
                        self.blocks[x,y-dy,z] = MOSS if dy==0 else STONE
        for index,cell in enumerate(self.layout["stone"]):
            if index not in self.stone:
                self.put(cell,LIT)
        for index in self.anchors:
            self.put(self.layout["anchors"][index],PLANK)
        for index,cell in enumerate(self.layout["modules"]):
            if index not in self.modules:
                self.put(cell,LIT)
        for key in ("bench","return_beacon","launcher","chest"):
            self.put(self.layout[key],ACTIVE)
        self.put(self.layout["lift"],PLANK)
        if self.stage>=5:
            self.put(self.layout["return_beacon"],LIT)
        for index in range(3):
            self.paint_ring(index)
        if self.stage>=9:
            self.put(self.layout["chest"],LIT)
        if self.stage>=10:
            self.open_bridge()

    def save(self):
        return dict(stage=self.stage,stone=sorted(self.stone),anchors=sorted(self.anchors),cores=self.cores,
                    modules=sorted(self.modules),flight=self.flight,aircraft=self.aircraft,beacons=self.beacons,rings=self.rings[:],crates=self.rig.save())

    def put(self,cell,material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def surface(self,x,y,z):
        height = self.platforms.get((x,z))
        return height if height is not None and y>=height-1 else 0

    def open_bridge(self):
        for x in (19,20):
            for z in (82,83):
                self.platforms[x,z] = 29
                self.put((x,29,z),PLANK)

    def paint_ring(self,index):
        x,y,z = self.layout["rings"][index]
        self.put((x,y,z),LIT if self.rings[index]==RING_TARGETS[index] else ACTIVE)
        for dx,dz in ((1,0),(0,1),(-1,0),(0,-1)):
            self.put((x+dx,y+2,z+dz),MASONRY)
        dx,dz = ((1,0),(0,1),(-1,0),(0,-1))[self.rings[index]//90]
        self.put((x+dx,y+2,z+dz),LIT)

    def status(self):
        if self.stage==0:
            return tr('Gather lightstone: {0}/6', 3*len(self.stone))
        if self.stage==3:
            return tr('Fit lift cores: {0}/3', self.cores) if self.cores<3 else "Ride the lift to the first island"
        if self.stage==6 and self.aircraft<4:
            return tr('Fit the aircraft parts: {0}/4',self.aircraft)
        if self.stage==7:
            return tr('Wind corridor: {0}/3 beacons | Land at the sanctuary', self.beacons)
        return GOALS[self.stage]

    @staticmethod
    def distance_sq(position,cell):
        return (position[0]-cell[0])**2+(position[1]-cell[1])**2+(position[2]-cell[2])**2

    @staticmethod
    def reach(cell):
        x,y,z = cell
        return x+.5,y,z+.5

    def available(self,position=None):
        layout,stage = self.layout,self.stage
        if stage==0:
            return [(self.reach(cell),"stone",index) for index,cell in enumerate(layout["stone"]) if index not in self.stone]
        if stage==2:
            return [(self.rig.target(position or layout["lift"]),"counterweight",0)]
        if stage==5:
            return [(self.reach(cell),"module",index) for index,cell in enumerate(layout["modules"]) if index not in self.modules]+[
                    (cell,"grapple",index) for index,cell in enumerate(layout["grapple"])]
        if stage==7:
            return [(layout["beacons"][self.beacons],"beacon",self.beacons)] if self.beacons<3 else [(layout["runway"],"land",0)]
        if stage==8:
            return [(self.reach(cell),"ring",index) for index,cell in enumerate(layout["rings"])]
        key = {1:"bench",3:"lift",4:"return_beacon",6:"launcher",9:"chest"}.get(stage)
        if key=="lift":
            return [(self.reach([19,1,12]),key,0)]
        return [(self.reach(layout[key]),key,0)] if key else []

    def next_action(self,position):
        choices = self.available(position)
        if self.stage==5:
            same_island = [target for target in choices if abs(position[1]-target[0][1])<1.5]
            choices = same_island or choices
        if self.stage==8:
            choices = [target for target in choices if self.rings[target[2]]!=RING_TARGETS[target[2]]] or choices
        return min(choices,key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def tick(self,dt):
        """Run the counterweight. Return True when the state must be saved."""
        if self.stage!=self.RIG or not self.rig.tick(dt):
            return False
        self.message = SENT_BACK if max(self.rig.loads)>=0 and not self.rig.matched() else ""
        if self.rig.locked:
            for index,cell in enumerate(self.layout["anchors"]):
                self.anchors.add(index)
                self.put(cell,PLANK)
            self.stage += 1
        return True

    def panel(self,position):
        if self.stage!=8:
            return None
        index = min(range(3),key=lambda i:self.distance_sq(position,self.reach(self.layout["rings"][i])))
        return index if self.distance_sq(position,self.reach(self.layout["rings"][index]))<=4 else None

    def rotate(self,position,direction):
        index = self.panel(position)
        if index is None or direction not in (-1,1):
            return False
        self.rings[index] = (self.rings[index]+90*direction)%360
        self.paint_ring(index)
        if tuple(self.rings)==RING_TARGETS:
            self.stage = 9
        return True

    def advance_flight(self,position,dx,dy,dz,dt):
        x,y,z = position
        wind = math.sin(z*.29)*dt*.7
        next_position = [x+dx+wind,y+dy,z+dz]
        a,b,c = next_position
        if not (6<a<37 and 35<c<82 and 19<b<42):
            checkpoint = self.layout["beacons"][self.beacons-1] if self.beacons else [15.5,29,43.5]
            self.message = "Safety net: returned to the last flight beacon."
            return checkpoint[:],True
        ground = self.platforms.get((math.floor(a),math.floor(c)))
        if ground is not None:
            next_position[1] = max(next_position[1],ground+1)
        if self.beacons<3 and self.distance_sq(next_position,self.layout["beacons"][self.beacons])<=6.25:
            self.beacons += 1
            self.message = tr('Wind beacon {0}/3 recorded.', self.beacons)
            return next_position,True
        return next_position,False

    def move_travel(self,dt):
        start,end,elapsed,duration,mode = self.travel
        elapsed = min(duration,elapsed+dt)
        phase = elapsed/duration
        ease = phase*phase*(3.-2.*phase)
        position = [a+(b-a)*ease for a,b in zip(start,end)]
        if mode=="grapple":
            position[1] += 2.8*math.sin(math.pi*phase)
        if elapsed==duration:
            self.travel = None
            if mode=="lift":
                self.stage = max(self.stage,4)
            return position,True
        self.travel = start,end,elapsed,duration,mode
        return position,False

    def interact(self,position,choice=None):
        if self.stage==self.RIG:
            return self.rig.take(position)
        target = self.next_action(position)
        if target is None or self.travel:
            return False
        cell,key,index = target
        if self.distance_sq(position,cell)>(9 if key=="land" else 4):
            return False
        self.message = ""
        if key=="stone":
            self.stone.add(index)
            self.put(self.layout["stone"][index],None)
            self.stage += len(self.stone)==2
            return True
        if key=="lift":
            if not self.has_power:
                self.message = "Activate plateau distribution to power the lift."
                return False
            if self.cores<3:
                self.cores += 1
            else:
                self.travel = (position[:],self.layout["lift_top"],0.,2.8,"lift")
            return True
        if key=="return_beacon":
            self.put(self.layout[key],LIT)
        if key=="module":
            self.modules.add(index)
            self.put(self.layout["modules"][index],None)
            self.stage += len(self.modules)==3
            return True
        if key=="grapple":
            if index not in self.modules:
                self.message = "Recover this island's navigation module first."
                return False
            self.travel = (position[:],self.layout["landing"][index],0.,1.35,"grapple")
            return True
        if key=="launcher":
            if self.aircraft<len(AIRCRAFT_PARTS):
                self.message = tr('{0} installed.',AIRCRAFT_PARTS[self.aircraft])
                self.aircraft += 1
                return True
            self.flight = True
        if key=="land":
            self.flight = False
        if key=="chest":
            self.open_bridge()
        if key in ("ring","beacon"):
            return False
        self.stage += 1
        return True


def islands_architecture(layout):
    blocks = {}
    for y in range(1,24):
        for x,z in ((18,11),(21,11),(18,14),(21,14)):
            blocks[x,y,z] = COPPER if y%5==0 else MASONRY
    for x,z in ((21,19),(26,31)):
        for y in range((23 if x==21 else 25)+1,(23 if x==21 else 25)+4):
            blocks[x+1,y,z] = MASONRY
    for bx,by,bz in layout["beacons"]:
        x,y,z = math.floor(bx),math.floor(by),math.floor(bz)
        for dx in (-2,-1,0,1,2):
            for dy in (-2,2):
                blocks[x+dx,y+dy,z] = LIT
        for dx in (-2,2):
            for dy in (-1,0,1):
                blocks[x+dx,y+dy,z] = COPPER
    for x in (16,25):
        for z in (73,79):
            for y in range(30,38):
                blocks[x,y,z] = MOSS if y%5==0 else MASONRY
            blocks[x,38,z] = LIT
    return blocks
