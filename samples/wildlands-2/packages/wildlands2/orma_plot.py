"""What makes the second campaign: world, missions, light, scenes and texts."""

import math

from . import orma_scenes
from .orma import CRASH, RELICS, SITES, SUMMITS, Forest, Orma
from .orma_items import JOURNAL
from .orma_missions import extension, missions
from .orma_shader import ORMA_SHADER
from .voxels import GROUND


class OrmaPlot:
    title = "The Dead Planet"
    save_key = "wildlands2_orma_world"
    background = "#b88a76"
    shader = ORMA_SHADER
    journal = JOURNAL
    spawn = (CRASH[0]+.5, GROUND+1., CRASH[1]+8.5)
    heading = math.pi
    world, scenery = Orma, Forest
    missions = staticmethod(missions)
    extension = staticmethod(extension)
    extras = staticmethod(orma_scenes.extras)
    play = staticmethod(orma_scenes.play)

    @staticmethod
    def climate(story):
        """State of the planet, from 0 to 1, for the progress reached."""
        if story.over:
            return .99
        if story.index == 9 and story.step > 5:
            return .78
        return (0., 0., 0., .02, .06, .06, .06, .42, .70, .70)[story.index]

    @staticmethod
    def clouds(story):
        return (0, 0, 0, 0, 1, 1, 1, 3, 3, 2, 1)[story.index]

    @staticmethod
    def masked(story):
        """Whether the player still needs a helmet."""
        return story.index*10+story.step > 0 and story.index*10+story.step < 99

    @staticmethod
    def safe(session):
        story, (x, _, z) = session.world, session.position
        if story.index >= 7:
            return True
        reached = [mission.site for mission in story.missions[:story.index+1]]
        if story.index >= 4:
            reached.append(RELICS)
        if story.index >= 6:
            reached += SUMMITS
        return any(math.hypot(x-a, z-b) < SITES.get((a, b), 34)+6 for a, b in reached)

    @staticmethod
    def air(brush, session):
        """Dust of the desert, then light rain from time to time."""
        if session.climate < .3:
            brush.weather("dust", 90, .05, 6.)
        elif session.world.index in (7, 8) and (brush.clock/70) % 1. < .3:
            brush.weather("drop", 160, 2.)
