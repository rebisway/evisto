"""School enrollment by road distance and animated school bus trips."""

from collections import defaultdict
from dataclasses import dataclass
from .routing import access, path_to, road_pose, service_tree, stops_for

SCHOOL = "school"
RANGE = 20
SEATS = 32


@dataclass
class SchoolBus:
    target: tuple
    path: tuple
    distance: float = 0.
    boarding: float = 0.
    pupils: int = 0


class Education:
    def __init__(self,city,saved):
        self.schools = {}
        self.coverage = {}
        self.candidates = {}
        self.students = {}
        self.enrolled = {}
        self.assignments = {}
        self.buses = {}
        self.next_stop = {}
        self.rides = saved.get("rides",0)
        self.reroute(city)

    def save(self):
        # Enrollment is derived from the current population and school capacity.
        return dict(rides=self.rides)

    def reroute(self,city):
        self.schools.clear()
        self.coverage.clear()
        nearby = defaultdict(list)
        stops = stops_for(city,{"home"})
        for school,kind in sorted(city.tiles.items()):
            if kind!=SCHOOL or not city.service_ready(school):
                continue
            previous,targets = service_tree(city,access(city,school),stops,RANGE)
            self.schools[school] = previous,targets
            for home,(_,distance) in targets.items():
                nearby[home].append((distance,school))
        self.candidates = {home:sorted(choices) for home,choices in nearby.items()}
        self.coverage = {home:choices[0][0] for home,choices in self.candidates.items()}
        self.next_stop = {school:index for school,index in self.next_stop.items() if school in self.schools}
        self.enroll(city)
        self.buses = {school:bus for school,bus in self.buses.items()
                      if all(road in city.connected for road in bus.path)}

    def enroll(self,city):
        self.students = {home:(count+4)//5 for home,count in city.people.items() if count>0}
        self.enrolled = {}
        self.assignments = {school:{} for school in self.schools}
        remaining = dict.fromkeys(self.schools,SEATS)
        # Homes closest to the school network enroll first. If one school fills
        # up, another reachable school can accept the remaining pupils.
        for home in sorted(self.students,key=lambda cell:(self.coverage.get(cell,RANGE+1),cell)):
            need = self.students[home]
            for _,school in self.candidates.get(home,()):
                seats = min(need,remaining[school])
                if seats:
                    self.assignments[school][home] = seats
                    remaining[school] -= seats
                    need -= seats
                if not need:
                    break
            if need<self.students[home]:
                self.enrolled[home] = self.students[home]-need
        self.buses = {school:bus for school,bus in self.buses.items()
                      if bus.target in self.assignments.get(school,{})}

    def growth_bonus(self,home):
        enrolled = self.enrolled.get(home,0)
        return 2 if enrolled and enrolled==self.students[home] else int(enrolled>0)

    def dispatch(self):
        for school,assignments in self.assignments.items():
            if school in self.buses or not assignments:
                continue
            previous,targets = self.schools[school]
            stops = sorted(assignments,key=lambda home:(targets[home][1],home))
            index = self.next_stop.get(school,0)%len(stops)
            home = stops[index]
            self.next_stop[school] = index+1
            self.buses[school] = SchoolBus(home,path_to(previous,targets[home][0]))

    def advance(self,city,traffic,dt):
        rides_before = self.rides
        self.dispatch()
        for school,bus in list(self.buses.items()):
            span = len(bus.path)-1
            road = bus.path[min(int(bus.distance),span)]
            if bus.distance<span:
                bus.distance = min(span,bus.distance+dt*3.4/max(1.,traffic.load(city,road)))
            elif bus.pupils:
                self.rides += bus.pupils
                del self.buses[school]
            else:
                bus.boarding += dt
                if bus.boarding>=.8:
                    bus.pupils = self.assignments[school][bus.target]
                    bus.path = bus.path[::-1]
                    bus.distance = 0.
        return self.rides!=rides_before

    def poses(self,city):
        for bus in self.buses.values():
            yield road_pose(city,bus.path,bus.distance)
