"""Wastewater treatment and local pollution from untreated discharges."""

from collections import defaultdict
from .utilities import UtilityGrid

SEWER = "sewer"
TREATMENT = "treatment plant"
OUTPUT = 32
LOAD = {"home":2,"shop":3}
CONDUCTORS = {"road",SEWER,TREATMENT}
RADIUS = 2
OFFSETS = tuple((dx,dz,RADIUS+1-abs(dx)-abs(dz))
                for dx in range(-RADIUS,RADIUS+1) for dz in range(-RADIUS,RADIUS+1)
                if abs(dx)+abs(dz)<=RADIUS)


class SewageGrid(UtilityGrid):
    def __init__(self):
        super().__init__(CONDUCTORS,LOAD)
        self.active_plants = {}
        self.pollution = {}

    def rebuild(self,tiles,terrain,power,water):
        self.active_plants = {cell:OUTPUT for cell,kind in tiles.items()
                              if kind==TREATMENT and power.powered(cell)}
        super().rebuild(tiles,terrain.neighbors,self.active_plants,water.served)

        # Untreated buildings discharge locally. Nearby discharges add together.
        pollution = defaultdict(int)
        for cell,kind in tiles.items():
            if kind not in LOAD or not water.served(cell) or self.served(cell):
                continue
            x,z = cell
            for dx,dz,weight in OFFSETS:
                target = (x+dx,z+dz)
                if terrain.contains(target):
                    pollution[target] += LOAD[kind]*weight
        self.pollution = dict(pollution)

    def level(self,cell):
        amount = self.pollution.get(cell,0)
        return 3 if amount>=12 else 2 if amount>=6 else int(amount>0)

    def growth_penalty(self,cell):
        return (0,2,4,8)[self.level(cell)]
