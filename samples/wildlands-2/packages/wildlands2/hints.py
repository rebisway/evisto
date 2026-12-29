"""Help on request, in three steps: a clue, the place to go, then the solution."""

from .awakening import Awakening

DEFAULT = "Stand at the golden beam and press E / Y."
# Clue and solution of each objective; None stands for the default solution.
HINTS = {
    "awakening": {
        0: ("Follow the pale reeds: they grow along the spring.", None),
        1: ("Fallen trunks are enough. Flint lies by the water.", "Pick up 12 logs and 2 flints west of the camp."),
        2: ("The workbench waits near the camp.", None),
        3: ("Four posts carry a roof. The shape is yours.", "Press N until the founders' shelter is complete."),
        4: ("Dry planks and flint give sparks.", None),
        5: ("Coal shows behind the waterfall.", "Take 4 coal pieces, then press E / Y twice in the cave."),
        6: ("Three engraved stones lead upstream.", None),
        7: ("Count the notches under each engraved symbol.", "From left to right: leaf, river, dawn."),
        8: ("A slab rings hollow under the altar.", None),
        9: ("The slot has the shape of the tablet.", None)},
    "forgotten-village": {
        "square": ("Follow the old road markers.", None),
        "rubble": ("Mossy rubble hides the well.", None),
        "bucket": ("A bucket lies near the well.", None),
        "well": ("Eight stones repair the well.", "Press E / Y at the well, once to repair it and once to draw water."),
        "flax": ("Tall flax grows behind the houses.", None),
        "rope": ("Six fibres make one rope.", None),
        "bridge": ("The old piers show both ends of the bridge.", "Press E / Y at the edge until six spans are laid."),
        "fragments": ("Look in the house, the attic and the mill.", None),
        "map_table": ("The river must flow from one fragment to the next.", "Turn the green fragment until its river meets the blue marks."),
        "statue": ("Each arm once pointed at its golden shadow.", "Turn the grey arrow until it lies above the golden arrow."),
        "lever": ("The rope reaches the ring behind the statue.", None),
        "ledger": ("The plan of the forge sleeps in the archives.", None)},
    "ancient-forge": {
        "outcrop": ("Green and rusty stains betray the ores.", None),
        "copper": ("Copper colours the western rock green.", None),
        "iron": ("Iron rusts along the eastern wall.", None),
        "wood": ("Dry wood is stacked near the hearth.", None),
        "clay": ("Clay lies in the middle of the quarry.", None),
        "bench": ("A raw copper sample reinforces the pickaxe.", None),
        "hearth": ("A closed hearth turns wood into charcoal.", None),
        "kiln": ("Compare the crucible with the engraved mold.", "Empty the crucible, then add copper, copper and iron."),
        "mold": ("Fire the clay mold before casting.", "Press E / Y twice: once for the mold, once for the key."),
        "anvil": ("The two gears must have the same size.", "Enlarge the blank twice, up to twelve teeth."),
        "console": ("Every wheel is ready: start the forge.", None)},
    "water-temple": {
        "gate": ("The bronze lock matches your key.", None),
        "bench": ("Metal edges make a bucket watertight.", None),
        "spring": ("Water rises to the west of the entrance.", None),
        "intake": ("Moss is thickest where water is blocked.", None),
        "channel": ("Water always runs down to the collector.", None),
        "wheel": ("Six even blades turn the wheel.", "Press E / Y six times at the wheel."),
        "conduit": ("Each conduit leads to one basin.", "Walk along each conduit and press E / Y at every step."),
        "basin": ("Match the grey marks with the golden ones.", "Fill the basins to 6, 3 and 8 units."),
        "valve": ("Three lamps must stay lit.", "Fill the basins to 6, 3 and 8 units, then open the valve."),
        "crystal": ("A blue glow answers behind the wall.", None),
        "generator": ("All the conduits meet at the generator.", None)},
    "observatory": {
        "ramp": ("Stone pillars mark the short way up.", "Press E / Y four times at the foot of the terrace."),
        "bench": ("A tube and two lenses make a spyglass.", None),
        "lens": ("Lenses shine in the store, the chest and the balcony.", None),
        "dome": ("The remaining arches show the curve.", "Press E / Y eight times at the dome."),
        "mounts": ("Three holders, three sizes.", "Swap the lenses until each one fills its frame."),
        "telescope": ("The Bird only shows at night.", None),
        "chart": ("Only the bright stars belong to the Bird.", "Mark 2,1 then 1,2 then 3,2 then 2,4 and press E / Y."),
        "mirror": ("Follow the light: each mirror throws it where its arrow points.",
                   "Send the light east, then north, then west to the projector."),
        "projector": ("The projector waits for a blue crystal.", None),
        "map": ("The largest star marks a shaft.", None)},
    "depths": {
        "equipment": ("Two new tools wait on the bench.", None),
        "hoist": ("A cable and a crank are missing.", "Press E / Y three times at the hoist."),
        "support": ("Cracked ceilings need props.", None),
        "drawbridge": ("The crates look alike, but the deck knows which ones are heavy.",
                       "Try the crates one by one, then keep the two which lower the deck the most."),
        "crystals": ("Conducting crystals pulse in the dark.", None),
        "plaques": ("Look at the arrows and count their notches.", None),
        "guide": ("The guide lacks two crystals.", None),
        "junction": ("Find the plaque with as many notches.", "Go left, then right, then straight ahead."),
        "generator": ("The lamps wait for one crystal.", None)},
    "power-grid": {
        "plans": ("The underground city keeps the plans.", None),
        "survey": ("Five foundations stand on the plateau.", None),
        "wire": ("Copper and crystal make conductors.", None),
        "generator": ("The empty rings fit two coils.", None),
        "segment": ("The line grows from the generator.", "Press E / Y along each line until it reaches its relay."),
        "frequency": ("Count the golden marks on the relay.", "Set the first three relays to 2, 4 and 6."),
        "regulator": ("One core and two capacitors are missing.", None),
        "switches": ("Copy the engraved row of lamps.", "Switch A and C on, and leave B off."),
        "pylon": ("The beam stops at the first obstacle.", None),
        "distribution": ("Wait for five steady lamps.", "Wait ten seconds, then press E / Y at the switch.")},
    "floating-islands": {
        "stone": ("Light stones float near the ground.", None),
        "bench": ("A light stone makes a light hook.", None),
        "counterweight": ("Studs give the weight of each crate. The platform must float at the golden marks.",
                          "Load nine studs in all: three and six, for example."),
        "lift": ("Three cores fit under the platform.", "Press E / Y four times on the platform."),
        "return_beacon": ("Mark the way back first.", None),
        "module": ("Shining crates hold the modules.", None),
        "grapple": ("A grapple post reaches the next island.", None),
        "launcher": ("Four parts make an aircraft.", "Press E / Y five times at the launcher."),
        "beacon": ("The banners show the way under the wind.", "Fly through the middle of each golden gate."),
        "land": ("The sanctuary lies beyond the last gate.", "Go down to the golden beam and press E / Y."),
        "ring": ("The grey arrow must follow the golden one.", "Turn each ring until both arrows are aligned."),
        "chest": ("The aligned rings release the chest.", None)},
    "ancient-memory": {
        "gate": ("The entrance bears the pattern of the ring.", None),
        "capsules": ("A sign floats above each capsule.", None),
        "projector": ("The notches in the rooms count the ages.", "Choose City, Mine, Water, Sky, Departure and press E / Y."),
        "register": ("One drawer opened with the last record.", None),
        "plans": ("Three tables are still lit.", None),
        "prototype": ("Emitters and receiver face each other.", "Press E / Y four times at the prototype."),
        "calibration": ("Listen, then play the same notes.",
                        "Low, high, middle, high, low. The lamps light up from the second listening."),
        "return_mode": ("One mode only carries images.", "Choose Welcome and press E / Y."),
        "sentinel": ("The keeper waits for the register.", None)},
    "great-return": {
        "depot": ("Six restored sites give six seals.", None),
        "worksite": ("Build from the ground up.", "Press E / Y at the worksite until the tower stands."),
        "feeds": ("Five relays feed the tower.", None),
        "replicas": ("Water, lightning, feather: three sockets.", None),
        "rings": ("Each ring drives the next one.", "Align the first ring, then the second, then the third."),
        "key_socket": ("The five inputs must stay steady.", "Wait fifteen seconds, then press E / Y at the socket twice."),
        "clear": ("Nothing may stand in the arrival zone.", None),
        "beacon": ("The builders need a welcome beacon.", None),
        "console": ("The last choice is yours.", "Press the confirmation button at the console.")},
}


def objective(session):
    """(mission, key, target cell) of the current objective, or None."""
    if not session.campaign:
        return None
    world = session.world
    mission = next(name for name, district in session.campaign.districts.items() if district.quest is world)
    position = session.local_position()
    if isinstance(world, Awakening):
        return (mission, world.step, world.target(position)) if world.step < len(world.steps) else None
    target = world.next_action(position)
    if not target:
        return None
    cell = target[0]
    if cell[1] < 0 <= position[1]:
        cell = world.layout["hoist"]      # the way down to an underground objective
    return mission, target[1], cell


class Help:
    """Level of help shown for the current objective."""

    def __init__(self):
        self.level = 0
        self.key = None

    def current(self, session):
        """Text and target to show, or None. A new objective hides the help."""
        goal = objective(session)
        key = goal and goal[:2]
        if key != self.key:
            self.key, self.level = key, 0
        if not self.level or not goal:
            return None
        clue, solution = HINTS[goal[0]][goal[1]]
        text = (clue, "Go to the golden beam.", solution or DEFAULT)[self.level-1]
        return text, goal[2] if self.level > 1 else None

    def ask(self, session):
        """Next level, then hide."""
        self.current(session)
        self.level = (self.level+1) % 4 if self.key else 0


def beam(ui, session, cell):
    """Golden beam above the target."""
    x, y, z = cell
    centre = 0. if isinstance(x, float) else .5
    region = next(d for d in session.campaign.districts.values() if d.quest is session.world)
    height = 5. if y < 0 else 16.
    at = region.position((x+centre, y+height/2, z+centre))
    return session.finale_meshes.instance(ui, "pulse", at, (.16, height, .16))
