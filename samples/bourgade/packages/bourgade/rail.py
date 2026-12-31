"""Rail infrastructure, passenger allocation and freight corridor lookup."""

from collections import deque
from dataclasses import dataclass
import math
from .routing import access, path_to, service_tree, stops_for

TRACK = "rail track"
STATION = "rail station"
LINE_COST = 95
LINE_UPKEEP = 8
TRACK_UPKEEP = 1
PASSENGERS = 220
CARGO = 12
WALK = 5


@dataclass
class RailLine:
    path: tuple
    catchments: tuple
    distance: float = 0.
    direction: int = 1
    dwell: float = .7


def elevation(city,cell):
    return .17 if city.terrain.water(cell) or city.tiles.get(cell)=="road" else .09


def train_pose(city,path,distance,direction=1):
    index = min(int(distance),len(path)-2)
    fraction = distance-index
    a,b = path[index:index+2]
    dx,dz = b[0]-a[0],b[1]-a[1]
    y = elevation(city,a)*(1.-fraction)+elevation(city,b)*fraction
    return (a[0]+.5+dx*fraction,y,a[1]+.5+dz*fraction,math.atan2(dx*direction,dz*direction))


class Rail:
    def __init__(self,city,saved):
        self.tracks = {tuple(cell) for cell in saved.get("tracks",[]) if city.terrain.contains(cell)}
        self.lines = [tuple(sorted(map(tuple,pair))) for pair in saved.get("lines",[])]
        self.routes = {}
        self.riders = {}
        self.remaining = {}
        self.reroute(city)

    def save(self):
        return dict(tracks=sorted(self.tracks),lines=self.lines)

    def route(self,city,a,b):
        if not all(city.connected_to_road(cell) and city.power.powered(cell) for cell in (a,b)):
            return ()
        roots = self.tracks.intersection(city.terrain.neighbors(a))
        ends = self.tracks.intersection(city.terrain.neighbors(b))
        previous = {cell:(None,0) for cell in sorted(roots)}
        queue = deque(previous)
        while queue:
            cell = queue.popleft()
            if cell in ends and previous[cell][1]>0:
                return path_to(previous,cell)
            for other in city.terrain.neighbors(cell):
                if other in self.tracks and other not in previous:
                    previous[other] = cell,previous[cell][1]+1
                    queue.append(other)
        return ()

    def connect(self,city,a,b):
        key = tuple(sorted((a,b)))
        if a==b:
            return "different terminus"
        if any(city.tiles.get(cell)!=STATION for cell in key):
            return "needs stations"
        if key in self.lines:
            return "line exists"
        if city.cash<LINE_COST:
            return "funds"
        if not self.route(city,*key):
            return "no rail route"
        city.cash -= LINE_COST
        self.lines.append(key)
        city.refresh_rail()
        return LINE_COST

    def remove(self,city,key):
        self.lines.remove(key)
        city.refresh_rail()

    def reroute(self,city):
        self.lines = [key for key in self.lines if all(city.tiles.get(cell)==STATION for cell in key)]
        previous = self.routes
        self.routes = {}
        stops = stops_for(city,{"home","shop","factory"})
        walks = {}
        for key in self.lines:
            path = self.route(city,*key)
            if not path:
                continue
            for station in key:
                if station not in walks:
                    _,targets = service_tree(city,access(city,station),stops,WALK)
                    walks[station] = {cell:distance for cell,(_,distance) in targets.items()}
            catchments = tuple(walks[station] for station in key)
            old = previous.get(key)
            if old and old.path==path:
                old.catchments = catchments
                self.routes[key] = old
            else:
                self.routes[key] = RailLine(path,catchments)
        self.reset_ridership()

    def choices(self,origin,destination):
        for key,route in self.routes.items():
            a,b = route.catchments
            if origin in a and destination in b:
                yield a[origin]+b[destination],key,1
            if origin in b and destination in a:
                yield b[origin]+a[destination],key,-1

    def reset_ridership(self):
        self.remaining = dict.fromkeys(self.routes,PASSENGERS)
        self.riders = dict.fromkeys(self.routes,0)

    def board(self,home,work,count):
        boarded = 0
        for _,key,_ in sorted(self.choices(home,work)):
            amount = min(count-boarded,self.remaining[key])
            self.remaining[key] -= amount
            self.riders[key] += amount
            boarded += amount
            if boarded==count:
                break
        return boarded

    def cargo_route(self,origin,destination,in_use):
        choices = (choice for choice in self.choices(origin,destination) if choice[1] not in in_use)
        best = min(choices,default=None)
        if best is None:
            return None,()
        _,key,direction = best
        path = self.routes[key].path
        return key,path if direction==1 else path[::-1]

    def advance(self,dt):
        for route in self.routes.values():
            if route.dwell>0:
                route.dwell = max(0.,route.dwell-dt)
                continue
            distance = route.distance+route.direction*4.8*dt
            last = len(route.path)-1
            route.distance = min(last,max(0.,distance))
            if distance<=0. or distance>=last:
                route.direction *= -1
                route.dwell = .85
