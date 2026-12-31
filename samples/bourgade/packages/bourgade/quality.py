"""Residential quality of life from local amenities and municipal services."""

from .routing import access, service_tree, stops_for

COMMUNITY = "community center"
PARK_RADIUS = 3
PARK_OFFSETS = tuple((dx,dz) for dx in range(-PARK_RADIUS,PARK_RADIUS+1)
                     for dz in range(-PARK_RADIUS,PARK_RADIUS+1)
                     if abs(dx)+abs(dz)<=PARK_RADIUS)


class Quality:
    def __init__(self,city):
        self.parks = set()
        self.centers = set()
        self.recreation = set()
        self.reroute(city)

    def reroute(self,city):
        self.parks = {(x+dx,z+dz) for (x,z),kind in city.tiles.items() if kind=="park"
                      for dx,dz in PARK_OFFSETS if city.tiles.get((x+dx,z+dz))=="home"}
        self.centers = {cell for cell,kind in city.tiles.items() if kind==COMMUNITY and city.service_ready(cell)}
        self.recreation.clear()
        stops = stops_for(city,{"home"})
        for center in self.centers:
            _,homes = service_tree(city,access(city,center),stops,8)
            self.recreation.update(homes)

    def score(self,city,home):
        value = (42+18*int(city.service_ready(home))+12*int(home in self.parks)
                 +12*int(home in self.recreation)+6*int(home in city.health.coverage)
                 +6*int(city.education.growth_bonus(home)==2)+4*int(home in city.fire.coverage)
                 +4*int(home in city.police.coverage)-4*city.sewage.level(home)
                 -city.police.risk.get(home,0)//2-8*int(home in city.fire.fires))
        return min(100,max(0,value))

    def average(self,city):
        population = city.population
        return sum(count*self.score(city,home) for home,count in city.people.items() if count)//max(1,population)
