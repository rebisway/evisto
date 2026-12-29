"""Archive playback, prototype assembly and portal calibration."""

from .i18n import tr
from .puzzles import Tune
from .valley_decor import MASONRY, MOSS
from .world import ACTIVE, COPPER, LIT, PLANK, STONE, World

DECK = 29
CAPSULES = ("Water","Sky","Mine","City","Departure")
ORDER = (3,2,0,1,4)
SIGNAL = (0,2,1,2,0)         # notes of the return signal, from low to high
PARTS = ("Ring","Emitter A","Emitter B","Receiver")
RECORDS = (
    "Water: reservoirs fed the builders' city and its growing districts.",
    "Sky: the high observatories watched for a route away from the valley.",
    "Mine: the underground city dug for crystals to power the network.",
    "City: the builders settled here and mapped the valley.",
    "Departure: the builders chose to leave before the disaster reached the valley.",
)
GOALS = (
    "Unlock the archive entrance with the island module",
    "Collect five memory capsules in the marked rooms",
    "Restore the projector with a lens and crystal",
    "Project the five memories in the order of their notches",
    "Read the recovered builders' register",
    "Recover three portal plans in the laboratory",
    "Assemble the ring, the two emitters and the receiver",
    "Play the return signal again on the prototype",
    "Set the portal to the correct return mode",
    "Wake the keeper and recover the central key",
    "Central key recovered | Sanctuary plans recorded",
)


class Archives(World):
    def __init__(self,data,saved):
        super().__init__(data)
        state = saved.get("archives",{})
        self.layout = data["archive"]
        self.stage = state.get("stage",0)
        self.capsules = set(state.get("capsules",[]))
        self.optics = state.get("optics",0)
        self.order = list(state.get("order",[]))
        self.plans = set(state.get("plans",[]))
        self.parts = state.get("parts",0)
        self.melody = Tune(3)
        self.mode = state.get("mode",0)
        self.has_module = False
        self.message = ""
        for cell,material in list(self.blocks.items()):
            x,y,z = cell
            self.blocks.pop(cell)
            self.blocks[x,y+DECK,z] = material
            if (x*7+z*13)%5:
                self.blocks[x,y+DECK-1,z] = STONE
        for key in ("projector","register","prototype","calibration","return_mode","sentinel"):
            self.put(self.layout[key],ACTIVE)
        for key in ("capsules","plans"):
            for index,cell in enumerate(self.layout[key]):
                if index not in getattr(self,key):
                    self.put(cell,LIT)
        if self.stage==0:
            for x in (19,20):
                for y in (30,31):
                    self.put((x,y,5),PLANK)
        if self.stage>=4:
            self.light_projection()
        for part in range(self.parts):
            self.install(part)
        if self.stage>=8:
            self.light_portal()
        if self.stage>=10:
            self.open_pass()
        else:
            for x in (19,20):
                for y in (30,31):
                    self.put((x,y,41),PLANK)

    def save(self):
        return dict(stage=self.stage,capsules=sorted(self.capsules),optics=self.optics,order=self.order[:],
                    plans=sorted(self.plans),parts=self.parts,mode=self.mode)

    def put(self,cell,material):
        x,y,z = cell
        if material is None:
            self.blocks.pop((x,y,z),None)
        else:
            self.blocks[x,y,z] = material
        self.mark_dirty(x,z)

    def open_pass(self):
        for x in (19,20):
            for y in (30,31):
                self.put((x,y,41),None)
        self.put(self.layout["sentinel"],LIT)

    def light_projection(self):
        self.put(self.layout["projector"],LIT)
        for x,z in ((16,18),(17,18),(18,18),(20,18),(21,18),(22,18)):
            self.put((x,DECK,z),LIT)

    def install(self,part):
        if part==0:
            for x in range(16,25):
                for y in range(30,38):
                    r = (x-20)**2+(y-34)**2
                    if 12<=r<=19:
                        self.put((x,y,36),COPPER)
        else:
            for y in (30,31,32):
                self.put(((16,24,20)[part-1],y,34 if part<3 else 37),MASONRY)

    def light_portal(self):
        self.put(self.layout["calibration"],LIT)
        for x in (18,19,21,22):
            self.put((x,34,36),LIT)

    def status(self):
        if self.stage==1:
            return tr('Collect the memory capsules: {0}/5', len(self.capsules))
        if self.stage==2:
            return tr('Restore projector optics: {0}/2', self.optics)
        if self.stage==5:
            return tr('Recover the laboratory plans: {0}/3', len(self.plans))
        if self.stage==6:
            return tr('Install prototype parts: {0}/4', self.parts)
        return GOALS[self.stage]

    @staticmethod
    def distance_sq(position,cell):
        return (position[0]-cell[0]-.5)**2+(position[2]-cell[2]-.5)**2

    def available(self):
        if self.stage in (1,5):
            key = "capsules" if self.stage==1 else "plans"
            return [(cell,key,index) for index,cell in enumerate(self.layout[key])
                    if index not in getattr(self,key)]
        key = {0:"gate",2:"projector",3:"projector",4:"register",6:"prototype",7:"calibration",
               8:"return_mode",9:"sentinel"}.get(self.stage)
        return [(self.layout[key],key,0)] if key else []

    def next_action(self,position):
        return min(self.available(),key=lambda entry:self.distance_sq(position,entry[0]),default=None)

    def panel(self,position):
        if self.stage==3 and self.distance_sq(position,self.layout["projector"])<=4:
            return "projection"
        if self.stage==4 and self.distance_sq(position,self.layout["projector"])<=4:
            return "playback"
        target = self.next_action(position)
        if target and self.distance_sq(position,target[0])<=4:
            if target[1] in ("calibration","return_mode"):
                return target[1]
        return None

    def queue_capsule(self,position,index):
        if self.panel(position)!="projection" or index not in self.capsules or index in self.order:
            return False
        self.order.append(index)
        self.message = ""
        return True

    def clear_order(self,position):
        if self.panel(position)!="projection" or not self.order:
            return False
        self.order.clear()
        self.message = ""
        return True

    def set_control(self,position,index):
        panel = self.panel(position)
        if panel=="calibration" and 0<=index<3 and not self.melody.playing:
            self.message = ""
            result = self.melody.strike(SIGNAL,index)
            if result is False:
                self.message = "Wrong note. Listen to the signal again."
            elif result:
                self.light_portal()
                self.stage += 1
            return bool(result)
        elif panel=="return_mode" and index in (0,1):
            self.mode = index
        else:
            return False
        self.message = ""
        return True

    def tick(self,dt):
        self.melody.tick(dt)

    def interact(self,position,choice=None):
        target = self.next_action(position)
        if target is None or self.distance_sq(position,target[0])>4:
            return False
        cell,key,index = target
        self.message = ""
        if key=="gate":
            if not self.has_module:
                self.message = "Recover the archive module from the island sanctuary."
                return False
            for x in (19,20):
                for y in (30,31):
                    self.put((x,y,5),None)
        elif key in ("capsules","plans"):
            collected = getattr(self,key)
            collected.add(index)
            self.put(cell,None)
            self.message = tr('{0} capsule recovered.', CAPSULES[index]) if key=="capsules" else "Portal plan recovered."
            self.stage += len(collected)==len(self.layout[key])
            return True
        elif key=="projector":
            if self.stage==2:
                self.optics += 1
                self.stage += self.optics==2
                return True
            if tuple(self.order)!=ORDER:
                self.message = "The memories do not follow each other. Look at the notches in the capsule rooms."
                return False
            self.light_projection()
            self.message = "Playback recovered. The builders prepared their departure."
        elif key=="register":
            self.message = "The builders left deliberately to escape the approaching catastrophe."
        elif key=="prototype":
            self.install(self.parts)
            self.message = tr('{0} installed.', PARTS[self.parts])
            self.parts += 1
            self.stage += self.parts==4
            return True
        elif key=="calibration":
            if not self.melody.playing:
                self.melody.play(SIGNAL)
            return False
        elif key=="return_mode" and self.mode!=1:
            self.message = "Observe returns images only."
            return False
        elif key=="sentinel":
            self.open_pass()
            self.message = "Keeper: carry this central key to the sanctuary."
        self.stage += 1
        return True


def archive_architecture():
    blocks = {}
    for z in (5,26,41):
        gaps = (19,20) if z==5 else (12,13,19,20,28,29)
        for x in range(5,37):
            for y in range(30,35+(x*3+z)%4):
                if x not in gaps or y>=33:
                    blocks[x,y,z] = MASONRY if (x+y)%11 else MOSS
    for x,z in ((7,9),(11,9),(28,9),(32,9),(6,20),(10,20),(29,20),(33,20),
                (15,17),(24,17),(15,21),(24,21),(8,31),(33,31),(16,38),(25,38)):
        for y in range(30,37):
            blocks[x,y,z] = MASONRY
        blocks[x,37,z] = LIT
    for z in range(6,42):
        for x in (5,36):
            if z%9 not in (0,1):
                for y in range(30,34+z%4):
                    blocks[x,y,z] = MOSS if (z+y)%9==0 else MASONRY
    return blocks
