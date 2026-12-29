import json
import math
from pathlib import Path

CHUNK = 8
AIR, GRASS, STONE, PLANK, WATER, COPPER, IRON, STATION, ACTIVE, LIT = range(10)
# Plants drawn over the grass; they are not blocks.
TUFT, FLOWER = 20, 21
STATION_MATERIALS = {"copper": COPPER, "iron": IRON, "station": STATION}
FACES = (
    ((1,0,0), ((1,0,0),(1,1,0),(1,1,1),(1,0,1))),
    ((-1,0,0), ((0,0,1),(0,1,1),(0,1,0),(0,0,0))),
    ((0,1,0), ((0,1,1),(1,1,1),(1,1,0),(0,1,0))),
    ((0,-1,0), ((0,0,0),(1,0,0),(1,0,1),(0,0,1))),
    ((0,0,1), ((0,0,1),(1,0,1),(1,1,1),(0,1,1))),
    ((0,0,-1), ((1,0,0),(0,0,0),(0,1,0),(1,1,0))),
)


def load_scenario(name):
    root = Path(__file__).resolve().parents[2] / "assets" / "scenarios"
    with (root / (name+".json")).open(encoding="utf-8") as file:
        data = json.load(file)
    if data["format"] != 1 or not data["rows"] or not data["rows"][0]:
        raise ValueError("Invalid scenario format.")
    width = len(data["rows"][0])
    if any(len(row)!=width or set(row)-set(".gs") for row in data["rows"]):
        raise ValueError("The map must be rectangular and use only ., g and s.")
    return data


class World:
    def __init__(self, data, spans=0, cleared=0, step=0):
        self.data = data
        self.blocks = {}
        self.spans = max(0,min(int(spans),len(data["bridge"])))
        self.rubble = [tuple(cell) for cell in data.get("rubble", [])]
        self.cleared = max(0, min(int(cleared), len(self.rubble)))
        for z,row in enumerate(data["rows"]):
            for x,ch in enumerate(row):
                if ch != ".":
                    self.blocks[x,0,z] = GRASS if ch == "g" else STONE
                if ch == "s":
                    self.blocks[x,1,z] = STONE
        for cell in self.rubble[self.cleared:]:
            self.blocks[cell] = STONE
        for cell in data["bridge"][:self.spans]:
            self.blocks[tuple(cell)] = PLANK
        self.steps = data.get("steps", [])
        self.step = max(0, min(int(step), len(self.steps)))
        for index, station in enumerate(self.steps):
            self.blocks[tuple(station["cell"])] = (
                ACTIVE if index == self.step else STATION_MATERIALS[station["material"]]
            )
        if self.steps and self.step == len(self.steps):
            self.blocks[tuple(self.steps[-1]["cell"])] = LIT
        self.dirty = {self.chunk(x,z) for x,_,z in self.blocks}

    @staticmethod
    def chunk(x,z):
        return x//CHUNK,z//CHUNK

    def interact(self, position, choice=None):
        if self.steps:
            return self.advance_station(position, choice)
        if self.cleared == len(self.rubble):
            return self.place_span(position)
        x, y, z = self.rubble[self.cleared]
        if math.hypot(position[0]-x-.5, position[2]-z-.5) > 2:
            return False
        del self.blocks[x,y,z]
        self.cleared += 1
        self.mark_dirty(x, z)
        return True

    def current_station(self):
        return self.steps[self.step] if self.step < len(self.steps) else None

    def station_in_reach(self, position):
        station = self.current_station()
        if station is None:
            return False
        x, _, z = station["cell"]
        return math.hypot(position[0]-x-.5, position[2]-z-.5) <= 2

    def dial(self, position):
        """Controls of the mechanism in reach, as (title, button labels), or None."""
        return None

    def turn_dial(self, position, index):
        """Use one control of the mechanism in reach."""
        return False

    def advance_station(self, position, choice):
        station = self.current_station()
        if not self.station_in_reach(position) or station.get("answer") != choice:
            return False
        x, y, z = station["cell"]
        self.step += 1
        if self.step < len(self.steps):
            self.blocks[x,y,z] = STATION_MATERIALS[station["material"]]
            self.mark_dirty(x, z)
            nx, ny, nz = self.steps[self.step]["cell"]
            self.blocks[nx,ny,nz] = ACTIVE
            self.mark_dirty(nx, nz)
        else:
            self.blocks[x,y,z] = LIT
            self.mark_dirty(x, z)
        return True

    def mark_dirty(self, x, z):
        self.dirty.update(self.chunk(x+dx,z+dz) for dx,dz in ((0,0),(1,0),(-1,0),(0,1),(0,-1)))

    def place_span(self, position):
        if self.spans == len(self.data["bridge"]):
            return False
        x,y,z = self.data["bridge"][self.spans]
        if math.hypot(position[0]-x-.5,position[2]-z-.5)>3:
            return False
        self.blocks[x,y,z] = PLANK
        self.spans += 1
        self.mark_dirty(x, z)
        return True

    def can_walk(self,x,z):
        for a in range(math.floor(x-.22), math.floor(x+.22)+1):
            for b in range(math.floor(z-.22), math.floor(z+.22)+1):
                if (a,0,b) not in self.blocks or (a,1,b) in self.blocks:
                    return False
        return True
