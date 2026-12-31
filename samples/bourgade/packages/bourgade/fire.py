"""Fire incidents, station coverage and emergency engine dispatch."""

from dataclasses import dataclass
from random import Random
from .routing import access, path_to, road_pose, service_tree, stops_for

STATION = "fire station"
FLAMMABLE = {"home","shop"}
RANGE = 18
SPREAD_AFTER = 9.
BURN_AFTER = 17.
SUPPRESSION_TIME = 1.4


@dataclass
class Incident:
    age: float = 0.
    spread: bool = False


@dataclass
class Engine:
    target: tuple
    path: tuple
    distance: float = 0.
    spraying: float = 0.
    returning: bool = False


class FireService:
    def __init__(self,city,saved):
        self.fires = {(x,z):Incident(age,spread) for x,z,age,spread in saved.get("fires",[])
                      if city.tiles.get((x,z)) in FLAMMABLE}
        self.saved = saved.get("saved",0)
        self.lost = saved.get("lost",0)
        self.stations = {}
        self.coverage = {}
        self.engines = {}
        self.clock = 0.
        self.reroute(city)

    def save(self):
        # Dispatch is rebuilt from the saved incidents and available stations.
        return dict(fires=[[x,z,fire.age,fire.spread] for (x,z),fire in sorted(self.fires.items())],
                    saved=self.saved,lost=self.lost)

    def ignite(self,city,cell):
        if city.tiles.get(cell) not in FLAMMABLE or cell in self.fires:
            return False
        self.fires[cell] = Incident()
        city.revision += 1
        return True

    def monthly(self,city):
        if len(self.fires)>=3:
            return
        candidates = sorted(cell for cell,kind in city.tiles.items() if cell not in self.fires
                            and (kind=="home" and city.people.get(cell,0)
                                 or kind=="shop" and city.service_ready(cell)))
        if candidates:
            random = Random(city.month*7919+city.terrain.size)
            if random.random()<min(.38,.12+.008*len(candidates)):
                self.ignite(city,random.choice(candidates))

    def reroute(self,city):
        self.stations.clear()
        self.coverage.clear()
        stops = stops_for(city,FLAMMABLE)
        for cell,kind in sorted(city.tiles.items()):
            if kind!=STATION or not city.service_ready(cell):
                continue
            previous,targets = service_tree(city,access(city,cell),stops,RANGE)
            self.stations[cell] = previous,targets
            for target,(_,distance) in targets.items():
                self.coverage[target] = min(distance,self.coverage.get(target,RANGE))
        self.fires = {cell:fire for cell,fire in self.fires.items()
                      if city.tiles.get(cell) in FLAMMABLE}
        self.engines = {station:engine for station,engine in self.engines.items()
                        if station in self.stations and all(road in city.connected for road in engine.path)}

    def dispatch(self):
        assigned = {engine.target for engine in self.engines.values() if not engine.returning}
        for target in sorted(self.fires,key=lambda cell:(-self.fires[cell].age,cell)):
            if target in assigned:
                continue
            options = ((targets[target][1],station) for station,(_,targets) in self.stations.items()
                       if station not in self.engines and target in targets)
            nearby = min(options,default=None)
            if nearby is not None:
                _,station = nearby
                previous,targets = self.stations[station]
                self.engines[station] = Engine(target,path_to(previous,targets[target][0]))

    def advance(self,city,traffic,dt):
        self.clock += dt
        changed = False
        self.dispatch()
        for station,engine in list(self.engines.items()):
            span = len(engine.path)-1
            road = engine.path[min(int(engine.distance),span)]
            if engine.distance<span:
                engine.distance = min(span,engine.distance+dt*5/max(1.,traffic.load(city,road)))
            elif engine.returning:
                del self.engines[station]
            else:
                engine.spraying += dt
                if engine.target not in self.fires or engine.spraying>=SUPPRESSION_TIME:
                    if self.fires.pop(engine.target,None) is not None:
                        self.saved += 1
                        city.revision += 1
                        changed = True
                    engine.path = engine.path[::-1]
                    engine.distance = 0.
                    engine.returning = True

        burned = []
        for cell,fire in list(self.fires.items()):
            fire.age += dt
            if fire.age>=BURN_AFTER:
                burned.append(cell)
            elif fire.age>=SPREAD_AFTER and not fire.spread:
                fire.spread = True
                for other in city.terrain.neighbors(cell):
                    if self.ignite(city,other):
                        changed = True
                        break
        for cell in burned:
            self.lost += 1
            city.burn_down(cell)
            changed = True
        return changed

    def poses(self,city):
        for engine in self.engines.values():
            yield road_pose(city,engine.path,engine.distance)
