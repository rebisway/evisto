"""Sparse electrical grid and deterministic allocation per connected circuit."""

from .utilities import UtilityGrid

OUTPUT = {"solar plant":12,"thermal plant":36}
LOAD = {"home":1,"pumping station":2,"shop":3,"treatment plant":4,"sorting center":3,
        "fire station":3,"police station":3,"hospital":4,"school":2,"factory":3,
        "rail station":2,"community center":2}
CONDUCTORS = {"road","power line",*OUTPUT}


class PowerGrid(UtilityGrid):
    def __init__(self):
        super().__init__(CONDUCTORS,LOAD)

    def rebuild(self,tiles,neighbors):
        sources = {cell:OUTPUT[kind] for cell,kind in tiles.items() if kind in OUTPUT}
        super().rebuild(tiles,neighbors,sources)

    def powered(self,cell):
        return self.served(cell)
