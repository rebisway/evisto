import math
import random

from .biomes import HIGHLANDS, MEADOW, WOODLAND
from .terrain import FACES, SCALE, TRIS

GOAT, BOAR = 0, 1
SPECIES = ("Mountain goat", "Wild boar")
COAT, HOOF, HORN, BRISTLE, SNOUT, TUSK, EYE = range(14,21)
STEPS = ((1,0),(0,1),(-1,0),(0,-1))


class Animal:
    def __init__(self, species, cell, height, rng):
        self.species, self.rng = species, rng
        self.cell, self.height = cell, height
        self.position = (cell[0]+.5, float(height), cell[1]+.5)
        self.destination = None
        self.destination_height = height
        self.progress, self.gait = 0.0, rng.random()*math.tau
        self.heading = rng.random()*math.tau
        self.wait = rng.uniform(.25,1.3)

    def choose(self, world, player, reserved):
        x,z = self.cell
        px,_,pz = player
        shy = (x+.5-px)**2+(z+.5-pz)**2 < 2.4**2
        home = HIGHLANDS if self.species == GOAT else WOODLAND
        options = []
        for dx,dz in STEPS:
            cell = x+dx,z+dz
            if cell in reserved:
                continue
            height = world.walking_floor(*cell,self.height)
            if height is None:
                continue
            biome = world.biome_at(*cell)
            grade = abs(height-self.height)
            score = self.rng.random()+(biome == home)*.48
            score += grade*(.22 if self.species == GOAT else -.35)
            score += .22*(math.sin(self.heading)*dx+math.cos(self.heading)*dz)
            if shy:
                score += .7*((x+.5-px)*dx+(z+.5-pz)*dz)
            options.append((score,cell,height,math.atan2(dx,dz)))
        if not options:
            self.wait = .7
            return
        _, self.destination, self.destination_height, self.heading = max(options)
        self.progress = 0.0
        self.speed = (1.8 if self.species == GOAT else 1.45)*(1.55 if shy else 1.0)

    def advance(self, world, dt, player, reserved):
        if self.destination is None:
            floor = world.walking_floor(*self.cell,self.height)
            if floor is not None:
                self.height = floor
                self.position = (self.cell[0]+.5,float(floor),self.cell[1]+.5)
            self.wait -= dt
            if self.wait <= 0:
                self.choose(world,player,reserved)
            return
        floor = world.walking_floor(*self.destination,self.height)
        if floor != self.destination_height:
            self.destination = None
            self.position = (self.cell[0]+.5,float(self.height),self.cell[1]+.5)
            self.wait = .25
            return
        self.progress = min(1,self.progress+dt*self.speed)
        t = self.progress
        x,z = self.cell
        tx,tz = self.destination
        dy = self.destination_height-self.height
        # Clear an uphill lip before crossing its edge; fall after crossing a downhill lip.
        step = min(1,t*3) if dy > 0 else max(0,(t-.52)/.48)
        bump = (.10 if self.species == GOAT else .04)*math.sin(t*math.pi)
        self.position = (x+.5+(tx-x)*t,self.height+dy*step+bump,z+.5+(tz-z)*t)
        self.gait += dt*self.speed*8
        if t >= 1:
            self.position = (tx+.5,float(self.destination_height),tz+.5)
            self.cell, self.height = self.destination, self.destination_height
            self.destination = None
            self.wait = self.rng.uniform(.25,1.05) if self.rng.random() < .35 else .04

    def geometry(self, mesh, time):
        x,y,z = self.position
        forward_x,forward_z = math.sin(self.heading),math.cos(self.heading)

        def box(cx,cy,cz, w,h,d, material):
            vertices = []
            for a,b,c in ((0,0,0),(0,0,1),(0,1,0),(0,1,1),(1,0,0),(1,0,1),(1,1,0),(1,1,1)):
                side = cx+(a-.5)*w
                front = cz+(c-.5)*d
                vertices.append(((x+forward_z*side+forward_x*front)*SCALE,
                                 (y+cy+(b-.5)*h)*SCALE,
                                 (z-forward_x*side+forward_z*front)*SCALE,material,0.0))
            for _, corners in FACES:
                mesh.extend(vertices[corners[i][0]*4+corners[i][1]*2+corners[i][2]] for i in TRIS)

        moving = self.destination is not None
        for j,(side,front) in enumerate(((-1,-1),(1,-1),(-1,1),(1,1))):
            swing = math.sin(self.gait+math.pi*(j in (1,2))) if moving else 0
            if self.species == GOAT:
                box(side*.23,.32+max(0,swing)*.11,front*.37+swing*.14,.16,.60,.17,HOOF)
            else:
                box(side*.25,.23+max(0,swing)*.09,front*.39+swing*.13,.18,.42,.18,BRISTLE)
        if self.species == GOAT:
            box(0,.82,0,.68,.57,1.17,COAT)
            box(0,1.02,.51,.36,.53,.42,COAT)
            box(0,1.24,.75,.41,.38,.55,COAT)
            box(0,1.05,.94,.28,.18,.29,COAT)
            box(0,.91,.89,.13,.23,.14,HOOF)
            box(0,1.00,-.66,.19,.16,.24,COAT)
            for s in (-1,1):
                box(s*.25,1.29,.60,.23,.12,.19,HOOF)
                box(s*.13,1.49,.62,.12,.24,.14,HORN)
                box(s*.15,1.62,.55,.09,.13,.13,HORN)
                box(s*.206,1.29,.89,.028,.074,.073,EYE)
        else:
            rooting = (1+math.sin(time*5+self.gait))*.045 if not moving else 0
            box(0,.68,0,.74,.62,1.26,BRISTLE)
            box(0,.98,.17,.33,.15,.86,HOOF)
            box(0,.68-rooting,.65,.56,.45,.54,BRISTLE)
            box(0,.48-rooting,.93,.43,.26,.44,SNOUT)
            box(0,.49-rooting,1.14,.33,.21,.08,HOOF)
            box(0,.72,-.70,.12,.16,.22,BRISTLE)
            for s in (-1,1):
                box(s*.21,.98-rooting,.55,.16,.23,.15,BRISTLE)
                box(s*.23,.49-rooting,.97,.095,.21,.15,TUSK)
                box(s*.28,.77-rooting,.78,.026,.072,.077,EYE)


class Wildlife:
    def __init__(self, world, enabled=True):
        self.animals = []
        self.time = 0.0
        if not enabled:
            return
        rng = random.Random(world.seed ^ 0x7ab41)
        plans = ((BOAR,(15,21)),(GOAT,(23,23)),(GOAT,(29,20)),(GOAT,(29,29)),
                 (BOAR,(17,27)),(BOAR,(14,30)),(BOAR,(21,29)))
        for species,(cx,cz) in plans:
            nearby = [(x,z) for x in range(max(1,cx-3),min(world.width-1,cx+4))
                      for z in range(max(1,cz-3),min(world.length-1,cz+4))]
            nearby.sort(key=lambda p: ((p[0]-cx)**2+(p[1]-cz)**2,rng.random()))
            occupied = {a.cell for a in self.animals}
            for cell in nearby:
                height = world.walking_floor(*cell,world.height_at(*cell)+1)
                if height is not None and cell not in occupied:
                    self.animals.append(Animal(species,cell,height,rng))
                    break

    def update(self, world, dt, player):
        self.time += dt
        for animal in self.animals:
            taken = {cell for other in self.animals if other is not animal
                     for cell in (other.cell,other.destination) if cell is not None}
            animal.advance(world,dt,player,taken)

    def geometry(self):
        mesh = []
        for animal in self.animals:
            animal.geometry(mesh,self.time)
        return mesh

    def nearby(self, player, radius=7):
        x,_,z = player
        counts = [0,0]
        for animal in self.animals:
            ax,_,az = animal.position
            if (ax-x)**2+(az-z)**2 <= radius**2:
                counts[animal.species] += 1
        return counts
