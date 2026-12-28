"""Builders, plan exchange and district reconstruction after the Return."""

from .i18n import tr
from .valley_decor import MASONRY, MOSS
from .world import COPPER, LIT, PLANK


PROJECTS = (
    ("Mara","Craft Quarter","Workshop plan",2,(13,30,9),(5,7),3),
    ("Ilan","Garden Quarter","Garden plan",3,(27,30,10),(30,7),3),
    ("Sera","Library Quarter","Library plan",4,(12,30,28),(6,28),4),
)
SALVAGE = ((5,30,15),(9,30,15),(31,30,15),(34,30,18),(36,30,22),
           (7,30,24),(7,30,33),(34,30,28))
DIALOGUE = (
    "I can trade the workshop plan for two salvage. Start with the workshop floor.",
    "Bring three salvage for the garden plan. Leave the central path open.",
    "The library plan costs four salvage. Its new shelves will hold the archive records.",
)


class Reconstruction:
    def __init__(self,world,saved):
        self.world = world
        self.salvage = saved.get("salvage",0)
        self.collected = set(saved.get("collected",[]))
        self.plans = set(saved.get("plans",[]))
        self.rows = [set(items) for items in saved.get("rows",[[],[],[]])]
        self.message = ""
        if world.stage==10:
            self.place_stock()
            for project,rows in enumerate(self.rows):
                for row in rows:
                    self.build_row(project,row)
                if self.complete(project):
                    self.finish(project)

    def save(self):
        return dict(salvage=self.salvage,collected=sorted(self.collected),
                    plans=sorted(self.plans),rows=[sorted(rows) for rows in self.rows])

    def place_stock(self):
        for i,cell in enumerate(SALVAGE):
            if i not in self.collected:
                self.world.put(cell,COPPER)

    def complete(self,index):
        return len(self.rows[index])==PROJECTS[index][6]

    def panel(self,position):
        if self.world.stage!=10:
            return None
        for index, project in enumerate(PROJECTS):
            _,_,_,_,builder,(x,z),depth = project
            if self.world.distance_sq(position,builder)<=5:
                return "builder",index
            center = (x+2,30,z+depth-1)
            if index in self.plans and self.world.distance_sq(position,center)<=9:
                return "site",index
        return None

    def nearby_salvage(self,position):
        near = [(self.world.distance_sq(position,cell),i) for i,cell in enumerate(SALVAGE) if i not in self.collected]
        if near:
            distance,index = min(near)
            if distance<=4:
                return index
        return None

    def interact(self,position):
        index = self.nearby_salvage(position)
        if index is None:
            return False
        self.collected.add(index)
        self.salvage += 3
        self.world.put(SALVAGE[index],None)
        self.message = "Recovered three salvage."
        return True

    def trade(self,position,index):
        if self.panel(position)!=("builder",index) or index in self.plans:
            return False
        _,_,plan,cost,*_ = PROJECTS[index]
        if self.salvage<cost:
            self.message = tr('Need {0} salvage to trade for the {1}.', cost, plan.lower())
            return False
        self.salvage -= cost
        self.plans.add(index)
        self.message = tr('{0} received. Go to the marked foundation.', plan)
        return True

    def build(self,position,index,row):
        if (self.panel(position)!=("site",index) or self.salvage<1
                or row in self.rows[index] or not 0<=row<PROJECTS[index][6]):
            return False
        self.salvage -= 1
        self.rows[index].add(row)
        self.build_row(index,row)
        if self.complete(index):
            self.finish(index)
            self.message = tr('{0} rebuilt.', PROJECTS[index][1])
        return True

    def build_row(self,index,row):
        _,_,_,_,_,(x,z),_ = PROJECTS[index]
        for dx in range(5):
            self.world.put((x+dx,29,z+row),PLANK if index!=1 else MOSS)
            if dx in (0,4):
                self.world.put((x+dx,30,z+row),MASONRY if index!=1 else MOSS)

    def finish(self,index):
        _,_,_,_,_,(x,z),depth = PROJECTS[index]
        for dz in range(depth):
            if index!=1:
                for dx in range(5):
                    self.world.put((x+dx,33+(dx in (1,2,3)),z+dz),PLANK)
                    if dx in (0,4):
                        self.world.put((x+dx,31,z+dz),MASONRY)
            else:
                self.world.put((x+1,30,z+dz),MOSS)
                if dz%2==0:
                    self.world.put((x+3,31,z+dz),LIT)
        self.world.put((x+2,32,z),LIT)
