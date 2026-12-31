"""Medical demand, ambulance transport and hospital stays."""

from dataclasses import dataclass
from .routing import access, path_to, road_pose, service_tree, stops_for

HOSPITAL = "hospital"
RANGE = 18
BEDS = 2
PICKUP_WINDOW = 15.
STAY = 4.


@dataclass
class Ambulance:
    target: tuple
    path: tuple
    distance: float = 0.
    loading: float = 0.
    loaded: bool = False


class HealthService:
    def __init__(self,city,saved):
        self.strain = {(x,z):value for x,z,value in saved.get("strain",[])
                       if city.tiles.get((x,z))=="home"}
        self.calls = {(x,z):age for x,z,age in saved.get("calls",[])
                      if city.tiles.get((x,z))=="home"}
        self.wards = {(x,z):{(px,pz):time for px,pz,time in patients}
                      for x,z,patients in saved.get("wards",[])}
        self.treated = saved.get("treated",0)
        self.missed = saved.get("missed",0)
        self.hospitals = {}
        self.coverage = {}
        self.ambulances = {}
        self.reroute(city)

    def save(self):
        # In-flight trips restart at the hospital. Pending calls keep their age
        # and admitted patients keep the remaining time on their hospital stay.
        return dict(strain=[[x,z,value] for (x,z),value in sorted(self.strain.items())],
                    calls=[[x,z,age] for (x,z),age in sorted(self.calls.items())],
                    wards=[[x,z,[[px,pz,time] for (px,pz),time in sorted(patients.items())]]
                           for (x,z),patients in sorted(self.wards.items()) if patients],
                    treated=self.treated,missed=self.missed)

    def set_strain(self,cell,value):
        if value>0:
            self.strain[cell] = min(10,value)
        else:
            self.strain.pop(cell,None)

    def reroute(self,city):
        self.hospitals.clear()
        self.coverage.clear()
        stops = stops_for(city,{"home"})
        for cell,kind in sorted(city.tiles.items()):
            if kind!=HOSPITAL or not city.service_ready(cell):
                continue
            previous,targets = service_tree(city,access(city,cell),stops,RANGE)
            self.hospitals[cell] = previous,targets
            for target,(_,distance) in targets.items():
                self.coverage[target] = min(distance,self.coverage.get(target,RANGE))
        for hospital in self.wards.keys()-self.hospitals.keys():
            for home in self.wards.pop(hospital):
                self.calls.setdefault(home,0.)
        self.strain = {cell:value for cell,value in self.strain.items() if city.tiles.get(cell)=="home"}
        self.calls = {cell:age for cell,age in self.calls.items() if city.tiles.get(cell)=="home"}
        self.ambulances = {hospital:ambulance for hospital,ambulance in self.ambulances.items()
                           if ambulance.target in self.hospitals.get(hospital,({},{}))[1]
                           and all(road in city.connected for road in ambulance.path)}

    def monthly(self,city):
        admitted = {home for patients in self.wards.values() for home in patients}
        candidates = []
        for cell,count in city.people.items():
            if not count:
                self.set_strain(cell,0)
                continue
            delta = -2 if cell in self.coverage else 1
            delta += 2*int(not city.water.served(cell)) + int(city.sewage.level(cell)>=2)
            self.set_strain(cell,self.strain.get(cell,0)+delta)
            if self.strain.get(cell,0)>=4 and cell not in self.calls and cell not in admitted:
                candidates.append(cell)
        if candidates and len(self.calls)<4:
            target = min(candidates,key=lambda cell:(-self.strain[cell],cell))
            self.calls[target] = 0.

    def dispatch(self):
        assigned = {ambulance.target for ambulance in self.ambulances.values()}
        for target in sorted(self.calls,key=lambda cell:(-self.calls[cell],cell)):
            if target in assigned:
                continue
            options = ((targets[target][1],hospital) for hospital,(_,targets) in self.hospitals.items()
                       if hospital not in self.ambulances and target in targets
                       and len(self.wards.get(hospital,{}))<BEDS)
            nearest = min(options,default=None)
            if nearest is not None:
                _,hospital = nearest
                previous,targets = self.hospitals[hospital]
                self.ambulances[hospital] = Ambulance(target,path_to(previous,targets[target][0]))

    def advance(self,city,traffic,dt):
        changed = False
        for patients in self.wards.values():
            for home in list(patients):
                patients[home] -= dt
                if patients[home]<=0:
                    del patients[home]
                    self.treated += 1
                    if city.tiles.get(home)=="home":
                        self.set_strain(home,self.strain.get(home,0)-5)
                    changed = True
        self.dispatch()
        for hospital,ambulance in list(self.ambulances.items()):
            span = len(ambulance.path)-1
            road = ambulance.path[min(int(ambulance.distance),span)]
            if ambulance.distance<span:
                ambulance.distance = min(span,ambulance.distance+dt*5/max(1.,traffic.load(city,road)))
            elif ambulance.loaded:
                self.wards.setdefault(hospital,{})[ambulance.target] = STAY
                self.calls.pop(ambulance.target)
                del self.ambulances[hospital]
                changed = True
            else:
                ambulance.loading += dt
                if ambulance.loading>=.8:
                    ambulance.path = ambulance.path[::-1]
                    ambulance.distance = 0.
                    ambulance.loaded = True
                    changed = True
        in_transit = {ambulance.target for ambulance in self.ambulances.values() if ambulance.loaded}
        for cell in self.calls.keys()-in_transit:
            self.calls[cell] += dt
            if self.calls[cell]>=PICKUP_WINDOW:
                self.calls.pop(cell)
                self.missed += 1
                self.set_strain(cell,self.strain.get(cell,0)+2)
                self.ambulances = {hospital:ambulance for hospital,ambulance in self.ambulances.items()
                                   if ambulance.target!=cell}
                changed = True
        return changed

    def poses(self,city):
        for ambulance in self.ambulances.values():
            yield road_pose(city,ambulance.path,ambulance.distance)
