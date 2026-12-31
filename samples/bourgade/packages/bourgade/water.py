"""Water distribution with electrically powered river intakes."""

from .utilities import OFFLINE, UtilityGrid

PUMP = "pumping station"
PIPE = "water pipe"
OUTPUT = 24
LOAD = {"home":2,"shop":3,"fire station":2,"hospital":3,"school":2,"factory":2,"community center":1}
CONDUCTORS = {"road",PIPE,PUMP}


class WaterGrid(UtilityGrid):
    def __init__(self):
        super().__init__(CONDUCTORS,LOAD)
        self.active_pumps = {}

    def rebuild(self,tiles,terrain,power):
        pumps = [cell for cell,kind in tiles.items() if kind==PUMP]
        self.active_pumps = {cell:OUTPUT for cell in pumps if power.powered(cell) and
                             any(terrain.water(n) for n in terrain.neighbors(cell))}
        super().rebuild(tiles,terrain.neighbors,self.active_pumps)
        for cell in pumps:
            if cell not in self.active_pumps:
                self.bands[cell] = OFFLINE
