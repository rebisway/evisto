"""Persistent waste stock and road-based sorting center fleets."""

from dataclasses import dataclass
from .routing import access, path_to, road_pose, service_tree, stops_for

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
            elif kind=="shop" and city.open_shop(cell):
                amount = LOAD[kind]
            else:
                continue
            self.pending[cell] = self.pending.get(cell,0)+amount

    def reroute(self,city):
        # A breadth-first tree per center shares paths to all customers.
        self.centers.clear()
        self.routes.clear()
        self.reachable.clear()
        stops = stops_for(city,LOAD)
        for center,kind in sorted(city.tiles.items()):
            if kind!=CENTER or not city.power.powered(center):
                continue
            roots = tuple(access(city,center))
            if not roots:
                continue
            previous,targets = service_tree(city,roots,stops)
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
        self.trucks.append(Truck(center,target,path_to(self.centers[center],road)))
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
            yield road_pose(city,truck.path,truck.distance)
