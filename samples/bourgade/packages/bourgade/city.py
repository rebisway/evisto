"""Persistent city state and deterministic monthly simulation."""

from collections import deque
from .power import OUTPUT, PowerGrid
from .terrain import GOALS,SIZES,Terrain
from .water import PIPE, PUMP, WaterGrid
from .sewage import SEWER, TREATMENT, SewageGrid
from .waste import CENTER, WasteCollection
from .fire import STATION, FireService
from .police import POLICE_STATION, PoliceService
from .health import HOSPITAL, HealthService
from .education import SCHOOL, Education
from .transit import LINE_UPKEEP, STOP, Transit
from .freight import FACTORY, Freight
from .rail import LINE_UPKEEP as RAIL_UPKEEP, STATION as RAIL_STATION, TRACK, TRACK_UPKEEP, Rail
from .finance import Finance
from .quality import COMMUNITY, Quality
from .scenario import SCENARIOS, missions

COSTS = {"road":10,"home":50,"shop":80,"park":30,"bulldoze":5,
         "power line":8,"solar plant":140,"thermal plant":280,PIPE:8,PUMP:160,
         SEWER:10,TREATMENT:210,CENTER:190,STATION:220,POLICE_STATION:200,HOSPITAL:260,SCHOOL:175,
         STOP:22,FACTORY:110,TRACK:14,RAIL_STATION:145,COMMUNITY:135}
MAINTENANCE = {"road":1,"power line":1,"solar plant":4,"thermal plant":9,PIPE:1,PUMP:5,
               SEWER:1,TREATMENT:7,CENTER:6,STATION:7,POLICE_STATION:7,HOSPITAL:9,SCHOOL:6,STOP:1,
               FACTORY:4,RAIL_STATION:5,COMMUNITY:6}
CAPACITY = 40
SHOP_JOBS = 80


class City:
    def __init__(self,size=512,goal=400,saved=None,scenario="classic"):
        saved = saved or {}
        size = saved.get("size",size)
        goal = saved.get("goal",goal)
        self.terrain = Terrain(size if size in SIZES else 512)
        self.goal = goal if goal in GOALS else 400
        self.tiles = {tuple(cell):kind for *cell,kind in saved.get("tiles",[])}
        self.people = {tuple(cell):count for *cell,count in saved.get("people",[])}
        scenario = saved.get("scenario",scenario)
        self.scenario = scenario if scenario in SCENARIOS else "classic"
        self.cash = saved.get("cash",SCENARIOS[self.scenario][1])
        self.finance = Finance(saved.get("finance",{}))
        self.automatic = bool(saved.get("automatic"))
        self.month = saved.get("month",0)
        self.last_income = saved.get("income",0)
        self.tax = saved.get("tax",9)
        self.tiles[self.terrain.start] = "road"
        self.dirty = {self.terrain.chunk(cell) for cell in self.tiles}
        self.revision = 0
        self.connected = set()
        self.reconnect()
        self.power = PowerGrid()
        self.water = WaterGrid()
        self.sewage = SewageGrid()
        self.update_utilities()
        self.fire = FireService(self,saved.get("fire",{}))
        self.police = PoliceService(self,saved.get("police",{}))
        self.health = HealthService(self,saved.get("health",{}))
        self.education = Education(self,saved.get("education",{}))
        self.waste = WasteCollection(self,saved.get("waste",{}))
        self.transit = Transit(self,saved.get("transit",{}))
        self.rail = Rail(self,saved.get("rail",{}))
        self.dirty.update(self.terrain.chunk(cell) for cell in self.rail.tracks)
        self.freight = Freight(self,saved.get("freight",{}))
        self.quality = Quality(self)

    def save(self):
        return dict(size=self.terrain.size,goal=self.goal,cash=self.cash,month=self.month,
                    tax=self.tax,income=self.last_income,waste=self.waste.save(),fire=self.fire.save(),
                    police=self.police.save(),health=self.health.save(),education=self.education.save(),
                    transit=self.transit.save(),freight=self.freight.save(),rail=self.rail.save(),
                    scenario=self.scenario,finance=self.finance.save(),automatic=self.automatic,
                    tiles=[[x,z,kind] for (x,z),kind in sorted(self.tiles.items())],
                    people=[[x,z,count] for (x,z),count in sorted(self.people.items())])

    def reconnect(self):
        previous = self.connected
        self.connected = {self.terrain.start}
        queue = deque(self.connected)
        while queue:
            for cell in self.terrain.neighbors(queue.popleft()):
                if cell not in self.connected and self.tiles.get(cell)=="road":
                    self.connected.add(cell)
                    queue.append(cell)
        for cell in previous^self.connected:
            self.invalidate(cell)

    def invalidate(self,cell):
        self.dirty.add(self.terrain.chunk(cell))
        self.dirty.update(self.terrain.chunk(neighbor) for neighbor in self.terrain.neighbors(cell)
                          if self.terrain.contains(neighbor))

    def update_utilities(self):
        previous = self.power.bands
        self.power.rebuild(self.tiles,self.terrain.neighbors)
        self.water.rebuild(self.tiles,self.terrain,self.power)
        self.sewage.rebuild(self.tiles,self.terrain,self.power,self.water)
        for cell in previous.keys() | self.power.bands.keys():
            if previous.get(cell)!=self.power.bands.get(cell):
                self.dirty.add(self.terrain.chunk(cell))

    def connected_to_road(self,cell):
        return any(neighbor in self.connected and not self.terrain.water(neighbor)
                   for neighbor in self.terrain.neighbors(cell))

    @property
    def population(self):
        return sum(self.people.values())

    @property
    def jobs(self):
        return SHOP_JOBS*sum(kind=="shop" and self.open_shop(cell)
                             for cell,kind in self.tiles.items())

    def open_shop(self,cell):
        return cell not in self.fire.fires and self.service_ready(cell)

    def service_ready(self,cell):
        return (self.connected_to_road(cell) and self.power.powered(cell)
                and self.water.served(cell))

    @property
    def crossed(self):
        return any(not self.terrain.water(cell) and self.terrain.bank(cell)>0 for cell in self.connected)

    @property
    def won(self):
        return all(value>=target for _,value,target in missions(self))

    @property
    def populated_banks(self):
        return len({self.terrain.bank(cell) for cell,count in self.people.items()
                    if count and self.connected_to_road(cell)})

    def check(self,cell,kind):
        if not self.terrain.contains(cell):
            return "outside"
        occupied = self.tiles.get(cell)
        if kind==TRACK:
            if cell in self.rail.tracks or occupied not in (None,"road"):
                return "occupied"
            price = 36 if self.terrain.water(cell) else COSTS[TRACK]
            return price if self.cash>=price else "funds"
        if kind=="bulldoze":
            if cell==self.terrain.start and cell not in self.rail.tracks:
                return "protected"
            if occupied is None and cell not in self.rail.tracks:
                return "empty"
        elif occupied or cell in self.rail.tracks and kind!="road":
            return "occupied"
        elif kind=="road":
            if not any(self.tiles.get(n)=="road" for n in self.terrain.neighbors(cell)):
                return "extend"
        elif self.terrain.water(cell):
            return "water"
        elif kind==PUMP:
            if not any(self.terrain.water(n) for n in self.terrain.neighbors(cell)):
                return "river access"
        elif kind not in OUTPUT and kind not in ("power line",PIPE,SEWER,TREATMENT) and not self.connected_to_road(cell):
            return "access"
        price = 28 if kind=="road" and self.terrain.water(cell) else COSTS[kind]
        return price if self.cash>=price else "funds"

    def build(self,cell,kind):
        cost = self.check(cell,kind)
        if not isinstance(cost,int):
            return cost
        self.cash -= cost
        if kind==TRACK or kind=="bulldoze" and cell in self.rail.tracks:
            if kind==TRACK:
                self.rail.tracks.add(cell)
            else:
                self.rail.tracks.remove(cell)
            self.invalidate(cell)
            self.refresh_rail()
        else:
            self.change_tile(cell,kind)
        return cost

    def refresh_rail(self):
        self.revision += 1
        self.rail.reroute(self)
        self.freight.reroute(self)

    def burn_down(self,cell):
        self.change_tile(cell,"bulldoze")

    def change_tile(self,cell,kind):
        old = self.tiles.get(cell)
        self.revision += 1
        if kind=="bulldoze":
            self.tiles.pop(cell)
            self.people.pop(cell,None)
        else:
            self.tiles[cell] = kind
        self.invalidate(cell)
        if kind=="road" or old=="road":
            self.reconnect()
        self.update_utilities()
        self.fire.reroute(self)
        self.police.reroute(self)
        self.health.reroute(self)
        self.education.reroute(self)
        self.waste.reroute(self)
        self.transit.reroute(self)
        self.rail.reroute(self)
        self.freight.reroute(self)
        self.quality.reroute(self)

    def advance(self):
        self.month += 1
        jobs = self.jobs
        for cell,kind in sorted(self.tiles.items()):
            if kind!="home":
                continue
            current = self.people.get(cell,0)
            if self.service_ready(cell):
                park = any(self.tiles.get(n)=="park" for n in self.terrain.neighbors(cell))
                growth = (max(1,8-self.tax//3)+2*park+self.education.growth_bonus(cell)
                          -self.sewage.growth_penalty(cell)
                          -self.police.risk.get(cell,0)//3-self.health.strain.get(cell,0)//4)
                growth += int(self.quality.score(self,cell)>=78)
                if cell in self.fire.fires:
                    growth = min(0,growth)
                employed = min(CAPACITY,max(0,current+growth),jobs)
                jobs -= employed
                current = max(current-5,employed)
            else:
                current = max(0,current-5)
            if self.people.get(cell,0)!=current:
                self.people[cell] = current
                self.invalidate(cell)
        self.waste.generate(self)
        self.fire.monthly(self)
        self.police.monthly(self)
        self.health.monthly(self)
        self.education.enroll(self)
        transport_kinds = ("road",STOP,RAIL_STATION)
        transport = sum(MAINTENANCE[kind] for kind in self.tiles.values() if kind in transport_kinds)
        transport += (LINE_UPKEEP*len(self.transit.lines)+RAIL_UPKEEP*len(self.rail.lines)
                      +TRACK_UPKEEP*len(self.rail.tracks))
        services = sum(MAINTENANCE.get(kind,2) for kind in self.tiles.values() if kind not in transport_kinds)
        self.last_income = self.finance.close_month(self,self.freight.monthly(self),services,transport)
        self.cash += self.last_income
