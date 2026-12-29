"""The ten missions of the second campaign, as data for the shared objectives."""

from .building import (AROUND, FLOOR, Build, forest_rules, greenhouse_rules, hall_rules, hive_rules, house,
                       housing_rules, pad_center, pad_rules, shelter_rules, soil_rules, wetland_rules)
from .orma import (BREACHES, CAMP, CANYON, CRASH, GREENHOUSE, LAUNCH, MINE, PLAIN, RELICS, RESERVE, SOLAR_RIDGE,
                   STATION, SUMMITS, elevation)
from .fabrics import Sail, Tarp
from .puzzles import Beam, Gears, Melody, Pipes, Web
from .rigs import Loads, Rig
from .tasks import Choose, Dial, Dials, Hold, Locate, Order, Route, Spots, Switches, Tend
from .voxels import BRONZE, FRAME, GLASS, GREEN, GROUND, HULL


class Mission:
    def __init__(self, name, title, site, tasks):
        self.name, self.title, self.site, self.tasks = name, title, site, tasks


def places(site):
    """Cell of the first free level at an offset from a site."""
    def at(x, z, level=1):
        a, b = site[0]+x, site[1]+z
        return a, elevation(a, b)+level, b
    return at


def center(site):
    """Middle of the floor of a cell at an offset from a site."""
    at = places(site)

    def middle(x, z):
        a, b, c = at(x, z)
        return a+.5, b, c+.5
    return middle


def area(site, x0, z0, x1, z1):
    return site[0]+x0, site[1]+z0, site[0]+x1, site[1]+z1


def grid(at, xs, zs):
    """Cells of a grid of pipes, by place: columns towards +x, rows towards +z."""
    return {(column, row): at(x, z) for column, x in enumerate(xs) for row, z in enumerate(zs)}


def drawn(name):
    """Model shown at each place once it is used."""
    return {"look": "fit", "model": name}


def crash():
    at, middle = places(CRASH), center(CRASH)
    yard = area(CRASH, -12, 4, 6, 18)

    def plan(build):
        x, z = yard[0]+6, yard[1]+5
        yield from house(x, z, 4, 4, (("recycler", 0, 3), ("battery", 3, 3)))

    def patch(index, hit):
        x, y, z = BREACHES[index]
        yield (CRASH[0]+x, GROUND+y, CRASH[1]+z), GREEN

    def mast():
        x, y, z = at(9, 2)
        return [((x, y+level, z), FRAME) for level in range(5)]+[((x+a, y+5, z), BRONZE) for a in (-1, 0, 1)]

    return Mission("B01", "B01 - The Crash", CRASH, [
        Spots("Search the medical bay for a suit and a kit", "The medical bay lies at the western end of the wreck.",
              cells=(at(-14, -9), at(-11, -9)), item=("suit", "medical kit"), decoys=(at(-6, -7), at(2, -9))),
        Spots("Take an intact battery from the technical bay", "Only one rack still shows green lamps.",
              cells=(at(-2, -9),), item="battery", decoys=(at(-7, -9),)),
        Spots("Plug the battery and refill your air reserve", "The blue pipe leads to the service socket.",
              cells=(at(-6, -1), at(-2, -1)), ordered=True, desk=True, takes={"battery": 1}, look="fit", model="lamp"),
        Spots("Make a multi-tool from three plates and a handle", "The maintenance crates hold spare parts.",
              "Pick up the four parts, then press E / Y at the workbench.",
              cells=(at(8, -4), at(10, -8), at(4, -14), at(7, -17)), item=("plate", "plate", "plate", "handle"),
              station=at(2, 1), cost={"plate": 3, "handle": 1}, product="multi-tool"),
        Build("Build an airtight shelter with an airlock", "Air escapes through the smallest gap. The shape is yours.",
              "Press N until the shelter is complete.", yard,
              ("wall", "glass", "door", "roof", "recycler", "battery"), shelter_rules, plan, batch=2),
        Spots("Seal the three breaches of the rescue module", "Vapour escapes from each breach.",
              cells=(at(12, 6), at(17, 9), at(20, 5)), results=patch, look="fit"),
        Loads("Hoist the new antenna mast", "The hoist rises with the load. Too heavy, it overshoots its golden marks.",
              "Load two crates with five studs in all.",
              Rig("hoist", "lift", middle(9, -2),
                  ((at(5, -1), 1), (at(7, -5), 4), (at(15, -4), 3), (at(16, -1), 2)),
                  ((at(12, -4), 1), (at(12, 0), 1)), 5, 2), mast),
        Spots("Analyse light, dark and rocky soil samples", "Sand, scorched ground and rock do not look alike.",
              "Take the three samples, then press E / Y at the analyser.",
              cells=(at(-15, 16), at(10, -15), at(16, 14)), item="soil sample", station=at(-15, 1),
              cost={"soil sample": 3}),
        Dials("Tune the distress beacon", "The log repeats three pulses, engraved in gold.",
              "Set the three dials to 2, 5 and 7.",
              [Dial(at(2, 20), 4, 2, 8), Dial(at(6, 20), 1, 5, 8), Dial(at(10, 20), 3, 7, 8)]),
        Hold("Send the survival signal", "Three steady lamps come before the transmission.",
             "Press E / Y, wait for the three lamps, then press E / Y again.", at(11, 5), 6., True, 3),
    ])


def energy():
    at = places(SOLAR_RIDGE)
    panels = (at(-8, -9), at(0, -9), at(8, -9))
    ores = (at(-15, 14), at(-11, 17), at(-7, 19), at(5, 19), at(9, 17), at(12, 14))
    return Mission("B02", "B02 - Energy", SOLAR_RIDGE, [
        Spots("Mine six silicon and six copper", "Shining deposits line the southern bank.",
              cells=ores, item=("silicon", "silicon", "silicon", "copper", "copper", "copper"), amount=2),
        Spots("Make twenty insulated cables", "Copper for the core, salvaged polymer around it.",
              "Pick up the two polymer rolls, then press E / Y at the workbench.",
              cells=(at(15, 6), at(16, 14)), item="polymer", station=at(-3, 3),
              cost={"copper": 4, "polymer": 2}, product="cable", count=20),
        Spots("Assemble three solar panels", "The workbench shows three empty frames.",
              "Press E / Y three times at the workbench.",
              station=at(3, 3), presses=3, cost={"silicon": 2, "cable": 2}, product="solar panel"),
        Dials("Turn the three panels towards the sun", "The golden arrow points at the sun.",
              "Turn each grey arrow until it lies above the golden one.",
              [Dial(cell, start, 5, 8, style="arrow", model="solar") for cell, start in zip(panels, (1, 3, 6))],
              takes={"solar panel": 3}),
        Spots("Stack three storage modules", "The modules join side by side on the frame.",
              cells=(at(-12, 0), at(-14, 0), at(-16, 0)), **drawn("cells")),
        Spots("Lay the main cable up to the storage", "The storage socket bears a hollow bolt.",
              cells=(at(0, -6), at(-3, -5), at(-6, -4), at(-8, -2), at(-10, -1)), ordered=True, takes={"cable": 5}, **drawn("lamp")),
        Switches("Set the breakers of the main line", "One breaker sends the power astray. Copy the engraved row.",
                 "Close A and C, leave B open.", at(-10, 5), (True, False, True)),
        Sail("Store the energy of the wind", "Dust and pennant show where the wind goes. It never blows straight for long.",
             "Turn the sail until its yard lies across the wind and its lamp shines. Do it again when the wind turns.",
             at(10, 5), (1, 4, 7), 3),
        Hold("Keep light and air running", "The storage covers the dips of the sun.",
             "Press E / Y at the switch, then wait twenty seconds.", at(5, 8), 20.),
        Spots("Start the auxiliary reactor", "The starter waits for the power of the line.",
              cells=(at(-14, 9),), desk=True, look="fit"),
    ])


def water():
    at = places(CANYON)
    source = at(4, 5)
    measures = (at(-9, 2), at(5, -6), at(15, 3), at(-2, 15))

    def rig(hit):
        x, y, z = source
        for a in (-1, 1):
            for b in (-1, 1):
                yield (x+a, y+hit, z+b), FRAME
        if hit == 2:
            for level in range(3, 6):
                yield (x, y+level, z), HULL if level < 5 else GREEN

    def store(index, hit):
        x, y, z = at(-14+index*2, -12)
        for level in range(3):
            yield (x, y+level, z), GLASS if level == 1 else HULL

    return Mission("B03", "B03 - The Search for Water", CANYON, [
        Spots("Make a ground scanner", "The repaired computer keeps the plan of the detector.",
              "Pick up the coil and the sensor, then press E / Y at the workbench.",
              cells=(at(10, -10), at(17, -8)), item=("coil", "sensor"), station=at(8, -4),
              cost={"coil": 1, "sensor": 1}, product="scanner"),
        Spots("Measure four points of the canyon", "Each measure draws a circle: water lies somewhere on it.",
              cells=measures, **drawn("probe")),
        Locate("Mark the place where the four circles cross", "A single point belongs to every circle.",
               "Stand where the golden circles cross and press E / Y.", source, measures),
        Spots("Raise the drill above the water", "A wide base keeps the drill upright.",
              "Pick up the three parts, then press E / Y three times at the marked point.",
              cells=(at(-10, -5), at(-12, 6), at(9, 12)), item=("strut", "motor", "drill bit"), station=source,
              takes={"strut": 1, "motor": 1, "drill bit": 1}, presses=3, station_results=rig, bare=True),
        Spots("Drill down to the water", "The gauge climbs towards the golden mark.",
              "Press E / Y eight times at the drill.", cells=(at(4, 5),), per=8, look="fit",
              gauges=(at(7, 5), (0, 2, 4, 6, 8, 10, 12, 14, 16), 16, 20)),
        Pipes("Join the pipes from the pump to the filter", "Water turns blue the pieces it reaches.",
              "Start from the pump: turn each piece until the next one turns blue.",
              grid(at, (-8, -5, -2, 1), (7, 10, 13)),
              (((3, 0), (2, 0)), ((2, 0), (2, 1)), ((2, 1), (3, 1)), ((3, 1), (3, 2)), ((3, 2), (2, 2)), ((2, 2), (1, 2)),
               ((1, 2), (1, 1)), ((1, 1), (1, 0)), ((1, 0), (0, 0)), ((0, 0), (0, 1)), ((0, 1), (0, 2))),
              ((3, 0), 1), (((0, 2), 3),), (1, 1, 3, 2, 1, 1, 3, 2, 1, 1, 1, 2)),
        Order("Load the three layers of the filter", "From the coarsest grain to the finest.",
              "Load the coarse sand, then the charcoal, then the membrane.",
              ((at(-14, 4), "medium"), (at(-17, 4), "sheet"), (at(-15, 8), "coarse")), (2, 0, 1), at(-11, 13)),
        Spots("Bring the purity above ninety", "Used charcoal no longer cleans the water.",
              "Press E / Y at the analyser, change the charcoal, then test again.",
              cells=(at(-7, 15), at(-11, 16), at(-7, 15)), ordered=True, look="fit",
              gauges=(at(-5, 17), (45, 72, 72, 96), 90, 100)),
        Spots("Build a tank of thirty units", "Three modules of ten units fit on the base.",
              cells=(at(-14, -10), at(-12, -10), at(-10, -10)), results=store, look="fit"),
        Hold("Send ten units of water to the base", "The counter turns towards the base.",
             "Press E / Y at the valve, then wait for the ten lamps.", at(-6, -10), 10., False, 10),
    ])


def beds(task):
    """Middle of the crop beds of the greenhouse, as walkable cells."""
    def cells(story):
        tiles = sorted(story.task(*task).tiles("tray"))
        return [(x, FLOOR, z) for x, z in tiles[::2][:8]]
    return cells


def garden():
    at = places(GREENHOUSE)
    site = area(GREENHOUSE, -12, -2, 8, 14)

    def plan(build):
        x, z = site[0]+7, site[1]+5
        for column in range(4):
            yield "tray", [(x+column, GROUND, z+row) for row in range(4)]
        yield from house(x, z, 4, 5, wall="glass", roof="skylight")

    crops = beds((3, 3))
    return Mission("B04", "B04 - The First Greenhouse", GREENHOUSE, [
        Dials("Open the seed capsule", "Its emergency label is engraved in gold.", "Set the three wheels to 3, 1 and 4.",
              [Dial(at(-14, -14), 0, 3, 5), Dial(at(-11, -14), 2, 1, 5), Dial(at(-8, -14), 0, 4, 5)],
              gives={"seeds": 5}),
        Choose("Test three soils and keep the neutral one", "Neutral soil reaches the golden mark, no more, no less.",
               "Test the three soils, then press E / Y again at the middle one.",
               (at(-2, -14), at(2, -14), at(6, -14)), (4, 7, 9), 7, 14, "neutral soil"),
        Spots("Mix sixteen blocks of growing soil", "Filtered water and capsule compost feed the soil.",
              "Pick up the compost and the water, then press E / Y four times at the mixer.",
              cells=(at(-10, -8), at(4, -9)), item=("compost", "water"), station=at(-4, -8), presses=4,
              takes={"compost": 1, "water": 1}, product="growing soil", count=4),
        Build("Build an airtight greenhouse with sixteen crop beds", "Plants need light from above and still air.",
              "Press N until the greenhouse is complete.", site,
              ("tray", "glass", "wall", "door", "skylight", "roof"), greenhouse_rules, plan, batch=2),
        Tarp("Fill the three tanks with the tarp", "Water runs to the lowest corner. Each winch pulls its corner and the next one.",
             "Lower the winch of a tank, then raise the next corner so that a single one stays low.",
             (at(14, 2), at(20, 2), at(20, 8), at(14, 8)), (1, 2, 3), (1, 1, 2, 2)),
        Dials("Set the heating", "The seed terminal shows the right warmth.", "Raise the heating to the golden mark, at 22.",
              [Dial(at(11, 6), 14, 22, 30, step=2, style="gauge", name="Heating")]),
        Dials("Set the lamps to half a day", "Plants also need darkness.", "Set the lamps to 12 hours out of 24.",
              [Dial(at(11, 10), 20, 12, 24, step=2, style="gauge", name="Hours of light")]),
        Tend("Grow the plants to maturity", "Watch warmth, light and water together.",
             "Press E / Y at each machine whose grey column falls under the golden mark.",
             ((at(11, 6), "heat", 3.2), (at(11, 10), "sun", 2.6), (at(11, 2), "drop", 3.8)), 24., crops),
        Spots("Harvest ten units and keep some seeds", "Only tall plants with orange fruit are ripe.",
              cells=lambda story: crops(story)[:5], item="harvest", amount=2, look="fit"),
        Hold("Plug in the biosensor", "Life must stay stable for a while.",
             "Press E / Y at the biosensor, then wait for the lamps.", at(11, 13), 8.),
    ])


def signal():
    at, far = places(CAMP), places(RELICS)
    source = far(0, -8)
    stations = (at(-12, -12), at(-4, 14), at(14, 10))
    course = [(478, FLOOR, 233), (498, FLOOR, 219), (520, FLOOR, 204), (540, FLOOR, 191)]
    return Mission("B05", "B05 - The Mysterious Signal", CAMP, [
        Dials("Tune the three antennas", "The peak of the spectrum stands alone.", "Bring the three gauges to 14.",
              [Dial(cell, start, 14, 20, step=step, style="gauge", name="Frequency", model="dish")
               for cell, start, step in zip(stations, (8, 18, 4), (2, 2, 2))]),
        Spots("Cross the bearings of the three stations", "Each station draws a line towards the source.",
              "Read the three stations, then press E / Y at the map table.",
              cells=stations, station=at(0, -2), look="fit", aim=source),
        Spots("Assemble a rover", "The garage shows where each part goes.",
              "Pick up the five parts, then press E / Y at the garage.",
              cells=(at(-15, 3), at(-9, 9), at(5, 14), at(15, 2), at(-6, -15)),
              item=("chassis", "wheels", "wheels", "motor", "battery"), station=at(5, -11),
              cost={"chassis": 1, "wheels": 2, "motor": 1, "battery": 1},
              on_done=lambda story: story.park(at(2, -8))),
        Route("Cross the desert in the rover", "The second beacon can refill the battery.",
              "Get in the rover with E / Y, pass the beacons and recharge at the second one.",
              course, "rover", relay=1),
        Route("Find the unknown station", "Look for a column with three branches.", None, (far(0, 0),)),
        Spots("Wake the station with a battery", "An adapter lies near the airlock.",
              "Pick up the adapter and the battery, then press E / Y at the coupler.",
              cells=(far(-6, 6), far(9, 8)), item=("adapter", "battery"), station=far(0, 5),
              cost={"adapter": 1, "battery": 1}),
        Melody("Answer the melody of the station", "The large bells ring low, the small ones ring high.",
               "Listen twice: the second time, each bell lights up with its note.",
               far(0, -1), (far(-7, -4), far(-3, -4), far(3, -4), far(7, -4)),
               ((0, 2, 1), (3, 1, 2, 0), (1, 3, 0, 2, 3))),
        Spots("Repair the drone", "Two motors glow red on the workshop screen.",
              "Pick up the two rotors, then press E / Y twice at the drone.",
              cells=(far(-13, 0), far(13, 1)), item="rotor", station=far(4, 11), presses=2, cost={"rotor": 1}),
        Route("Fly the drone around the interference", "The beacons go around the red field.",
              "Press E / Y at the pad, then steer through the three golden beacons.",
              (far(14, 16, 9), far(24, 4, 12), far(12, -16, 10)), "drone", far(4, 11), dangers=((570, 66, 182, 5.5),)),
        Spots("Read the climate archive", "The drone rests on the reading stand.",
              cells=(far(-2, 9),), desk=True, look="fit", gives={"climate archive": 1}),
    ])


def industry():
    at, middle = places(MINE), center(MINE)
    veins = (at(-14, -8), at(-14, 0), at(-13, 9))

    def extractor(step):
        x, y, z = at(-16, -10)
        for level in range(5):
            yield (x, y+level, z), FRAME if level < 4 else BRONZE
            yield (x, y+level, z+4), FRAME if level < 4 else BRONZE
        for shift in range(5):
            yield (x, y+5, z+shift), HULL

    def arm():
        x, y, z = at(14, 5)
        return [((x, y+level, z), BRONZE if level == 3 else FRAME) for level in range(4)]+[((x+1, y+3, z), BRONZE)]

    return Mission("B06", "B06 - Industry", MINE, [
        Spots("Scan three veins", "One vein is never enough.", cells=veins, **drawn("probe")),
        Order("Set the extractor on the right vein", "The machine only bites the rock it bears on its plate.",
              "Press E / Y at the vein which bears the sign of ore.",
              ((at(-13, -8), "ore"), (at(-13, 0), "square"), (at(-12, 9), "waste")), (0,), at(-9, -11), extractor),
        Dials("Feed the refinery", "Check the line before adding matter.", "Raise the feed to 10.",
              [Dial(at(6, -11), 2, 10, 16, step=2, style="gauge", name="Power")]),
        Dials("Melt five ingots of colony alloy", "The terminal engraves both shares in gold.",
              "Set two iron and one silicon, then press E / Y five times at the furnace.",
              [Dial(at(4, -15), 0, 2, 4, name="Iron"), Dial(at(1, -15), 3, 1, 4, name="Silicon")],
              confirm=at(-2, -13), presses=5, product="alloy ingot"),
        Gears("Start the conveyor", "Chains link the rollers: the lit frames move together.",
              "Line up rollers 4, 2, 1 then 3, wind the crank five times and pull the lever.",
              [(at(x, -6), start, 1) for x, start in zip((-9, -5, -1, 3), (0, 3, 2, 2))],
              ((0, 2), (1, 0), (2,), (3, 1)), at(-5, -1), at(9, -6)),
        Dials("Set the sorter", "Each bin bears the sign of what it takes.",
              "Give ore to the first bin and waste to the second.",
              [Dial(at(7, -2), 1, 0, 3, style="symbol", signs=("ore", "waste", "drop"), name="First bin"),
               Dial(at(10, -2), 0, 1, 3, style="symbol", signs=("ore", "waste", "drop"), name="Second bin")]),
        Dials("Teach the rule of the machine", "Low stock starts the motor.",
              "Set the stock, then the low arrow, then the motor.",
              [Dial(at(-6, 4), 1, 0, 3, style="symbol", signs=("stock", "heat", "sun"), name="Sensor"),
               Dial(at(-2, 4), 0, 1, 2, style="symbol", signs=("up", "down"), name="Condition"),
               Dial(at(2, 4), 2, 1, 3, style="symbol", signs=("lamp", "motor", "drop"), name="Action")]),
        Loads("Balance the loading arm with the four crates", "The arm only locks when it is level and fully loaded.",
              "Put one and five studs on one side, two and four on the other.",
              Rig("arm", "balance", middle(10, 13),
                  ((at(8, 19), 4), (at(12, 19), 1), (at(8, 8), 5), (at(12, 8), 2)),
                  ((at(7, 12), -1), (at(7, 15), -1), (at(13, 12), 1), (at(13, 15), 1)), 0, 4), arm),
        Dials("Deliver ten ingots without a jam", "The slowest machine holds back the others.",
              "Set the three machines to 4 and wait ten seconds.",
              [Dial(at(-7, 9), 4, 4, 6, name="Output"), Dial(at(-1, 9), 2, 4, 6, name="Output"),
               Dial(at(5, 9), 6, 4, 6, name="Output")], hold=10.),
        Hold("Run a full cycle alone", "All the machines draw power together.",
             "Press E / Y at the main switch, then wait for the lamps.", at(10, 3), 30., False, 10),
    ])


def atmosphere():
    at = places(STATION)
    tops = [places(summit)(0, 0) for summit in SUMMITS]
    feet = [(x, y, z+2) for x, y, z in tops]

    def raised(index, hit):
        x, y, z = tops[index]
        if hit == 0:
            for a in (-1, 0, 1):
                for b in (-1, 0, 1):
                    yield (x+a, y-1, z+b), FRAME
            yield (x, y, z), HULL
        else:
            for level in range(hit*3-2, hit*3+1):
                yield (x, y+level, z), (HULL, HULL, BRONZE, GREEN)[hit]
            if hit == 3:
                for a, b in AROUND:
                    yield (x+a, y+8, z+b), BRONZE

    return Mission("B07", "B07 - The Atmosphere", STATION, [
        Spots("Make three weather probes", "The factory delivered the cases and the sensors.",
              "Pick up both crates, then press E / Y three times at the workbench.",
              cells=(at(-6, 8), at(9, 6)), item=("probe case", "sensor"), station=at(-3, 0), presses=3,
              product="probe", takes={"probe case": 1, "sensor": 1}),
        Spots("Set a probe on each summit", "Three hills surround the station.", cells=feet, takes={"probe": 3},
              **drawn("probe")),
        Spots("Read pressure, humidity and oxygen", "Each probe sends its reading to one desk.",
              cells=(at(-6, -3), at(0, -6), at(6, -3)), desk=True, look="fit", model="lamp"),
        Spots("Assemble three air treatment modules", "Each part has its own slot.",
              "Pick up the three crates, then press E / Y three times at the workbench.",
              cells=(at(-9, 3), at(3, 9), at(10, 1)), item=("filter", "motor", "coil"), station=at(3, 0), presses=3,
              product="air module", takes={"filter": 1, "motor": 1, "coil": 1}),
        Spots("Raise a tower on each summit", "Base, mast, module, then the coupling.",
              "Press E / Y four times on each summit.", cells=feet, per=4, results=raised, look="fit",
              takes={"air module": 3}),
        Beam("Send the light through the three receivers", "Follow the beam: each mirror throws it where its arrow points.",
             "Turn the mirrors along the path north, east, south, then west.", at(-12, 6), 1,
             ((at(-5, 6), 1), (at(-5, 10), 3), (at(7, 10), 0), (at(7, 3), 2), (at(2, 6), 1)),
             (at(-5, 8), at(1, 10), at(-1, 3))),
        Dials("Share the air between the valleys", "The middle tower serves the largest valley.",
              "Set the towers to 30, 40 and 30.",
              [Dial(at(x, 12), start, goal, 100, step=10, style="gauge", name="Share")
               for x, start, goal in ((-4, 50, 30), (0, 20, 40), (4, 50, 30))]),
        Spots("Repair the weather station", "A single input is dark.",
              "Pick up the spare sensor, then press E / Y at the station.",
              cells=(at(11, 8),), item="sensor", station=at(-8, -4), cost={"sensor": 1}),
        Dials("Balance humidity and warmth", "Two controls, two golden marks, twenty quiet seconds.",
              "Set humidity to 60 and warmth to 50, then wait.",
              [Dial(at(-2, -9), 20, 60, 100, step=10, style="gauge", name="Humidity"),
               Dial(at(2, -9), 90, 50, 100, step=10, style="gauge", name="Warmth")], hold=20.),
        Spots("Start the rain programme", "Towers and station now speak together.",
              cells=(at(0, 9),), desk=True, look="fit"),
    ])


def life():
    at = places(RESERVE)
    soil = area(RESERVE, -14, -22, -3, -12)
    marsh = area(RESERVE, 4, -20, 15, -9)
    wood = area(RESERVE, 5, 5, 22, 18)
    meadow = area(RESERVE, -16, 6, -3, 19)

    def soil_plan(build):
        for column in range(8):
            yield "soil", [(soil[0]+2+column, GROUND, soil[1]+3+row) for row in range(4)]

    def marsh_plan(build):
        x, z = marsh[0]+4, marsh[1]+4
        for a in (0, 2):
            for b in (0, 2):
                yield "basin", [(x+a+c, GROUND-depth, z+b+d) for c in (0, 1) for d in (0, 1) for depth in (0, 1)]
        for index in range(4):
            yield "reed", [(x+index, FLOOR, z-1)]
            yield "reed", [(x+index, FLOOR, z+4)]

    def wood_plan(build):
        for index in range(10):
            yield ("fern", "palm", "bulb")[index % 3], [(wood[0]+1+(index % 5)*3, FLOOR, wood[1]+3+index//5*4)]

    def meadow_plan(build):
        for index in range(3):
            x, z = meadow[0]+2+index*4, meadow[1]+6
            yield "flower", [(x-1, FLOOR, z+2)]
            yield "flower", [(x+1, FLOOR, z+2)]
            yield "hive", [(x, FLOOR, z)]

    def hives(story):
        return [(x, FLOOR, z) for x, z in sorted(story.task(7, 6).tiles("hive"))[:3]]

    return Mission("B08", "B08 - Life", RESERVE, [
        Order("Collect the three microbe cultures", "Rings on each vial give its number.",
              "Take the vial with one ring, then two, then three.",
              ((at(-14, -4), "two"), (at(-12, 0), "three"), (at(-14, 4), "one")), (2, 0, 1), at(-9, -7), item="cultures"),
        Spots("Build a compact laboratory", "The enclosure keeps the dust away.",
              "Pick up both parts, then press E / Y at the laboratory.",
              cells=(at(-2, 3), at(12, -4)), item=("enclosure", "analyser"), station=at(-6, -4),
              cost={"enclosure": 1, "analyser": 1}, product="laboratory"),
        Tend("Grow two tanks of algae", "A dark tank does not grow.",
             "Press E / Y at each machine whose grey column falls under the golden mark.",
             ((at(0, -9), "sun", 3.4), (at(0, -5), "drop", 2.8), (at(0, -1), "leaf", 4.)), 16.,
             (at(3, -7), at(3, -4)), "reed"),
        Build("Spread thirty-two blocks of rich soil", "Growing soil and cultures make the ground alive.",
              "Press N until the field is complete.", soil, ("soil",), soil_rules, soil_plan),
        Build("Dig a wetland with a planted shore", "Four by four, two blocks deep, reeds all around.",
              "Press N until the wetland is complete.", marsh, ("basin", "reed"), wetland_rules, marsh_plan),
        Build("Plant ten trees of three species", "A single species falls ill at once. Leave some space.",
              "Press N until the grove is complete.", wood, ("fern", "palm", "bulb"), forest_rules, wood_plan),
        Build("Install three pollinator shelters", "They only stay close to flowers.",
              "Press N until the meadow is complete.", meadow, ("hive", "flower"), hive_rules, meadow_plan),
        Spots("Release the pollinators", "Open each shelter and let them reach the flowers.",
              cells=hives, look="fit", model="swarm", wait=6.),
        Web("Balance plants, grazers and hunters", "Each species feeds the next one, which eats it in return.",
            "Release plants twice, grazers three times and hunters once.",
            [Dial(at(-2, 9), 12, 13, 20, style="gauge", name="Plants"), Dial(at(2, 9), 5, 12, 20, style="gauge", name="Grazers"),
             Dial(at(0, 14), 5, 10, 20, style="gauge", name="Hunters")],
            ((2, 1, 0), (-1, 2, 1), (0, -1, 2))),
        Tend("Keep the forest stable", "Water, food and diversity hold together.",
             "Press E / Y at each machine whose grey column falls under the golden mark.",
             ((at(20, -4), "drop", 3.), (at(20, 0), "leaf", 2.4), (at(16, 1), "circle", 3.6)), 30.),
    ])


def orbital():
    at, middle = places(LAUNCH), center(LAUNCH)
    yard = area(LAUNCH, -13, -2, 8, 17)

    def plan(build):
        for column in range(9):
            yield "slab", [(yard[0]+6+column, GROUND, yard[1]+5+row) for row in range(9)]
        yield "service", [(yard[0]+5, FLOOR, yard[1]+7)]
        yield "service", [(yard[0]+5, FLOOR, yard[1]+11)]

    def pad(story):
        return pad_center(story.task(8, 2), 9)

    def loading(story):
        x, y, z = pad(story)
        return [(x, y, z+3)]

    def post():
        x, y, z = at(-9, -11)
        for a in range(3):
            for level in range(3):
                yield (x+a, y+level, z), HULL if level != 1 else GLASS
        for level in range(3, 7):
            yield (x+1, y+level, z), FRAME
        yield (x+1, y+7, z), GREEN

    return Mission("B09", "B09 - The Orbital Call", LAUNCH, [
        Spots("Mine six heatproof ores", "Dark rocks stand on the eastern edge.",
              cells=(at(12, 19), at(16, 15), at(20, 10)), item="heatproof ore", amount=2),
        Spots("Make three engine modules and a cartridge", "The industrial terminal keeps the plans.",
              "Press E / Y four times at the workshop.",
              station=at(-14, -5), presses=4, product="engine module", takes={"heatproof ore": 12}),
        Build("Pave a launch pad with two service posts", "Nine by nine, flat and clear.",
              "Press N until the pad is complete.", yard, ("slab", "service"), pad_rules(9, False, 2), plan),
        Order("Stack the rocket", "Heavy parts carry the light ones.",
              "Load the engine, the tank, the body, then the nose.",
              ((at(-4, -8), "body"), (at(0, -8), "engine"), (at(4, -8), "nose"), (at(8, -8), "tank")), (1, 3, 0, 2),
              at(2, -13), item="rocket"),
        Spots("Assemble the satellite", "Its sensor looks down at the planet.",
              "Pick up the four parts, then press E / Y at the workbench.",
              cells=(at(-15, 4), at(-17, 10), at(-3, 19), at(5, 20)), item=("strut", "dish", "battery", "sensor"),
              station=at(-15, 1), cost={"strut": 1, "dish": 1, "battery": 1, "sensor": 1}, product="satellite"),
        Spots("Load the satellite in the nose", "The loading rail comes from the edge of the pad.",
              cells=loading, look="fit", takes={"satellite": 1}),
        Loads("Raise the mast of the control post", "The further from the mast, the stronger a crate pulls.",
              "Put three studs on the far plate, two in the middle and one near the mast.",
              Rig("mast", "mast", middle(-8, -11), ((at(-14, -15), 1), (at(-12, -15), 3), (at(-10, -15), 2)),
                  ((at(-10, -11), 1), (at(-12, -11), 2), (at(-14, -11), 3)), 14, 3), post),
        Order("Rebuild the launch sequence", "Each step waits for the previous one.",
              "Touch the check mark, the link, the key, then the arrow.",
              ((at(-2, -17), "key"), (at(2, -17), "check"), (at(6, -17), "up"), (at(10, -17), "link")), (1, 3, 0, 2),
              at(-6, -17)),
        Order("Choose the path of the rocket", "One path crosses the position of the fleet.",
              "Choose the desk which bears the sign of the fleet.",
              ((at(10, -12), "eye"), (at(14, -10), "fleet"), (at(14, -14), "away")), (1,), at(7, -12)),
        Hold("Launch and call the fleet", "Every lamp must be steady before the button.",
             "Press E / Y, wait for the lamps, then press E / Y again.", at(-5, -12), 8., True),
    ])


def colony():
    at = places(PLAIN)
    homes = area(PLAIN, -24, -22, 0, -6)
    commons = area(PLAIN, 6, -24, 22, -8)
    field = area(PLAIN, 6, 8, 27, 29)
    rocks = [(PLAIN[0]+x, FLOOR, PLAIN[1]+z) for x, z in ((12, 14), (19, 22), (15, 19))]

    def homes_plan(build):
        for a, b in ((2, 2), (12, 2), (2, 10), (12, 10)):
            yield from house(homes[0]+a, homes[1]+b, 3, 2, (("bed", 0, 1), ("bed", 1, 1), ("bed", 2, 1)))

    def commons_plan(build):
        yield from house(commons[0]+4, commons[1]+4, 6, 5, wall="glass")

    def field_plan(build):
        for column in range(15):
            yield "track", [(field[0]+3+column, GROUND, field[1]+3+row) for row in range(15)]
        for a in (0, 14):
            for b in (0, 14):
                yield "beacon", [(field[0]+3+a, FLOOR, field[1]+3+b)]

    def doors(story):
        """Free cell in front of each home."""
        result = []
        for room in story.task(9, 0).rooms():
            if room.doors and room.contents["bed"]:
                x, y, z = room.doors[0]
                a, b = next(way for way in AROUND if (x-way[0], z-way[1]) in room.floor)
                result.append((x+a, y, z+b))
        return sorted(result)[:4]

    return Mission("B10", "B10 - The First Breath", PLAIN, [
        Build("Build four homes for twelve settlers", "Twelve names stand on the arrival list.",
              "Press N until the homes are complete.", homes,
              ("wall", "glass", "door", "roof", "skylight", "bed"), housing_rules, homes_plan, batch=4),
        Spots("Bring power and water to each home", "A dark home is not connected.",
              cells=doors, per=2, look="fit", model="lamp"),
        Build("Build a common hall", "Room for everyone, in the shape you like.", "Press N until the hall is complete.",
              commons, ("wall", "glass", "door", "roof", "skylight"), hall_rules, commons_plan, batch=3),
        Spots("Store thirty units of water and food", "Greenhouse and tank already fill the crates.",
              "Pick up the six crates, then press E / Y at the depot.",
              cells=(at(-27, 0), at(-25, 4), at(-22, 0), at(-27, 14), at(-24, 17), at(-21, 13)),
              item=("water", "water", "water", "food", "food", "food"), amount=10, station=at(-26, -7),
              cost={"water": 30, "food": 30}),
        Pipes("Bring the power of the reactor to the three districts", "Current lights up the cables it reaches.",
              "Start from the reactor, on the western side: turn each cable until the next one shines.",
              grid(at, (-17, -14, -11, -8), (-3, 0, 3, 6)),
              (((0, 2), (1, 2)), ((1, 2), (1, 1)), ((1, 1), (0, 1)), ((0, 1), (0, 0)), ((1, 1), (1, 0)), ((1, 0), (2, 0)),
               ((1, 2), (1, 3)), ((1, 3), (0, 3)), ((1, 2), (2, 2)), ((2, 2), (2, 1)), ((2, 1), (3, 1)), ((3, 1), (3, 0)),
               ((2, 2), (2, 3)), ((2, 3), (3, 3)), ((3, 3), (3, 2))),
              ((0, 2), 3), (((0, 0), 2), ((3, 0), 2), ((3, 2), 1)), (1, 2, 1, 1, 3, 1, 1, 2, 1, 3, 2, 1, 1, 2, 3, 1), "power"),
        Spots("Light the three climate beacons", "Water, air, warmth and plants add up.",
              cells=(at(-14, 20), at(-2, 30), at(30, 0)), look="fit", model="tower",
              gauges=(at(-2, 9), (35, 50, 65, 85), 80, 100)),
        Build("Clear and pave the landing field", "Four beacons mark the corners. Nothing in the middle.",
              "Press N until the landing field is complete.", field, ("track", "beacon"), pad_rules(15, True),
              field_plan, rocks=rocks, batch=2),
        Beam("Send the guiding light to the landing field", "Follow the beam: each mirror throws it where its arrow points.",
             "Turn the mirrors along the path west, south, east, north, then east.", at(2, 12), 0,
             ((at(2, 18), 1), (at(-6, 18), 2), (at(-6, 26), 0), (at(4, 26), 3), (at(4, 22), 0)),
             (at(-2, 18), at(-6, 22), at(-1, 26), at(7, 22))),
        Spots("Step out without a helmet", "The monitor tells when the air is safe.",
              "Press E / Y at the monitor, then at the airlock.",
              cells=(at(-6, 14), at(-10, 14)), ordered=True, desk=True, look="fit", model="lamp"),
        Hold("Clear the fleet to land", "Every lamp of the arrival list must shine.",
             "Press E / Y, wait for the lamps, then press E / Y again.", at(2, 2), 6., True, 6),
    ])


def missions():
    return [build() for build in (crash, energy, water, garden, signal, industry, atmosphere, life, orbital, colony)]


def extension():
    """Free building around the colony once the story is over."""
    x, z = PLAIN
    return Build("Extend the colony as you like", "The planet is yours to shape.", None, (x-36, z-36, x+36, z+36),
                 ("wall", "glass", "door", "roof", "skylight", "bed", "tray", "soil", "slab", "basin", "reed", "flower",
                  "fern", "palm", "bulb", "hive", "lamp"), None, lambda build: ())


