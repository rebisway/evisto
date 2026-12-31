"""Factory production, retail inventories and road freight."""

from collections import Counter
from dataclasses import dataclass
from .routing import access, path_to, road_pose, service_tree, stops_for
from .rail import CARGO

FACTORY = "factory"
OUTPUT = 10
FACTORY_STORAGE = 30
SHOP_STORAGE = 12
MONTHLY_SALES = 4
TRUCK_LOAD = 6
ROAD_LOAD = 3


@dataclass
class Delivery:
    shop: tuple
    path: tuple
    cargo: int
    rail_line: tuple | None = None
    distance: float = 0.
    unloading: float = 0.


class Freight:
    def __init__(self,city,saved):
        self.inventory = {(x,z):amount for x,z,amount in saved.get("inventory",[])
                          if city.tiles.get((x,z)) in (FACTORY,"shop")}
        self.delivered = saved.get("delivered",0)
        self.rail_delivered = saved.get("rail_delivered",0)
        self.produced = saved.get("produced",0)
        self.sold = saved.get("sold",0)
        self.factories = {}
        self.covered = set()
        self.trucks = {}
        self.road_load = Counter()
        self.reroute(city)

    def save(self):
        # A reloaded truck starts at its depot. Credit unsent cargo to the
        # factory in the snapshot so the same goods can be dispatched again.
        inventory = self.inventory.copy()
        for factory,truck in self.trucks.items():
            if truck.cargo:
                inventory[factory] = inventory.get(factory,0)+truck.cargo
        return dict(inventory=[[x,z,amount] for (x,z),amount in sorted(inventory.items()) if amount],
                    delivered=self.delivered,rail_delivered=self.rail_delivered,
                    produced=self.produced,sold=self.sold)

    def update_load(self):
        self.road_load.clear()
        for truck in self.trucks.values():
            if truck.rail_line is None:
                self.road_load.update({road:ROAD_LOAD for road in truck.path})

    def reroute(self,city):
        self.factories.clear()
        self.covered.clear()
        stops = stops_for(city,{"shop"})
        for cell,kind in sorted(city.tiles.items()):
            if kind==FACTORY and city.service_ready(cell):
                previous,targets = service_tree(city,access(city,cell),stops)
                self.factories[cell] = previous,targets
                self.covered.update(targets)
        self.inventory = {cell:amount for cell,amount in self.inventory.items()
                          if city.tiles.get(cell) in (FACTORY,"shop")}
        for factory,truck in list(self.trucks.items()):
            if truck.rail_line is None:
                valid_path = all(road in city.connected for road in truck.path)
            else:
                route = city.rail.routes.get(truck.rail_line)
                valid_path = route and truck.path in (route.path,route.path[::-1])
            if truck.shop in self.factories.get(factory,({},{}))[1] and valid_path:
                continue
            if city.tiles.get(factory)==FACTORY and truck.cargo:
                self.inventory[factory] = self.inventory.get(factory,0)+truck.cargo
            del self.trucks[factory]
        self.update_load()

    def monthly(self,city):
        self.produced = self.sold = 0
        for factory in self.factories:
            stock = self.inventory.get(factory,0)
            truck = self.trucks.get(factory)
            reserved = truck.cargo if truck else 0
            produced = min(OUTPUT,max(0,FACTORY_STORAGE-stock-reserved))
            self.inventory[factory] = stock+produced
            self.produced += produced
        for cell,kind in city.tiles.items():
            if kind=="shop" and city.open_shop(cell):
                stock = self.inventory.get(cell,0)
                sold = min(stock,MONTHLY_SALES)
                self.inventory[cell] = stock-sold
                self.sold += sold
        return self.sold*2

    def dispatch(self,city):
        reserved = Counter()
        in_use = set()
        for truck in self.trucks.values():
            reserved[truck.shop] += truck.cargo
            if truck.rail_line is not None:
                in_use.add(truck.rail_line)
        changed = False
        for factory,(previous,targets) in self.factories.items():
            stock = self.inventory.get(factory,0)
            if not stock or factory in self.trucks:
                continue
            choices = ((self.inventory.get(shop,0)+reserved[shop],distance,shop)
                       for shop,(_,distance) in targets.items() if city.open_shop(shop))
            best = min(choices,default=None)
            if best is None or best[0]>=SHOP_STORAGE:
                continue
            occupied,_,shop = best
            rail_line,path = city.rail.cargo_route(factory,shop,in_use)
            cargo = min(stock,CARGO if rail_line is not None else TRUCK_LOAD,SHOP_STORAGE-occupied)
            if rail_line is not None:
                in_use.add(rail_line)
            else:
                path = path_to(previous,targets[shop][0])
            self.inventory[factory] = stock-cargo
            reserved[shop] += cargo
            self.trucks[factory] = Delivery(shop,path,cargo,rail_line)
            changed = True
        return changed

    def advance(self,city,traffic,dt):
        topology_changed = self.dispatch(city)
        delivered_before = self.delivered
        if topology_changed:
            self.update_load()
        for factory,truck in list(self.trucks.items()):
            span = len(truck.path)-1
            road = truck.path[min(int(truck.distance),span)]
            if truck.distance<span:
                speed = 4.0 if truck.rail_line is not None else 3.1/max(1.,traffic.load(city,road))
                truck.distance = min(span,truck.distance+dt*speed)
            elif truck.cargo:
                truck.unloading += dt
                if truck.unloading>=.75:
                    if city.open_shop(truck.shop):
                        self.inventory[truck.shop] = self.inventory.get(truck.shop,0)+truck.cargo
                        self.delivered += truck.cargo
                        if truck.rail_line is not None:
                            self.rail_delivered += truck.cargo
                    else:
                        self.inventory[factory] = self.inventory.get(factory,0)+truck.cargo
                    truck.cargo = 0
                    truck.distance = 0.
                    truck.path = truck.path[::-1]
            else:
                del self.trucks[factory]
                topology_changed = True
        if topology_changed:
            self.update_load()
        return self.delivered!=delivered_before

    def poses(self,city):
        for truck in self.trucks.values():
            if truck.rail_line is None:
                yield road_pose(city,truck.path,truck.distance)
