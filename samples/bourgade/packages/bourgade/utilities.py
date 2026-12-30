"""Connected-component capacity allocation for city utilities."""

from collections import deque

OFFLINE, SHORTAGE, LIVE = range(3)


class UtilityGrid:
    def __init__(self,conductors,loads):
        self.conductors = conductors
        self.loads = loads
        self.bands = {}
        self.capacity = self.demand = self.supplied = 0

    def rebuild(self,tiles,neighbors,sources,has_load=None):
        # Walk built conductors only, and allocate each circuit independently.
        circuits = {}
        capacity = []
        for root in sorted(cell for cell,kind in tiles.items() if kind in self.conductors):
            if root in circuits:
                continue
            circuit = len(capacity)
            circuits[root] = circuit
            queue = deque([root])
            output = 0
            while queue:
                cell = queue.popleft()
                output += sources.get(cell,0)
                for other in neighbors(cell):
                    if other not in circuits and tiles.get(other) in self.conductors:
                        circuits[other] = circuit
                        queue.append(other)
            capacity.append(output)

        remaining = capacity.copy()
        demand = 0
        bands = {}
        # Serve housing first. Each building draws its full load from one circuit.
        consumers = sorted((self.loads[kind],cell) for cell,kind in tiles.items()
                           if kind in self.loads and (has_load is None or has_load(cell)))
        for load,cell in consumers:
            demand += load
            candidates = {circuits[n] for n in neighbors(cell) if n in circuits}
            live = [circuit for circuit in candidates if capacity[circuit]]
            if not live:
                bands[cell] = OFFLINE
                continue
            circuit = max(live,key=lambda c:(remaining[c],capacity[c],-c))
            if remaining[circuit]<load:
                bands[cell] = SHORTAGE
                continue
            remaining[circuit] -= load
            bands[cell] = LIVE

        for cell,circuit in circuits.items():
            bands[cell] = LIVE if capacity[circuit] else OFFLINE
        self.bands = bands
        self.capacity = sum(capacity)
        self.demand = demand
        self.supplied = self.capacity-sum(remaining)

    def served(self,cell):
        return self.bands.get(cell)==LIVE
