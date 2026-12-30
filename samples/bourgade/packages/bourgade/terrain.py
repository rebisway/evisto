"""Deterministic terrain. Only requested coordinates are evaluated."""

import math

CHUNK = 16
SIZES = (128,512,2048)
GOALS = (200,400,800)


class Terrain:
    def __init__(self,size):
        self.size = size
        z = size//2
        self.start = (self.river(z)-10,z)

    def contains(self,cell):
        return all(0<=axis<self.size for axis in cell)

    def river(self,z):
        return self.size//2+round(9*math.sin(z*.038)+4*math.sin(z*.092))

    def width(self,z):
        return 2+int(math.sin(z*.067)>.15)

    def water(self,cell):
        x,z = cell
        return abs(x-self.river(z))<=self.width(z)

    def bank(self,cell):
        x,z = cell
        return -1 if x<self.river(z) else 1

    @staticmethod
    def neighbors(cell):
        x,z = cell
        return ((x-1,z),(x+1,z),(x,z-1),(x,z+1))

    @staticmethod
    def chunk(cell):
        return cell[0]//CHUNK,cell[1]//CHUNK
