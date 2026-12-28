import math

SIDE, HEIGHT, CHUNK = 36, 24, 9
SEA, SCALE = 5, 0.25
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

def inside(x, y, z):
    return 0 <= x < SIDE and 0 <= y < HEIGHT and 0 <= z < SIDE

def index(x, y, z):
    return (x*SIDE+z)*HEIGHT+y

def quad(mesh, x, y, z, corners, material, size=1, drop=0):
    points = tuple(((x+a*size)*SCALE, (y+b*size-drop)*SCALE,
                    (z+c*size)*SCALE, material, 0.0) for a,b,c in corners)
    mesh.extend(points[i] for i in TRIS)

SKY = []
for normal, corners in FACES:
    quad(SKY, -32, -40, -32, corners[::-1], 11, 100)

class World:
    def __init__(self, seed):
        self.seed = seed
        self.blocks = bytearray(SIDE*SIDE*HEIGHT)
        self.heights = {}
        self.chunks = {}
        self.all_chunks = {(x,z) for x in range(SIDE//CHUNK) for z in range(SIDE//CHUNK)}
        self.dirty = set(self.all_chunks)
        self.mesh = SKY[:]
        self.mesh_key = None
        self.edits = {}
        phase = seed % 100 / 18
        for x in range(SIDE):
            for z in range(SIDE):
                bank = abs(x - (8.5 + 2.7*math.sin(z*.145+phase)))
                hills = 4.8*noise(seed,x/12,z/12)+3.4*noise(seed+7,x/6,z/6)
                ridge = 3.2*max(0,(x-23)/13)*noise(seed+13,x/8,z/11)
                height = int(3.8+hills+ridge-5.0*max(0,1-bank/5))
                clearing = max(abs(x-18), abs(z-18))
                if clearing <= 4:
                    height = 7
                elif clearing == 5:
                    height = int((height+7)/2)
                height = int(clamp(height, 2, 16))
                self.heights[x,z] = height
                for y in range(height+1):
                    material = STONE
                    if y == 0:
                        material = BEDROCK
                    elif y == height:
                        material = SAND if height <= SEA+1 and bank < 6 else GRASS
                    elif y >= height-2:
                        material = EARTH
                    elif hash_grid(seed+5,x,z,y) > .947:
                        material = ORE
                    self.blocks[index(x,y,z)] = material
                for y in range(height+1, SEA+1):
                    self.blocks[index(x,y,z)] = WATER
        for x in range(2,SIDE-2):
            for z in range(2,SIDE-2):
                if max(abs(x-18),abs(z-18)) <= 5 or self.heights[x,z] <= SEA+1:
                    continue
                biome = noise(seed+91,x/10,z/10)
                if hash_grid(seed+32,x,z) > .967-.024*biome:
                    self.tree(x,z,3+int(2.4*hash_grid(seed+51,x,z)))
        self.tree(*START_TREE, 5)
        for x,y,z,material in ((21,8,19,STONE),(22,8,19,STONE),(22,8,20,STONE),
                               (22,9,19,STONE),(23,8,19,ORE),(22,9,20,STONE)):
            self.blocks[index(x,y,z)] = material
        self.base = bytes(self.blocks)

    def tree(self, x, z, height):
        bottom = self.heights[x,z]+1
        for y in range(bottom, bottom+height):
            self.blocks[index(x,y,z)] = LOG
        for dy, radius in ((-2,2),(-1,2),(0,1),(1,0)):
            y = bottom+height+dy
            for a in range(-radius,radius+1):
                for b in range(-radius,radius+1):
                    if abs(a)+abs(b) > radius+1:
                        continue
                    i = index(x+a,y,z+b)
                    if not self.blocks[i]:
                        self.blocks[i] = LEAVES

    def block(self, x, y, z):
        return self.blocks[index(x,y,z)] if inside(x,y,z) else EMPTY

    def change(self, x, y, z, material):
        i = index(x,y,z)
        self.blocks[i] = material
        if self.base[i] == material:
            self.edits.pop(i, None)
        else:
            self.edits[i] = material
        for dx,dz in ((0,0),(-1,0),(1,0),(0,-1),(0,1)):
            if 0 <= x+dx < SIDE and 0 <= z+dz < SIDE:
                self.dirty.add(((x+dx)//CHUNK,(z+dz)//CHUNK))
        self.mesh_key = None

    def build_chunk(self, cx, cz):
        mesh = []
        tops = {}
        for x in range(cx*CHUNK,(cx+1)*CHUNK):
            for z in range(cz*CHUNK,(cz+1)*CHUNK):
                for y in range(HEIGHT):
                    material = self.blocks[index(x,y,z)]
                    if not material:
                        continue
                    for (dx,dy,dz), corners in FACES:
                        if y == 0 and dy < 0:
                            continue
                        neighbor = self.block(x+dx,y+dy,z+dz)
                        if neighbor and (neighbor != WATER or material == WATER):
                            continue
                        if dy > 0:
                            tops.setdefault((y,material),set()).add((x,z))
                        elif material != WATER or dy == 0:
                            quad(mesh,x,y,z,corners,material,drop=.13 if material == WATER else 0)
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
        for chunk in self.dirty:
            self.chunks[chunk] = self.build_chunk(*chunk)
        self.dirty.clear()
        mesh = SKY[:]
        nearby = sorted(self.all_chunks,key=lambda p: ((p[0]-key[0])**2+(p[1]-key[1])**2,p))
        for chunk in nearby:
            faces = self.chunks[chunk]
            remaining = 60000-len(mesh)
            mesh.extend(faces[:remaining])
            if len(mesh) == 60000:
                break
        self.mesh, self.mesh_key = mesh, key
        return mesh
