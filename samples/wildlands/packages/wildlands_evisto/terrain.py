import math

from .biomes import HIGHLANDS, MEADOW, WOODLAND, classify
from . import watchtower

CHUNK = 9
MIN_HEIGHT, MAX_HEIGHT = 24, 128        # the blocks beyond 24 are depth under the ground
MIN_SIDE, MAX_SIDE = 36, 2000           # width (x) and length (z) in blocks; the camp is in the first 36
VIEW = 4                                # chunks shown on each side of the player
BUDGET = 5                              # distant chunk meshes built per frame
MAX_VERTICES = 60000
# SCALE: scene units per block. The near plane of ui.mesh (0.3 unit) must stay inside the collision box.
SEA, SCALE = 5, 1.25
EMPTY, GRASS, EARTH, STONE, LOG, LEAVES, PLANK, ORE, WATER, SAND, BEDROCK = range(11)
HOTBAR = (LOG, PLANK, STONE, EARTH, LEAVES, ORE)
CREATIVE_BAR = (*HOTBAR, GRASS, SAND)
NAMES = {LOG: "Timber", PLANK: "Planks", STONE: "Stone", EARTH: "Earth",
         LEAVES: "Leaves", ORE: "Copper", GRASS: "Turf", SAND: "Sand",
         WATER: "Water", BEDROCK: "Bedrock"}
SWATCHES = ("#8d5f3d", "#d9a770", "#9aa9b0", "#ac7952", "#6a9c5e", "#d48b60", "#8ba94f", "#dec38e")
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

def sky(eye):
    """A box around the eye, beyond the farthest chunk shown."""
    mesh = []
    for _, corners in FACES:
        quad(mesh, eye[0]-36, eye[1]-36, eye[2]-36, corners[::-1], 11, 72)
    return mesh

def mirror(v):
    """Repeats the biome layout of the first 36 blocks back and forth over large worlds."""
    return 36-abs(36-v%72)

class World:
    """Blocks are generated chunk by chunk, when first read."""
    def __init__(self, seed, generation=2, width=MIN_SIDE, length=MIN_SIDE, height=MIN_HEIGHT, flat=False, tower=False):
        self.width, self.length, self.height = width, length, height
        self.depth = height-MIN_HEIGHT     # raises the whole landscape
        self.sea = SEA+self.depth
        self.seed = seed
        self.generation = generation
        self.flat = flat
        self.tower = tower
        self.phase = seed % 100 / 18
        self.columns = {}           # (x,z) -> height, biome, river distance, damp
        self.chunks = {}            # (cx,cz) -> blocks
        self.meshes = {}
        self.mesh = []
        self.mesh_key = None
        self.edits = {}             # index -> material, the part which is saved
        self.chunk_edits = {}       # (cx,cz) -> indices of self.edits

    def column(self, x, z):
        if self.tower:
            return watchtower.ground(x,z), MEADOW, 100, 0
        if self.flat:
            return 7+self.depth, MEADOW, 100, 0
        found = self.columns.get((x,z))
        if found:
            return found
        seed, generation = self.seed, self.generation
        u, v = mirror(x), mirror(z)
        bank = abs(u - (8.5 + 2.7*math.sin(z*.145+self.phase)))
        hills = 4.8*noise(seed,x/12,z/12)+3.4*noise(seed+7,x/6,z/6)
        ridge = 3.2*max(0,(u-23)/13)*noise(seed+13,x/8,z/11)
        height = int(3.8+hills+ridge-5.0*max(0,1-bank/5))
        damp = noise(seed+91,x/10,z/10)
        biome = classify(u,v,bank,height,damp,SEA)
        clearing = max(abs(x-18), abs(z-18))
        if generation >= 2:
            if biome == HIGHLANDS:
                height += int(6*clamp((u-23)/9,0,1)*(.45+.55*noise(seed+31,x/6,z/9)))
            elif bank < 2:
                height = min(height,SEA-1)
        if clearing <= 4:
            height = 7
        elif clearing == 5:
            height = int((height+7)/2)
        found = self.columns[x,z] = (int(clamp(height,2,16))+self.depth, biome, bank, damp)
        return found

    def height_at(self, x, z):
        return self.column(x,z)[0]

    def generate(self, cx, cz):
        if self.tower:
            data = watchtower.chunk(self,cx,cz)
        elif self.flat:
            surface = self.height_at(0,0)
            profile = bytes([BEDROCK])+bytes([STONE])*(surface-3)+bytes([EARTH,EARTH,GRASS])
            data = bytearray(profile.ljust(self.height,b"\0")*(CHUNK*CHUNK))
        else:
            data = self.landscape(cx,cz)
        for i in self.chunk_edits.get((cx,cz),()):
            column, y = divmod(i,self.height)
            x,z = divmod(column,self.length)
            local = ((x%CHUNK)*CHUNK+z%CHUNK)*self.height+y
            data[local] = self.edits[i]
        self.chunks[cx,cz] = data
        return data

    def landscape(self, cx, cz):
        data = bytearray(CHUNK*CHUNK*self.height)
        x0, z0 = cx*CHUNK, cz*CHUNK
        seed, generation = self.seed, self.generation

        def put(x, y, z, material, keep=False):
            a, b = x-x0, z-z0
            if 0 <= a < CHUNK and 0 <= b < CHUNK and self.inside(x,y,z):
                i = (a*CHUNK+b)*self.height+y
                if not (keep and data[i]):
                    data[i] = material

        for x in range(x0, min(x0+CHUNK,self.width)):
            for z in range(z0, min(z0+CHUNK,self.length)):
                height, biome, bank, damp = self.column(x,z)
                for y in range(height+1):
                    material = STONE
                    if y == 0:
                        material = BEDROCK
                    elif y == height:
                        material = SAND if height <= self.sea+1 and bank < 6 else GRASS
                        if generation >= 2 and biome == HIGHLANDS and (height >= 12+self.depth or damp < .53):
                            material = STONE
                    elif y >= height-2:
                        material = EARTH
                    elif hash_grid(seed+5,x,z,y) > .947:
                        material = ORE
                    put(x,y,z,material)
                for y in range(height+1, self.sea+1):
                    put(x,y,z,WATER)

        def tree(x, z, height, pine=False):
            bottom = self.height_at(x,z)+1
            for y in range(bottom, bottom+height):
                put(x,y,z,LOG)
            crown = ((-3,2),(-2,1),(-1,2),(0,1),(1,0)) if pine else ((-2,2),(-1,2),(0,1),(1,0))
            for dy, radius in crown:
                for a in range(-radius,radius+1):
                    for b in range(-radius,radius+1):
                        if abs(a)+abs(b) <= radius+1:
                            put(x+a,bottom+height+dy,z+b,LEAVES,keep=True)

        # crowns reach two blocks beyond their trunk, hence the margin
        for x in range(max(2,x0-2), min(self.width-2,x0+CHUNK+2)):
            for z in range(max(2,z0-2), min(self.length-2,z0+CHUNK+2)):
                height, biome, bank, damp = self.column(x,z)
                if max(abs(x-18),abs(z-18)) <= 5 or height <= self.sea+1:
                    continue
                density = .967-.024*damp
                if generation >= 2:
                    density = {WOODLAND:.912, MEADOW:.986}.get(biome,.996)
                if hash_grid(seed+32,x,z) > density:
                    pine = generation >= 2 and biome == WOODLAND
                    tree(x,z,3+int(2.4*hash_grid(seed+51,x,z))+2*pine,pine)
        tree(*START_TREE, 5)
        for x,y,z,material in ((21,8,19,STONE),(22,8,19,STONE),(22,8,20,STONE),
                               (22,9,19,STONE),(23,8,19,ORE),(22,9,20,STONE)):
            put(x,y+self.depth,z,material)
        return data

    def inside(self, x, y, z):
        return 0 <= x < self.width and 0 <= y < self.height and 0 <= z < self.length

    def index(self, x, y, z):
        return (x*self.length+z)*self.height+y

    def block(self, x, y, z):
        if not self.inside(x,y,z):
            return EMPTY
        cx, a = divmod(x,CHUNK)
        cz, b = divmod(z,CHUNK)
        data = self.chunks.get((cx,cz)) or self.generate(cx,cz)
        return data[(a*CHUNK+b)*self.height+y]

    def biome_at(self, x, z):
        return self.column(int(clamp(x,0,self.width-1)),int(clamp(z,0,self.length-1)))[1]

    def walking_floor(self, x, z, near):
        if not (1 <= x < self.width-1 and 1 <= z < self.length-1):
            return None
        for height in (near,near+1,near-1):
            if (0 < height < self.height and self.block(x,height-1,z) not in (EMPTY,WATER,LEAVES,LOG)
                    and self.block(x,height,z) == EMPTY and self.block(x,height+1,z) == EMPTY):
                return height
        return None

    def set_edit(self, x, y, z, material):
        """Records a change, applied again when the chunk is generated."""
        i = self.index(x,y,z)
        self.edits[i] = material
        self.chunk_edits.setdefault((x//CHUNK,z//CHUNK),set()).add(i)

    def change(self, x, y, z, material):
        self.block(x,y,z)                       # makes sure the chunk exists
        self.chunks[x//CHUNK,z//CHUNK][((x%CHUNK)*CHUNK+z%CHUNK)*self.height+y] = material
        self.set_edit(x,y,z,material)
        for dx,dz in ((0,0),(-1,0),(1,0),(0,-1),(0,1)):
            self.meshes.pop(((x+dx)//CHUNK,(z+dz)//CHUNK),None)
        self.mesh_key = None

    def lowest_shown(self, x, z, edited):
        """Blocks under this height are buried on all sides: deep worlds skip them."""
        if not (0 < x < self.width-1 and 0 < z < self.length-1):
            return 0
        ground = min(self.height_at(x+a,z+b) for a,b in ((0,0),(1,0),(-1,0),(0,1),(0,-1)))
        return max(0,min(ground,edited-1))

    def build_chunk(self, cx, cz):
        mesh = []
        tops = {}
        edited = min((i%self.height for a in (-1,0,1) for b in (-1,0,1)
                      for i in self.chunk_edits.get((cx+a,cz+b),())), default=self.height)
        for x in range(cx*CHUNK,min((cx+1)*CHUNK,self.width)):
            for z in range(cz*CHUNK,min((cz+1)*CHUNK,self.length)):
                for y in range(self.lowest_shown(x,z,edited),self.height):
                    material = self.block(x,y,z)
                    if not material:
                        continue
                    tone = material
                    if material == GRASS:
                        tone = 12 if self.column(x,z)[1] == WOODLAND else 13 if self.column(x,z)[1] == HIGHLANDS else GRASS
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

    def geometry(self, x, z, yaw, pitch):
        """Terrain around the player, nearest chunks first. It extends over the following frames."""
        px, pz = x/CHUNK, z/CHUNK
        # chunks behind the player are left out, unless the view looks down on them
        heading = int(yaw/(math.pi/8)) if abs(pitch) < .9 else None
        key = (int(px), int(pz), heading)
        if self.mesh_key == key:
            return self.mesh
        forward = None if heading is None else (math.sin((heading+.5)*math.pi/8), math.cos((heading+.5)*math.pi/8))
        shown = []
        for cx in range(max(0,int(px)-VIEW), min((self.width-1)//CHUNK,int(px)+VIEW)+1):
            for cz in range(max(0,int(pz)-VIEW), min((self.length-1)//CHUNK,int(pz)+VIEW)+1):
                dx, dz = cx+.5-px, cz+.5-pz
                distance = math.hypot(dx,dz)
                if forward and distance > 1.6 and dx*forward[0]+dz*forward[1] < -.25*distance:
                    continue
                shown.append((distance,cx,cz))
        mesh, built, complete = [], 0, True
        for distance, cx, cz in sorted(shown):
            faces = self.meshes.get((cx,cz))
            if faces is None:
                if distance > 1.6 and built >= BUDGET:
                    complete = False
                    continue
                faces = self.meshes[cx,cz] = self.build_chunk(cx,cz)
                built += 1
            mesh.extend(faces[:MAX_VERTICES-len(mesh)])
            if len(mesh) == MAX_VERTICES:
                break
        # meshes left far behind are dropped, a long walk would keep them all
        for cx, cz in [c for c in self.meshes if max(abs(c[0]-px),abs(c[1]-pz)) > VIEW+3]:
            del self.meshes[cx,cz]
        self.mesh, self.mesh_key = mesh, key if complete else None
        return mesh
