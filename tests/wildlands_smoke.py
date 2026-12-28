"""Fast gameplay regression checks for the packaged Wildlands modules."""

import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sample = Path(__file__).resolve().parents[1] / "samples" / "wildlands"
sys.path.insert(0, str(sample / "packages"))

from wildlands_evisto.camera import view
from wildlands_evisto.game import Game
from wildlands_evisto.terrain import GRASS, PLANK, SAND, SAVE
from wildlands_evisto.watchtower import ANSWER, BRIDGE, CONSOLE, MARKERS


def exploration():
    game = Game({"version": 1, "seed": 471972})
    assert not game.creative and not game.challenge
    assert game.target()[0] is not None
    assert game.mine(game.target()) and game.craft(0)
    assert game.counts[PLANK] == 4
    assert game.chart.mark(game.pos[0], game.pos[2])
    game.third_person = True
    assert Game(game.snapshot()).snapshot() == game.snapshot()


def creative():
    game = Game(size=(45, 54, 30), creative=True)
    assert game.fly and game.world.block(36, 13, 30) == GRASS
    game.slot = game.palette.index(SAND)
    assert game.build(((36, 13, 30), (36, 14, 30), GRASS))
    assert game.counts[SAND] == 0
    assert Game(game.snapshot()).world.block(36, 14, 30) == SAND

    game.pos = [18.5, 14., 16.5]
    game.pitch = game.yaw = 0.
    game.world.change(18, 15, 20, PLANK)
    hit, distance = game.trace()
    _, focus, avatar = view(game.world, game.eye(), game.facing(), game.yaw, True, distance)
    assert hit[0] == (18, 15, 20) and avatar and focus[2] == 20
    for x in (18, 19):
        for y in range(14, 18):
            game.world.change(x, y, 15, PLANK)
    assert not view(game.world, game.eye(), game.facing(), game.yaw, True, distance)[2]


def watchtower():
    game = Game(tower=True)
    assert game.mode == "journal" and not game.unlimited
    for _, _, z in BRIDGE:
        game.pos = [18.5, 8, z-.5]
        assert game.challenge.interact(game)
    for point in MARKERS:
        game.pos = list(point)
        assert game.challenge.interact(game)
    game.pos = list(CONSOLE)
    game.challenge.interact(game)
    assert game.mode == "beacon" and not game.challenge.try_light(game)
    game.challenge.dials = list(ANSWER)
    assert game.challenge.try_light(game)
    game = Game(game.snapshot())
    assert game.mode == "finale" and game.challenge.pending
    assert game.challenge.finish_finale(game) and game.unlimited
    assert game.build((None, (21, 8, 27), 0))
    game.challenge.start_finale(game)
    assert not game.challenge.finish_finale(game)
    assert Game(game.snapshot()).snapshot() == game.snapshot()


def verify_vulkan_save(path):
    with Path(path).open(encoding="utf-8-sig") as file:
        project = json.load(file)
    data = project["script_data"]
    state = (json.loads(data) if isinstance(data, str) else data)[SAVE]
    assert "watchtower" in state and not state["watchtower"]["lit"]
    assert state["stock"][1] == len(BRIDGE)
    assert state["chart"]["seen"]


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run the Wildlands checks with Python assertions enabled.")
    if len(sys.argv) > 1:
        verify_vulkan_save(sys.argv[1])
        print("Saved Vulkan scenario: OK")
    else:
        exploration()
        creative()
        watchtower()
        print("Wildlands Python: exploration, construction, camera, bridge, finale and reload OK")
