"""Inventory, construction and quest rules for the opening valley."""

from .i18n import tr
from .recipes import awakening_recipe
from .shelter import Shelter
from .world import ACTIVE, COPPER, IRON, LIT, PLANK, STATION, World


SUPPLY_MATERIAL = {"wood": PLANK, "flint": IRON, "coal": COPPER}
CORNER_POSTS = tuple((x, z) for x in (0, 3) for z in (0, 3))
FLOOR = tuple((x, z) for z in range(4) for x in range(4))
PLAN = (FLOOR, CORNER_POSTS, FLOOR, ((1, 2),))
PARCHMENT_CELL = (15,1,7)
# Altar puzzle: (symbol, notches) carved on each waystone. The disks must show the
# symbols in the order of the notches.
MARKS = ((1, 2), (0, 1), (2, 3))
SOLUTION = [symbol for symbol, _ in sorted(MARKS, key=lambda mark: mark[1])]


class Awakening(World):
    def __init__(self, data, saved):
        progress = saved.get("survival", {})
        super().__init__(data, step=progress.get("step", 0))
        self.inventory = dict(progress.get("inventory", {}))
        self.collected = set(progress.get("collected", []))
        self.built = [set(map(tuple, cells)) for cells in progress.get("built", [[], [], [], []])]
        self.supplies = data["survival"]["supplies"]
        self.site = data["survival"]["site"]
        self.markers = data["survival"]["markers"]
        self.read_markers = set(progress.get("markers", []))
        self.message = ""
        self.disks = list(progress.get("disks", [2, 0, 1]))
        self.parchment = progress.get("parchment", self.step>0)
        for index, supply in enumerate(self.supplies):
            if index not in self.collected:
                self.set_block(tuple(supply["cell"]), SUPPLY_MATERIAL[supply["item"]])
        for index, cell in enumerate(self.markers):
            self.set_block(tuple(cell), LIT if index in self.read_markers else STATION)
        pieces = progress.get("shelter", [])
        # Checkpoints older than the free-form shelter list the pieces of a fixed plan.
        for layer, cells in enumerate(self.built):
            for coordinate in cells:
                pieces = pieces+self.install_piece(layer, coordinate)
        self.shelter = Shelter(self, pieces)
        if self.step >= 5:
            self.set_block(tuple(self.steps[4]["cell"]), LIT)
        if self.step >= 6:
            self.set_block(tuple(self.steps[5]["cell"]), LIT)
        if self.step >= len(self.steps):
            self.open_gate()

    def save(self):
        return dict(step=self.step, inventory=self.inventory.copy(), collected=sorted(self.collected),
                    markers=sorted(self.read_markers),
                    parchment=self.parchment, shelter=self.shelter.save(), disks=self.disks[:])

    def set_block(self, cell, material):
        self.blocks[cell] = material
        self.mark_dirty(cell[0], cell[2])

    def remove_block(self, cell):
        self.blocks.pop(cell, None)
        self.mark_dirty(cell[0], cell[2])

    def open_gate(self):
        self.remove_block(tuple(self.steps[-1]["cell"]))

    def add(self, item, amount=1):
        self.inventory[item] = self.inventory.get(item, 0) + amount

    def pay(self, **cost):
        if any(self.inventory.get(item, 0) < amount for item, amount in cost.items()):
            return False
        for item, amount in cost.items():
            self.inventory[item] -= amount
        return True

    @staticmethod
    def in_reach(position, cell):
        return (position[0]-cell[0]-.5)**2 + (position[2]-cell[2]-.5)**2 <= 4

    def supplies_needed(self):
        if self.step in (1, 2):
            return ("wood", "flint")
        if self.step>=3 and self.step!=5 and self.inventory.get("axe",0):
            return ("wood",)
        if self.step == 5 and not self.inventory.get("torches", 0):
            return ("coal",)
        return ()

    def target(self, position):
        if self.step == 1:
            wanted = tuple(item for item, amount in (("wood", 12), ("flint", 2))
                           if self.inventory.get(item, 0) < amount)
        elif self.step == 5 and self.inventory.get("coal", 0) < 4:
            wanted = self.supplies_needed()
        else:
            wanted = ()
        targets = [supply["cell"] for index, supply in enumerate(self.supplies)
                   if index not in self.collected and supply["item"] in wanted]
        if self.step == 6:
            targets = [cell for index, cell in enumerate(self.markers)
                       if index not in self.read_markers]
        return min(targets, key=lambda cell: (position[0]-cell[0]-.5)**2 +
                   (position[2]-cell[2]-.5)**2, default=self.steps[self.step]["cell"])

    def harvest(self, position):
        wanted = self.supplies_needed()
        candidates = [
            (index, supply) for index, supply in enumerate(self.supplies)
            if index not in self.collected and supply["item"] in wanted
            and self.in_reach(position, supply["cell"])
        ]
        if not candidates:
            return False
        index, supply = min(candidates, key=lambda pair:
                            (position[0]-pair[1]["cell"][0]-.5)**2 +
                            (position[2]-pair[1]["cell"][2]-.5)**2)
        self.collected.add(index)
        if self.step == 3:
            self.add("planks", 4)
        else:
            self.add(supply["item"])
        self.remove_block(tuple(supply["cell"]))
        self.harvest_action = "axe" if supply["item"]=="wood" else "hand"
        self.message = "Four planks sawn." if self.step == 3 else tr("Gathered {0}",supply["item"])
        if self.step == 1 and self.inventory.get("wood", 0) >= 12 and self.inventory.get("flint", 0) >= 2:
            super().advance_station(self.steps[1]["cell"], None)
        return True

    def install_piece(self, layer, coordinate):
        """Pieces of the former fixed plan: floor, posts, roof, bed."""
        x, z = (base + offset for base, offset in zip(self.site, coordinate))
        if layer == 0:
            self.set_block((x, 0, z), PLANK)
            return []
        return [[x, y, z, "bed" if layer == 3 else "plank"] for y in ((1, 2), (3,), (1,))[layer-1]]

    def complete_shelter(self):
        self.message = ""
        super().advance_station(self.steps[3]["cell"], None)

    def current_recipe(self):
        return awakening_recipe(self.step,self.inventory)

    def recipe_in_reach(self,position):
        return self.station_in_reach(position)

    def turn_disk(self, position, index):
        """Show the next symbol on one altar disk; the altar opens on the right order."""
        if self.step != 7 or not self.station_in_reach(position):
            return False
        self.disks[index] = (self.disks[index]+1) % 3
        if self.disks == SOLUTION:
            World.advance_station(self, position, None)
        return True

    def interact(self, position, choice=None):
        self.message = ""
        if not self.parchment and self.in_reach(position,PARCHMENT_CELL):
            self.parchment = True
            return True
        if self.harvest(position):
            return True
        if self.step == 6:
            for index, cell in enumerate(self.markers):
                if index not in self.read_markers and self.in_reach(position, cell):
                    self.read_markers.add(index)
                    self.set_block(tuple(cell), LIT)
                    if len(self.read_markers) == len(self.markers):
                        super().advance_station(self.steps[6]["cell"], None)
                    return True
            return False
        if self.step in (1, 3, 7) or not self.station_in_reach(position):
            return False
        recipe = self.current_recipe()
        if self.step == 2:
            logs = self.inventory.get("wood", 0)
            if not self.pay(**dict(recipe.costs)):
                return False
            self.add("axe")
            self.add("planks", (logs-1)*4)
        elif self.step == 4:
            if not self.pay(**dict(recipe.costs)):
                return False
        elif self.step == 5:
            if not self.inventory.get("torches", 0):
                if not self.pay(**dict(recipe.costs)):
                    self.message = "Gather four coal pieces near the cave"
                    return False
                self.add(recipe.item,recipe.count)
                self.message = "Four torches crafted. Interact again to place one."
                return True
            self.pay(torches=1)
            self.harvest_action = "torch"
        elif self.step == 9 and not self.pay(tablet=1):
            return False
        previous = self.step
        if not super().interact(position, choice):
            return False
        if previous == 0:
            self.add("canteen")
        elif previous in (4, 5):
            self.set_block(tuple(self.steps[previous]["cell"]), LIT)
        elif previous == 8:
            self.add("tablet")
        elif previous == 9:
            self.open_gate()
        return True
