"""Route commuters over the road graph and animate representative vehicles."""

from collections import Counter, defaultdict, deque
from dataclasses import dataclass
import math

from .city import SHOP_JOBS
from .transit import BUS_LOAD

VEHICLE_LIMIT = 140
BRIDGE_CAPACITY = 70
ROAD_CAPACITY = 150


@dataclass
class Vehicle:
    path: tuple
    delay: float
    index: int = 0
    progress: float = 0.


class Traffic:
    def __init__(self):
        self.vehicles = []
        self.demand = Counter()
        self.waiting = Counter()
        self.signature = None
        self.commuters = 0
        self.bus_commuters = 0
        self.rail_commuters = 0

    @staticmethod
    def portals(city,cell):
        return [road for road in city.terrain.neighbors(cell)
                if road in city.connected and not city.terrain.water(road)]

    def routes(self,city):
        # One breadth-first walk per populated home finds nearby workplaces.
        # Reserve jobs as commuters are assigned so a shop cannot overfill.
        jobs = {cell:SHOP_JOBS for cell,kind in city.tiles.items()
                if kind=="shop" and city.open_shop(cell)}
        shops = defaultdict(list)
        for cell in sorted(jobs):
            for road in self.portals(city,cell):
                shops[road].append(cell)
        for home,count in sorted(city.people.items()):
            if count<=0:
                continue
            entrances = self.portals(city,home)
            previous = dict.fromkeys(entrances)
            queue = deque(entrances)
            while queue and count:
                road = queue.popleft()
                for shop in shops.get(road,()):
                    passengers = min(count,jobs[shop])
                    if not passengers:
                        continue
                    jobs[shop] -= passengers
                    count -= passengers
                    path = [road]
                    while previous[path[-1]] is not None:
                        path.append(previous[path[-1]])
                    yield home,shop,tuple(reversed(path)),passengers
                    if not count:
                        break
                for next_road in city.terrain.neighbors(road):
                    if next_road in city.connected and next_road not in previous:
                        previous[next_road] = road
                        queue.append(next_road)

    def sync(self,city):
        if self.signature==(city.revision,city.month):
            return
        self.signature = (city.revision,city.month)
        self.demand.clear()
        self.waiting.clear()
        self.commuters = 0
        self.bus_commuters = 0
        self.rail_commuters = 0
        city.transit.reset_ridership()
        city.rail.reset_ridership()
        # Keep phases of routes that survived a city update. Roads removed or
        # disconnected immediately remove the affected vehicle routes.
        previous = defaultdict(deque)
        for vehicle in self.vehicles:
            previous[min(vehicle.path,vehicle.path[::-1])].append(vehicle)
        self.vehicles = []
        totals = Counter()
        for home,shop,path,passengers in self.routes(city):
            self.commuters += passengers
            rail_riders = city.rail.board(home,shop,passengers)
            bus_riders = city.transit.board(home,shop,passengers-rail_riders)
            self.rail_commuters += rail_riders
            self.bus_commuters += bus_riders
            drivers = passengers-bus_riders-rail_riders
            if drivers:
                self.demand.update({tile:drivers for tile in path})
                if len(path)>1:
                    totals[min(path,path[::-1])] += drivers
        for corridor in city.transit.corridors.values():
            self.demand.update({tile:BUS_LOAD for tile in corridor.path})
        for path,passengers in sorted(totals.items(),key=lambda item:(-item[1],item[0])):
            count = min(VEHICLE_LIMIT-len(self.vehicles),max(1,math.ceil(passengers/10)))
            for index in range(count):
                self.vehicles.append(previous[path].popleft() if previous[path]
                                     else Vehicle(path,index*.29+(len(self.vehicles)%9)*.15))
            if len(self.vehicles)>=VEHICLE_LIMIT:
                break

    def load(self,city,tile):
        capacity = BRIDGE_CAPACITY if city.terrain.water(tile) else ROAD_CAPACITY
        return self.road_demand(city,tile)/capacity

    def road_demand(self,city,tile):
        return self.demand[tile]+city.freight.road_load[tile]

    def band(self,city,tile):
        load = self.load(city,tile)
        return 2 if load>=1 or self.waiting[tile]>=2 else 1 if load>=.55 or self.waiting[tile] else 0

    def advance(self,city,dt):
        self.waiting.clear()
        # Separate opposing lanes. Follow the leading car on the same
        # directed segment and wait at a junction when its next lane is full.
        lanes = defaultdict(list)
        for car in self.vehicles:
            if car.delay<=0:
                a,b = car.path[car.index:car.index+2]
                lanes[a,b].append(car.progress)
        for car in sorted(self.vehicles,key=lambda v:v.progress,reverse=True):
            a,b = car.path[car.index:car.index+2]
            lane = lanes[a,b]
            if car.delay>0:
                car.delay = max(0,car.delay-dt)
                if not car.delay:
                    if any(progress<.23 for progress in lane):
                        car.delay = .12
                        self.waiting[a] += 1
                    else:
                        lane.append(car.progress)
                continue
            lane.remove(car.progress)
            pressure = max(self.load(city,a),self.load(city,b))
            proposed = car.progress+dt*2.35/max(1.,pressure)
            ahead = min((value for value in lane if value>=car.progress),default=2.)
            proposed = min(proposed,ahead-.23)
            if proposed>=1 and car.index+2<len(car.path):
                following = lanes[b,car.path[car.index+2]]
                if any(value<.23 for value in following):
                    proposed = .98
                else:
                    car.index += 1
                    car.progress = 0.
                    following.append(0.)
                    continue
            if proposed>=1:
                car.path = car.path[::-1]
                car.index = 0
                car.progress = 0.
                car.delay = .55
                continue
            if proposed<=car.progress+.001:
                self.waiting[a] += 1
            car.progress = max(car.progress,proposed)
            lane.append(car.progress)

    def poses(self,city):
        for car in self.vehicles:
            if car.delay>0:
                continue
            a,b = car.path[car.index:car.index+2]
            dx,dz = b[0]-a[0],b[1]-a[1]
            progress = car.progress
            y0 = .116 if city.terrain.water(a) else .045
            y1 = .116 if city.terrain.water(b) else .045
            yield (a[0]+.5+dx*progress+dz*.15,
                   y0+(y1-y0)*progress,
                   a[1]+.5+dz*progress-dx*.15,
                   math.atan2(dx,dz))
