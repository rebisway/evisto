"""Conservative monthly planning for the optional automatic mayor."""

from .freight import FACTORY
from .quality import COMMUNITY
from .sewage import TREATMENT
from .water import PUMP
from .fire import STATION
from .police import POLICE_STATION
from .health import HOSPITAL

RESERVE = 125


def manage(city):
    # Keep manual construction available. Automation never demolishes or borrows.
    city.tax = 20 if city.cash<600 else 14 if city.cash<1200 else 9
    terrain = city.terrain
    origin_x,origin_z = terrain.start
    neighbors = {cell for road in city.connected for cell in terrain.neighbors(road)
                 if terrain.contains(cell) and cell not in city.tiles and cell not in city.rail.tracks}
    frontier = sorted(neighbors,key=lambda cell:(abs(cell[1]-origin_z),abs(cell[0]-origin_x),cell))
    lots = [cell for cell in frontier if not terrain.water(cell) and city.connected_to_road(cell)]

    def place(kind,candidates):
        for cell in candidates:
            price = city.check(cell,kind)
            if isinstance(price,int) and city.cash-price>=RESERVE:
                city.build(cell,kind)
                return kind
        return None

    if city.power.capacity-city.power.demand<6:
        return place("thermal plant",lots) or place("road",frontier)
    if not city.crossed:
        east = sorted((cell for cell in frontier if cell[0]>origin_x and abs(cell[1]-origin_z)<=3),
                      key=lambda cell:(-cell[0],abs(cell[1]-origin_z),cell))
        return place("road",east) or place("road",frontier)
    if city.water.capacity-city.water.demand<3:
        banks = (cell for cell in lots if any(terrain.water(n) for n in terrain.neighbors(cell)))
        approach = (road for road in frontier if not terrain.water(road) and
                    any(cell in neighbors and not terrain.water(cell) and
                        any(terrain.water(n) for n in terrain.neighbors(cell)) for cell in terrain.neighbors(road)))
        return place(PUMP,banks) or place("road",approach) or place("road",frontier)
    if city.sewage.demand+4>city.sewage.capacity:
        return place(TREATMENT,lots) or place("road",frontier)
    buildings = city.tiles.values()
    for population,kind in ((12,STATION),(24,POLICE_STATION),(35,HOSPITAL)):
        if city.population>=population and kind not in buildings:
            return place(kind,lots) or place("road",frontier)
    if sum(kind=="shop" for kind in buildings)*80<min(city.goal,city.population+40):
        return place("shop",lots) or place("road",frontier)
    if FACTORY not in buildings and city.cash>850 and city.population>=80:
        return place(FACTORY,lots)
    homes = [cell for cell,kind in city.tiles.items() if kind=="home"]
    bank = min((-1,1),key=lambda side:sum(terrain.bank(cell)==side for cell in homes))
    if len(homes)*40<city.goal or not any(terrain.bank(cell)==bank for cell in homes):
        favored = sorted(lots,key=lambda cell:terrain.bank(cell)!=bank)
        return place("home",favored) or place("road",frontier)
    if COMMUNITY not in buildings and city.cash>850 and city.population>=city.goal//2:
        return place(COMMUNITY,lots)
    return None
