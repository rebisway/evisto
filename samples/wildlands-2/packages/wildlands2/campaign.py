"""Deterministic terrain and sparse checkpoints for the shared campaign map."""

import math
from functools import lru_cache

from .archives import DECK, Archives, archive_architecture
from .awakening import Awakening
from .depths import SILL, Depths, depths_architecture
from .forge import AncientForge, forge_architecture
from .islands import SkyIslands, islands_architecture
from .observatory import Observatory, observatory_architecture
from .power_grid import PowerGrid, plateau_architecture
from .sanctuary import Sanctuary, sanctuary_architecture
from .temple import WaterTemple, temple_architecture
from .valley_decor import LEAVES, MASONRY, valley_landmarks
from .village import ForgottenVillage, village_architecture
from .world import CHUNK, COPPER, FACES, FLOWER, GRASS, LIT, PLANK, STONE, TUFT, WATER, World

SIZE = 2048
HEIGHT = 256
GROUND = 72
RADIUS = 6
SAVE_KEY = "wildlands2_builders_world"
AWAKENING = "awakening"
VILLAGE = "forgotten-village"
FORGE = "ancient-forge"
TEMPLE = "water-temple"
OBSERVATORY = "observatory"
DEPTHS = "depths"
GRID = "power-grid"
ISLANDS = "floating-islands"
ARCHIVES = "ancient-memory"
SANCTUARY = "great-return"
ORIGINS = {AWAKENING:(1008,960), VILLAGE:(1021,1030), FORGE:(1021,1094),
           TEMPLE:(1021,1164), OBSERVATORY:(1028,1236), DEPTHS:(1028,1306), GRID:(1028,1416), ISLANDS:(1028,1486), ARCHIVES:(1028,1600), SANCTUARY:(1028,1676)}
TRAIL_START = 1036
TRAIL_END = 1037


class District:
    def __init__(self, name, quest):
        self.x, self.z = ORIGINS[name]
        self.quest = quest
        self.width = len(quest.data["rows"][0])
        self.depth = len(quest.data["rows"])
        self.original = type(quest)(quest.data,{}).blocks

    def contains(self, x, z):
        return self.x <= x < self.x+self.width and self.z <= z < self.z+self.depth

    def local(self, position):
        x,y,z = position
        return [x-self.x, y-GROUND, z-self.z]

    def position(self, local):
        x,y,z = local
        return [x+self.x, y+GROUND, z+self.z]

    def changes(self):
        blocks = self.quest.blocks
        return [[x+self.x,y+GROUND,z+self.z,blocks.get((x,y,z))]
                for x,y,z in sorted(self.original.keys() | blocks.keys())
                if self.original.get((x,y,z)) != blocks.get((x,y,z))]


class Campaign:
    def __init__(self, maps, saved):
        self.districts = {
            AWAKENING: District(AWAKENING, Awakening(maps[AWAKENING], saved.get(AWAKENING, {}))),
            VILLAGE: District(VILLAGE, ForgottenVillage(maps[VILLAGE],saved)),
            FORGE: District(FORGE, AncientForge(maps[FORGE],saved)),
            TEMPLE: District(TEMPLE, WaterTemple(maps[TEMPLE],saved)),
            OBSERVATORY: District(OBSERVATORY, Observatory(maps[OBSERVATORY],saved)),
            DEPTHS: District(DEPTHS, Depths(maps[DEPTHS],saved)),
            GRID: District(GRID, PowerGrid(maps[GRID],saved)),
            ISLANDS: District(ISLANDS, SkyIslands(maps[ISLANDS],saved)),
            ARCHIVES: District(ARCHIVES, Archives(maps[ARCHIVES],saved)),
            SANCTUARY: District(SANCTUARY, Sanctuary(maps[SANCTUARY],saved)),
        }
        for district in self.districts.values():
            if hasattr(district.quest,"rig"):
                district.quest.rig.shift = district.x,GROUND,district.z
        for x,y,z,material in saved.get("blocks", []):
            district = self.district_at(x,z)
            if (district is None or not 0 <= y < HEIGHT
                    or (district is self.districts[VILLAGE] and "village" not in saved)):
                continue
            cell = (x-district.x,y-GROUND,z-district.z)
            if district is self.districts[SANCTUARY] and district.quest.stage==10:
                px,py,pz = district.quest.layout["portal"]
                if cell[0]-px in (-2,1,3) and cell[2]==pz-2 and 0<=cell[1]-py<3 and material in (COPPER,LIT):
                    continue
            if material is None:
                district.quest.blocks.pop(cell, None)
            else:
                district.quest.blocks[cell] = material
        self.torches = set(map(tuple,saved.get("torches",[])))
        self.dirty = set()
        self.loaded = set()
        self.center = None
        self.radius, self.grass = RADIUS, True   # see settings.VALLEY
        self.bridge_was_open = False
        self.sanctuary_pass_was_open = False
        self.landmarks = valley_landmarks(GROUND, STONE, PLANK, LIT)
        # Ruined ribs flank the road without narrowing its two walking lanes.
        for z,height in ((1000,7),(1008,5),(1018,8)):
            for x in (1032,1041):
                for y in range(GROUND+1,GROUND+height):
                    self.landmarks[x,y,z] = MASONRY
            if height == 8:
                for x in range(1032,1042):
                    self.landmarks[x,GROUND+height-1,z] = MASONRY
        village = self.districts[VILLAGE]
        self.landmarks.update({(x+village.x,y+GROUND,z+village.z):material
                               for (x,y,z),material in village_architecture().items()})
        forge = self.districts[FORGE]
        self.landmarks.update({(x+forge.x,y+GROUND,z+forge.z):material
                               for (x,y,z),material in forge_architecture().items()})
        temple = self.districts[TEMPLE]
        self.landmarks.update({(x+temple.x,y+GROUND,z+temple.z):material
                               for (x,y,z),material in temple_architecture().items()})
        observatory = self.districts[OBSERVATORY]
        self.landmarks.update({(x+observatory.x,y+GROUND,z+observatory.z):material
                               for (x,y,z),material in observatory_architecture().items()})
        depths = self.districts[DEPTHS]
        self.landmarks.update({(x+depths.x,y+GROUND,z+depths.z):material
                               for (x,y,z),material in depths_architecture().items()})
        grid = self.districts[GRID]
        self.landmarks.update({(x+grid.x,y+GROUND,z+grid.z):material
                               for (x,y,z),material in plateau_architecture(grid.quest.layout["relays"]).items()})
        islands = self.districts[ISLANDS]
        self.landmarks.update({(x+islands.x,y+GROUND,z+islands.z):material
                               for (x,y,z),material in islands_architecture(islands.quest.layout).items()})
        archives = self.districts[ARCHIVES]
        self.landmarks.update({(x+archives.x,y+GROUND,z+archives.z):material
                               for (x,y,z),material in archive_architecture().items()})
        sanctuary = self.districts[SANCTUARY]
        self.landmarks.update({(x+sanctuary.x,y+GROUND,z+sanctuary.z):material
                               for (x,y,z),material in sanctuary_architecture().items()})
        # A lone lit block is a lantern, drawn as a model by surroundings.py.
        self.lanterns = sorted(
            (x,y,z) for (x,y,z),material in self.landmarks.items() if material==LIT
            and not any(self.landmarks.get((x+a,y+b,z+c))==LIT for (a,b,c),_ in FACES))
        for cell in self.lanterns:
            del self.landmarks[cell]
        self.landmark_tops = {}
        for x,y,z in self.landmarks:
            self.landmark_tops[x,z] = max(y,self.landmark_tops.get((x,z),0))

    def district_at(self, x, z):
        for district in self.districts.values():
            if district.contains(x,z):
                return district
        return None

    def district_for_play(self, position):
        if position[2] >= ORIGINS[SANCTUARY][1]-4:
            sanctuary = self.districts[SANCTUARY].quest
            requirements = (("Archives",ARCHIVES,10),("Forge",FORGE,9),("Water",TEMPLE,11),
                            ("Sky",OBSERVATORY,10),("City",DEPTHS,9),("Islands",ISLANDS,10))
            sanctuary.seals = {name for name,region,stage in requirements
                               if self.districts[region].quest.stage>=stage}
            sanctuary.has_key = self.sanctuary_pass_open()
            grid = self.districts[GRID].quest
            sanctuary.power = grid.signals() if grid.online else [False]*5
            return self.districts[SANCTUARY]
        if position[2] >= ORIGINS[ARCHIVES][1]-4:
            archives = self.districts[ARCHIVES].quest
            archives.has_module = self.bridge_open()
            return self.districts[ARCHIVES]
        if position[2] >= ORIGINS[ISLANDS][1]-4:
            islands = self.districts[ISLANDS].quest
            islands.has_power = self.districts[GRID].quest.online
            return self.districts[ISLANDS]
        if position[2] >= ORIGINS[GRID][1]-4:
            grid = self.districts[GRID].quest
            grid.has_plans = self.districts[DEPTHS].quest.stage>=9
            return self.districts[GRID]
        if position[2] >= ORIGINS[DEPTHS][1]-4:
            mine = self.districts[DEPTHS].quest
            mine.has_coordinates = self.districts[OBSERVATORY].quest.stage>=10
            return self.districts[DEPTHS]
        if position[2] >= ORIGINS[OBSERVATORY][1]-4:
            observatory = self.districts[OBSERVATORY].quest
            observatory.has_crystal = self.districts[TEMPLE].quest.stage>=11
            return self.districts[OBSERVATORY]
        if position[2] >= ORIGINS[TEMPLE][1]-4:
            self.districts[TEMPLE].quest.has_key = bool(self.districts[FORGE].quest.inventory.get("temple key"))
            return self.districts[TEMPLE]
        if position[2] >= ORIGINS[FORGE][1]-4:
            return self.districts[FORGE]
        return self.districts[VILLAGE if position[2] >= ORIGINS[VILLAGE][1]-4 else AWAKENING]

    def save(self):
        valley = self.districts[AWAKENING].quest
        village = self.districts[VILLAGE].quest
        return {"torches":sorted(self.torches),AWAKENING: {"survival":valley.save()}, "village":village.save(), "forge":self.districts[FORGE].quest.save(),
                "temple":self.districts[TEMPLE].quest.save(),
                "observatory":self.districts[OBSERVATORY].quest.save(),
                "depths":self.districts[DEPTHS].quest.save(),
                "power_grid":self.districts[GRID].quest.save(),
                "islands":self.districts[ISLANDS].quest.save(),
                "archives":self.districts[ARCHIVES].quest.save(),
                "sanctuary":self.districts[SANCTUARY].quest.save(),
                "blocks":[block for district in self.districts.values() for block in district.changes()]}

    @staticmethod
    @lru_cache(maxsize=16384)
    def elevation(x,z):
        # Flatten the authored valley and connecting trail into the foothills.
        if 1034 <= x <= 1039 and (1062 <= z <= 1093 or 1128 <= z <= 1163):
            return GROUND
        if 1041 <= x <= 1046 and 1202 <= z <= 1235:
            return GROUND
        if 1041 <= x <= 1046 and 1270 <= z <= 1305:
            return GROUND+max(0,1273-z)
        if 1045 <= x <= 1050 and (1384 <= z <= 1415 or 1452 <= z <= 1485):
            return GROUND
        distance = math.hypot(max(1002-x,0,x-1058),max(954-z,0,z-1068))
        transition = min(1.,distance/75)
        broad = math.sin(x*.006+z*.004)*math.cos(z*.007-x*.002)
        hills = 14*math.sin(x*.037+z*.012)*math.sin(z*.029)
        ridges = 8*math.sin(x*.081)*math.cos(z*.061)
        west = (67+11*math.sin(z*.105))*math.exp(-((x-996)/13)**2)
        east = (75+9*math.cos(z*.14))*math.exp(-((x-1056)/12)**2)
        escarpment = (west+east)*max(0,1-abs(z-980)/86)
        terraces = 3*round(escarpment/3)+2*math.sin(x*.67+z*.37)
        terrain = GROUND+transition*(56*broad+hills+ridges)+min(1.,distance/4)*terraces
        if 1043 <= x <= 1051 and 975 <= z <= 985:
            terrain = min(terrain,GROUND-2)
        return max(8,min(HEIGHT-12,round(terrain)))

    @staticmethod
    def rim(x,z):
        return (1008 <= x < 1042 and z == 959
                or x in (1007,1042) and 960 <= z <= 993
                or z == 994 and 1007 <= x <= 1042 and x not in (TRAIL_START,TRAIL_END))

    @staticmethod
    @lru_cache(maxsize=4096)
    def tree_cell(gx,gz):
        seed = (gx*73856093 ^ gz*19349663) & 0x7fffffff
        if seed%5 == 0:
            return None
        x,z = gx*8+2+seed%4,gz*8+2+(seed//13)%4
        if not (3 <= x < SIZE-3 and 3 <= z < SIZE-3):
            return None
        if (1003 <= x <= 1045 and 955 <= z <= 1065
                or 1031 <= x <= 1042 and (1065 <= z <= 1097 or 1125 <= z <= 1167)
                or 1039 <= x <= 1048 and (1202 <= z <= 1238 or 1267 <= z <= 1309)
                or 1043 <= x <= 1052 and (1384 <= z <= 1419 or 1452 <= z <= 1489)):
            return None
        return x,z,4+seed%4

    def tree(self,x,z):
        if 974 <= x <= 1085 and 937 <= z <= 1008:
            gx,gz = x//5,z//5
            a,b = gx*5+2,gz*5+2
            seed = (gx*73856093 ^ gz*19349663) & 0x7fffffff
            if (1004 <= a <= 1044 and 955 <= b <= 994
                    or 1044 <= a <= 1057 and 974 <= b <= 985
                    or 1029 <= a <= 1044 and b >= 995
                    or seed%8 == 0):
                return None
            tree = (a,b,6+seed%6)
        else:
            tree = self.tree_cell(x//8,z//8)
        if tree is None:
            return None
        a,b,height = tree
        if max(abs(x-a),abs(z-b)) > 2:
            return None
        ground = self.top(a,b)
        return a,b,ground,height

    def bridge_open(self):
        return self.districts[ISLANDS].quest.stage>=10

    @staticmethod
    def air_bridge(x,z):
        return 1046 <= x <= 1049 and 1570 <= z < 1600

    def sanctuary_pass_open(self):
        return self.districts[ARCHIVES].quest.stage>=10

    def active_air_bridge(self,x,z):
        if not 1046 <= x <= 1049:
            return False
        return (self.air_bridge(x,z) and self.bridge_open()
                or 1644 <= z < 1676 and self.sanctuary_pass_open())

    def block(self, x,y,z):
        if not (0 <= x < SIZE and 0 <= z < SIZE and 0 <= y < HEIGHT):
            return None
        landmark = self.landmarks.get((x,y,z))
        if landmark is not None:
            return landmark
        district = self.district_at(x,z)
        if district:
            if district is self.districts[DEPTHS]:
                return district.quest.geometry(x-district.x,y-GROUND,z-district.z)
            if y == GROUND and district is self.districts[VILLAGE] and z < district.z+2:
                return COPPER if TRAIL_START <= x <= TRAIL_END else None
            if y >= GROUND:
                local_x,local_z = x-district.x,z-district.z
                cell = (local_x,y-GROUND,local_z)
                material = district.quest.blocks.get(cell)
                if (material is None and district is self.districts[OBSERVATORY]
                        and local_z>=11 and y<GROUND+4 and district.quest.data["rows"][local_z][local_x]=="g"):
                    return STONE
                return material
            return STONE
        if self.active_air_bridge(x,z):
            if y==GROUND+DECK:
                return PLANK
            if y==GROUND+DECK+1 and x in (1046,1049):
                return MASONRY
        ground = self.top(x,z)
        if y < ground:
            return STONE
        if y == ground:
            if self.rim(x,z) or ground > 110:
                return STONE
            if TRAIL_START <= x <= TRAIL_END and (993 <= z < 1032 or 1062 <= z < 1094 or 1128 <= z < 1164):
                return COPPER
            if 1043 <= x <= 1044 and (1202 <= z <= 1235 or 1270 <= z <= 1305):
                return COPPER
            if 1047 <= x <= 1048 and (1384 <= z <= 1415 or 1452 <= z <= 1485):
                return COPPER
            return GRASS
        tree = self.tree(x,z)
        if tree:
            a,b,base,height = tree
            dy = y-base
            radius = abs(x-a)+abs(z-b)
            if radius == 0 and 1 <= dy <= height:
                return PLANK
            if height-2 <= dy <= height+1 and radius <= (2 if dy >= height else 3):
                return LEAVES
        return None

    def top(self, x,z):
        return GROUND+5 if self.rim(x,z) else self.elevation(x,z)

    def walk(self, x, y, z):
        footprint = [(a,b) for a in range(math.floor(x-.22),math.floor(x+.22)+1)
                     for b in range(math.floor(z-.22),math.floor(z+.22)+1)]
        if any(not (0 <= a < SIZE and 0 <= b < SIZE) for a,b in footprint):
            return None
        surfaces = []
        for a,b in footprint:
            district = self.district_at(a,b)
            if district is self.districts[OBSERVATORY]:
                surfaces.append(GROUND+Observatory.surface(a-district.x,b-district.z))
            elif district is self.districts[DEPTHS]:
                surfaces.append(GROUND+Depths.surface(a-district.x,b-district.z))
            elif district is self.districts[ISLANDS]:
                surfaces.append(GROUND+district.quest.surface(a-district.x,y-GROUND,b-district.z))
            elif district in (self.districts[ARCHIVES],self.districts[SANCTUARY]) or (self.active_air_bridge(a,b) and y>=GROUND+DECK):
                surfaces.append(GROUND+DECK)
            else:
                surfaces.append(GROUND if district else self.top(a,b))
        target = max(surfaces)+1
        if abs(target-y)>1:
            return None
        for (a,b),surface in zip(footprint,surfaces):
            if target-surface > 2 or self.block(a,surface,b) is None:
                return None
            if self.block(a,target,b) is not None or self.block(a,target+1,b) is not None:
                return None
        return target

    @staticmethod
    def chunks_around(center, radius):
        x,z = center
        return {(cx,cz) for cx in range(max(0,x-radius),min(SIZE//CHUNK,x+radius+1))
                for cz in range(max(0,z-radius),min(SIZE//CHUNK,z+radius+1))}

    def stream(self, position, preview=None):
        self.center = World.chunk(math.floor(position[0]),math.floor(position[2]))
        visible = self.chunks_around(self.center,self.radius)
        preview_center = World.chunk(math.floor(preview[0]),math.floor(preview[2])) if preview else None
        upcoming = self.chunks_around(preview_center,4) if preview_center else set()
        loaded = visible | upcoming
        self.dirty.update(loaded-self.loaded)
        self.dirty.intersection_update(loaded)
        self.loaded = loaded
        bridge_open = self.bridge_open()
        if bridge_open != self.bridge_was_open:
            self.dirty.update(World.chunk(x,z) for x in (1045,1046,1049,1050)
                              for z in range(1569,1601) if World.chunk(x,z) in loaded)
            self.bridge_was_open = bridge_open
        pass_open = self.sanctuary_pass_open()
        if pass_open != self.sanctuary_pass_was_open:
            self.dirty.update(World.chunk(x,z) for x in (1045,1046,1049,1050)
                              for z in range(1643,1677) if World.chunk(x,z) in loaded)
            self.sanctuary_pass_was_open = pass_open
        for district in self.districts.values():
            for cx,cz in district.quest.dirty:
                first = World.chunk(district.x+cx*CHUNK,district.z+cz*CHUNK)
                last = World.chunk(district.x+(cx+1)*CHUNK-1,district.z+(cz+1)*CHUNK-1)
                self.dirty.update((a,b) for a in range(first[0],last[0]+1)
                                  for b in range(first[1],last[1]+1) if (a,b) in loaded)
            district.quest.dirty.clear()
        return visible,upcoming,preview_center

    @staticmethod
    def plants(x,y,z):
        """Two crossed cards of grass or flowers on some of the grass blocks."""
        seed = (x*73856093 ^ z*19349663) & 0x7fffffff
        if seed%5:
            return
        material = FLOWER if seed%7 == 0 else TUFT
        for (a,b),(c,d) in (((.1,.15),(.9,.85)),((.15,.9),(.85,.1))):
            corners = ((x+a,y,z+b),(x+c,y,z+d),(x+c,y+.6,z+d),(x+a,y+.6,z+b))
            yield corners,(0,1,0),material
            yield corners[::-1],(0,1,0),material

    def faces(self, chunk):
        cx,cz = chunk
        for x in range(cx*CHUNK,(cx+1)*CHUNK):
            for z in range(cz*CHUNK,(cz+1)*CHUNK):
                district = self.district_at(x,z)
                adjacent = [GROUND-1 if self.district_at(a,b) else self.top(a,b)
                            for a,b in ((x-1,z),(x+1,z),(x,z-1),(x,z+1))]
                top = GROUND+3 if district else self.top(x,z)
                if district is self.districts[OBSERVATORY]:
                    top = GROUND+12
                if district is self.districts[ARCHIVES]:
                    top = GROUND+38
                if district is self.districts[SANCTUARY]:
                    top = GROUND+(49 if 15 <= x-district.x <= 23 and 12 <= z-district.z <= 20 else 43)
                if self.active_air_bridge(x,z):
                    top = max(top,GROUND+DECK+1)
                if district is self.districts[GRID]:
                    top = max(top,GROUND+6)
                if district is self.districts[ISLANDS]:
                    local = (x-district.x,z-district.z)
                    if local in district.quest.platforms:
                        top = GROUND+district.quest.platforms[local]+4
                bottom = min(top, *adjacent)
                if district is self.districts[DEPTHS]:
                    bottom = GROUND+SILL-1
                    if 17 <= z-district.z <= 22 and 8 <= x-district.x <= 25:
                        water = GROUND+SILL-.25
                        yield ((x,water,z+1),(x+1,water,z+1),(x+1,water,z),(x,water,z)),(0,1,0),WATER
                tree = self.tree(x,z)
                if tree and not district:
                    top = max(top,tree[2]+tree[3]+1)
                top = max(top,self.landmark_tops.get((x,z),0))
                if x in (0,SIZE-1) or z in (0,SIZE-1):
                    bottom = max(0,bottom-5)
                for y in range(bottom,top+1):
                    material = self.block(x,y,z)
                    if material is None:
                        continue
                    for normal,corners in FACES:
                        a,b,c = normal
                        if self.block(x+a,y+b,z+c) is None:
                            if b == 1 and self.grass and material == GRASS and district is not self.districts[DEPTHS]:
                                yield from self.plants(x,y+1,z)
                            yield tuple((x+i,y+j,z+k) for i,j,k in corners),normal,material
                if district is self.districts[VILLAGE] and 15 <= z-district.z <= 17:
                    if district.quest.blocks.get((x-district.x,0,z-district.z)) is None:
                        y=GROUND-.17
                        yield ((x,y,z+1),(x+1,y,z+1),(x+1,y,z),(x,y,z)),(0,1,0),WATER
