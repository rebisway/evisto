"""Progress of each scenario, read from its saved data for the start screen."""

from functools import lru_cache

from .campaign import ARCHIVES, AWAKENING, DEPTHS, FORGE, GRID, ISLANDS, OBSERVATORY, SANCTUARY, SAVE_KEY, TEMPLE, VILLAGE
from .i18n import tr, translate
from .sandbox import FREE, FREE_SAVE, TUTORIAL, TUTORIAL_SAVE

# Missions of the first campaign: scenario, its key in the save and the stage which ends it.
VALLEY = ((AWAKENING, AWAKENING, 10), (VILLAGE, "village", 10), (FORGE, "forge", 9), (TEMPLE, "temple", 11),
          (OBSERVATORY, "observatory", 10), (DEPTHS, "depths", 9), (GRID, "power_grid", 1),
          (ISLANDS, "islands", 10), (ARCHIVES, "archives", 10), (SANCTUARY, "sanctuary", 10))


def finished(name, quest):
    """Whether a mission of the first campaign is complete."""
    last = next(entry[2] for entry in VALLEY if entry[0] == name)
    if name == AWAKENING:
        return quest.step >= last
    return quest.online if name == GRID else quest.stage >= last


@lru_cache(maxsize=None)
def outline(plot):
    """Title and number of objectives of each mission of an expedition."""
    return tuple((mission.title, len(mission.tasks)) for mission in plot.missions())


def valley(saved, maps):
    """Missions done, part of the present one and its title."""
    for index, (name, key, last) in enumerate(VALLEY):
        state = saved.get(key) or {}
        if name == AWAKENING:
            stage = (state.get("survival") or {}).get("step", 0)
        else:
            stage = int(state.get("online", False)) if name == GRID else state.get("stage", 0)
        if stage < last:
            return index, stage/last, maps[name]["title"]
    return len(VALLEY), 0., ""


def expedition(story, plot):
    missions = outline(plot)
    index = story.get("mission", 0)
    if index >= len(missions):
        return len(missions), 0., ""
    title, steps = missions[index]
    return index, story.get("step", 0)/steps, title


def progress(ui, scenario, plots, maps):
    """Line of text and part done, from 0 to 1 or None without a bar."""
    if scenario == TUTORIAL:
        done = bool(ui.data.get(TUTORIAL_SAVE))
        return translate("Completed" if done else "Learn the controls"), 1. if done else None
    if scenario == FREE:
        edits = len((ui.data.get(FREE_SAVE) or {}).get("edits", ()))
        return tr("Blocks changed: {0}", edits) if edits else translate("Build what you like"), None
    if scenario in plots:
        plot = plots[scenario]
        saved, count = ui.data.get(plot.save_key), len(outline(plot))
        state = expedition(saved.get("story", {}), plot) if saved else None
    else:
        saved, count = (ui.data.get(SAVE_KEY) or {}).get("campaign"), len(VALLEY)
        state = valley(saved, maps) if saved else None
    if state is None:
        return tr("{0} missions", count), 0.
    index, part, title = state
    if index >= count:
        return translate("Completed"), 1.
    return f"{index}/{count}  |  {translate(title)}", (index+part)/count
