"""Neighborhood crime, road patrols and incident response."""

from dataclasses import dataclass
from .routing import access, path_to, road_pose, service_tree, stops_for

POLICE_STATION = "police station"
SERVICED = {"home","shop"}
RANGE = 16
RESPONSE_WINDOW = 14.
CALL_THRESHOLD = 5


@dataclass
class Patrol:
    target: tuple
    path: tuple
    responding: bool
    distance: float = 0.
    waiting: float = 0.
    returning: bool = False


class PoliceService:
    def __init__(self,city,saved):
        self.risk = {(x,z):risk for x,z,risk in saved.get("risk",[])
                     if city.tiles.get((x,z)) in SERVICED}
        self.calls = {(x,z):age for x,z,age in saved.get("calls",[])
                      if city.tiles.get((x,z)) in SERVICED}
        self.closed = saved.get("closed",0)
        self.missed = saved.get("missed",0)
        self.stations = {}
        self.coverage = {}
        self.patrols = {}
        self.next_stop = {}
        self.reroute(city)

    def save(self):
        return dict(risk=[[x,z,risk] for (x,z),risk in sorted(self.risk.items())],
                    calls=[[x,z,age] for (x,z),age in sorted(self.calls.items())],
                    closed=self.closed,missed=self.missed)

    def set_risk(self,cell,value):
        if value>0:
            self.risk[cell] = min(10,value)
        else:
            self.risk.pop(cell,None)

    def reroute(self,city):
        self.stations.clear()
        self.coverage.clear()
        stops = stops_for(city,SERVICED)
        for cell,kind in sorted(city.tiles.items()):
            if kind!=POLICE_STATION or not city.power.powered(cell):
                continue
            previous,targets = service_tree(city,access(city,cell),stops,RANGE)
            if not previous:
                continue
            tour = sorted(targets,key=lambda target:(-targets[target][1],target))
            self.stations[cell] = previous,targets,tour
            for target,(_,distance) in targets.items():
                self.coverage[target] = min(distance,self.coverage.get(target,RANGE))
        self.risk = {cell:risk for cell,risk in self.risk.items() if city.tiles.get(cell) in SERVICED}
        self.calls = {cell:age for cell,age in self.calls.items() if city.tiles.get(cell) in SERVICED}
        self.next_stop = {cell:index for cell,index in self.next_stop.items() if cell in self.stations}
        self.patrols = {station:patrol for station,patrol in self.patrols.items()
                        if station in self.stations and patrol.target in self.stations[station][1]
                        and all(road in city.connected for road in patrol.path)}

    def monthly(self,city):
        candidates = []
        for cell,kind in city.tiles.items():
            if kind not in SERVICED:
                continue
            occupied = city.people.get(cell,0)>0 if kind=="home" else city.open_shop(cell)
            delta = -2 if cell in self.coverage or not occupied else 2
            self.set_risk(cell,self.risk.get(cell,0)+delta)
            if occupied and self.risk.get(cell,0)>=CALL_THRESHOLD and cell not in self.calls:
                candidates.append(cell)
        if candidates and len(self.calls)<3:
            target = min(candidates,key=lambda cell:(-self.risk[cell],cell))
            self.calls[target] = 0.

    def dispatch(self):
        assigned = {patrol.target for patrol in self.patrols.values()
                    if patrol.responding and not patrol.returning}
        for station,(previous,targets,tour) in self.stations.items():
            if station in self.patrols or not tour:
                continue
            available = (cell for cell in self.calls if cell in targets and cell not in assigned)
            target = min(available,key=lambda cell:(-self.calls[cell],targets[cell][1],cell),default=None)
            responding = target is not None
            if responding:
                assigned.add(target)
            else:
                index = self.next_stop.get(station,0)%len(tour)
                target = tour[index]
                self.next_stop[station] = index+1
            self.patrols[station] = Patrol(target,path_to(previous,targets[target][0]),responding)

    def advance(self,city,traffic,dt):
        changed = False
        self.dispatch()
        for station,patrol in list(self.patrols.items()):
            span = len(patrol.path)-1
            road = patrol.path[min(int(patrol.distance),span)]
            if patrol.distance<span:
                speed = 4.5 if patrol.responding else 3.2
                patrol.distance = min(span,patrol.distance+dt*speed/max(1.,traffic.load(city,road)))
            elif patrol.returning:
                del self.patrols[station]
            else:
                patrol.waiting += dt
                if patrol.waiting>=.8:
                    old_risk = self.risk.get(patrol.target,0)
                    if patrol.target in self.calls:
                        self.calls.pop(patrol.target)
                        self.closed += 1
                        self.set_risk(patrol.target,old_risk-4)
                        changed = True
                    elif old_risk:
                        self.set_risk(patrol.target,old_risk-1)
                        changed = True
                    patrol.path = patrol.path[::-1]
                    patrol.distance = 0.
                    patrol.returning = True
        for cell in list(self.calls):
            self.calls[cell] += dt
            if self.calls[cell]>=RESPONSE_WINDOW:
                self.calls.pop(cell)
                self.missed += 1
                self.set_risk(cell,self.risk.get(cell,0)+2)
                changed = True
        return changed

    def poses(self,city):
        for patrol in self.patrols.values():
            yield road_pose(city,patrol.path,patrol.distance)
