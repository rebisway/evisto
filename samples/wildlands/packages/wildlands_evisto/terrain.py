import math

from .biomes import HIGHLANDS, MEADOW, WOODLAND, classify

HEIGHT, CHUNK = 24, 9
SIZES = (36, 54, 72)                    # blocks along each side of a world; the camp is in the first 36
# SCALE: scene units per block. The near plane of ui.mesh (0.3 unit) must stay inside the collision box.
SEA, SCALE = 5, 1.25
EMPTY, GRASS, EARTH, STONE, LOG, LEAVES, PLANK, ORE, WATER, SAND, BEDROCK = range(11)
HOTBAR = (LOG, PLANK, STONE, EARTH, LEAVES, ORE)
NAMES = {LOG: "Timber", PLANK: "Planks", STONE: "Stone", EARTH: "Earth",
         LEAVES: "Leaves", ORE: "Copper", GRASS: "Turf", SAND: "Sand",
         WATER: "Water", BEDROCK: "Bedrock"}
SWATCHES = ("#8d5f3d", "#d9a770", "#9aa9b0", "#ac7952", "#6a9c5e", "#d48b60")
SAVE = "wildlands_save"
START_TREE = (18, 21)
FACES = (
    ((1, 0, 0), ((1,0,0),(1,1,0),(1,1,1),(1,0,1))),
    ((-1, 0, 0), ((0,0,1),(0,1,1),(0,1,0),(0,0,0))),
    ((0, 1, 0), ((0,1,1),(1,1,1),(1,1,0),(0,1,0))),
    ((0, -1, 0), ((0,0,0),(1,0,0),(1,0,1),(0,0,1))),
    ((0, 0, 1), ((0,0,1),(1,0,1),(1,1,1),(0,1,1))),
    ((0, 0, -1), ((1,0,0),(0,0,0),(0,1,0),(1,1,0))),
)
TRIS = (0, 1, 2, 0, 2, 3)

def clamp(x, low, high):
    return max(low, min(high, x))

def hash_grid(seed, x, z, y=0):
    n = (seed ^ (x * 374761393) ^ (z * 668265263) ^ (y * 1442695041)) & 0xffffffff
    n = ((n ^ (n >> 13)) * 1274126177) & 0xffffffff
    return ((n ^ (n >> 16)) & 0xffff) / 65535

def noise(seed, x, z):
    ix, iz = math.floor(x), math.floor(z)
    a, b = x-ix, z-iz
    a, b = a*a*(3-2*a), b*b*(3-2*b)
    c, d = hash_grid(seed,ix,iz), hash_grid(seed,ix,iz+1)
    e, f = hash_grid(seed,ix+1,iz), hash_grid(seed,ix+1,iz+1)
    return (c+(e-c)*a)*(1-b)+(d+(f-d)*a)*b


def quad(mesh, x, y, z, corners, material, size=1, drop=0):
    points = tuple(((x+a*size)*SCALE, (y+b*size-drop)*SCALE,
                    (z+c*size)*SCALE, material, 0.0) for a,b,c in corners)
    mesh.extend(points[i] for i in TRIS)

def sky(x, z):
    """A box around the block column (x, z); each vertex carries that centre for the shader."""
    mesh = []
    for _, corners in FACES:
        quad(mesh, x-26, -16, z-26, corners[::-1], 11, 52)
    return [vertex[:4]+(float(x*256+z),) for vertex in mesh]

class World:
    def __init__(self, seed, generation=2, side=SIZES[0]):
        self.side = side
        self.seed = seed
        self.generation = generation
        self.blocks = bytearray(side*side*HEIGHT)
        self.heights = {}
        self.biomes = {}
        self.chunks = {}
        self.all_chunks = {(x,z) for x in range(side//CHUNK) for z in range(side//CHUNK)}
        self.dirty = set(self.all_chunks)
        self.mesh = []
        self.mesh_key = None
        self.edits = {}
        phase = seed % 100 / 18
        for x in range(side):
            for z in range(side):
                bank = abs(x - (8.5 + 2.7*math.sin(z*.145+phase)))
                hills = 4.8*noise(seed,x/12,z/12)+3.4*noise(seed+7,x/6,z/6)
                ridge = 3.2*max(0,(x-23)/13)*noise(seed+13,x/8,z/11)
                height = int(3.8+hills+ridge-5.0*max(0,1-bank/5))
                damp = noise(seed+91,x/10,z/10)
                biome = classify(x,z,bank,height,damp,SEA)
                clearing = max(abs(x-18), abs(z-18))
                if generation >= 2:
                    if biome == HIGHLANDS:
                        height += int(6*clamp((x-23)/9,0,1)*(.45+.55*noise(seed+31,x/6,z/9)))
                    elif bank < 2:
                        height = min(height,SEA-1)
                if clearing <= 4:
                    height = 7
                elif clearing == 5:
                    height = int((height+7)/2)
                height = int(clamp(height, 2, 16))
                self.heights[x,z] = height
                self.biomes[x,z] = biome
                for y in range(height+1):
                    material = STONE
                    if y == 0:
                        material = BEDROCK
                    elif y == height:
                        material = SAND if height <= SEA+1 and bank < 6 else GRASS
                        if generation >= 2 and biome == HIGHLANDS and (height >= 12 or damp < .53):
                            material = STONE
                    elif y >= height-2:
                        material = EARTH
                    elif hash_grid(seed+5,x,z,y) > .947:
                        material = ORE
                    self.blocks[self.index(x,y,z)] = material
                for y in range(height+1, SEA+1):
                    self.blocks[self.index(x,y,z)] = WATER
        for x in range(2,side-2):
            for z in range(2,side-2):
                if max(abs(x-18),abs(z-18)) <= 5 or self.heights[x,z] <= SEA+1:
                    continue
                damp = noise(seed+91,x/10,z/10)
                biome = self.biomes[x,z]
                density = .967-.024*damp
                if generation >= 2:
                    density = {WOODLAND:.912, MEADOW:.986}.get(biome,.996)
                if hash_grid(seed+32,x,z) > density:
                    pine = generation >= 2 and biome == WOODLAND
                    self.tree(x,z,3+int(2.4*hash_grid(seed+51,x,z))+2*pine,pine)
        self.tree(*START_TREE, 5)
        for x,y,z,material in ((21,8,19,STONE),(22,8,19,STONE),(22,8,20,STONE),
                               (22,9,19,STONE),(23,8,19,ORE),(22,9,20,STONE)):
            self.blocks[self.index(x,y,z)] = material
        self.base = bytes(self.blocks)

    def inside(self, x, y, z):
        return 0 <= x < self.side and 0 <= y < HEIGHT and 0 <= z < self.side

    def index(self, x, y, z):
        return (x*self.side+z)*HEIGHT+y

    def tree(self, x, z, height, pine=False):
        bottom = self.heights[x,z]+1
        for y in range(bottom, bottom+height):
            self.blocks[self.index(x,y,z)] = LOG
        crown = ((-3,2),(-2,1),(-1,2),(0,1),(1,0)) if pine else ((-2,2),(-1,2),(0,1),(1,0))
        for dy, radius in crown:
            y = bottom+height+dy
            for a in range(-radius,radius+1):
                for b in range(-radius,radius+1):
                    if abs(a)+abs(b) > radius+1:
                        continue
                    if not self.inside(x+a,y,z+b):
                        continue
                    i = self.index(x+a,y,z+b)
                    if not self.blocks[i]:
                        self.blocks[i] = LEAVES

    def block(self, x, y, z):
        return self.blocks[self.index(x,y,z)] if self.inside(x,y,z) else EMPTY

    def biome_at(self, x, z):
        return self.biomes[int(clamp(x,0,self.side-1)),int(clamp(z,0,self.side-1))]

    def walking_floor(self, x, z, near):
        if not (1 <= x < self.side-1 and 1 <= z < self.side-1):
            return None
        for height in (near,near+1,near-1):
            if (0 < height < HEIGHT and self.block(x,height-1,z) not in (EMPTY,WATER,LEAVES,LOG)
                    and self.block(x,height,z) == EMPTY and self.block(x,height+1,z) == EMPTY):
                return height
        return None

    def change(self, x, y, z, material):
        i = self.index(x,y,z)
        self.blocks[i] = material
        if self.base[i] == material:
            self.edits.pop(i, None)
        else:
            self.edits[i] = material
        for dx,dz in ((0,0),(-1,0),(1,0),(0,-1),(0,1)):
            if 0 <= x+dx < self.side and 0 <= z+dz < self.side:
                self.dirty.add(((x+dx)//CHUNK,(z+dz)//CHUNK))
        self.mesh_key = None

    def build_chunk(self, cx, cz):
        mesh = []
        tops = {}
        for x in range(cx*CHUNK,(cx+1)*CHUNK):
            for z in range(cz*CHUNK,(cz+1)*CHUNK):
                for y in range(HEIGHT):
                    material = self.blocks[self.index(x,y,z)]
                    if not material:
                        continue
                    tone = material
                    if material == GRASS:
                        tone = 12 if self.biomes[x,z] == WOODLAND else 13 if self.biomes[x,z] == HIGHLANDS else GRASS
                    for (dx,dy,dz), corners in FACES:
                        if y == 0 and dy < 0:
                            continue
                        neighbor = self.block(x+dx,y+dy,z+dz)
                        if neighbor and (neighbor != WATER or material == WATER):
                            continue
                        if dy > 0:
                            tops.setdefault((y,tone),set()).add((x,z))
                        elif material != WATER or dy == 0:
                            quad(mesh,x,y,z,corners,tone,drop=.13 if material == WATER else 0)
        # Merge level surfaces in the chunk; procedural textures still use world coordinates.
        for (y,material), cells in tops.items():
            height = (y+1-(.13 if material == WATER else 0))*SCALE
            while cells:
                x,z = min(cells)
                end_x, end_z = x+1, z+1
                while (end_x,z) in cells:
                    end_x += 1
                while all((a,end_z) in cells for a in range(x,end_x)):
                    end_z += 1
                cells.difference_update((a,b) for a in range(x,end_x) for b in range(z,end_z))
                corners = tuple((a*SCALE,height,b*SCALE,material,0.0)
                                for a,b in ((x,end_z),(end_x,end_z),(end_x,z),(x,z)))
                mesh.extend(corners[i] for i in TRIS)
        return mesh

    def geometry(self, x, z):
        key = (int(x)//CHUNK,int(z)//CHUNK)
        if self.mesh_key == key:
            return self.mesh
        mesh = sky(int(x), int(z))
        nearby = sorted(self.all_chunks,key=lambda p: ((p[0]-key[0])**2+(p[1]-key[1])**2,p))
        for chunk in nearby:
            if chunk in self.dirty:
                self.chunks[chunk] = self.build_chunk(*chunk)
                self.dirty.discard(chunk)
            faces = self.chunks[chunk]
            remaining = 60000-len(mesh)
            mesh.extend(faces[:remaining])
            if len(mesh) == 60000:
                break
        self.mesh, self.mesh_key = mesh, key
        return mesh
