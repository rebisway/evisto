"""Authored voxel landmarks around the Awakening valley."""

LEAVES, MASONRY, CASCADE, FOAM, MOSS = range(10,15)


def valley_landmarks(ground, stone, timber, light):
    blocks = {}

    def put(x, dy, z, material):
        blocks[x,ground+dy,z] = material

    # Broken gatehouse with a clear two-lane opening at ground level.
    for z in range(987,992):
        for x in range(1031,1041):
            wing = x <= 1034 or x >= 1038
            for y in range(1,19):
                perimeter = x in (1031,1034,1038,1040) or z in (987,991)
                crenel = y == 18 and (x+z)%2 == 0
                lintel = 8 <= y <= 10
                if (wing and perimeter and y < 16+(x+z)%3) or lintel or (wing and crenel):
                    material = MOSS if (x*7+y*13+z)%17 < 3 and y<13 else MASONRY
                    put(x,y,z,material)
    for x in (1034,1038):
        put(x,5,986,light)

    # The western watchtower has buttresses, tall window slots and a broken crown.
    for z in range(976,983):
        for x in range(1010,1017):
            edge_x,edge_z = x in (1010,1016),z in (976,982)
            for y in range(1,22):
                window = 6 <= y <= 9 and (x==1013 or z==979)
                roof = y in (16,17)
                broken = y >= 18 and (x*5+z*3)%7 < y-16
                if not broken and (roof or ((edge_x or edge_z) and not window)):
                    put(x,y,z,MOSS if (x+y+z)%9==0 else MASONRY)
    for z in (977,981):
        for x in (1009,1017):
            for y in range(1,7):
                put(x,y,z,MASONRY)
    put(1016,7,979,light)

    # Grove inside the valley walls. Leave the resource rows and quest path clear.
    for i,(x,z) in enumerate(((1010,963),(1011,973),(1018,976),(1012,986),
                              (1018,986),(1022,984),(1037,964),(1038,970),
                              (1039,975),(1036,982),(1040,985))):
        height = 6+i%4
        for y in range(1,height+1):
            put(x,y,z,timber)
        for dx in range(-2,3):
            for dz in range(-2,3):
                for dy in (-2,-1,0,1,2):
                    if abs(dx)+abs(dz)+abs(dy) <= 4 and (dx or dz or dy>0):
                        put(x+dx,height+dy,z+dz,LEAVES)

    # Eastern spillway. Three staggered curtains fall into a rock-lined basin.
    for z in range(977,984):
        for x in range(1044,1052):
            put(x,-1,z,FOAM if x>=1049 and (x+z)%3!=0 else CASCADE)
        for y in range(0,40-abs(z-980)*2):
            x = 1051 if y>=17 else 1050 if y>=8 else 1049
            put(x,y,z,CASCADE if (y+z)%13 else FOAM)
        for x in range(1051,1055):
            put(x,39-abs(z-980)*2,z,CASCADE)
    for index in range(37):
        x,z = 1045+index%4,976+(index*7)%10
        put(x,index%5,z,FOAM if index%3==0 else stone)
    return blocks
