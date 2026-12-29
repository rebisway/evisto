"""Hidden keepsakes of the campaigns: places, texts and models."""

from .voxels import BRONZE, VIOLET
from .world import COPPER, LIT, WATER

REACH = 1.9
CRATE = .8                   # side of the crates to push


class Secret:
    """`cell` is the free cell which holds it, `side` its direction in the area named by `region`.

    With `plates`, it stays hidden until each of these cells carries one of the `crates`.
    """

    def __init__(self, region, cell, side, name, note, crates=(), plates=()):
        self.region, self.cell, self.side, self.name, self.note = region, cell, side, name, note
        self.crates, self.plates = crates, plates


VALLEY = (
    Secret("A01", (1010, 73, 984), "west", "Child's whistle", "Someone taught the birds of the camp this very tune."),
    Secret("A02", (1031, 73, 1057), "northwest", "Weaver's comb", "Forty names are carved on it, one for each weaver."),
    Secret("A03", (1044, 73, 1123), "north", "Smith's thimble", "Too small for a hand: it capped the first key."),
    Secret("A04", (1052, 73, 1170), "southeast", "Clay fish", "It was thrown in the basins to wish for rain."),
    Secret("A05", (1056, 73, 1246), "east", "Star button", "The watchers wore one for each night without clouds."),
    Secret("A06", (1048, 73, 1313), "south", "Miner's candle", "It never burned: it was kept for the day of the return."),
    Secret("A07", (1031, 73, 1449), "northwest", "Copper beetle", "Lightning struck it twice. It still hums a little."),
    Secret("A08", (1058, 73, 1499), "southeast", "Kite ribbon", "The first islands were reached by the wind alone."),
    Secret("A09", (1063, 102, 1640), "northeast", "Blank page", "The last archivist left room for your story."),
    Secret("A10", (1036, 102, 1722), "northwest", "House key", "It opens a door in the city beyond the portal."),
    Secret("A07", (1035, 73, 1424), "southwest", "Porter's hook", "Two crates, two plates: the porters weighed every load.",
           ((1034, 73, 1423), (1036, 73, 1426)), ((1038, 73, 1426), (1032, 73, 1422))),
)
ORMA = (
    Secret("B01", (68, 96, 105), "southwest", "Mission badge", "The name on it was scratched out on purpose."),
    Secret("B02", (111, 80, 235), "west", "Glass bead", "Lightning on sand makes them. There were storms here."),
    Secret("B03", (302, 83, 188), "east", "River pebble", "Polished by a stream nobody has seen for ages."),
    Secret("B04", (280, 78, 296), "northwest", "Fossil seed", "It looks like the ones the ship carried."),
    Secret("B05", (412, 89, 246), "west", "Tuning fork", "It gives the first note of the station."),
    Secret("B06", (526, 92, 302), "southeast", "Toy digger", "Even the builders of machines had children."),
    Secret("B07", (343, 87, 399), "southwest", "Wind chime", "It had been silent since the air went thin."),
    Secret("B08", (248, 78, 501), "west", "Amber bee", "The planet had its own bees, long ago."),
    Secret("B09", (566, 106, 569), "east", "Star chart", "One star is circled: the sun of the refugees."),
    Secret("B10", (351, 83, 381), "northwest", "Painted stone", "A house, a tree, two suns. The same dream as yours."),
    Secret("B02", (189, 61, 246), "east", "Cargo seal", "It closed a crate which nobody came to collect.",
           ((187, 61, 244), (190, 61, 248)), ((192, 61, 248), (186, 61, 247))),
)


def shrine(valley):
    """A gem on its base, as (centre, extent, material) boxes around the middle of the cell."""
    metal, gem = (COPPER, WATER) if valley else (BRONZE, VIOLET)
    yield (0, -.44, 0), (.5, .12, .5), metal
    yield (0, -.34, 0), (.3, .1, .3), metal
    for size, height in ((.14, -.2), (.26, -.08), (.32, .06), (.22, .2), (.1, .31)):
        yield (0, height, 0), (size, .13, size), gem
    for x in (-.2, .2):
        yield (x, -.24, 0), (.06, .2, .06), LIT
