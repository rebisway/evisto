"""Scheduled bus corridors, walking catchments and commuter mode choice."""

from collections import defaultdict
from dataclasses import dataclass
from .routing import access, path_to, road_pose, service_tree, stops_for

STOP = "bus stop"
LINE_COST = 65
LINE_UPKEEP = 6
CAPACITY = 120
BUS_LOAD = 4
WALK = 3


@dataclass
class Bus:
    distance: float = 0.
    dwell: float = .65


@dataclass
class Corridor:
    path: tuple
    loop: tuple
    stops: set
    boarding: set
    walking: dict
    buses: tuple


class Transit:
    def __init__(self,city,saved):
        self.lines = [tuple(sorted((tuple(a),tuple(b)))) for a,b in saved.get("lines",[])
                      if city.tiles.get(tuple(a))==STOP and city.tiles.get(tuple(b))==STOP and a!=b]
        self.corridors = {}
        self.stop_options = {}
        self.remaining = {}
        self.riders = {}
        self.reroute(city)

    def save(self):
        return dict(lines=self.lines)

    def connect(self,city,a,b):
        key = tuple(sorted((a,b)))
        if a==b:
            return "different terminus"
        if any(city.tiles.get(cell)!=STOP for cell in key):
            return "needs stops"
        if key in self.lines:
            return "line exists"
        if city.cash<LINE_COST:
            return "funds"
        if not self.path(city,key,stops_for(city,{STOP})):
            return "no bus road"
        city.cash -= LINE_COST
        city.revision += 1
        self.lines.append(key)
        self.reroute(city)
        return LINE_COST

    def remove(self,city,key):
        self.lines.remove(key)
        city.revision += 1
        self.reroute(city)

    @staticmethod
    def path(city,key,stop_roads):
        start,end = key
        previous,ends = service_tree(city,access(city,start),stop_roads)
        if end in ends:
            route = path_to(previous,ends[end][0])
            if len(route)>1:
                return route
        return ()

    def reroute(self,city):
        stops = stops_for(city,{STOP})
        buildings = stops_for(city,{"home","shop"})
        self.lines = [key for key in self.lines if all(city.tiles.get(cell)==STOP for cell in key)]
        previous = self.corridors
        self.corridors = {}
        options = defaultdict(list)
        catchments = {}
        for key in self.lines:
            route = self.path(city,key,stops)
            if not route:
                continue
            walking = defaultdict(list)
            served = set()
            boarding = set()
            for index,road in enumerate(route):
                for stop in stops[road]:
                    if stop in served:
                        continue
                    served.add(stop)
                    boarding.add(road)
                    options[stop].append(key)
                    if stop not in catchments:
                        _,catchments[stop] = service_tree(city,access(city,stop),buildings,WALK)
                    for cell,(_,distance) in catchments[stop].items():
                        walking[cell].append((index,distance))
            old = previous.get(key)
            buses = old.buses if old and old.path==route else (Bus(),Bus(len(route)-1))
            self.corridors[key] = Corridor(route,route+route[-2::-1],served,boarding,walking,buses)
        self.stop_options = dict(options)
        self.reset_ridership()

    def reset_ridership(self):
        self.remaining = dict.fromkeys(self.corridors,CAPACITY)
        self.riders = dict.fromkeys(self.corridors,0)

    def board(self,home,work,count):
        if not count:
            return 0
        choices = []
        for key,corridor in self.corridors.items():
            origin = corridor.walking.get(home,())
            destination = corridor.walking.get(work,())
            walk = min((a_walk+b_walk for a,a_walk in origin for b,b_walk in destination if a!=b),
                       default=None)
            if walk is not None and self.remaining[key]:
                choices.append((walk,key))
        boarded = 0
        for _,key in sorted(choices):
            passengers = min(count-boarded,self.remaining[key])
            self.remaining[key] -= passengers
            self.riders[key] += passengers
            boarded += passengers
            if boarded==count:
                break
        return boarded

    def advance(self,city,traffic,dt):
        for corridor in self.corridors.values():
            path = corridor.loop
            for bus in corridor.buses:
                if bus.dwell>0.:
                    bus.dwell = max(0.,bus.dwell-dt)
                    continue
                index = int(bus.distance)
                pressure = max(1.,traffic.load(city,path[index]))
                proposed = bus.distance+dt*2.7/pressure
                if proposed>=index+1:
                    at = (index+1)%(len(path)-1)
                    bus.distance = float(at)
                    if path[at] in corridor.boarding:
                        bus.dwell = .65
                else:
                    bus.distance = proposed

    def poses(self,city):
        for corridor in self.corridors.values():
            for bus in corridor.buses:
                yield road_pose(city,corridor.loop,bus.distance)
