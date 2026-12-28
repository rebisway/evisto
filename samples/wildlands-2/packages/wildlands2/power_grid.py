"""Build and commission the plateau relay network."""

from .i18n import tr
from .valley_decor import MASONRY, MOSS
from .world import ACTIVE, COPPER, LIT, PLANK, World

FREQUENCIES = (2,4,6)
CIRCUIT = [True,False,True]
HOLD_SECONDS = 10


class PowerGrid(World):
    def __init__(self,data,saved):
        super().__init__(data)
        state = saved.get("power_grid",{})
        self.layout = data["grid"]
        self.surveyed = set(state.get("surveyed",[]))
        self.wire = state.get("wire",0)
        self.generator = state.get("generator",False)
        self.connected = list(state.get("connected",[0]*5))
        self.frequencies = list(state.get("frequencies",[0]*3))
        self.regulator = state.get("regulator",False)
        self.pylon = state.get("pylon",False)
        self.switches = list(state.get("switches",[False]*3))
        self.online = state.get("online",False)
        self.stable = 0.
        self.has_plans = False
        self.message = ""
        for key in ("workbench","generator","pylon","distribution"):
            self.put(self.layout[key],ACTIVE)
        for route,count in zip(self.layout["routes"],self.connected):
            for cell in route[:count]:
                self.put(cell,COPPER)
        if self.pylon:
            self.raise_pylon()
        self.refresh()
        self.paint_exit()

    def save(self):
        return dict(surveyed=sorted(self.surveyed),wire=self.wire,generator=self.generator,
                    connected=self.connected[:],frequencies=self.frequencies[:],regulator=self.regulator,
                    pylon=self.pylon,switches=self.switches[:],online=self.online)

    def put(self,cell,material):
        x,y,z = cell
        if self.blocks.get((x,y,z))!=material:
            self.blocks[x,y,z] = material
            self.mark_dirty(x,z)

    def linked(self,index):
        return self.connected[index]==len(self.layout["routes"][index])

    def signals(self):
        ready = [self.frequencies[i]==FREQUENCIES[i] for i in range(3)]
        ready.extend((self.regulator,self.pylon and self.switches==CIRCUIT))
        return [self.generator and self.linked(i) and state
                and (i!=4 or self.linked(3) and self.regulator) for i,state in enumerate(ready)]

    def refresh(self):
        flags = self.signals()
        for index,(cell,on) in enumerate(zip(self.layout["relays"],flags)):
            self.put(cell,LIT if on else ACTIVE)
            x,_,z = cell
            self.put((x,4,z),LIT if on else COPPER)
            for route_cell in self.layout["routes"][index][:self.connected[index]]:
                self.put(route_cell,LIT if on else COPPER)
        self.put(self.layout["generator"],LIT if self.generator else ACTIVE)
        self.put(self.layout["distribution"],LIT if self.online else ACTIVE)
        if not all(flags):
            self.stable = 0.

    def raise_pylon(self):
        x,_,z = self.layout["pylon"]
        for y in range(1,7):
            self.put((x,y,z),MASONRY if y<6 else LIT)

    def paint_exit(self):
        for x in (19,20):
            cell = (x,1,33)
            if self.online:
                self.blocks.pop(cell,None)
                self.mark_dirty(x,33)
            else:
                self.put(cell,PLANK)

    def tick(self,dt):
        self.stable = min(HOLD_SECONDS,self.stable+dt) if all(self.signals()) else 0.

    @staticmethod
    def distance_sq(position,cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def available(self):
        layout = self.layout
        if self.online:
            return []
        if not self.has_plans:
            return [(layout["workbench"],"plans",0)]
        if len(self.surveyed)<5:
            return [(cell,"survey",i) for i,cell in enumerate(layout["relays"]) if i not in self.surveyed]
        if not self.generator:
            return [(layout["workbench"] if not self.wire else layout["generator"],
                     "wire" if not self.wire else "generator",0)]
        actions = []
        for i,route in enumerate(layout["routes"]):
            if i==4 and not self.pylon:
                continue
            if not self.linked(i):
                actions.append((route[self.connected[i]],"segment",i))
            elif i<3 and self.frequencies[i]!=FREQUENCIES[i]:
                actions.append((layout["relays"][i],"frequency",i))
            elif i==3 and not self.regulator:
                actions.append((layout["relays"][i],"regulator",i))
            elif i==4 and self.switches!=CIRCUIT:
                actions.append((layout["relays"][i],"switches",i))
        if self.regulator and not self.pylon:
            actions.append((layout["pylon"],"pylon",0))
        if all(self.signals()):
            actions.append((layout["distribution"],"distribution",0))
        return actions

    def next_action(self,position):
        return min(self.available(),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def panel(self,position):
        for i,cell in enumerate(self.layout["relays"]):
            if not self.linked(i) or self.distance_sq(position,cell)>4:
                continue
            if i<3 or i==4 and self.pylon:
                return i
        return None

    def tune(self,position,control):
        index = self.panel(position)
        if index is None or self.online:
            return False
        if index==4 and control in (0,1,2):
            self.switches[control] = not self.switches[control]
        elif index<3 and control in (-1,1):
            self.frequencies[index] = (self.frequencies[index]+control)%9
        else:
            return False
        self.refresh()
        return True

    def interact(self,position,choice=None):
        target = self.next_action(position)
        if target is None or self.distance_sq(position,target[0])>4:
            return False
        cell,key,index = target
        self.message = ""
        if key=="plans":
            self.message = "Relight the underground city to recover the relay plans."
            return False
        if key=="survey":
            self.surveyed.add(index)
        elif key=="wire":
            self.wire = sum(map(len,self.layout["routes"]))
            self.message = "Fabricated 24 conductors from the workshop's copper and crystal stocks."
        elif key=="generator":
            self.generator = True
            self.message = "Both generator coils fitted."
        elif key=="segment":
            if not self.wire:
                return False
            self.wire -= 1
            self.connected[index] += 1
        elif key=="regulator":
            self.regulator = True
            self.message = "Regulator core and both capacitors fitted."
        elif key=="pylon":
            self.pylon = True
            self.raise_pylon()
        elif key=="distribution":
            if self.stable<HOLD_SECONDS:
                self.message = "All five lamps must stay green for ten seconds."
                return False
            self.online = True
            self.paint_exit()
        else:
            return False
        self.refresh()
        return True

    def status(self):
        if self.online:
            return "Distribution online | Follow the rear road to the island lift"
        if not self.has_plans:
            return "Recover the relay plans from the underground city"
        if len(self.surveyed)<5:
            return tr('Survey relay foundations {0}/5', len(self.surveyed))
        if not self.generator:
            return "Fabricate the conductors" if not self.wire else "Fit both generator coils"
        live = sum(self.signals())
        if live==5:
            return tr('Five signals green | {0:.1f}/{1} s | Distribution switch', self.stable, HOLD_SECONDS)
        return tr('Lay and configure relays | Conductors {0} | Signals {1}/5', self.wire, live)


def plateau_architecture(relays):
    blocks = {}
    for x,_,z in relays:
        for dy in (2,3):
            blocks[x,dy,z] = MASONRY
        for dx in (-1,1):
            blocks[x+dx,4,z] = PLANK
        blocks[x,5,z] = COPPER
    for z in (4,30):
        for x in range(7,28):
            if x not in (15,16,19,20):
                for y in range(1,2+(x*7+z)%3):
                    blocks[x,y,z] = MOSS if y==1 else MASONRY
    for x,z in ((7,19),(23,11),(22,28),(12,26)):
        for y in range(1,7):
            blocks[x,y,z] = MASONRY
    return blocks
