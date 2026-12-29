"""Construction and final portal commissioning in the campaign sanctuary."""

from .i18n import translate, tr
from .archives import DECK
from .reconstruction import Reconstruction
from .valley_decor import MASONRY, MOSS
from .world import ACTIVE, COPPER, LIT, PLANK, STONE, World

ANGLES = (90,180,0)
HOLD_SECONDS = 15
PORTAL = 15
SEALS = ("Archives","Forge","Water","Sky","City","Islands")


class Sanctuary(World):
    def __init__(self,data,saved):
        super().__init__(data)
        state = saved.get("sanctuary",{})
        self.layout = data["sanctuary"]
        self.stage = state.get("stage",0)
        self.rows_built = set(state.get("rows",[]))
        self.supports = set(state.get("supports",[]))
        self.tiers = state.get("tiers",0)
        self.feeds = set(state.get("feeds",[]))
        self.replicas = set(state.get("replicas",[]))
        self.rings = list(state.get("rings",[270,90,0]))
        self.cleared_landing = set(state.get("cleared",[]))
        self.marker = state.get("marker",False)
        self.stable = 0.
        self.seals = set()
        self.power = [False]*5
        self.has_key = False
        self.message = ""
        self.finale = None
        for cell,material in list(self.blocks.items()):
            x,y,z = cell
            self.blocks.pop(cell)
            self.blocks[x,y+DECK,z] = material
            if (x*7+z*13)%5:
                self.blocks[x,y+DECK-1,z] = STONE
        for key in ("depot","worksite","key_socket","console"):
            self.put(self.layout[key],ACTIVE)
        for key,installed in (("feeds",self.feeds),("replicas",self.replicas)):
            for index,cell in enumerate(self.layout[key]):
                self.put(cell,LIT if index in installed else ACTIVE)
        for index in self.feeds:
            self.run_feed(index)
        for index,row in enumerate(self.layout["rubble"]):
            if index not in self.cleared_landing:
                self.put(row,MOSS)
        for index in self.rows_built:
            self.place_row(index)
        for index in self.supports:
            self.place_support(index)
        for index in range(self.tiers):
            self.place_tier(index)
        for index in range(3):
            self.paint_ring(index)
        if self.marker:
            self.put(self.layout["beacon"],LIT)
        if self.stage>=8:
            self.put(self.layout["key_socket"],LIT)
        if self.stage==10:
            self.open_portal()
        self.reconstruction = Reconstruction(self,state.get("reconstruction",{}))

    def save(self):
        return dict(stage=self.stage,rows=sorted(self.rows_built),supports=sorted(self.supports),
                    tiers=self.tiers,feeds=sorted(self.feeds),replicas=sorted(self.replicas),
                    rings=self.rings[:],cleared=sorted(self.cleared_landing),marker=self.marker,
                    reconstruction=self.reconstruction.save())

    def put(self,cell,material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def place_row(self,index):
        x,z = self.layout["foundation"]
        for dx in range(9):
            self.put((x+dx,DECK,z+index),MASONRY if index in (0,8) or dx in (0,8) else PLANK)

    def place_support(self,index):
        x,z = self.layout["foundation"]
        dx,dz = ((0,0),(8,0),(0,8),(8,8))[index]
        for y in range(DECK+1,DECK+6):
            self.put((x+dx,y,z+dz),MASONRY)

    def place_tier(self,index):
        x,z = self.layout["foundation"]
        bottom = DECK+1+index*6
        for dx,dz in ((2,2),(6,2),(2,6),(6,6)):
            for y in range(bottom,bottom+6):
                self.put((x+dx,y,z+dz),COPPER if y==bottom+5 else MASONRY)
        for dx in range(2,7):
            for dz in range(2,7):
                if dx in (2,6) or dz in (2,6):
                    self.put((x+dx,bottom+5,z+dz),LIT if dx==4 or dz==4 else COPPER)
        for y in range(bottom,bottom+6):
            self.put((x+4,y,z+4),LIT)

    def run_feed(self,index):
        x,_,z = self.layout["feeds"][index]
        tx,tz = ((15,14),(15,19),(19,20),(23,19),(23,14))[index]
        for a in range(min(x,tx),max(x,tx)+1):
            self.put((a,DECK,z),COPPER)
        for b in range(min(z,tz),max(z,tz)+1):
            self.put((tx,DECK,b),LIT)

    def paint_ring(self,index):
        x,y,z = self.layout["rings"][index]
        for dx,dz in ((1,0),(0,1),(-1,0),(0,-1)):
            self.put((x+dx,y+2,z+dz),MASONRY)
        dx,dz = ((1,0),(0,1),(-1,0),(0,-1))[self.rings[index]//90]
        self.put((x+dx,y+2,z+dz),LIT)
        self.put((x,y,z),LIT if self.rings[index]==ANGLES[index] else ACTIVE)

    def open_portal(self):
        x,y,z = self.layout["portal"]
        for dx in range(-5,6):
            for dy in range(0,12):
                r = (dx/5)**2+((dy-5.5)/5.5)**2
                if .72<r<1.38:
                    self.put((x+dx,y+dy,z),MASONRY if (dx+dy)%4 else LIT)
                elif r<=.72:
                    self.put((x+dx,y+dy,z),PORTAL)
        self.put(self.layout["console"],LIT)

    def tick(self,dt):
        if self.stage==6 and all(self.power) and len(self.feeds)==5:
            self.stable = min(HOLD_SECONDS,self.stable+dt)
        elif self.stage==6:
            self.stable = 0.

    @staticmethod
    def distance_sq(position,cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def available(self):
        layout,stage = self.layout,self.stage
        if stage in (3,4,5):
            key = {3:"feeds",4:"replicas",5:"rings"}[stage]
            done = (self.feeds if stage==3 else self.replicas if stage==4 else
                    {i for i,angle in enumerate(self.rings) if angle==ANGLES[i]})
            left = [(cell,key,i) for i,cell in enumerate(layout[key]) if i not in done]
            return left[:1] if stage==5 else left
        if stage==8:
            return [(cell,"clear",i) for i,cell in enumerate(layout["rubble"]) if i not in self.cleared_landing]+(
                [] if self.marker else [(layout["beacon"],"beacon",0)])
        key = {0:"depot",1:"worksite",2:"worksite",6:"key_socket",7:"key_socket",9:"console"}.get(stage)
        return [(layout[key],key,0)] if key else []

    def next_action(self,position):
        return min(self.available(),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def panel(self,position):
        if self.stage==1 and self.distance_sq(position,self.layout["worksite"])<=4:
            return "foundation",0
        if self.stage==5:
            index = min(range(3),key=lambda i:self.distance_sq(position,self.layout["rings"][i]))
            if self.distance_sq(position,self.layout["rings"][index])<=4:
                return "rings",index
        if self.stage==9 and self.distance_sq(position,self.layout["console"])<=4:
            return "portal",0
        return None

    def build_row(self,position,index):
        if self.panel(position)!=("foundation",0) or not 0<=index<9 or index in self.rows_built:
            return False
        self.rows_built.add(index)
        self.place_row(index)
        return True

    def rotate(self,position,direction):
        panel = self.panel(position)
        if not panel or panel[0]!="rings" or direction not in (-1,1):
            return False
        index = panel[1]
        # Each ring drives the following one.
        for moved in range(index,min(index+2,3)):
            self.rings[moved] = (self.rings[moved]+90*direction)%360
            self.paint_ring(moved)
        if tuple(self.rings)==ANGLES:
            self.stage = 6
        return True

    def clear_arrival(self):
        x,z = self.layout["landing_zone"]
        return all((a,y,b) not in self.blocks for a in range(x,x+8) for b in range(z,z+8)
                   for y in (30,31,32) if (a,y,b)!=tuple(self.layout["beacon"]))

    def status(self):
        stages = (
            tr('Register the campaign seals: {0}/6', len(self.seals)),
            tr('Build the 9 x 9 foundation: {0}/9 rows and {1}/4 supports', len(self.rows_built), len(self.supports)),
            tr('Build the three tower tiers: {0}/3', self.tiers),
            tr('Connect tower feeds: {0}/5', len(self.feeds)),
            tr('Fit replica crystals: {0}/3', len(self.replicas)),
            "Align the three linked rings to the engraved angles",
            tr('Keep all five signals stable: {0:.1f}/{1} s', self.stable, HOLD_SECONDS),
            "Insert the central key",
            tr('Clear the 8 x 8 arrival zone: {0}/6 obstructions', len(self.cleared_landing)),
            "Verify the arrival zone and confirm opening at the console",
            "The builders have returned | Talk to a builder to rebuild a quarter",
        )
        return stages[self.stage]

    def interact(self,position,choice=None):
        target = self.next_action(position)
        if target is None or self.distance_sq(position,target[0])>4:
            return False
        cell,key,index = target
        self.message = ""
        if self.stage==0 and set(SEALS)!=self.seals:
            self.message = tr("Missing seals: {0}", ", ".join(translate(seal) for seal in SEALS if seal not in self.seals))
            return False
        if self.stage==1:
            if len(self.rows_built)<9:
                return self.build_row(position,next(i for i in range(9) if i not in self.rows_built))
            index = len(self.supports)
            self.supports.add(index)
            self.place_support(index)
            self.stage += len(self.supports)==4
            return True
        if self.stage==2:
            self.place_tier(self.tiers)
            self.tiers += 1
            self.stage += self.tiers==3
            return True
        if key in ("feeds","replicas"):
            installed = getattr(self,key)
            installed.add(index)
            self.put(cell,LIT)
            if key=="feeds":
                self.run_feed(index)
            self.stage += len(installed)==len(self.layout[key])
            return True
        if self.stage==5:
            return False
        if self.stage==6 and self.stable<HOLD_SECONDS:
            self.message = "All five inputs must remain active for fifteen seconds."
            return False
        if self.stage==7:
            if not self.has_key:
                self.message = "Recover the central key from the archive keeper."
                return False
            self.put(cell,LIT)
        if self.stage==8:
            if key=="clear":
                self.cleared_landing.add(index)
                self.put(cell,None)
            else:
                self.marker = True
                self.put(cell,LIT)
            self.stage += self.marker and self.clear_arrival()
            return True
        if self.stage==9:
            if choice!="open" or not all(self.power) or not self.clear_arrival():
                self.message = "Use the confirmation button with all five feeds and the arrival zone clear."
                return False
            self.open_portal()
            self.finale = 0.
        self.stage += 1
        if self.stage==10:
            self.reconstruction.place_stock()
        return True


def sanctuary_architecture():
    blocks = {}
    for z in (5,45):
        for x in range(6,40):
            if x not in (19,20):
                for y in range(30,33+(x*7)%4):
                    blocks[x,y,z] = MASONRY if (x+y)%8 else MOSS
    for x,z in ((8,11),(31,11),(8,24),(31,24),(8,38),(36,40),(13,42),(25,42)):
        for y in range(30,40):
            blocks[x,y,z] = MASONRY
        blocks[x,40,z] = LIT
    return blocks
