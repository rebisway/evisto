"""Persistent waste stock and road-based sorting center fleets."""

from collections import defaultdict, deque
from dataclasses import dataclass
import math

CENTER = "sorting center"
TRUCKS_PER_CENTER = 2
TRUCK_CAPACITY = 8
LOAD = {"home":1,"shop":2}


@dataclass
class Truck:
    center: tuple
    target: tuple
    path: tuple
    distance: float = 0.
    cargo: int = 0
    returning: bool = False


class WasteCollection:
    def __init__(self,city,saved):
        self.pending = {tuple(cell):amount for *cell,amount in saved.get("pending",[])
                        if city.tiles.get(tuple(cell)) in LOAD and amount>0}
        self.sorted = saved.get("sorted",0)
        self.centers = {}
        self.routes = {}
        self.reachable = set()
        self.trucks = []
        if "pending" not in saved:
            self.generate(city)
        self.reroute(city)

    def save(self):
        # Return cargo in transit to its origin in the snapshot. Trucks start
        # new trips after loading, without dropping or double-counting waste.
        pending = self.pending.copy()
        for truck in self.trucks:
            if truck.cargo:
                pending[truck.target] = pending.get(truck.target,0)+truck.cargo
        return dict(pending=[[x,z,amount] for (x,z),amount in sorted(pending.items())],
                    sorted=self.sorted)

    def generate(self,city):
        for cell,kind in city.tiles.items():
            if kind=="home" and city.people.get(cell,0):
                amount = (city.people[cell]+19)//20
            elif kind=="shop" and city.service_ready(cell):
                amount = LOAD[kind]
            else:
                continue
            self.pending[cell] = self.pending.get(cell,0)+amount

    def access(self,city,cell):
        return (road for road in city.terrain.neighbors(cell)
                if road in city.connected and not city.terrain.water(road))

    def reroute(self,city):
        # A breadth-first tree per center shares paths to all customers.
        self.centers.clear()
        self.routes.clear()
        self.reachable.clear()
        stops = defaultdict(list)
        for cell,kind in sorted(city.tiles.items()):
            if kind in LOAD:
                for road in self.access(city,cell):
                    stops[road].append(cell)
        for center,kind in sorted(city.tiles.items()):
            if kind!=CENTER or not city.power.powered(center):
                continue
            roots = dict.fromkeys(self.access(city,center))
            if not roots:
                continue
            previous = {road:(None,0) for road in roots}
            queue = deque(roots)
            targets = {}
            while queue:
                road = queue.popleft()
                depth = previous[road][1]
                for target in stops[road]:
                    targets.setdefault(target,(road,depth))
                for other in city.terrain.neighbors(road):
                    if other in city.connected and other not in previous:
                        previous[other] = road,depth+1
                        queue.append(other)
            self.centers[center] = previous
            self.routes[center] = targets
            self.reachable.update(targets)

        self.pending = {cell:amount for cell,amount in self.pending.items()
                        if city.tiles.get(cell) in LOAD}
        surviving = []
        for truck in self.trucks:
            if (truck.target in self.routes.get(truck.center,{})
                    and all(tile in city.connected for tile in truck.path)):
                surviving.append(truck)
            elif truck.cargo and city.tiles.get(truck.target) in LOAD:
                self.pending[truck.target] = self.pending.get(truck.target,0)+truck.cargo
        self.trucks = surviving

    def dispatch(self,center,assigned):
        targets = self.routes[center]
        target = min((cell for cell in self.pending if cell in targets and cell not in assigned),
                     key=lambda cell:(-self.pending[cell],targets[cell][1],cell),default=None)
        if target is None:
            return
        road,_ = targets[target]
        previous = self.centers[center]
        path = [road]
        while previous[path[-1]][0] is not None:
            path.append(previous[path[-1]][0])
        self.trucks.append(Truck(center,target,tuple(reversed(path))))
        assigned.add(target)

    def advance(self,city,traffic,dt):
        sorted_before = self.sorted
        active = []
        for truck in self.trucks:
            # Road length in tiles. A same-stop trip still takes loading time.
            span = max(.5,len(truck.path)-1)
            road = truck.path[min(int(truck.distance),len(truck.path)-1)]
            truck.distance += dt*4/max(1.,traffic.load(city,road))
            if truck.distance<span:
                active.append(truck)
            elif truck.returning:
                self.sorted += truck.cargo
            else:
                stock = self.pending.get(truck.target,0)
                truck.cargo = min(TRUCK_CAPACITY,stock)
                if stock>truck.cargo:
                    self.pending[truck.target] = stock-truck.cargo
                else:
                    self.pending.pop(truck.target,None)
                truck.path = truck.path[::-1]
                truck.distance = 0.
                truck.returning = True
                active.append(truck)
        self.trucks = active
        assigned = {truck.target for truck in active if not truck.returning}
        for center in self.centers:
            free = TRUCKS_PER_CENTER-sum(truck.center==center for truck in active)
            if free and not any(truck.center==center and not truck.returning and truck.distance<.36
                                for truck in active):
                self.dispatch(center,assigned)
        return self.sorted!=sorted_before

    def poses(self,city):
        for truck in self.trucks:
            if len(truck.path)==1:
                x,z = truck.path[0]
                yield x+.64,.047,z+.50,0.
                continue
            index = min(int(truck.distance),len(truck.path)-2)
            progress = min(1.,truck.distance-index)
            a,b = truck.path[index:index+2]
            dx,dz = b[0]-a[0],b[1]-a[1]
            y0 = .116 if city.terrain.water(a) else .045
            y1 = .116 if city.terrain.water(b) else .045
            yield (a[0]+.5+dx*progress+dz*.15,y0+(y1-y0)*progress,
                   a[1]+.5+dz*progress-dx*.15,math.atan2(dx,dz))
