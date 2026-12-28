import math
import random

from .terrain import (World, clamp, MIN_SIDE, MAX_SIDE, MIN_HEIGHT, MAX_HEIGHT, EMPTY, GRASS, EARTH, STONE,
                      LOG, PLANK, ORE, WATER, SAND, BEDROCK, HOTBAR, CREATIVE_BAR, NAMES, SAVE)
from .wildlife import Wildlife
from .avatar import Avatar
from .watchtower import BRIDGE, LENS, PLAQUE, TRIM, Watchtower
from .chart import Chart

def new_seed():
    return random.getrandbits(30)

class Game:
    def __init__(self, saved=None, size=(MIN_SIDE,MIN_SIDE,MIN_HEIGHT), creative=False, tower=False):
        saved = saved if isinstance(saved,dict) and saved.get("version") == 1 else {}
        if saved:
            size = saved.get("size",MIN_SIDE)
            size = [size,size] if isinstance(size,int) else list(size)
            size.append(saved.get("height",MIN_HEIGHT))
        size = [int(clamp(v,low,high)) for v,low,high in
                zip(size,(MIN_SIDE,MIN_SIDE,MIN_HEIGHT),(MAX_SIDE,MAX_SIDE,MAX_HEIGHT))]
        self.challenge = Watchtower(saved.get("watchtower")) if (("watchtower" in saved) if saved else tower) else None
        if self.challenge:
            size = (MIN_SIDE,MIN_SIDE,MIN_HEIGHT)
        self.creative = (bool(saved.get("creative")) if saved else creative) and self.challenge is None
        self.world = World(int(saved["seed"]) if "seed" in saved else new_seed(),
                           saved.get("generation",1) if saved else 2,
                           *size,flat=self.creative,tower=self.challenge is not None)
        self.palette = CREATIVE_BAR if self.unlimited else HOTBAR
        self.new_world = 2 if self.challenge else int(self.creative)
        self.new_size = [str(v) for v in size]   # typed in the new world screen
        self.field = 0
        self.fly = self.creative
        self.third_person = False
        self.avatar = Avatar()
        self.music = True
        self.glide = 0.0                  # blocks still to walk for the mouse wheel
        self.counts = {m:0 for m in self.palette}
        self.slot, self.pickaxe, self.placed = 0, self.creative, 0
        self.mode, self.recipe = "play", 0
        self.previous = set()
        self.swung = -10.0                 # time of the last stroke
        self.mouse_held = [False,False]
        self.captured = False
        self.time = self.last_save = None
        self.changed = False
        self.notice = "Select a block and build. T toggles flight." if self.creative else "Aim at the tree and harvest timber."
        self.notice_until = 5
        if self.challenge:
            self.slot = self.palette.index(PLANK)
            self.counts[PLANK] = len(BRIDGE)
            self.notice = "Follow the sandy path to the ravine."
        self.spawn()
        if saved:
            self.restore(saved)
        if self.challenge and self.challenge.pending:
            self.challenge.start_finale(self)
        elif self.challenge and not saved:
            self.mode = "journal"
        self.chart = Chart(self.world,saved.get("chart"))
        self.chart.reveal(self.pos[0],self.pos[2])
        self.wildlife = Wildlife(self.world,enabled=not self.creative and self.challenge is None)

    def spawn(self):
        self.pos = [18.5,8.0+self.world.depth,16.5]
        self.yaw, self.pitch, self.vy = 0.0, -.06, 0.0
        self.grounded = True

    def restore(self, saved):
        for i, material in saved.get("blocks", []):
            if 0 <= i < self.world.width*self.world.length*self.world.height and 0 <= material <= BEDROCK and i % self.world.height:
                column, y = divmod(i,self.world.height)
                x,z = divmod(column,self.world.length)
                self.world.set_edit(x,y,z,material)
        for m,value in zip(self.palette,saved.get("stock",[])):
            self.counts[m] = max(0,int(value))
        self.slot = int(clamp(saved.get("slot",0),0,len(self.palette)-1))
        self.pickaxe = self.creative or bool(saved.get("pickaxe"))
        self.placed = int(saved.get("placed",0))
        pos = saved.get("position",self.pos)
        self.fly = bool(saved.get("fly",self.creative)) and (self.challenge is None or self.challenge.lit)
        self.third_person = bool(saved.get("third_person",False))
        if len(pos) == 3 and (self.fly or not self.collides(pos)):
            self.pos = list(pos)
        self.yaw = float(saved.get("yaw",self.yaw))
        self.pitch = clamp(float(saved.get("pitch",self.pitch)),-1.47,1.47)
        self.notice = "Expedition resumed."

    def snapshot(self):
        state = {"version":1,"size":[self.world.width,self.world.length],"height":self.world.height,"fly":self.fly,"seed":self.world.seed,"generation":self.world.generation,
                "blocks":[list(pair) for pair in sorted(self.world.edits.items())],
                "creative":self.creative,"third_person":self.third_person,
                "stock":[self.counts[m] for m in self.palette],"slot":self.slot,
                "pickaxe":self.pickaxe,"placed":self.placed,"position":list(self.pos),
                "yaw":self.yaw,"pitch":self.pitch,"chart":self.chart.snapshot()}
        if self.challenge:
            state["watchtower"] = self.challenge.snapshot()
        return state

    def save(self, ui, now):
        ui.data[SAVE] = self.snapshot()
        self.last_save, self.changed = now, False

    def say(self, text):
        self.notice, self.notice_until = text, (self.time or 0)+3.8

    @property
    def unlimited(self):
        return self.creative or bool(self.challenge and self.challenge.lit)

    def unlock_building(self):
        self.palette = CREATIVE_BAR
        for material in self.palette:
            self.counts.setdefault(material,0)

    def eye(self):
        x,y,z = self.pos
        return x,y+1.56,z

    def facing(self):
        c = math.cos(self.pitch)
        return math.sin(self.yaw)*c, math.sin(self.pitch), math.cos(self.yaw)*c

    def collides(self, pos):
        x,y,z = pos
        if not (.30 <= x <= self.world.width-.30 and .01 <= y < self.world.height+5 and .30 <= z <= self.world.length-.30):
            return True
        for a in range(math.floor(x-.27),math.floor(x+.27)+1):
            for b in range(math.floor(y+.001),math.floor(y+1.82)+1):
                for c in range(math.floor(z-.27),math.floor(z+.27)+1):
                    if self.world.block(a,b,c) not in (EMPTY,WATER):
                        return True
        return False

    def move(self, side, forward, jump, fast, dt):
        speed = (6 if fast else 4.25)
        wet = self.world.block(*(math.floor(v) for v in self.pos)) == WATER
        speed *= .57 if wet else 1
        norm = max(1,math.hypot(side,forward))
        dx = (math.sin(self.yaw)*forward+math.cos(self.yaw)*side)*speed*dt/norm
        dz = (math.cos(self.yaw)*forward-math.sin(self.yaw)*side)*speed*dt/norm
        if jump and (self.grounded or wet):
            self.vy = 7.0 if not wet else 3.3
            self.grounded = False
        self.vy = max(-10,self.vy-19*dt)
        for axis, delta in ((0,dx),(2,dz),(1,self.vy*dt)):
            candidate = self.pos[:]
            candidate[axis] += delta
            if not self.collides(candidate):
                self.pos = candidate
                if axis == 1:
                    self.grounded = False
            elif axis == 1:
                self.grounded = self.vy < 0
                self.vy = 0

    def soar(self, side, forward, rise, fast, dt):
        """Flight goes through the blocks: it is there to look at the scene."""
        speed = (30 if fast else 11)*dt/max(1,math.hypot(side,forward))
        x,y,z = self.pos
        x += (math.sin(self.yaw)*forward+math.cos(self.yaw)*side)*speed
        z += (math.cos(self.yaw)*forward-math.sin(self.yaw)*side)*speed
        self.pos = [clamp(x,.3,self.world.width-.3), clamp(y+rise*9*dt,1,self.world.height+16),
                    clamp(z,.3,self.world.length-.3)]

    def toggle_flight(self):
        if self.challenge and not self.challenge.lit:
            self.say("Use the bridge to cross the ravine.")
            return
        self.fly = not self.fly
        self.vy = 0
        if not self.fly:
            self.pos[1] = min(self.pos[1],self.world.height+4)
            while self.collides(self.pos) and self.pos[1] < self.world.height+4:
                self.pos[1] = math.floor(self.pos[1])+1.01
        self.say("Flight: Space up, E down, T to land." if self.fly else "Walking.")

    def target(self):
        return self.trace()[0]

    def trace(self):
        origin, direction = self.eye(), self.facing()
        cell = [math.floor(v) for v in origin]
        signs = [1 if v>0 else -1 for v in direction]
        strides = [1/abs(v) if abs(v)>1e-8 else 1e9 for v in direction]
        edge = [(cell[i]+(signs[i]>0)-origin[i])/direction[i]
                if abs(direction[i])>1e-8 else 1e9 for i in range(3)]
        distance, previous = 0, None
        while distance < 5.6:
            material = self.world.block(*cell)
            if material not in (EMPTY,WATER):
                return (tuple(cell), previous, material), max(.18,distance)
            previous = tuple(cell)
            axis = min(range(3),key=edge.__getitem__)
            distance = edge[axis]
            edge[axis] += strides[axis]
            cell[axis] += signs[axis]
        return (None,None,EMPTY), 12.0

    def mine(self, hit):
        self.swung = self.time or 0.0
        cell, previous, material = hit
        if self.challenge:
            if not self.challenge.lit and (cell not in BRIDGE or material != PLANK):
                self.say("Harvesting is limited to bridge planks during this scenario.")
                return False
            if self.challenge.lit and (cell in BRIDGE or material in (PLAQUE,TRIM,LENS)):
                self.say("The restored landmark is protected.")
                return False
        if cell is None or material == BEDROCK:
            self.say("Aim at a harvestable block.")
            return False
        if material == ORE and not self.pickaxe:
            self.say("Copper needs a stone pickaxe.")
            return False
        item = EARTH if material in (GRASS,SAND) else material
        if not self.unlimited:
            self.counts[item] += 1
        self.world.change(*cell,EMPTY)
        self.say(("Removed " if self.unlimited else "+1 ")+NAMES[item])
        return True

    def build(self, hit):
        cell = hit[1]
        item = self.palette[self.slot]
        if self.challenge and not self.challenge.lit and not self.challenge.can_build(self.world,cell,item):
            self.say("Fill the missing bridge spans in order with planks.")
            return False
        if not self.unlimited and not self.counts[item]:
            self.say("No "+NAMES[item].lower()+" selected in stock.")
            return False
        if cell is None or not self.world.inside(*cell) or self.world.block(*cell) not in (EMPTY,WATER):
            self.say("Aim at the face where you want to build.")
            return False
        old = self.world.block(*cell)
        self.world.change(*cell,item)
        if not self.fly and self.collides(self.pos):
            self.world.change(*cell,old)
            self.say("Step back before placing this block.")
            return False
        if not self.unlimited:
            self.counts[item] -= 1
        self.placed += 1
        self.say("Placed "+NAMES[item].lower())
        return True

    def craft(self, recipe):
        if recipe == 0 and self.counts[LOG] >= 1:
            self.counts[LOG] -= 1
            self.counts[PLANK] += 4
            self.slot = 1
            self.say("Crafted four planks.")
            return True
        if recipe == 1 and not self.pickaxe and self.counts[PLANK] >= 2 and self.counts[STONE] >= 3:
            self.counts[PLANK] -= 2
            self.counts[STONE] -= 3
            self.pickaxe = True
            self.say("Stone pickaxe ready. Copper can now be mined.")
            return True
        self.say("Pickaxe already equipped." if recipe == 1 and self.pickaxe else "Gather the recipe materials first.")
        return False
