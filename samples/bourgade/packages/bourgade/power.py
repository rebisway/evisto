"""Sparse electrical grid and deterministic allocation per connected circuit."""

from collections import deque

OUTPUT = {"solar plant":12,"thermal plant":36}
LOAD = {"home":1,"shop":3}
CONDUCTORS = {"road","power line",*OUTPUT}
OFFLINE, SHORTAGE, LIVE = range(3)


class PowerGrid:
    def __init__(self):
        self.bands = {}
        self.capacity = self.demand = self.supplied = 0

    def rebuild(self,tiles,neighbors):
        # Walk built conductors only. Roads and bridge decks include a conduit.
        circuits = {}
        capacity = []
        for root in sorted(cell for cell,kind in tiles.items() if kind in CONDUCTORS):
            if root in circuits:
                continue
            circuit = len(capacity)
            circuits[root] = circuit
            queue = deque([root])
            output = 0
            while queue:
                cell = queue.popleft()
                output += OUTPUT.get(tiles[cell],0)
                for other in neighbors(cell):
                    if other not in circuits and tiles.get(other) in CONDUCTORS:
                        circuits[other] = circuit
                        queue.append(other)
            capacity.append(output)

        remaining = capacity.copy()
        demand = 0
        bands = {}
        # Serve housing first. Each building draws its full load from one circuit.
        consumers = sorted((LOAD[kind],cell) for cell,kind in tiles.items() if kind in LOAD)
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

    def powered(self,cell):
        return self.bands.get(cell)==LIVE
