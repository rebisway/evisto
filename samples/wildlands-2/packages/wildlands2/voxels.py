"""Streamed voxel world made of a height function, fixed structures and player pieces."""

from array import array
import math
import time

from .render import quad

GROUND = 60
EMPTY = object()

# Materials of the expedition worlds, read by the shader of each campaign.
(SAND, ROCK, DARK, ROAD, HULL, FRAME, GLASS, PIPE, GREEN, RED, SOLAR, SOIL, LEAF, VIOLET, RELIC,
 DOOR, TRUNK, CANOPY, BULB, BRONZE, FAR, ORE, SILICA, CLOTHING, BELT, PAD, HUMUS, TUFTS, CONSOLE,
 BLUE, FLUID, CROP, CROWN) = range(50, 83)
# The player walks through these.
PASSABLE = {None, FLUID, DOOR}
# Faces behind these stay visible.
CLEAR = {None, FLUID, DOOR, GLASS}
SIDES = (
    ((1,0,0), ((1,0,0),(1,1,0),(1,1,1),(1,0,1))),
    ((-1,0,0), ((0,0,1),(0,1,1),(0,1,0),(0,0,0))),
    ((0,1,0), ((0,1,1),(1,1,1),(1,1,0),(0,1,0))),
    ((0,-1,0), ((0,0,0),(1,0,0),(1,0,1),(0,0,1))),
    ((0,0,1), ((0,0,1),(1,0,1),(1,1,1),(0,1,1))),
    ((0,0,-1), ((1,0,0),(0,0,0),(0,1,0),(1,1,0))),
)


class VoxelWorld:
    CHUNK = 16
    NEAR = 3                 # chunks meshed around the player
    SITES = 7                # chunks with structures stay visible up to this distance
    BUDGET = .008            # seconds of meshing per frame
    grass = True
    size = 704

    def __init__(self):
        self.base = {}       # fixed structures
        self.changes = {}    # results of the objectives and player pieces, None where dug
        self.built = {}      # chunk -> number of cells which differ from the terrain
        self.torches = set()
        self.loaded = set()
        self.dirty = set()
        self.center = None

    # Terrain, defined by each campaign.
    def height(self, x, z):
        return GROUND

    def ground(self, x, y, z, top):
        return SAND if y == top else ROCK

    def trunk(self, x, y, z):
        """Whether a grown tree fills the cell."""
        return False

    def top(self, x, z):
        return self.height(x, z)

    def chunk(self, x, z):
        return x//self.CHUNK, z//self.CHUNK

    def structure(self, cells):
        """Add fixed blocks."""
        for cell, material in cells.items():
            self.base[cell] = material
            key = self.chunk(cell[0], cell[2])
            self.built[key] = self.built.get(key, 0)+1

    def set(self, cell, material):
        if self.changes.get(cell, EMPTY) == material:
            return
        self.changes[cell] = material
        key = self.chunk(cell[0], cell[2])
        self.built[key] = self.built.get(key, 0)+1
        self.touch(cell)

    def restore(self, cell):
        """Undo a change."""
        if cell in self.changes:
            del self.changes[cell]
            self.touch(cell)

    def touch(self, cell):
        x, _, z = cell
        self.dirty.update(self.chunk(x+a, z+b) for a in (-1, 0, 1) for b in (-1, 0, 1))

    def block(self, x, y, z):
        cell = (x, y, z)
        found = self.changes.get(cell, EMPTY)
        if found is not EMPTY:
            return found
        found = self.base.get(cell)
        if found is not None:
            return found
        top = self.height(x, z)
        if y <= top:
            return self.ground(x, y, z, top)
        return TRUNK if self.trunk(x, y, z) else None

    def solid(self, x, y, z):
        return self.block(x, y, z) not in PASSABLE

    def footprint(self, x, z):
        return [(a, b) for a in range(math.floor(x-.22), math.floor(x+.22)+1)
                for b in range(math.floor(z-.22), math.floor(z+.22)+1)]

    def fits(self, cells, level):
        return not any(self.solid(a, level, b) or self.solid(a, level+1, b) for a, b in cells)

    def walk(self, x, y, z):
        """Height of the feet at (x, z) for a step from height y, or None."""
        cells = self.footprint(x, z)
        if any(not (2 <= a < self.size-2 and 2 <= b < self.size-2) for a, b in cells):
            return None
        y = math.floor(y+.5)
        for level in (y+1, y, y-1):
            if any(self.solid(a, level-1, b) for a, b in cells):
                return level if self.fits(cells, level) else None
        return None

    def settle(self, position):
        """Place of the player once the blocks around have changed: pushed aside, or fallen."""
        x, y, z = position
        cells = self.footprint(x, z)
        level = math.floor(y+.5)
        if not self.fits(cells, level):
            around = sorted((math.hypot(a, b)+(6*rise if rise > 0 else -rise*.3), a, rise, b) for a in range(-5, 6)
                            for b in range(-5, 6) for rise in (0, -1, -2, -3, 1))
            for _, a, rise, b in around:
                column = [(math.floor(x)+a, math.floor(z)+b)]
                if self.fits(column, level+rise) and self.solid(column[0][0], level+rise-1, column[0][1]):
                    return [column[0][0]+.5, float(level+rise), column[0][1]+.5]
        while level > 1 and not any(self.solid(a, level-1, b) for a, b in cells):
            level -= 1
        return [x, float(level), z]

    # Streaming and meshing.
    def visible(self, position):
        cx, cz = self.chunk(math.floor(position[0]), math.floor(position[2]))
        limit = self.size//self.CHUNK
        near = {(x, z) for x in range(max(0, cx-self.NEAR), min(limit, cx+self.NEAR+1))
                for z in range(max(0, cz-self.NEAR), min(limit, cz+self.NEAR+1))}
        self.center = cx, cz
        # Far away, only the structures are drawn, over the coarse relief.
        far = {(*key, True) for key in self.built.keys()-near
               if max(abs(key[0]-cx), abs(key[1]-cz)) <= self.SITES}
        return near | far

    def faces(self, chunk):
        """Vertices of a chunk, or of its structures alone for a key which ends with True."""
        bare, chunk = len(chunk) == 3, chunk[:2]
        vertices = array("f")
        size = self.CHUNK
        x0, z0 = chunk[0]*size, chunk[1]*size
        special = any((chunk[0]+a, chunk[1]+b) in self.built for a in (-1, 0, 1) for b in (-1, 0, 1))
        heights = {(x, z): self.height(x, z) for x in range(x0-1, x0+size+1) for z in range(z0-1, z0+size+1)}
        if not special:
            self.terrain(vertices, x0, z0, heights)
            return vertices
        cells = {}
        for source in (self.base, self.changes):
            for cell, material in self.chunk_cells(source, chunk).items():
                cells[cell] = material
        seen = {}
        changes, base = self.changes, self.base

        def block(x, y, z):
            cell = (x, y, z)
            if cell not in seen:
                found = changes.get(cell, EMPTY)
                if found is EMPTY:
                    found = base.get(cell)
                    if found is None:
                        top = heights.get((x, z))
                        if top is None:
                            top = heights[x, z] = self.height(x, z)
                        found = self.ground(x, y, z, top) if y <= top else None
                seen[cell] = found
            return seen[cell]

        dug = {}
        for (x, y, z), material in cells.items():
            if material in CLEAR:
                for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
                    key = (x+a, z+b)
                    dug[key] = min(dug.get(key, y), y-1)
        todo = {cell for cell, material in cells.items() if material is not None}
        for x in range(x0, x0+size if not bare else x0):
            for z in range(z0, z0+size):
                top = heights[x, z]
                low = min(top, heights[x-1, z]+1, heights[x+1, z]+1, heights[x, z-1]+1, heights[x, z+1]+1)
                for y in range(min(low, dug.get((x, z), low)), top+1):
                    todo.add((x, y, z))
        for x, y, z in todo:
            material = block(x, y, z)
            if material is None or material == DOOR:
                continue
            for normal, corners in SIDES:
                a, b, c = normal
                other = block(x+a, y+b, z+c)
                if other not in CLEAR or other == material:
                    continue
                if material == FLUID:
                    if b == 1:
                        quad(vertices, tuple((x+i, y+.82, z+k) for i, j, k in corners), normal, material)
                    continue
                axis = 0 if a else 1 if b else 2
                corners = tuple((x+i, y+j, z+k) for i, j, k in corners)
                shades = []
                for i, j, k in corners:
                    if axis == 0:
                        around = ((x+a, j-1, k-1), (x+a, j-1, k), (x+a, j, k-1), (x+a, j, k))
                    elif axis == 1:
                        around = ((i-1, y+b, k-1), (i-1, y+b, k), (i, y+b, k-1), (i, y+b, k))
                    else:
                        around = ((i-1, j-1, z+c), (i-1, j, z+c), (i, j-1, z+c), (i, j, z+c))
                    shades.append(sum(block(*cell) not in CLEAR for cell in around))
                quad(vertices, corners, normal, material, shades)
        return vertices

    def chunk_cells(self, source, chunk):
        """Cells of a layer in a chunk. The fixed layer is indexed once."""
        if source is self.base:
            if not hasattr(self, "index"):
                self.index = {}
                for cell, material in self.base.items():
                    self.index.setdefault(self.chunk(cell[0], cell[2]), {})[cell] = material
            return self.index.get(chunk, {})
        return {cell: material for cell, material in source.items() if self.chunk(cell[0], cell[2]) == chunk}

    def terrain(self, vertices, x0, z0, heights):
        """Faces of a chunk without structures, from its heights alone."""
        size, ground, extend = self.CHUNK, self.ground, vertices.extend
        for x in range(x0, x0+size):
            for z in range(z0, z0+size):
                top = heights[x, z]
                x1, z1, y = x+1, z+1, top+1
                west, east = heights[x-1, z], heights[x+1, z]
                north, south = heights[x, z-1], heights[x, z+1]
                a = (west > top)+(south > top)+(heights[x-1, z1] > top)
                b = (east > top)+(south > top)+(heights[x1, z1] > top)
                c = (east > top)+(north > top)+(heights[x1, z-1] > top)
                d = (west > top)+(north > top)+(heights[x-1, z-1] > top)
                m = ground(x, top, z, top)
                va, vb = (x, y, z1, 0, 1, 0, m, a), (x1, y, z1, 0, 1, 0, m, b)
                vc, vd = (x1, y, z, 0, 1, 0, m, c), (x, y, z, 0, 1, 0, m, d)
                extend(va+vb+vc+va+vc+vd if a+c <= b+d else vb+vc+vd+vb+vd+va)
                for low, nx, nz, p, q, r, t in ((east, 1, 0, x1, z, x1, z1), (west, -1, 0, x, z1, x, z),
                                                (south, 0, 1, x1, z1, x, z1), (north, 0, -1, x, z, x1, z)):
                    for level in range(low+1, y):
                        m = ground(x, level, z, top)
                        dark = 2 if level == low+1 else 0
                        va = (p, level, q, nx, 0, nz, m, dark)
                        vc = (r, level+1, t, nx, 0, nz, m, 0)
                        extend(va+(p, level+1, q, nx, 0, nz, m, 0)+vc+va+vc+(r, level, t, nx, 0, nz, m, dark))


class Terrain:
    """Graphics handles of the chunks and of the distant relief."""

    def __init__(self):
        self.handles = {}
        self.empty = set()      # chunks without anything to draw
        self.stale = set()
        self.far = None
        self.reach = 0          # rings of chunks ready around the player

    def release(self, ui):
        for handle in self.handles.values():
            ui.mesh_release(handle)
        self.handles.clear()
        self.empty.clear()
        if self.far is not None:
            ui.mesh_release(self.far)
            self.far = None

    def distant(self, ui, world):
        """Coarse relief of the whole map, hidden close to the player by the shader."""
        step, size = 8, world.size
        points = {(x, z): world.height(min(x, size-1), min(z, size-1))+.7
                  for x in range(0, size+1, step) for z in range(0, size+1, step)}
        vertices = array("f")
        for x in range(0, size, step):
            for z in range(0, size, step):
                a, b = points[x, z+step], points[x+step, z+step]
                c, d = points[x+step, z], points[x, z]
                nx, nz = (a+d-b-c)/2, (c+d-a-b)/2
                length = math.sqrt(nx*nx+nz*nz+step*step)
                quad(vertices, ((x, a, z+step), (x+step, b, z+step), (x+step, c, z), (x, d, z)),
                     (nx/length, step/length, nz/length), FAR)
        self.far = ui.mesh_upload(vertices)

    def sync(self, ui, world, position, params, hurry=1.):
        """Mesh the missing chunks, closest first, and return the draws."""
        if self.far is None:
            self.distant(ui, world)
        visible = world.visible(position)
        for key in [key for key in self.handles if key not in visible]:
            ui.mesh_release(self.handles.pop(key))
        self.empty &= visible
        cx, cz = world.center
        # A changed chunk can be drawn in full or by its structures alone: mark each version.
        for key in world.dirty:
            self.stale.update((key, (*key, True)))
        world.dirty.clear()
        known = self.handles.keys() | self.empty
        self.stale &= known
        work = sorted((key for key in visible if key not in known or key in self.stale),
                      key=lambda key: ((key[0]-cx)**2+(key[1]-cz)**2, key))
        end = time.perf_counter()+world.BUDGET*hurry
        for key in work:
            vertices = world.faces(key)
            self.stale.discard(key)
            self.empty.discard(key)
            if not vertices:
                self.empty.add(key)
                if key in self.handles:
                    ui.mesh_release(self.handles.pop(key))
            elif key in self.handles:
                ui.mesh_update(self.handles[key], vertices)
            else:
                self.handles[key] = ui.mesh_upload(vertices)
            if time.perf_counter() > end:
                break
        known = self.handles.keys() | self.empty
        missing = [max(abs(key[0]-cx), abs(key[1]-cz)) for key in visible if len(key) == 2 and key not in known]
        self.reach = min(missing, default=world.NEAR+1)-1
        return [{"mesh": handle, "params": params} for _, handle in sorted(self.handles.items())
                ]+[{"mesh": self.far, "params": params}]
