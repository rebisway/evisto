"""Road access and shared shortest paths for municipal fleets."""

from collections import defaultdict, deque
import math


def access(city,cell):
    return (road for road in city.terrain.neighbors(cell)
            if road in city.connected and not city.terrain.water(road))


def stops_for(city,kinds):
    stops = defaultdict(list)
    for cell,kind in sorted(city.tiles.items()):
        if kind in kinds:
            for road in access(city,cell):
                stops[road].append(cell)
    return stops


def service_tree(city,roots,stops,limit=None):
    previous = {road:(None,0) for road in roots}
    queue = deque(previous)
    targets = {}
    while queue:
        road = queue.popleft()
        depth = previous[road][1]
        for target in stops[road]:
            targets.setdefault(target,(road,depth))
        if depth==limit:
            continue
        for other in city.terrain.neighbors(road):
            if other in city.connected and other not in previous:
                previous[other] = road,depth+1
                queue.append(other)
    return previous,targets


def path_to(previous,road):
    path = [road]
    while previous[path[-1]][0] is not None:
        path.append(previous[path[-1]][0])
    return tuple(reversed(path))


def road_pose(city,path,distance):
    if len(path)==1:
        x,z = path[0]
        return x+.64,.047,z+.50,0.
    index = min(int(distance),len(path)-2)
    progress = min(1.,distance-index)
    a,b = path[index:index+2]
    dx,dz = b[0]-a[0],b[1]-a[1]
    y0 = .116 if city.terrain.water(a) else .045
    y1 = .116 if city.terrain.water(b) else .045
    return (a[0]+.5+dx*progress+dz*.15,y0+(y1-y0)*progress,
            a[1]+.5+dz*progress-dx*.15,math.atan2(dx,dz))
