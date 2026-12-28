import math

from .terrain import EMPTY, WATER


def view(world, eyes, forward, yaw, third_person, aim_distance):
    """Return eye, aim point and whether there is room to draw the player."""
    focus = tuple(a+b*aim_distance for a,b in zip(eyes,forward))
    if not third_person:
        return eyes, focus, False
    sn,cs = math.sin(yaw),math.cos(yaw)
    offset = (1.32*cs-4.1*sn, max(.62,.85-2.5*forward[1]), -1.32*sn-4.1*cs)
    length = math.sqrt(sum(v*v for v in offset))
    steps = math.ceil(length/.10)
    clear = 0
    for step in range(1,steps+1):
        test = tuple(a+b*step/steps for a,b in zip(eyes,offset))
        if blocked(world,test):
            break
        clear = step
    # When a shoulder peeks around a corner, keep the target visible from both eyes.
    for step in range(clear,0,-4):
        if step/steps*length < 1.5:
            break
        camera = tuple(a+b*step/steps for a,b in zip(eyes,offset))
        if aim_distance > 6 or sightline(world,camera,focus):
            return camera,focus,True
    return eyes,focus,False


def sightline(world, camera, focus):
    delta = tuple(b-a for a,b in zip(camera,focus))
    steps = max(1,math.ceil(math.sqrt(sum(v*v for v in delta))/.11))
    for step in range(1,steps):
        cell = tuple(math.floor(a+b*step/steps) for a,b in zip(camera,delta))
        if world.block(*cell) not in (EMPTY,WATER):
            return False
    return True


def blocked(world, point):
    x,y,z = point
    radius = .32
    for a in range(math.floor(x-radius),math.floor(x+radius)+1):
        for b in range(math.floor(y-radius),math.floor(y+radius)+1):
            for c in range(math.floor(z-radius),math.floor(z+radius)+1):
                if world.block(a,b,c) not in (EMPTY,WATER):
                    return True
    return False
